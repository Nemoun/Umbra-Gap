#pragma once

#include <array>
#include <cstddef>
#include <optional>

namespace umbra {
class ShadowPass {
public:
    static constexpr int resolution = 1024;

    ShadowPass();
    ShadowPass(int layers, int side);
    ~ShadowPass();
    ShadowPass(const ShadowPass&) = delete;
    ShadowPass& operator=(const ShadowPass&) = delete;

    void begin(int layer, bool clearDepth = true) const;
    void end() const;
    void bindDepthTexture(int unit = 0) const;
    void beginTiming();
    void endTiming();
    std::optional<double> gpuMilliseconds();

private:
    int side_;
    unsigned int framebuffer_ = 0;
    unsigned int depthTexture_ = 0;
    std::array<unsigned int, 4> timers_{};
    std::size_t oldestTimer_ = 0;
    std::size_t pendingTimers_ = 0;
    bool timing_ = false;
    std::optional<double> gpuMilliseconds_;
};
}
