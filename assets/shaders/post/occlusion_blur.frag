#version 330 core

in vec2 vUv;
out float visibility;

uniform sampler2D uSource;
uniform sampler2D uDepth;
uniform sampler2D uNormal;
uniform vec2 uStep;

void main() {
    float depth = viewDepth(texture(uDepth, vUv).r);
    vec3 normal = texture(uNormal, vUv).xyz;
    float sum = 0.0;
    float weights = 0.0;
    for (int i = -2; i <= 2; ++i) {
        vec2 uv = vUv + float(i) * uStep;
        float delta = abs(viewDepth(texture(uDepth, uv).r) - depth);
        float alignment = max(dot(normal, texture(uNormal, uv).xyz), 0.0);
        float edge = i == 0 ? 1.0 : exp(-12.0 * delta) * pow(alignment, 5.0);
        float weight = (3.0 - abs(float(i))) * edge;
        sum += texture(uSource, uv).r * weight;
        weights += weight;
    }
    visibility = sum / weights;
}
