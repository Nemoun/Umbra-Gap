#version 330 core

in vec2 vUv;
out vec4 fragmentColor;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform bool uUseBloom;
uniform bool uToneMap;
uniform vec3 uGrade; // exposure, saturation, bloom

void main() {
    vec3 linearColor = texture(uScene, vUv).rgb;
    if (uUseBloom) linearColor += uGrade.z * texture(uBloom, vUv).rgb;
    if (uGrade.x != 1.0) linearColor *= uGrade.x;
    if (uToneMap) {
        vec3 x = linearColor * 1.09;
        linearColor = (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);
    }
    if (uGrade.y != 1.0) {
        float luma = dot(linearColor, vec3(0.2126, 0.7152, 0.0722));
        linearColor = mix(vec3(luma), linearColor, uGrade.y);
    }
    fragmentColor = vec4(pow(clamp(linearColor, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
