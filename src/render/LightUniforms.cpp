#include "LightUniforms.hpp"

#include "ShaderProgram.hpp"

#include <GL/glew.h>

#include <cmath>
#include <string>

namespace umbra {
LightUniforms::LightUniforms(const ShaderProgram& program, bool useColor, int count)
    : shadowDepth_(program.uniformLocation("uShadowDepth")), count_(count) {
    for (int i = 0; i < count_; ++i) {
        const std::string prefix = "uLights[" + std::to_string(i) + "].";
        const auto uniform = [&](const char* field) { return program.uniformLocation((prefix + field).c_str()); };
        lights_[i] = {uniform("viewProjection"), uniform("position"), uniform("direction"),
                      uniform("coneCosines"), uniform("range"), uniform("intensity"),
                      uniform("directional"), useColor ? uniform("color") : -1};
    }
}

void LightUniforms::upload(const SceneLights& lights, const ShadowMatrices& matrices) const {
    for (int i = 0; i < count_; ++i) {
        const auto& light = lights[i];
        const auto& location = lights_[i];
        glUniform1f(location.intensity, light.enabled ? light.intensity : 0.0f);
        if (light.enabled && light.intensity > 0.0f) {
            glUniformMatrix4fv(location.viewProjection, 1, GL_FALSE, matrices[i].data());
            glUniform3f(location.position, light.position.x, light.position.y, light.position.z);
            const float length = std::hypot(light.direction.x, light.direction.y, light.direction.z);
            glUniform3f(location.direction, light.direction.x / length, light.direction.y / length,
                        light.direction.z / length);
            glUniform2f(location.coneCosines, std::cos(light.outerAngle), std::cos(light.innerAngle));
            glUniform1f(location.range, light.range);
            glUniform1i(location.directional, light.directional);
            glUniform3f(location.color, light.color.x, light.color.y, light.color.z);
        }
    }
    glUniform1i(shadowDepth_, 0);
}
}
