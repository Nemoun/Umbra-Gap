#version 330 core

in vec3 vColor;
in vec3 vWorldPosition;
flat in vec3 vNormal;
out vec4 fragmentColor;

uniform bool uUseLighting;
uniform mat4 uLightViewProjection;
uniform vec3 uLightPosition;
uniform vec3 uLightDirection;
uniform vec2 uConeCosines;
uniform float uLightRange;
uniform float uLightIntensity;
uniform sampler2D uShadowDepth;

float shadowVisibility(float facing) {
    vec4 clip = uLightViewProjection * vec4(vWorldPosition, 1.0);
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

void main() {
    if (!uUseLighting) {
        fragmentColor = vec4(vColor, 1.0);
        return;
    }

    float direct = 0.0;
    if (uLightIntensity > 0.0) {
        vec3 toLight = uLightPosition - vWorldPosition;
        float distanceToLight = length(toLight);
        vec3 lightVector = toLight / max(distanceToLight, 0.0001);
        float facing = max(dot(vNormal, lightVector), 0.0);
        float cone = smoothstep(uConeCosines.x, uConeCosines.y, dot(-lightVector, uLightDirection));
        if (cone > 0.0 && facing > 0.0 && distanceToLight < uLightRange) {
            float fade = 1.0 - distanceToLight / uLightRange;
            float attenuation = fade * fade / (1.0 + 0.09 * distanceToLight * distanceToLight);
            direct = uLightIntensity * attenuation * cone * facing * shadowVisibility(facing);
        }
    }
    fragmentColor = vec4(vColor * (0.28 + direct), 1.0);
}
