#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aColor;

uniform vec2 uRotation;
uniform float uAspect;
uniform vec3 uEye;
uniform vec3 uRight;
uniform vec3 uUp;
uniform vec3 uForward;
uniform vec3 uCenter;
uniform vec3 uHalfSize;
uniform float uBrightness;

out vec3 vColor;

void main() {
    vec3 local = aPosition * uHalfSize;
    vec3 rotated = vec3(uRotation.x * local.x + uRotation.y * local.z,
                        local.y,
                        -uRotation.y * local.x + uRotation.x * local.z);
    vec3 offset = uCenter + rotated - uEye;
    vec3 view = vec3(dot(offset, uRight), dot(offset, uUp), -dot(offset, uForward));

    float nearPlane = 0.1;
    float farPlane = 100.0;
    float focalLength = 1.73;
    gl_Position = vec4(focalLength * view.x / uAspect, focalLength * view.y,
                       -(farPlane + nearPlane) / (farPlane - nearPlane) * view.z
                       - (2.0 * farPlane * nearPlane) / (farPlane - nearPlane),
                       -view.z);
    vColor = aColor * uBrightness;
}
