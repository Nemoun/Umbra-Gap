#version 330 core

const int maxProbePoints = 9;
uniform vec3 uProbePositions[exposureLightCount * maxProbePoints];
out float exposure;

void main() {
    int index = int(gl_FragCoord.y) * 3 + int(gl_FragCoord.x);
    float sum = 0.0;
    for (int i = 0; i < exposureLightCount; ++i) {
        if (uLights[i].intensity <= 0.0) continue;
        vec3 position = uProbePositions[i * maxProbePoints + index];
        vec3 lightVector;
        float strength = lightStrength(uLights[i], position, lightVector);
        if (strength > 0.0) {
            // Account for the moon map's world-space footprint at surface-mounted probes.
            if (uLights[i].directional) {
                float texelWorld = uLights[i].range / float(textureSize(uShadowDepth, 0).x);
                position += lightVector * (2.0 * texelWorld);
            }
            sum += strength * shadowVisibility(i, position, 1.0);
        }
    }
    exposure = clamp(sum, 0.0, 1.0);
}
