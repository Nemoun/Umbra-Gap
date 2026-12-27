#include "GameAudio.hpp"

#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace umbra {
namespace {
constexpr int rate = 22050;
constexpr const char* names[] = {"night","fountain","monitor","bell","glass-break",
    "shutdown","warning","online","lift","pickup","caught","escape","step","boot"};
static_assert(std::size(names)==int(Cue::Count));

// Authoring tools export little-endian mono PCM with the standard 44-byte header.
std::vector<short> readClip(const std::filesystem::path& file) {
    std::ifstream in(file,std::ios::binary);
    char header[44];
    if (!in.read(header,44)) return {};
    WAVEFORMATEX fmt{};
    DWORD size;
    std::memcpy(&fmt,header+20,16);
    std::memcpy(&size,header+40,4);
    if (std::memcmp(header,"RIFF",4) || std::memcmp(header+8,"WAVEfmt ",8) ||
        std::memcmp(header+36,"data",4) || fmt.wFormatTag!=WAVE_FORMAT_PCM ||
        fmt.nChannels!=1 || fmt.wBitsPerSample!=16 || fmt.nSamplesPerSec!=rate ||
        size%2 || size>rate*2*120) return {};
    std::vector<short> clip(size/2);
    if (!in.read(reinterpret_cast<char*>(clip.data()),size)) return {};
    return clip;
}
}

struct GameAudio::Output {
    HWAVEOUT device = nullptr;
    struct Block {
        WAVEHDR header{};
        short pcm[rate/60]{};
    };
    std::array<Block,4> blocks{};
    unsigned next = 0;
    bool paused = false;

    ~Output() {
        if (!device) return;
        waveOutReset(device);
        for (auto& b : blocks)
            if (b.header.dwFlags & WHDR_PREPARED)
                waveOutUnprepareHeader(device,&b.header,sizeof(WAVEHDR));
        waveOutClose(device);
    }
};

GameAudio::GameAudio() = default;
GameAudio::~GameAudio() = default;

void GameAudio::load(const std::filesystem::path& directory) {
    reset();
    for (std::size_t i=0; i<clips_.size(); ++i) {
        clips_[i] = readClip(directory/(std::string(names[i])+".wav"));
        if (clips_[i].empty()) std::fprintf(stderr,"Unavailable audio: %s.wav\n",names[i]);
    }
}

bool GameAudio::open() {
    WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,rate,rate*2,2,16,0};
    auto device = std::make_unique<Output>();
    if (waveOutOpen(&device->device,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR)
        return false;
    for (auto& b : device->blocks) {
        b.header.lpData = reinterpret_cast<char*>(b.pcm);
        b.header.dwBufferLength = sizeof(b.pcm);
        if (waveOutPrepareHeader(device->device,&b.header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR)
            return false;
    }
    output_ = std::move(device);
    return true;
}

void GameAudio::reset() {
    voices_ = {};
    loops_ = {};
    room_ = 0;
    if (output_) {
        waveOutReset(output_->device);
        output_->paused = false;
        output_->next = 0;
    }
}

void GameAudio::configure(bool sound, bool ambience) {
    if (!sound && enabled_) reset();
    enabled_ = sound;
    ambient_ = ambience;
}

void GameAudio::play(Cue cue, float gain) {
    const auto& clip = clips_[int(cue)];
    if (!enabled_ || clip.empty() || gain<=0) return;
    for (auto& v : voices_) {
        if (!v.clip) {
            v = {&clip,0,room_*.19f,gain};
            return;
        }
    }
}

float GameAudio::attenuation(Vec3 listener, Vec3 source, float range) {
    const float d = std::hypot(listener.x-source.x,listener.y-source.y,listener.z-source.z);
    const float t = std::clamp(1-d/range,0.f,1.f);
    return t*t*(3-2*t);
}

void GameAudio::listen(std::string_view region, Vec3 position, float monitorGain, bool inWorld) {
    // A and B are outdoors. Door B/C straddles the x=12 threshold.
    float outside = !region.empty() && (region.front()=='A' || region.front()=='B') ? 1.f : 0.f;
    if (region=="B/C") outside = std::clamp(.5f+(12-position.x)/.64f,0.f,1.f);
    room_ = inWorld ? 1-outside : 0;
    const float level = inWorld && ambient_ ? 1.f : 0.f;
    loops_[int(Cue::Night)].target = outside*level;
    constexpr float fountainGain = .15775f; // 25% of the previous 0.631 gain
    loops_[int(Cue::Fountain)].target = fountainGain*outside*level*attenuation(position,{-24.1f,.72f,-1.4f},12);
    loops_[int(Cue::Monitor)].target = monitorGain*level;
}

void GameAudio::render(short* samples, int count) {
    std::fill_n(samples,count,short{});
    if (!enabled_) return;
    constexpr int delay = rate*83/1000;
    for (int i=0; i<count; ++i) {
        float mix = 0;
        for (std::size_t j=0; j<loops_.size(); ++j) {
            const auto& clip = clips_[j];
            auto& loop = loops_[j];
            if (clip.empty()) continue;
            const float speed = j==int(Cue::Monitor) ? .018f : .00023f;
            loop.gain += (loop.target-loop.gain)*speed;
            mix += clip[loop.offset++]*loop.gain;
            if (loop.offset==clip.size()) loop.offset = 0;
        }
        for (auto& v : voices_) {
            if (!v.clip) continue;
            const auto& clip = *v.clip;
            if (v.offset<clip.size()) mix += v.gain*clip[v.offset];
            if (v.offset>=delay) mix += v.gain*v.echo*clip[v.offset-delay];
            if (++v.offset>=clip.size()+delay) v = {};
        }
        samples[i] = short(std::clamp(mix,-32767.f,32767.f));
    }
}

void GameAudio::pump(bool paused) {
    if (!output_ || !enabled_) return;
    auto& out = *output_;
    if (paused!=out.paused) {
        if (paused) waveOutPause(out.device);
        else waveOutRestart(out.device);
        out.paused = paused;
    }
    if (paused) return;
    // Keep a bounded queue. Never wait for the driver on a simulation step.
    for (std::size_t i=0; i<out.blocks.size(); ++i) {
        auto& b = out.blocks[out.next];
        if (b.header.dwFlags & WHDR_INQUEUE) break;
        render(b.pcm,int(std::size(b.pcm)));
        if (waveOutWrite(out.device,&b.header,sizeof(WAVEHDR))!=MMSYSERR_NOERROR) {
            output_.reset();
            break;
        }
        out.next = (out.next+1)%out.blocks.size();
    }
}
}
