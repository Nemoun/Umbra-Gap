#version 330 core

in vec2 vUv;
out vec3 bloom;
uniform sampler2D uSource;

void main() {
    vec2 texel = 1.0 / vec2(textureSize(uSource, 0));
    bloom = vec3(0.0);
    // Average subpixels after extraction so small emitters still contribute.
    for (int y = -1; y <= 1; y += 2) {
        for (int x = -1; x <= 1; x += 2) {
            vec3 color = texture(uSource, vUv + vec2(x, y) * texel).rgb;
            float brightness = max(max(color.r, color.g), color.b);
            float mask = smoothstep(0.92, 1.58, brightness);
            bloom += min(color, vec3(5.0)) * mask * 0.25;
        }
    }
}
