#version 330 core

in vec2 vUv;
out vec4 fragmentColor;

uniform sampler2D uDirect;
uniform sampler2D uAmbient;
uniform sampler2D uOcclusion;
uniform sampler2D uDepth;
uniform sampler2D uNormal;
uniform bool uUseOcclusion;

float upsampleVisibility() {
    ivec2 size = textureSize(uOcclusion, 0);
    vec2 pixel = vUv * vec2(size) - 0.5;
    ivec2 base = ivec2(floor(pixel));
    vec2 blend = fract(pixel);
    float depth = viewDepth(texture(uDepth, vUv).r);
    vec3 normal = texture(uNormal, vUv).xyz;
    float sum = 0.0;
    float weights = 0.0;
    for (int y = 0; y <= 1; ++y) {
        for (int x = 0; x <= 1; ++x) {
            ivec2 p = clamp(base + ivec2(x, y), ivec2(0), size - 1);
            vec2 uv = (vec2(p) + 0.5) / vec2(size);
            float delta = abs(viewDepth(texture(uDepth, uv).r) - depth);
            float alignment = max(dot(normal, texture(uNormal, uv).xyz), 0.0);
            float weight = (x == 0 ? 1.0 - blend.x : blend.x) * (y == 0 ? 1.0 - blend.y : blend.y);
            weight *= exp(-12.0 * delta) * pow(alignment, 5.0);
            sum += texelFetch(uOcclusion, p, 0).r * weight;
            weights += weight;
        }
    }
    return weights > 0.00001 ? sum / weights : 1.0;
}

void main() {
    vec3 ambient = texture(uAmbient, vUv).rgb;
    float visibility = uUseOcclusion && any(greaterThan(ambient, vec3(0.0))) ? upsampleVisibility() : 1.0;
    fragmentColor = vec4(texture(uDirect, vUv).rgb + ambient * visibility, 1.0);
}
