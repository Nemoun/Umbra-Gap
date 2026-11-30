#version 330 core

uniform vec3 uProbePositions[9];
out float exposure;

void main() {
    int index = int(gl_FragCoord.y) * 3 + int(gl_FragCoord.x);
    vec3 position = uProbePositions[index];
    vec3 lightVector;
    float strength = spotlightStrength(position, lightVector);
    exposure = 0.0;
    if (strength > 0.0) {
        exposure = clamp(strength * shadowVisibility(position, 1.0), 0.0, 1.0);
    }
}
