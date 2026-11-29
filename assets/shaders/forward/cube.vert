#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aColor;

uniform vec2 uRotation;
uniform float uAspect;

out vec3 vColor;

void main() {
    float pitch = 0.52;
    float cp = cos(pitch);
    float sp = sin(pitch);
    vec3 yawed = vec3(uRotation.x * aPosition.x + uRotation.y * aPosition.z,
                      aPosition.y,
                      -uRotation.y * aPosition.x + uRotation.x * aPosition.z);
    vec3 view = vec3(yawed.x, cp * yawed.y - sp * yawed.z,
                    sp * yawed.y + cp * yawed.z - 3.2);

    float nearPlane = 0.1;
    float farPlane = 20.0;
    float focalLength = 2.15;
    gl_Position = vec4(focalLength * view.x / uAspect, focalLength * view.y,
                       -(farPlane + nearPlane) / (farPlane - nearPlane) * view.z
                       - (2.0 * farPlane * nearPlane) / (farPlane - nearPlane),
                       -view.z);
    vColor = aColor;
}
