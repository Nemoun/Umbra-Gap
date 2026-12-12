#include "ShadowPass.hpp"

#include "../scene/SceneSnapshot.hpp"

#include <GL/glew.h>

#include <stdexcept>

namespace umbra {
ShadowPass::ShadowPass() : ShadowPass(maxSceneLights, resolution) {}

ShadowPass::ShadowPass(int layers, int side) : side_(side) {
    glGenTextures(1, &depthTexture_);
    glBindTexture(GL_TEXTURE_2D_ARRAY, depthTexture_);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_DEPTH_COMPONENT24, side_, side_,
                 layers, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    constexpr float border[] = {1.0f, 1.0f, 1.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_BORDER_COLOR, border);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);

    glGenFramebuffers(1, &framebuffer_);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, depthTexture_, 0, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    const auto status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        glDeleteFramebuffers(1, &framebuffer_);
        glDeleteTextures(1, &depthTexture_);
        throw std::runtime_error("Shadow depth framebuffer is incomplete");
    }
    glGenQueries(static_cast<GLsizei>(timers_.size()), timers_.data());
}

ShadowPass::~ShadowPass() {
    glDeleteQueries(static_cast<GLsizei>(timers_.size()), timers_.data());
    glDeleteFramebuffers(1, &framebuffer_);
    glDeleteTextures(1, &depthTexture_);
}

void ShadowPass::begin(int layer, bool clearDepth) const {
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, depthTexture_, 0, layer);
    glViewport(0, 0, side_, side_);
    glEnable(GL_DEPTH_TEST);
    if (clearDepth) glClear(GL_DEPTH_BUFFER_BIT);
}

void ShadowPass::end() const {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ShadowPass::bindDepthTexture(int unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D_ARRAY, depthTexture_);
}

std::optional<double> ShadowPass::gpuMilliseconds() {
    while (pendingTimers_ > 0) {
        const auto timer = timers_[oldestTimer_];
        GLint ready = GL_FALSE;
        glGetQueryObjectiv(timer, GL_QUERY_RESULT_AVAILABLE, &ready);
        if (!ready) break;
        GLuint64 nanos = 0;
        glGetQueryObjectui64v(timer, GL_QUERY_RESULT, &nanos);
        gpuMilliseconds_ = static_cast<double>(nanos) / 1000000.0;
        oldestTimer_ = (oldestTimer_ + 1) % timers_.size();
        --pendingTimers_;
    }
    return gpuMilliseconds_;
}

void ShadowPass::beginTiming() {
    gpuMilliseconds();
    if (pendingTimers_ < timers_.size()) {
        glBeginQuery(GL_TIME_ELAPSED, timers_[(oldestTimer_ + pendingTimers_) % timers_.size()]);
        timing_ = true;
    }
}

void ShadowPass::endTiming() {
    if (timing_) {
        glEndQuery(GL_TIME_ELAPSED);
        ++pendingTimers_;
        timing_ = false;
    }
}
}
