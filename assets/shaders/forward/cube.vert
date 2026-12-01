#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aColor;
layout (location = 2) in vec3 aNormal;

uniform vec2 uRotation;
uniform mat4 uViewProjection;
uniform vec3 uCenter;
uniform vec3 uHalfSize;
uniform float uBrightness;
uniform vec3 uTint;

out vec3 vColor;
out vec3 vWorldPosition;
flat out vec3 vNormal;

vec3 rotateYaw(vec3 value) {
    return vec3(uRotation.x * value.x + uRotation.y * value.z,
                value.y,
                -uRotation.y * value.x + uRotation.x * value.z);
}

void main() {
    vWorldPosition = uCenter + rotateYaw(aPosition * uHalfSize);
    gl_Position = uViewProjection * vec4(vWorldPosition, 1.0);
    vNormal = rotateYaw(aNormal);
    vColor = aColor * uBrightness * uTint;
}
