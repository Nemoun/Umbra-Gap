uniform vec2 uDepthRange;

float viewDepth(float depth) {
    float nearPlane = uDepthRange.x;
    float farPlane = uDepthRange.y;
    return nearPlane * farPlane / mix(farPlane, nearPlane, depth);
}
