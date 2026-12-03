// Keep the layer count in sync with maxSceneLights in SceneSnapshot.hpp.
const int lightCount = 6;
const int exposureLightCount = 4;
struct Light {
    mat4 viewProjection;
    vec3 position;
    vec3 direction;
    vec2 coneCosines;
    float range;
    float intensity;
    bool directional;
    vec3 color;
};
uniform Light uLights[lightCount];
uniform sampler2DArray uShadowDepth;

float shadowVisibility(int index, vec3 worldPosition, float facing) {
    vec4 clip = uLights[index].viewProjection * vec4(worldPosition, 1.0);
    if (clip.w <= 0.0) {
        return 0.0;
    }
    vec3 projected = clip.xyz / clip.w * 0.5 + 0.5;
    if (any(lessThan(projected, vec3(0.0))) || any(greaterThan(projected, vec3(1.0)))) {
        return 0.0;
    }

    float bias = max(0.00008, 0.0006 * (1.0 - facing));
    vec2 texel = 1.0 / vec2(textureSize(uShadowDepth, 0).xy);
    float visible = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            float depth = texture(uShadowDepth, vec3(projected.xy + vec2(x, y) * texel, float(index))).r;
            visible += step(projected.z - bias, depth);
        }
    }
    return visible / 9.0;
}

float lightStrength(Light light, vec3 worldPosition, out vec3 lightVector) {
    if (light.directional) {
        lightVector = -light.direction;
        return light.intensity;
    }
    vec3 toLight = light.position - worldPosition;
    float distanceToLight = length(toLight);
    lightVector = toLight / max(distanceToLight, 0.0001);
    float cone = smoothstep(light.coneCosines.x, light.coneCosines.y, dot(-lightVector, light.direction));
    float fade = max(1.0 - distanceToLight / light.range, 0.0);
    float attenuation = fade * fade / (1.0 + 0.09 * distanceToLight * distanceToLight);
    return light.intensity * attenuation * cone;
}

float monitorStrength(Light light, vec3 point, out vec3 toLight) {
    vec3 offset = light.position - point;
    float distanceToLight = length(offset);
    toLight = offset / max(distanceToLight, 0.0001);
    float cone = smoothstep(light.coneCosines.x, light.coneCosines.y, dot(-toLight, light.direction));
    float reach = 1.0 - smoothstep(0.94, 1.0, distanceToLight / light.range);
    return light.intensity * cone * reach / (1.0 + 0.10 * distanceToLight * distanceToLight);
}
