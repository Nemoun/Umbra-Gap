#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aColor;
layout (location = 2) in vec3 aNormal;

layout (location = 3) in vec3 aFaceNormal;

uniform vec2 uRotation;
uniform vec2 uPitch;
uniform mat4 uViewProjection;
uniform vec3 uCenter;
uniform vec3 uHalfSize;
uniform float uBrightness;
uniform vec3 uTint;

out vec3 vColor;
out vec3 vWorldPosition;
out vec3 vNormal;
flat out vec3 vTangent;
out vec2 vMaterialUv;
out vec2 vPanelPosition;
out vec3 vBoxPosition;

vec3 rotateYaw(vec3 value) {
    return vec3(uRotation.x * value.x + uRotation.y * value.z,
                value.y,
                -uRotation.y * value.x + uRotation.x * value.z);
}

vec3 orient(vec3 value) {
    return rotateYaw(vec3(value.x, uPitch.x * value.y - uPitch.y * value.z,
                                   uPitch.x * value.z + uPitch.y * value.y));
}

void main() {
    vec3 local = aPosition * uHalfSize;
    vec3 normal = normalize((dot(aFaceNormal, aFaceNormal) > 0.0 ? aFaceNormal : aNormal) / uHalfSize);
    vec3 axis = abs(normal.x) > 0.72 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 tangent = normalize(axis - normal * dot(normal, axis));
    vec3 bitangent = cross(normal, tangent);
    vWorldPosition = uCenter + orient(local);
    gl_Position = uViewProjection * vec4(vWorldPosition, 1.0);
    vNormal = orient(normalize(aNormal / uHalfSize));
    vTangent = orient(tangent);
    vMaterialUv = vec2(dot(local, tangent), dot(local, bitangent));
    vBoxPosition = aPosition;
    vPanelPosition = aPosition.xy;
    vColor = aColor * uBrightness * uTint;
}
