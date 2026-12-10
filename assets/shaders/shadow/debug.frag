#version 330 core

in vec2 vUv;
out vec4 fragmentColor;

uniform sampler2DArray uShadowDepth;
uniform vec2 uDepthRange;
uniform int uDepthLayer;

void main() {
    float depth = texture(uShadowDepth, vec3(vUv, float(uDepthLayer))).r;
    float nearPlane = uDepthRange.x;
    float farPlane = uDepthRange.y;
    float distanceToLight = nearPlane * farPlane / (farPlane - depth * (farPlane - nearPlane));
    float shade = 1.0 - clamp((distanceToLight - nearPlane) / (farPlane - nearPlane), 0.0, 1.0);
    fragmentColor = vec4(vec3(shade), 1.0);
}
