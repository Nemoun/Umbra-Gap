#version 330 core

in vec2 vUv;
out vec4 fragmentColor;
uniform sampler2D uText;
uniform vec2 uMeters;
uniform int uReticle;

void main() {
    if (uReticle != 0) {
        vec2 p = abs(vUv - 0.5);
        float distance = uReticle == 2 ? abs(p.x + p.y - 0.33) : length(p);
        float fill = 1.0 - smoothstep(0.035, 0.080, distance);
        float outline = 1.0 - smoothstep(0.090, 0.135, distance);
        vec3 ink = uReticle == 2 ? vec3(1.0, 0.74, 0.35) : vec3(0.84, 0.89, 0.90);
        fragmentColor = vec4(mix(vec3(0.08), ink, fill), 0.85 * max(fill, outline));
        return;
    }
    float ink = texture(uText, vec2(vUv.x, 1.0 - vUv.y)).r;
    vec3 panel = vUv.x < 0.008 ? vec3(0.30, 0.77, 0.70) : vec3(0.04, 0.07, 0.10);
    if (vUv.y > 0.055 && vUv.y < 0.095) {
        if (uMeters.x >= 0.0 && vUv.x >= 0.04 && vUv.x < 0.47) {
            panel = vUv.x < 0.04 + 0.43 * uMeters.x ? vec3(0.21, 0.72, 0.85) : vec3(0.13);
        }
        if (uMeters.y >= 0.0 && vUv.x >= 0.53 && vUv.x < 0.96) {
            panel = vUv.x < 0.53 + 0.43 * uMeters.y ? vec3(0.97, 0.40, 0.27) : vec3(0.13);
        }
    }
    fragmentColor = vec4(mix(panel, vec3(0.94, 0.97, 0.99), ink), mix(0.94, 1.0, ink));
}
