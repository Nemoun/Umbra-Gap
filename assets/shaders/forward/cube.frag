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

    vec3 lightVector;
    float strength = spotlightStrength(vWorldPosition, lightVector);
    float facing = max(dot(vNormal, lightVector), 0.0);
    float direct = 0.0;
    if (strength > 0.0 && facing > 0.0) {
        direct = strength * facing * shadowVisibility(vWorldPosition, facing);
    }
    fragmentColor = vec4(vColor * (0.28 + direct), uOpacity);
}
