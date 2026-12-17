#version 330 core

in vec2 vUv;
out vec4 fragmentColor;
uniform int uReticle;

void main() {
    vec2 p = abs(vUv - 0.5);
    float distance = uReticle == 2 ? abs(p.x + p.y - 0.33) : length(p);
    float fill = 1.0 - smoothstep(0.035, 0.080, distance);
    float outline = 1.0 - smoothstep(0.090, 0.135, distance);
    vec3 ink = uReticle == 2 ? vec3(1.0, 0.74, 0.35) : vec3(0.84, 0.89, 0.90);
    fragmentColor = vec4(mix(vec3(0.08), ink, fill), 0.85 * max(fill, outline));
}
