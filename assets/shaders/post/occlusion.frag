#version 330 core

in vec2 vUv;
out float visibility;

uniform sampler2D uDepth;
uniform sampler2D uNormal;
uniform vec2 uProjectionScale;
uniform mat3 uWorldToView;

vec3 viewPosition(vec2 uv, float distance) {
    return vec3((uv * 2.0 - 1.0) * distance / uProjectionScale, distance);
}

void main() {
    visibility = 1.0;
    float depth = texture(uDepth, vUv).r;
    if (depth >= 1.0) return;

    vec3 position = viewPosition(vUv, viewDepth(depth));
    vec3 normal = normalize(uWorldToView * texture(uNormal, vUv).xyz);
    vec3 axis = abs(normal.z) < 0.95 ? vec3(0.0, 0.0, 1.0) : vec3(1.0, 0.0, 0.0);
    vec3 tangent = normalize(cross(normal, axis));
    vec3 bitangent = cross(normal, tangent);
    // A static pixel rotation hides spoke patterns without changing across frames.
    float rotation = 6.283185 * fract(dot(floor(gl_FragCoord.xy), vec2(0.06711056, 0.00583715)) * 52.9829189);
    const float radius = 0.95;
    const int count = 16;
    float occlusion = 0.0;
    for (int i = 0; i < count; ++i) {
        float fraction = (float(i) + 0.5) / float(count);
        float altitude = mix(0.10, 0.77, fraction);
        float azimuth = rotation + float(i) * 2.399963;
        vec3 plane = cos(azimuth) * tangent + sin(azimuth) * bitangent;
        vec3 direction = plane * sqrt(1.0 - altitude * altitude) + normal * altitude;
        vec3 samplePosition = position + direction * radius * mix(0.18, 1.0, fraction);
        if (samplePosition.z <= uDepthRange.x) continue;
        vec2 uv = samplePosition.xy * uProjectionScale / samplePosition.z * 0.5 + 0.5;
        if (any(lessThan(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) continue;
        float surfaceDepth = viewDepth(texture(uDepth, uv).r);
        vec3 difference = viewPosition(uv, surfaceDepth) - position;
        float nearby = 1.0 - smoothstep(0.50 * radius, radius, length(difference));
        if (surfaceDepth < samplePosition.z - 0.037 && dot(difference, normal) > 0.025) {
            occlusion += nearby;
        }
    }
    visibility = max(0.42, 1.0 - 2.65 * occlusion / float(count));
}
