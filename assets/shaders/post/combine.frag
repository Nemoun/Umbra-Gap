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
uniform bool uRegionalSky;
uniform vec3 uSkyColors[3];
uniform vec4 uFog;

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

vec3 paintedSky(vec3 ray) {
    float azimuth = atan(ray.z, ray.x);
    float elevation = max(ray.y, 0.0);
    vec3 sky = mix(uSkyColors[1], uSkyColors[0], smoothstep(0.0, 0.75, elevation));
    vec2 grid = vec2(azimuth, elevation) * vec2(71, 112);
    vec2 cell = floor(grid);
    float hash = fract(sin(dot(cell, vec2(157.31, 53.27))) * 23421.631);
    vec2 pin = vec2(hash, fract(hash * 29.7)) * 0.58 + 0.21;
    float star = 1.0 - smoothstep(0.021, 0.087, length(fract(grid) - pin));
    sky += vec3(0.26, 0.23, 0.37) * star * step(0.87, hash) * smoothstep(0.09, 0.22, elevation);
    float halo = max(dot(ray, normalize(vec3(0.88, 0.27, -0.62))), 0.0);
    sky += vec3(0.11, 0.075, 0.16) * pow(halo, 145.0);
    sky = mix(sky, vec3(0.78, 0.68, 0.88), smoothstep(0.99949, 0.99969, halo));

    float farRidge = 0.105 + 0.038 * sin(5.0 * azimuth + 1.4) + 0.026 * sin(11.0 * azimuth);
    sky = mix(vec3(0.073, 0.042, 0.126), sky, smoothstep(farRidge - .003, farRidge + .003, ray.y));
    float nearRidge = 0.068 + 0.025 * cos(7.0 * azimuth) + 0.010 * sin(19.0 * azimuth);
    sky = mix(vec3(0.038, 0.041, 0.080), sky, smoothstep(nearRidge - .003, nearRidge + .003, ray.y));
    float treetops = 0.025 + 0.014 * cos(13.0 * azimuth) + 0.023 * pow(abs(sin(72.0 * azimuth)), 3.0);
    return mix(uSkyColors[2] * 0.69, sky, smoothstep(treetops - .002, treetops + .002, ray.y));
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
    float depth = 1.0;
    if (uRegionalSky || uNightSky) depth = texture(uDepth, vUv).r;
    if ((uRegionalSky || uNightSky) && depth >= 1.0) {
        vec3 ray = normalize(uSkyBasis * vec3(vUv * 2.0 - 1.0, 1.0));
        fragmentColor = vec4(uRegionalSky ? paintedSky(ray) : courtyardSky(ray), 1.0);
        return;
    }
    vec3 ambient = texture(uAmbient, vUv).rgb;
    float visibility = uUseOcclusion && any(greaterThan(ambient, vec3(0.0))) ? upsampleVisibility() : 1.0;
    vec3 surface = texture(uDirect, vUv).rgb + ambient * visibility;
    if (uRegionalSky) {
        float fog = min(0.13, 1.0 - exp(-uFog.w * max(0.0, viewDepth(depth) - 3.0)));
        surface = mix(surface, uFog.rgb, fog);
    }
    fragmentColor = vec4(surface, 1.0);
}
