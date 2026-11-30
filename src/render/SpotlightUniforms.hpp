#pragma once

#include "../math/Vec3.hpp"

#include <array>

namespace umbra {
class ShaderProgram;
struct SceneLight;

struct Spotlight {
    std::array<float, 16> viewProjection;
    Vec3 direction;
};

class SpotlightUniforms {
public:
    explicit SpotlightUniforms(const ShaderProgram& program);
    void upload(const SceneLight& light, const Spotlight& spotlight) const;

private:
    int viewProjection_;
    int position_;
    int direction_;
    int coneCosines_;
    int range_;
    int intensity_;
    int shadowDepth_;
};
}
