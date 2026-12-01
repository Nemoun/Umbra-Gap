#version 330 core

in vec2 vUv;
out vec4 fragmentColor;
uniform sampler2D uText;
uniform vec2 uMeters;

void main() {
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
