#pragma once

#include "../scene/SceneSnapshot.hpp"

#include <array>

namespace umbra {
class ShaderProgram;
using ShadowMatrix = std::array<float, 16>;
using ShadowMatrices = std::array<ShadowMatrix, maxSceneLights>;

class LightUniforms {
public:
    LightUniforms(const ShaderProgram& program, bool useColor, int count = maxSceneLights);
    void upload(const SceneLights& lights, const ShadowMatrices& matrices) const;

private:
    struct Locations {
        int viewProjection;
        int position;
        int direction;
        int coneCosines;
        int range;
        int intensity;
        int directional;
        int color;
    };
    std::array<Locations, maxSceneLights> lights_;
    int shadowDepth_;
    int count_;
};
}
