#version 330 core

in vec2 vUv;
out vec4 fragmentColor;

uniform sampler2D uSceneDepth;
uniform vec3 uEye;
uniform vec3 uForward;
uniform vec3 uRayRight;
uniform vec3 uRayUp;
uniform vec2 uDepthRange;
uniform float uScatteringScale;
uniform bool uTightBeam;

// Clip a world-space ray against the six planes of the spotlight's shadow frustum.
bool clipToLight(vec4 origin, vec4 direction, inout float entry, inout float exit) {
    for (int axis = 0; axis < 3; ++axis) {
        for (int sign = -1; sign <= 1; sign += 2) {
            float offset = origin.w + float(sign) * origin[axis];
            float slope = direction.w + float(sign) * direction[axis];
            if (abs(slope) < 0.00001) {
                if (offset < 0.0) return false;
            } else if (slope > 0.0) {
                entry = max(entry, -offset / slope);
            } else {
                exit = min(exit, -offset / slope);
            }
        }
    }
    return exit > entry;
}

float beamVisibility(int layer, vec4 clip, vec2 texel) {
    vec3 projected = clip.xyz / clip.w * 0.5 + 0.5;
    float visible = 0.0;
    // A compact PCF filter softens silhouettes in the air without blurring across the scene depth.
    for (int y = -1; y <= 1; y += 2) {
        for (int x = -1; x <= 1; x += 2) {
            float depth = texture(uShadowDepth, vec3(projected.xy + vec2(x, y) * texel, float(layer))).r;
            visible += step(projected.z - 0.00008, depth);
        }
    }
    return visible * 0.25;
}

vec3 scatterBeam(int layer, vec3 ray, float entry, float exit, float scale) {
    Light lamp = uLights[layer];
    if (lamp.intensity <= 0.0) return vec3(0.0);
    vec4 lightOrigin = lamp.viewProjection * vec4(uEye, 1.0);
    vec4 lightRay = lamp.viewProjection * vec4(ray, 0.0);
    if (!clipToLight(lightOrigin, lightRay, entry, exit)) return vec3(0.0);

    bool monitor = layer >= exposureLightCount;
    int steps = monitor ? 16 : 28;
    if (uTightBeam && !monitor) steps = 18;
    float stride = (exit - entry) / float(steps);
    vec2 texel = 0.5 / vec2(textureSize(uShadowDepth, 0).xy);
    float scattering = 0.0;
    for (int i = 0; i < steps; ++i) {
        float distance = entry + (float(i) + 0.5) * stride;
        vec3 point = uEye + ray * distance;
        vec3 toLamp;
        float strength = monitor ? monitorStrength(lamp, point, toLamp) : lightStrength(lamp, point, toLamp);
        if (strength > 0.0) {
            float travel = length(lamp.position - point);
            float phase = 0.55 + 0.45 * pow(max(dot(ray, toLamp), 0.0), 2.0);
            float transmission = exp(-0.055 * (distance + travel));
            if (uTightBeam && !monitor) {
                float radial = dot(-toLamp, lamp.direction);
                transmission *= smoothstep(lamp.coneCosines.x, mix(lamp.coneCosines.x, lamp.coneCosines.y, .85), radial);
            }
            scattering += strength * beamVisibility(layer, lightOrigin + lightRay * distance, texel)
                           * phase * transmission;
        }
    }
    return lamp.color * (1.0 - exp(-0.42 * scattering * stride)) * scale;
}

void main() {
    vec2 ndc = vUv * 2.0 - 1.0;
    vec3 ray = normalize(uForward + ndc.x * uRayRight + ndc.y * uRayUp);
    float depth = texture(uSceneDepth, vUv).r;
    float nearPlane = uDepthRange.x;
    float farPlane = uDepthRange.y;
    float viewDepth = nearPlane * farPlane / (farPlane - depth * (farPlane - nearPlane));
    float cosView = dot(ray, uForward);
    float entry = nearPlane / cosView;
    float exit = viewDepth / cosView;
    vec3 scattering = vec3(0.0);
    for (int layer = 0; layer < exposureLightCount; ++layer) {
        scattering += scatterBeam(layer, ray, entry, exit, uScatteringScale);
    }
    for (int layer = exposureLightCount; layer < lightCount; ++layer) {
        scattering += scatterBeam(layer, ray, entry, exit, uTightBeam ? 0.061 : 0.095);
    }
    fragmentColor = vec4(scattering, 0.0);
}
