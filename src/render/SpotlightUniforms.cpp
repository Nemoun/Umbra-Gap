#include "SpotlightUniforms.hpp"

#include "ShaderProgram.hpp"
#include "../scene/SceneSnapshot.hpp"

#include <GL/glew.h>

#include <cmath>

namespace umbra {
SpotlightUniforms::SpotlightUniforms(const ShaderProgram& program)
    : viewProjection_(program.uniformLocation("uLightViewProjection")),
      position_(program.uniformLocation("uLightPosition")),
      direction_(program.uniformLocation("uLightDirection")),
      coneCosines_(program.uniformLocation("uConeCosines")),
      range_(program.uniformLocation("uLightRange")),
      intensity_(program.uniformLocation("uLightIntensity")),
      shadowDepth_(program.uniformLocation("uShadowDepth")) {}

void SpotlightUniforms::upload(const SceneLight& light, const Spotlight& spotlight) const {
    glUniformMatrix4fv(viewProjection_, 1, GL_FALSE, spotlight.viewProjection.data());
    glUniform3f(position_, light.position.x, light.position.y, light.position.z);
    glUniform3f(direction_, spotlight.direction.x, spotlight.direction.y, spotlight.direction.z);
    glUniform2f(coneCosines_, std::cos(light.outerAngle), std::cos(light.innerAngle));
    glUniform1f(range_, light.range);
    glUniform1f(intensity_, light.enabled ? light.intensity : 0.0f);
    glUniform1i(shadowDepth_, 0);
}
}
