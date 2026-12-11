#version 330 core

in vec2 vUv;
out vec4 fragmentColor;
uniform sampler2D uDepth;
uniform sampler2D uNormal;

float edgeAt(vec2 uv, float center, vec3 normal) {
    float raw = texture(uDepth, uv).r;
    float neighbor = viewDepth(raw);
    // Mark the visible, near side of a silhouette only.
    float depthEdge = smoothstep(0.08, 0.24, (neighbor - center) / max(1.0, center * 0.13));
    vec3 nearbyNormal = texture(uNormal, uv).xyz;
    float crease = smoothstep(0.36, 0.85, 1.0 - dot(normal, nearbyNormal));
    crease *= (1.0 - smoothstep(0.04, 0.14, abs(neighbor - center))) * step(raw, 0.99999);
    return max(depthEdge, 0.48 * crease);
}

void main() {
    float raw = texture(uDepth, vUv).r;
    if (raw >= 1.0) discard;
    float depth = viewDepth(raw);
    float distanceFade = smoothstep(3.0, 29.0, depth);
    vec2 stepUv = 1.0 / vec2(textureSize(uDepth, 0));
    vec3 normal = texture(uNormal, vUv).xyz;
    float horizontal = max(edgeAt(vUv + vec2(stepUv.x, 0), depth, normal),
                           edgeAt(vUv - vec2(stepUv.x, 0), depth, normal));
    float vertical = max(edgeAt(vUv + vec2(0, stepUv.y), depth, normal),
                         edgeAt(vUv - vec2(0, stepUv.y), depth, normal));
    float edge = max(horizontal, vertical);
    float shoulder = 0.24 * (1.0 - distanceFade);
    // Blend in part of the second pixel nearby. Fractional offsets on the
    // nearest-filtered depth buffer would otherwise always select pixel one.
    if (edge < shoulder && shoulder > 0.02) {
        vec2 wider = 2.0 * stepUv;
        float secondX = max(edgeAt(vUv + vec2(wider.x, 0), depth, normal),
                            edgeAt(vUv - vec2(wider.x, 0), depth, normal));
        float secondY = max(edgeAt(vUv + vec2(0, wider.y), depth, normal),
                            edgeAt(vUv - vec2(0, wider.y), depth, normal));
        edge = max(edge, shoulder * max(secondX, secondY));
    }
    float alpha = edge * mix(0.70, 0.34, distanceFade);
    fragmentColor = vec4(0.009, 0.005, 0.020, alpha);
}
