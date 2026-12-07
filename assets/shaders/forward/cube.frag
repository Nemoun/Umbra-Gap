#version 330 core

in vec3 vColor;
in vec3 vWorldPosition;
in vec3 vNormal;
flat in vec3 vTangent;
in vec2 vMaterialUv;
in vec2 vPanelPosition;
layout(location = 0) out vec4 fragmentColor;
layout(location = 1) out vec3 ambientColor;
layout(location = 2) out vec3 surfaceNormal;

uniform bool uUseLighting;
uniform float uOpacity;
uniform bool uHdr;
uniform bool uSeparateAmbient;
uniform vec3 uEmission;
uniform vec3 uCamera;
uniform vec4 uAccentPositionRange;
uniform vec3 uAccentRadiance;
uniform vec4 uAccentWall;
uniform bool uUseMaterial;
uniform sampler2D uAlbedo;
uniform sampler2D uNormalMap;
uniform vec4 uSurface; // roughness, metalness, repeats per meter, normal strength
uniform float uBrightness;

vec3 specularResponse(vec3 normal, vec3 light, vec3 view, vec3 reflectance, float roughness) {
    vec3 halfway = normalize(light + view);
    float nl = max(dot(normal, light), 0.0);
    float nv = max(dot(normal, view), 0.01);
    float nh = max(dot(normal, halfway), 0.0);
    float vh = max(dot(view, halfway), 0.0);
    float a = roughness * roughness;
    float a2 = a * a;
    float divisor = nh * nh * (a2 - 1.0) + 1.0;
    float distribution = a2 / (3.141593 * divisor * divisor);
    float k = (roughness + 1.0) * (roughness + 1.0) * 0.125;
    float masking = (nl / mix(nl, 1.0, k)) * (nv / mix(nv, 1.0, k));
    vec3 fresnel = reflectance + (1.0 - reflectance) * pow(1.0 - vh, 5.0);
    return min(distribution * masking / max(4.0 * nl * nv, 0.001), 8.0) * fresnel;
}

void main() {
    vec3 baseColor = uHdr ? pow(max(vColor, vec3(0.0)), vec3(2.2)) : vColor;
    vec3 surfaceDirection = normalize(vNormal);
    vec3 normal = surfaceDirection;
    if (uUseMaterial) {
        vec2 uv = vMaterialUv * uSurface.z;
        baseColor = texture(uAlbedo, uv).rgb * mix(0.72, 1.0, uBrightness);
        if (uSurface.w > 0.0) {
            vec3 relief = texture(uNormalMap, uv).xyz * 2.0 - 1.0;
            relief.xy *= uSurface.w;
            vec3 tangent = normalize(vTangent - surfaceDirection * dot(vTangent, surfaceDirection));
            normal = normalize(mat3(tangent, cross(surfaceDirection, tangent), surfaceDirection) * relief);
        }
    }
    ambientColor = vec3(0.0);
    surfaceNormal = surfaceDirection;
    if (!uUseLighting) {
        fragmentColor = vec4(baseColor + uEmission, uOpacity);
        return;
    }

    vec3 direct = vec3(0.0);
    vec3 eye = normalize(uCamera - vWorldPosition);
    float metallic = uUseMaterial ? uSurface.y : 0.0;
    vec3 diffuse = baseColor * (1.0 - metallic * 0.67);
    vec3 reflectance = mix(vec3(0.04), baseColor, metallic);
    for (int i = 0; i < lightCount; ++i) {
        if (uLights[i].intensity <= 0.0) continue;
        vec3 lightVector;
        bool monitor = i >= exposureLightCount;
        float strength = monitor ? monitorStrength(uLights[i], vWorldPosition, lightVector)
                                 : lightStrength(uLights[i], vWorldPosition, lightVector);
        float facing = max(dot(normal, lightVector), 0.0);
        float geometricFacing = max(dot(surfaceDirection, lightVector), 0.0);
        if (strength > 0.0 && facing > 0.0 && geometricFacing > 0.0) {
            // Bias the surface lookup away from the receiver to reduce grazing-angle self-shadowing.
            float normalBias = monitor ? 0.012 : 0.025;
            if (uHdr && uLights[i].directional) {
                // The moon's orthographic map covers the whole map, so its PCF taps span more world space.
                float texelSize = uLights[i].range / float(textureSize(uShadowDepth, 0).x);
                normalBias = max(normalBias, 1.6 * texelSize * sqrt(max(1.0 - geometricFacing * geometricFacing, 0.0)));
            }
            vec3 shadowPosition = vWorldPosition + surfaceDirection * normalBias;
            vec3 response = diffuse;
            if (uUseMaterial && !monitor) {
                response += 0.62 * specularResponse(normal, lightVector, eye, reflectance, uSurface.x);
            }
            direct += uLights[i].color * strength * facing *
                      shadowVisibility(i, shadowPosition, geometricFacing) * response;
        }
    }
    if (uAccentPositionRange.w > 0.0 && uUseMaterial) {
        vec3 offset = uAccentPositionRange.xyz - vWorldPosition;
        float d2 = dot(offset, offset);
        float reach = clamp(1.0 - d2 / (uAccentPositionRange.w * uAccentPositionRange.w), 0.0, 1.0);
        float wallDepth = uAccentWall.w - dot(offset, uAccentWall.xyz);
        if (reach > 0.0 && wallDepth >= -0.005) {
            vec3 direction = offset * inversesqrt(max(d2, 0.0001));
            float incidence = max(dot(normal, direction), 0.0);
            vec3 response = diffuse + 0.62 * specularResponse(normal, direction, eye, reflectance, uSurface.x);
            direct += uAccentRadiance * (incidence * reach * reach / (0.28 + d2)) * response;
        }
    }
    vec3 ambient = baseColor * mix(0.28, 0.23, metallic);
    if (uUseMaterial && uHdr) {
        // Cool skylight fills upward planes while vertical recesses retain deep blue shadow.
        float sky = smoothstep(-0.75, 0.9, surfaceDirection.y);
        ambient *= mix(vec3(0.53, 0.68, 0.89), vec3(0.87, 1.02, 1.12), sky);
    }
    ambientColor = uSeparateAmbient ? ambient : vec3(0.0);
    float alpha = uUseMaterial && uOpacity < 1.0
        ? mix(uOpacity * 0.31, uOpacity * 1.65, pow(1.0 - max(dot(surfaceDirection, eye), 0.0), 2.0)) : uOpacity;
    vec3 emission = uEmission;
    if (uUseMaterial) {
        // A broad pool of transmitted light gives panes and lenses a recessed, warm core.
        float core = 1.0 - smoothstep(0.08, 1.45, length(vPanelPosition - vec2(-0.12, -0.32)));
        emission *= mix(vec3(0.39, 0.25, 0.20), vec3(1.55, 1.69, 1.34), core);
    }
    fragmentColor = vec4(direct + ambient - ambientColor + emission, alpha);
}
