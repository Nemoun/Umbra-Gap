#version 330 core

layout (location = 0) in vec3 aPosition;
layout (location = 1) in vec3 aColor;
layout (location = 2) in vec3 aNormal;

layout (location = 3) in vec3 aFaceNormal;
layout (location = 4) in vec2 aUv;
layout (location = 5) in vec3 aInstanceCenter;
layout (location = 6) in vec3 aInstanceHalfSize;
layout (location = 7) in vec4 aInstanceStyle;

uniform vec2 uRotation;
uniform vec2 uPitch;
uniform mat4 uViewProjection;
uniform vec3 uCenter;
uniform vec3 uHalfSize;
uniform float uBrightness;
uniform vec3 uTint;
uniform bool uDecorating;
uniform float uBreeze;
uniform vec2 uPlant;

out vec3 vColor;
out vec3 vWorldPosition;
out vec3 vNormal;
flat out vec3 vTangent;
out vec2 vMaterialUv;
out vec2 vPanelPosition;
out vec3 vBoxPosition;
flat out vec2 vPaletteUv;
out vec2 vWaterUv;

vec3 rotateYaw(vec3 value) {
    vec2 yaw = uDecorating ? aInstanceStyle.xy : uRotation;
    return vec3(yaw.x * value.x + yaw.y * value.z,
                value.y,
                -yaw.y * value.x + yaw.x * value.z);
}

vec3 orient(vec3 value) {
    return rotateYaw(vec3(value.x, uPitch.x * value.y - uPitch.y * value.z,
                                   uPitch.x * value.z + uPitch.y * value.y));
}

void main() {
    vec3 halfSize = uDecorating ? aInstanceHalfSize : uHalfSize;
    vec3 local = aPosition * halfSize;
    vec3 normal = normalize((dot(aFaceNormal, aFaceNormal) > 0.0 ? aFaceNormal : aNormal) / halfSize);
    vec3 axis = abs(normal.x) > 0.72 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 tangent = normalize(axis - normal * dot(normal, axis));
    vec3 bitangent = cross(normal, tangent);
    vWorldPosition = (uDecorating ? aInstanceCenter : uCenter) + orient(local);
    vNormal = orient(normalize(aNormal / halfSize));
    if (uDecorating && uPlant.x > 0. && uBreeze >= 0.) {
        float height = clamp(.5+.5*aPosition.y,0.,1.);
        vec2 bend = uPlant.x*plantWind(aInstanceCenter.xz,uBreeze,uPlant.y);
        vWorldPosition.xz += bend*height*height;
        vNormal.y -= dot(vNormal.xz,bend)*height/max(halfSize.y,.01);
        vNormal = normalize(vNormal);
    }
    gl_Position = uViewProjection * vec4(vWorldPosition, 1.0);
    vTangent = orient(tangent);
    vMaterialUv = vec2(dot(local, tangent), dot(local, bitangent));
    vBoxPosition = aPosition;
    vPanelPosition = aPosition.xy;
    vColor = aColor * uBrightness * uTint;
    vPaletteUv = vec2(aInstanceStyle.w < 0.0 ? aUv.x : aInstanceStyle.w, aInstanceStyle.z);
    vWaterUv = aUv;
}
