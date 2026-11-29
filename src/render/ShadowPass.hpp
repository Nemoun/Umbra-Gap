#pragma once

namespace umbra {
class ShadowPass {
public:
    static constexpr int resolution = 1024;

    ShadowPass();
    ~ShadowPass();
    ShadowPass(const ShadowPass&) = delete;
    ShadowPass& operator=(const ShadowPass&) = delete;

    void begin() const;
    void end() const;
    void bindDepthTexture() const;

private:
    unsigned int framebuffer_ = 0;
    unsigned int depthTexture_ = 0;
};
}
