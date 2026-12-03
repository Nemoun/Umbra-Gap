#version 330 core

in vec3 vColor;
in vec3 vWorldPosition;
flat in vec3 vNormal;
out vec4 fragmentColor;

uniform bool uUseLighting;
uniform float uOpacity;

void main() {
    if (!uUseLighting) {
        fragmentColor = vec4(vColor, uOpacity);
        return;
    }

    vec3 direct = vec3(0.0);
    for (int i = 0; i < lightCount; ++i) {
        if (uLights[i].intensity <= 0.0) continue;
        vec3 lightVector;
        float strength = lightStrength(uLights[i], vWorldPosition, lightVector);
        float facing = max(dot(vNormal, lightVector), 0.0);
        if (strength > 0.0 && facing > 0.0) {
            // Bias the surface lookup away from the receiver to reduce grazing-angle self-shadowing.
            vec3 shadowPosition = vWorldPosition + vNormal * 0.025;
            direct += uLights[i].color * strength * facing * shadowVisibility(i, shadowPosition, facing);
        }
    }
    fragmentColor = vec4(vColor * (0.28 + direct), uOpacity);
}
