#version 330 core

in vec2 vUv;
out vec4 fragmentColor;
uniform sampler2D uText;

void main() {
    float ink = texture(uText, vec2(vUv.x, 1.0 - vUv.y)).r;
    vec3 panel = vUv.x < 0.008 ? vec3(0.30, 0.77, 0.70) : vec3(0.04, 0.07, 0.10);
    fragmentColor = vec4(mix(panel, vec3(0.94, 0.97, 0.99), ink), mix(0.94, 1.0, ink));
}
