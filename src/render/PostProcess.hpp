#pragma once

#include "ShaderProgram.hpp"
#include "../scene/Appearance.hpp"

#include <array>
#include <optional>

namespace umbra {
struct CameraView;

struct PostEffects {
    bool ambientOcclusion = true;
    bool bloom = true;
    bool toneMapping = true;
};

class PostProcess {
public:
    explicit PostProcess(const std::filesystem::path& assets);
    ~PostProcess();
    PostProcess(const PostProcess&) = delete;
    PostProcess& operator=(const PostProcess&) = delete;

    void beginScene(int width, int height, Vec3 background);
    void composite(const CameraView& view, float focal, float nearPlane, float farPlane, bool occlusion,
                   bool nightSky, Vec3 moonDirection, const std::optional<RegionLook>& look);
    void outline(float nearPlane, float farPlane);
    std::optional<double> outlineGpuMilliseconds() { return outlineTimer_.poll(); }
    std::optional<double> occlusionGpuMilliseconds() { return occlusionTimer_.poll(); }
    void beginTransparency() const;
    void present(const PostEffects& effects, const std::optional<RegionLook>& look, Vec3 danger, bool grading) const;
    unsigned int sceneDepth() const { return depth_; }

private:
    struct Target {
        unsigned int framebuffer = 0;
        unsigned int texture = 0;
    };
    void resize(int width, int height);

    ShaderProgram occlusion_;
    ShaderProgram occlusionBlur_;
    ShaderProgram combine_;
    ShaderProgram outline_;
    ShaderProgram bloomExtract_;
    ShaderProgram bloomBlur_;
    ShaderProgram present_;
    int occlusionProjection_;
    int occlusionBasis_;
    int occlusionRange_;
    int contactProfile_;
    int blurOcclusionRange_;
    int blurOcclusionStep_;
    int combineRange_;
    int combineEnabled_;
    int skyEnabled_;
    int skyBasis_;
    int moonDirection_;
    int regionalSky_;
    int skyColors_;
    int fog_;
    int outlineRange_;
    int bloomStep_;
    int presentBloom_;
    int presentToneMap_;
    int presentGrade_, presentBalance_;
    int presentDanger_;

    unsigned int sceneFramebuffer_ = 0;
    unsigned int compositeFramebuffer_ = 0;
    std::array<unsigned int, 3> sceneColors_{};
    unsigned int depth_ = 0;
    unsigned int compositeColor_ = 0;
    std::array<Target, 2> occlusionTargets_{};
    std::array<Target, 2> bloomTargets_{};
    struct PassTimer {
        PassTimer();
        ~PassTimer();
        std::optional<double> poll();
        void begin();
        void end();
        std::array<unsigned int, 3> queries{};
        std::size_t oldest = 0;
        std::size_t pending = 0;
        std::optional<double> milliseconds;
    };
    PassTimer outlineTimer_;
    PassTimer occlusionTimer_;
    int width_ = 0;
    int height_ = 0;
};
}
