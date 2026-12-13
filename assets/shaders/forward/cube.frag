#version 330 core

in vec3 vColor;
in vec3 vWorldPosition;
in vec3 vNormal;
flat in vec3 vTangent;
in vec2 vMaterialUv;
in vec2 vPanelPosition;
in vec3 vBoxPosition;
uniform vec3 uHalfSize;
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
uniform int uArtMoon;
uniform sampler2DArray uMoonDepth;
uniform bool uPrinted;
uniform bool uCourtyardGround;
uniform bool uWorldPaving;
uniform sampler2DArray uLayers;
uniform int uFinish;
uniform bool uObjectWood;
uniform vec3 uFinishOptions;
uniform bool uRoughnessMask;
uniform int uDisplayFinish; // 0 ordinary, 1 marble, 2 brass, 3 celadon
uniform samplerCube uGallery;
uniform samplerCube uNextEnvironment;
uniform float uReflectionMix; // negative disables regional reflections
uniform vec4 uGalleryProbe;
uniform vec4 uSurface; // roughness, metalness, repeats per meter, normal strength
uniform float uBrightness;
uniform bool uRegionalLook;
uniform vec3 uLookTint;
uniform vec4 uLookAmbient;
uniform vec3 uLookBounce;
uniform vec3 uActorRim;
uniform bool uDecorating;
uniform int uDecorEmissionSwatch;
uniform bool uFountainWater;
uniform float uWaterTime;
uniform sampler2D uDecorPalette;
flat in vec2 vPaletteUv;
in vec2 vWaterUv;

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

// Bilinear filtering of the depth comparisons (not the stored depths) keeps
// a narrow moving shadow continuous as the receiver crosses a shadow texel.
float moonVisibility(vec3 position) {
    vec4 clip = uLights[uArtMoon].viewProjection * vec4(position, 1.0);
    vec3 p = clip.xyz / clip.w * 0.5 + 0.5;
    if (any(lessThan(p, vec3(0.0))) || any(greaterThan(p, vec3(1.0)))) return 0.0;
    vec2 size = vec2(textureSize(uMoonDepth, 0).xy);
    vec2 pixel = p.xy * size - 0.5;
    vec2 weight = fract(pixel);
    vec2 origin = floor(pixel) + 0.5;
    float visible = 0.0;
    for (int y=0; y<2; ++y) for (int x=0; x<2; ++x) {
        float depth = texture(uMoonDepth, vec3((origin + vec2(x,y)) / size, 0)).r;
        visible += step(p.z - 0.00018, depth) * (x == 0 ? 1.0-weight.x : weight.x)
                                              * (y == 0 ? 1.0-weight.y : weight.y);
    }
    return visible;
}

float pathDistance(vec2 p, vec2 start, vec2 end) {
    vec2 segment = end - start;
    vec2 offset = p - start;
    return length(offset - segment * clamp(dot(offset, segment) / dot(segment, segment), 0.0, 1.0));
}

float groundHash(vec2 p) {
    vec3 q = fract(vec3(p.xyx) * .1031);
    q += dot(q, q.yzx + 33.33);
    return fract((q.x + q.y) * q.z);
}

float groundNoise(vec2 p) {
    vec2 cell = floor(p);
    vec2 blend = smoothstep(vec2(0.0), vec2(1.0), fract(p));
    return mix(mix(groundHash(cell), groundHash(cell + vec2(1,0)), blend.x),
               mix(groundHash(cell + vec2(0,1)), groundHash(cell + vec2(1,1)), blend.x), blend.y);
}

// Packed linear layers: relative luminance, roughness, normal.xy. Keep gameplay
// lightStrength and the silhouette normal independent of surface detail.
vec4 finishSample(int layer, vec2 metres) {
    return texture(uLayers, vec3(metres*.5, float(layer)));
}

vec3 gardenFinish(vec2 p, float distanceToPath, float edge, float mottle,
                  inout float roughness, inout vec4 relief) {
    float grass = smoothstep(1.49,1.89,edge + .17*mottle);
    float soil = smoothstep(1.23,1.42,edge);
    float sand = smoothstep(1.3,1.72,edge + .08*mottle);
    float curb = smoothstep(1.15,1.18,distanceToPath)*(1.0-smoothstep(1.29,1.32,distanceToPath));
    float joint = smoothstep(.0,.042,abs(fract(1.6*(p.x<5.0?p.x:p.y))-.5));
    vec4 stone = finishSample(8,p*.5); // 4 m across for the sixteen paving blocks
    vec4 margin = finishSample(6,p);
    vec4 gravel = finishSample(11,p);
    vec4 dirt = finishSample(10,p);
    vec4 sandLayer = finishSample(12,p);
    vec4 lawn = finishSample(9,p);
    float bare = smoothstep(.70,1.03,groundNoise(p*1.24)+.15*mottle);
    float basin = length(p - vec2(-24.1,1.4));
    float shoulder = 1.0 - smoothstep(1.35,1.63,basin + .08*mottle);
    bare = max(bare,shoulder);
    // The gravel apron follows the stone ring, not the path centreline.
    soil = max(soil,shoulder);
    sand *= 1.0-shoulder;
    vec4 ground = mix(mix(gravel,sandLayer,sand),dirt,max(bare,sand*.65));
    ground = mix(ground,gravel,shoulder);
    vec4 data = mix(mix(mix(stone,ground,soil),lawn,grass*(1.0-bare)),margin,curb);
    vec3 colour = mix(vec3(.239,.221,.199),vec3(.145,.122,.091),soil);
    colour = mix(colour,vec3(.038,.095,.044),grass*(1.0-bare));
    colour = mix(colour,vec3(.228,.212,.186)*(.45+.55*joint),curb);
    roughness = uFinishOptions.y > .5 ? mix(.52,clamp(data.g,.58,.95),soil) : .68;
    relief = vec4(data.ba,1.0,roughness);
    return colour*(1.0 + .18*mottle + (data.r-.5)*mix(.75,1.25,grass));
}

void surfaceFinish(int layer, vec3 direction, inout vec3 colour, inout vec3 normal,
                   inout float roughness, inout float metallic) {
    // Keep flush enamel/brass medallions clean, especially under the puzzle light.
    if (uDecorating && direction.y > .94 && vWorldPosition.y < .03) return;
    if (layer == 15) {
        int row = int(vPaletteUv.y*8.0);
        int swatch = int(vPaletteUv.x*32.0);
        if (row == 7 || (swatch >= 20 && swatch <= 23 && row == 4)) layer = 7;
        else if (row == 4 || swatch < 4 || (swatch >= 24 && swatch <= 27)) layer = 2;
        else if (row < 2) layer = 5;
        else layer = abs(direction.y) > .8 ? 0 : 2;
    }
    if (layer == 13 && vWorldPosition.y > .8) layer = 6;
    vec3 tangent = normalize(vTangent-direction*dot(vTangent,direction));
    vec3 across = cross(direction,tangent);
    // Use the same metre-scaled local UV as the base wood, even while dragging.
    vec2 p = !uDecorating && uObjectWood ? vMaterialUv :
             vec2(dot(vWorldPosition,tangent),dot(vWorldPosition,across));
    vec4 data = finishSample(layer,p);
    float strength = layer == 0 ? .47 : layer == 1 ? 1.02 : layer == 6 ? .55 : .78;
    if (layer == 3) colour = vec3(.345,.173,.072);
    if (layer == 4) colour = vec3(.207,.238,.269);
    if (layer == 1) colour = mix(colour,vec3(.49,.46,.41),.38);
    colour *= 1.0 + strength*(data.r-.5);
    if (layer == 7) metallic = .56;
    float target = layer == 0 ? .36 : layer == 7 ? .38 : layer == 2 || layer == 3 ? .54 : .74;
    roughness = clamp(target + uFinishOptions.y*(data.g-.55)*.62,.23,.93);
    vec2 slope = (data.ba*2.0-1.0)*(layer == 1 ? 1.48 : .82);
    normal = normalize(normal + uFinishOptions.x*(tangent*slope.x+across*slope.y));
}

vec3 courtyardSurface(vec2 p, vec3 stone, inout float roughness, inout vec4 relief) {
    // World-space joins keep the same route across the individual floor boxes.
    float distanceToPath = pathDistance(p, vec2(-34.0, 4.4), vec2(-18.4, 3.9));
    distanceToPath = min(distanceToPath, pathDistance(p, vec2(-18.4, 3.9), vec2(5.0, 3.55)));
    distanceToPath = min(distanceToPath, pathDistance(p, vec2(5.0, 3.55), vec2(8.8, .65)));
    distanceToPath = min(distanceToPath, pathDistance(p, vec2(8.8, .65), vec2(9.8, 1.6)));
    distanceToPath = min(distanceToPath, pathDistance(p, vec2(9.8, 1.6), vec2(9.8, 12.0)));
    distanceToPath = min(distanceToPath, pathDistance(p, vec2(9.8, 12.0), vec2(11.3, 17.0)));
    distanceToPath = min(distanceToPath, pathDistance(p, vec2(11.3, 17.0), vec2(13.0, 17.0)));
    float mottle = 1.4 * groundNoise(p * 2.3) - .7;
    float edge = distanceToPath + .21 * mottle + .1 * (groundNoise(p * 12.0) - .5);
    if (uFinish == 8) return gardenFinish(p,distanceToPath,edge,mottle,roughness,relief);
    float soil = smoothstep(1.28, 1.49, edge);
    float lawn = smoothstep(1.46, 1.78, edge);
    vec2 patch = p * vec2(45.0, 38.0);
    vec2 leaf = fract(patch) - .5;
    float seed = groundHash(floor(patch));
    leaf.x -= (seed - .5) * (leaf.y + 1.0);
    float blade = (1.0 - smoothstep(.035, .15, abs(leaf.x))) *
                  (1.0 - smoothstep(.18, .46, abs(leaf.y))) *
                  (1.0 - smoothstep(.3, .95, length(fwidth(patch))));
    vec3 grass = vec3(.034, .078, .044) * (1.0 + .32*mottle + .26*blade*(seed + .25));
    vec3 earth = vec3(.071, .054, .041) * (1.0 + .17*mottle);
    if (uWorldPaving) {
        // Follow the real path through bends. Break up the outer gravel edge into mossy pockets.
        float along = p.x < 5.0 ? p.x : p.y;
        float curb = smoothstep(1.14,1.17,distanceToPath)*(1.0-smoothstep(1.30,1.32,distanceToPath));
        float gap = smoothstep(.0,.04,abs(fract(along*1.6)-.5));
        stone = mix(stone, vec3(.22,.204,.17)*(.52+.48*gap+.1*mottle), curb);
        float chip = groundHash(floor(p*22.0));
        float gravel = smoothstep(1.31,1.39,distanceToPath)*(1.0-smoothstep(1.46,1.68,edge));
        earth = mix(earth, mix(vec3(.05,.083,.037),vec3(.17,.15,.118),chip), gravel);
        lawn *= smoothstep(1.33,1.46,distanceToPath);
        soil = max(soil*(1.0-curb),gravel);
        relief.xyz = mix(relief.xyz,vec3(.5,.5,1.0),curb);
    }
    roughness = mix(roughness, .95, soil);
    relief.xyz = mix(relief.xyz, vec3(.5, .5, 1.0), soil);
    return mix(mix(stone, earth, soil), grass, lawn);
}

void main() {
    vec3 baseColor = uHdr ? pow(max(vColor, vec3(0.0)), vec3(2.2)) : vColor;
    vec3 surfaceDirection = normalize(vNormal);
    vec3 normal = surfaceDirection;
    vec3 eye = normalize(uCamera - vWorldPosition);
    float roughness = uSurface.x;
    float waterAlpha = 1.0;
    vec3 waterHighlight = vec3(0.0);
    if (uDecorating) {
        if (uFountainWater) {
            float flash;
            if (vWaterUv.y >= 2.0) {
                float down = vWaterUv.y - 2.0;
                float across = vWaterUv.x;
                float phase = 26.0*down - 16.0*uWaterTime + .8*sin(13.0*across);
                float filaments = .56*sin(23.0*across + .5*sin(phase)) + .44*cos(phase);
                float rim = smoothstep(.28,.48,abs(across-.5));
                flash = smoothstep(.42,.91,filaments) * (.65 + .35*sin(7.0*down-4.0*uWaterTime));
                waterAlpha = .11 + .12*rim + .19*flash;
                normal = normalize(surfaceDirection + vec3(.10*cos(phase), .075*sin(phase), .08*filaments));
            } else {
                float radius = length(vWaterUv);
                float ripple = 29.0*radius - 8.0*uWaterTime;
                float chop = 17.0*vWaterUv.x + 13.0*vWaterUv.y - 3.0*uWaterTime;
                float wave = sin(ripple + .38*sin(chop));
                float breakup = smoothstep(-.22,.66,cos(chop) + .35*sin(7.0*vWaterUv.y));
                flash = smoothstep(.58,.96,wave) * breakup * (1.0 - smoothstep(.88,1.0,radius));
                waterAlpha = .13 + .16*flash;
                normal = normalize(surfaceDirection + vec3(.15*cos(ripple), 0, .12*sin(chop)));
            }
            float fresnel = pow(1.0 - clamp(abs(dot(normal, eye)), 0.0, 1.0), 3.0);
            waterAlpha += .25*fresnel;
            baseColor = vec3(.038,.105,.132);
            roughness = .16;
            waterHighlight = fresnel*vec3(.09,.20,.27) +
                flash*(vWaterUv.y >= 2.0 ? vec3(.31,.60,.73) : vec3(.20,.38,.49));
        } else {
            baseColor = texture(uDecorPalette, vPaletteUv).rgb;
        }
    } else if (uUseMaterial) {
        vec2 uv = uPrinted ? clamp(vPanelPosition * 0.5 + 0.5, 0.002, 0.998) : vMaterialUv * uSurface.z;
        // Sample one slab interior, excluding the joints baked into the tile edges.
        if (uDisplayFinish == 1) uv = .5 + .78 * vMaterialUv;
        if (uDisplayFinish == 2) uv = vMaterialUv;
        if (uCourtyardGround || uWorldPaving) {
            vec2 metres = vWorldPosition.xz * vec2(1.0, -1.0);
            uv = metres * uSurface.z;
            if (uCourtyardGround && uWorldPaving && uFinish != 8) {
                float garden = smoothstep(11.0, 12.5, metres.y);
                uv += garden * .044 * (vec2(groundNoise(metres), groundNoise(metres.yx + 3.0)) - .5);
            }
        }
        vec4 detail = vec4(.5,.5,1.0,1.0);
        if (uFinish != 8 && uFinish != 3 && uFinish != 4) {
            baseColor = texture(uAlbedo, uv).rgb * mix(0.72, 1.0, uBrightness);
            detail = texture(uNormalMap, uv);
            if (uRoughnessMask) roughness = clamp(detail.a, 0.08, 1.0);
        }
        if (uCourtyardGround) baseColor = courtyardSurface(vWorldPosition.xz * vec2(1.0, -1.0), baseColor, roughness, detail);
        if (uSurface.w > 0.0 && uFinish != 3 && uFinish != 4) {
            vec3 relief = detail.xyz * 2.0 - 1.0;
            relief.xy *= uSurface.w;
            vec3 tangent = normalize(vTangent - surfaceDirection * dot(vTangent, surfaceDirection));
            normal = normalize(mat3(tangent, cross(surfaceDirection, tangent), surfaceDirection) * relief);
        }
    }
    float metallic = uUseMaterial ? uSurface.y : 0.0;
    if (uUseMaterial && uFinish >= 0 && uFinish != 14) {
        if (uFinish != 8) surfaceFinish(uFinish,surfaceDirection,baseColor,normal,roughness,metallic);
        if (uFinishOptions.z > .5) roughness = .72;
    }
    if (uDisplayFinish == 3) {
        // The lip and shoulder carry a thinner, lighter glaze than the foot.
        float height = vBoxPosition.y;
        float shoulder = smoothstep(-.55, .64, height);
        float lip = smoothstep(.88, .96, height);
        baseColor *= mix(vec3(.52,.63,.75), vec3(1.55,1.13,1.09), shoulder);
        baseColor = mix(baseColor, vec3(.43,.81,.68), .58 * lip);
        if (uRoughnessMask) roughness = clamp(roughness * (.86 - .21 * shoulder), .115, .30);
    } else if (uDisplayFinish == 2) {
        if (uRoughnessMask) roughness = clamp(roughness * .82, .18, .39);
    } else if (uDisplayFinish == 1) {
        if (uRoughnessMask) roughness = clamp(roughness * .84, .29, .53);
    }
    ambientColor = vec3(0.0);
    surfaceNormal = surfaceDirection;
    if (uRegionalLook) baseColor *= uLookTint;
    if (!uUseLighting) {
        fragmentColor = vec4(baseColor + uEmission, uOpacity);
        return;
    }

    vec3 direct = vec3(0.0);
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
                response += 0.62 * specularResponse(normal, lightVector, eye, reflectance, roughness);
            }
            float visibility = i == uArtMoon ? moonVisibility(vWorldPosition + surfaceDirection * 0.014)
                                                   : shadowVisibility(i, shadowPosition, geometricFacing);
            vec3 lightColor = uLights[i].color;
            if (uRegionalLook && !monitor) {
                if (uLights[i].directional) lightColor = vec3(0.45, 0.74, 1.0);
                else if (lightColor.r > lightColor.b) lightColor = vec3(1.0, 0.68, 0.33);
                else lightColor = mix(lightColor, vec3(0.76, 0.89, 1.0), 0.65);
            }
            direct += lightColor * strength * facing * visibility * response;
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
            vec3 response = diffuse + 0.62 * specularResponse(normal, direction, eye, reflectance, roughness);
            direct += uAccentRadiance * (incidence * reach * reach / (0.28 + d2)) * response;
        }
    }
    vec3 ambient = baseColor * mix(0.28, 0.23, metallic);
    if (uUseMaterial && uHdr) {
        // Cool skylight fills upward planes while vertical recesses retain deep blue shadow.
        float sky = smoothstep(-0.75, 0.9, surfaceDirection.y);
        ambient *= mix(vec3(0.53, 0.68, 0.89), vec3(0.87, 1.02, 1.12), sky);
    }
    if (uRegionalLook) {
        float up = smoothstep(-0.65, 0.85, surfaceDirection.y);
        ambient = baseColor * uLookAmbient.w * mix(uLookBounce, uLookAmbient.rgb, up) *
                  mix(1.0, 0.8, metallic);
        // Art-only cloth bounce. The guard and exposure paths never read this value.
        float edge = 1.0 - abs(dot(surfaceDirection, eye));
        float cloth = dot(surfaceDirection, vec3(-0.32, 0.81, 0.49));
        ambient += uActorRim * (0.54 + 0.32 * cloth + 0.36 * edge * edge * edge);
    }
    float nv = clamp(dot(normal, eye), 0.0, 1.0);
    float grazing = pow(1.0 - nv, 5.0);
    float influence = uGalleryProbe.w * (1.0 - smoothstep(2.5, 5.0,
                            distance(vWorldPosition, uGalleryProbe.xyz)));
    bool glass = uUseMaterial && uOpacity < 1.0;
    vec3 windowReflection = vec3(0.0);
    if (uRegionalLook && uReflectionMix >= 0.0 && uUseMaterial && !uDecorating &&
        (glass || metallic > .1 || roughness < .50 || (surfaceDirection.y > .8 && roughness < .84))) {
        vec3 reflected = reflect(-eye, normal);
        float lod = clamp(roughness * 7.0, .7, 6.0);
        vec3 radiance = textureLod(uGallery, reflected, lod).rgb;
        if (uReflectionMix > 0.0)
            radiance = mix(radiance, textureLod(uNextEnvironment, reflected, lod).rgb, uReflectionMix);
        vec3 fresnel = mix(reflectance, max(vec3(1.0 - roughness), reflectance), grazing);
        // Keep the see-through area readable and avoid mirror-like floors.
        if (glass) {
            // Keep transmission intact. Bring out the reflected windows at
            // intermediate angles, then limit grazing highlights on the pane.
            float tilt = 1.0 - nv;
            vec3 weight = fresnel * .65 + vec3(.12 * tilt * tilt);
            windowReflection = radiance * min(weight, vec3(.15));
        } else {
            float weight = (1.0 - smoothstep(.38, .84, roughness)) * mix(.46, .22, metallic);
            if (metallic <= .1 && surfaceDirection.y <= .8)
                weight *= 1.0 - smoothstep(.34, .50, roughness);
            if (uDisplayFinish == 3) {
                // A clear dielectric layer over the coloured ceramic.
                ambient += radiance * min(fresnel, vec3(.42)) * (1.13 - roughness);
            } else if (uDisplayFinish == 2) {
                ambient += radiance * min(fresnel, vec3(.66)) * (.68 - .65 * roughness);
            } else {
                ambient += radiance * min(fresnel, vec3(.30)) * weight;
            }
        }
    } else if (uUseMaterial && influence > 0.0) {
        vec3 reflected = reflect(-eye, normal);
        vec3 radiance = 8.0 * textureLod(uGallery, reflected, roughness * 7.0).rgb;
        vec3 fresnel = mix(reflectance, max(vec3(1.0 - roughness), reflectance), grazing);
        vec3 reflection = influence * radiance * fresnel * (1.0 - 0.5 * roughness);
        if (glass) windowReflection = reflection;
        else direct += reflection;
    }
    ambientColor = uSeparateAmbient ? ambient : vec3(0.0);
    float alpha = uOpacity;
    if (uDecorating && uFountainWater) alpha = waterAlpha;
    if (glass) {
        // On a box face the second-smallest distance is the distance to its nearest edge.
        vec3 d = (1.0 - abs(vBoxPosition)) * uHalfSize;
        float border = max(min(d.x, d.y), min(max(d.x, d.y), d.z));
        float edge = 1.0 - smoothstep(0.018, 0.044 + fwidth(border), border);
        float oblique = pow(1.0 - nv, 2.0);
        alpha = clamp(0.65 * uOpacity + 0.45 * oblique + 0.28 * edge, 0.02, 0.85);
        ambient += vec3(0.035, 0.16, 0.18) * (0.25 + 0.75 * oblique + edge);
        // Straight-alpha blending attenuates the transmitted layer. The window
        // radiance is already Fresnel-weighted and must only be weighted once.
        direct += windowReflection / alpha;
    }
    vec3 emission = uEmission;
    if (uDecorating) {
        // The wall shade gets a warm ceramic gradient, leaving the bracket dark.
        emission *= smoothstep(-.84, .45, vBoxPosition.y);
        if (int(vPaletteUv.x * 32.0) == uDecorEmissionSwatch)
            emission = vec3(2.5, .92, .19);
        emission += waterHighlight;
    } else if (uUseMaterial) {
        // A broad pool of transmitted light gives panes and lenses a recessed, warm core.
        float core = 1.0 - smoothstep(0.08, 1.45, length(vPanelPosition - vec2(-0.12, -0.32)));
        emission *= mix(vec3(0.39, 0.25, 0.20), vec3(1.55, 1.69, 1.34), core);
    }
    fragmentColor = vec4(direct + ambient - ambientColor + emission, alpha);
}
