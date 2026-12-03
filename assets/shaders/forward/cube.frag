#version 330 core

in vec3 vColor;
in vec3 vWorldPosition;
flat in vec3 vNormal;
layout(location = 0) out vec4 fragmentColor;
layout(location = 1) out vec3 ambientColor;
layout(location = 2) out vec3 surfaceNormal;

uniform bool uUseLighting;
uniform float uOpacity;
uniform bool uHdr;
uniform bool uSeparateAmbient;
uniform vec3 uEmission;

void main() {
    vec3 baseColor = uHdr ? pow(max(vColor, vec3(0.0)), vec3(2.2)) : vColor;
    ambientColor = vec3(0.0);
    surfaceNormal = vNormal;
    if (!uUseLighting) {
        fragmentColor = vec4(baseColor + uEmission, uOpacity);
        return;
    }

    vec3 direct = vec3(0.0);
    for (int i = 0; i < lightCount; ++i) {
        if (uLights[i].intensity <= 0.0) continue;
        vec3 lightVector;
        bool monitor = i >= exposureLightCount;
        float strength = monitor ? monitorStrength(uLights[i], vWorldPosition, lightVector)
                                 : lightStrength(uLights[i], vWorldPosition, lightVector);
        float facing = max(dot(vNormal, lightVector), 0.0);
        if (strength > 0.0 && facing > 0.0) {
            // Bias the surface lookup away from the receiver to reduce grazing-angle self-shadowing.
            float normalBias = monitor ? 0.012 : 0.025;
            if (uHdr && uLights[i].directional) {
                // The moon's orthographic map covers the whole map, so its PCF taps span more world space.
                float texelSize = uLights[i].range / float(textureSize(uShadowDepth, 0).x);
                normalBias = max(normalBias, 1.6 * texelSize * sqrt(max(1.0 - facing * facing, 0.0)));
            }
            vec3 shadowPosition = vWorldPosition + vNormal * normalBias;
            direct += uLights[i].color * strength * facing * shadowVisibility(i, shadowPosition, facing);
        }
    }
    vec3 ambient = baseColor * 0.28;
    ambientColor = uSeparateAmbient ? ambient : vec3(0.0);
    fragmentColor = vec4(baseColor * direct + ambient - ambientColor + uEmission, uOpacity);
}
