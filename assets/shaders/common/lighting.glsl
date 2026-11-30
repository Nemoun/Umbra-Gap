uniform mat4 uLightViewProjection;
uniform vec3 uLightPosition;
uniform vec3 uLightDirection;
uniform vec2 uConeCosines;
uniform float uLightRange;
uniform float uLightIntensity;
uniform sampler2D uShadowDepth;

float shadowVisibility(vec3 worldPosition, float facing) {
    vec4 clip = uLightViewProjection * vec4(worldPosition, 1.0);
    if (clip.w <= 0.0) {
        return 0.0;
    }
    vec3 projected = clip.xyz / clip.w * 0.5 + 0.5;
    if (any(lessThan(projected, vec3(0.0))) || any(greaterThan(projected, vec3(1.0)))) {
        return 0.0;
    }

    float bias = max(0.00008, 0.0006 * (1.0 - facing));
    vec2 texel = 1.0 / vec2(textureSize(uShadowDepth, 0));
    float visible = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            float depth = texture(uShadowDepth, projected.xy + vec2(x, y) * texel).r;
            visible += step(projected.z - bias, depth);
        }
    }
    return visible / 9.0;
}

float spotlightStrength(vec3 worldPosition, out vec3 lightVector) {
    vec3 toLight = uLightPosition - worldPosition;
    float distanceToLight = length(toLight);
    lightVector = toLight / max(distanceToLight, 0.0001);
    float cone = smoothstep(uConeCosines.x, uConeCosines.y, dot(-lightVector, uLightDirection));
    float fade = max(1.0 - distanceToLight / uLightRange, 0.0);
    float attenuation = fade * fade / (1.0 + 0.09 * distanceToLight * distanceToLight);
    return uLightIntensity * attenuation * cone;
}
