#version 330 core

in vec2 vUv;
out vec4 fragmentColor;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform bool uUseBloom;
uniform bool uToneMap;

void main() {
    vec3 linearColor = texture(uScene, vUv).rgb;
    if (uUseBloom) linearColor += 0.16 * texture(uBloom, vUv).rgb;
    if (uToneMap) {
        vec3 x = linearColor * 1.09;
        linearColor = (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);
    }
    fragmentColor = vec4(pow(clamp(linearColor, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
