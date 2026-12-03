#version 330 core

in vec2 vUv;
out vec3 bloom;
uniform sampler2D uSource;
uniform vec2 uStep;

void main() {
    bloom = texture(uSource, vUv).rgb * 0.227027;
    bloom += (texture(uSource, vUv + 1.384615 * uStep).rgb +
              texture(uSource, vUv - 1.384615 * uStep).rgb) * 0.316216;
    bloom += (texture(uSource, vUv + 3.230769 * uStep).rgb +
              texture(uSource, vUv - 3.230769 * uStep).rgb) * 0.070270;
}
