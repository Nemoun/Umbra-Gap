#version 330 core

in vec2 vUv;
out vec4 fragmentColor;

uniform sampler2D uDirect;
uniform sampler2D uAmbient;
uniform sampler2D uOcclusion;
uniform sampler2D uDepth;
uniform sampler2D uNormal;
uniform bool uUseOcclusion;
uniform bool uNightSky;
uniform mat3 uSkyBasis;
uniform vec3 uMoonDirection;

vec3 courtyardSky(vec3 ray) {
    float azimuth = atan(ray.z, ray.x);
    float elevation = max(ray.y, 0.0);
    vec3 sky = mix(vec3(0.135, 0.17, 0.24), vec3(0.018, 0.029, 0.085),
                   smoothstep(0.0, 0.63, elevation));
    float moon = max(dot(ray, normalize(uMoonDirection)), 0.0);
    sky += vec3(0.17, 0.24, 0.29) * pow(moon, 65.0);
    sky += vec3(1.4, 1.62, 1.68) * smoothstep(0.99950, 0.99966, moon);
    // Two continuous silhouettes wrap the courtyard beyond its playable walls.
    float ridge = 0.12 + 0.043*sin(3.0*azimuth) + 0.022*sin(9.0*azimuth);
    sky = mix(vec3(0.085, 0.112, 0.157), sky, smoothstep(ridge-0.003, ridge+0.003, ray.y));
    float crown = 0.068 + 0.024*cos(7.0*azimuth) + 0.024*abs(sin(51.0*azimuth))
                + 0.012*abs(sin(87.0*azimuth));
    return mix(vec3(0.035, 0.063, 0.090), sky, smoothstep(crown-0.002, crown+0.002, ray.y));
}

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
    if (uNightSky && texture(uDepth, vUv).r >= 1.0) {
        fragmentColor = vec4(courtyardSky(normalize(uSkyBasis * vec3(vUv * 2.0 - 1.0, 1.0))), 1.0);
        return;
    }
    vec3 ambient = texture(uAmbient, vUv).rgb;
    float visibility = uUseOcclusion && any(greaterThan(ambient, vec3(0.0))) ? upsampleVisibility() : 1.0;
    fragmentColor = vec4(texture(uDirect, vUv).rgb + ambient * visibility, 1.0);
}
