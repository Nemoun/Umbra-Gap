#version 330 core

in vec2 vUv;
out vec4 fragmentColor;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform bool uUseBloom;
uniform bool uToneMap;
uniform vec3 uDanger;
uniform vec4 uBalance; // regional RGB bias and contrast
uniform vec3 uGrade; // exposure, saturation, bloom

void main() {
    vec2 uv = vUv + uDanger.xy;
    vec3 linearColor = texture(uScene, uv).rgb;
    if (uUseBloom) linearColor += uGrade.z * texture(uBloom, uv).rgb;
    if (uGrade.x != 1.0) linearColor *= uGrade.x;
    if (uToneMap) {
        vec3 x = linearColor * 1.09;
        linearColor = (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);
    }
    if (uGrade.y != 1.0) {
        float luma = dot(linearColor, vec3(0.2126, 0.7152, 0.0722));
        linearColor = mix(vec3(luma), linearColor, uGrade.y);
    }
    // Smoothly roll off at both ends. Keep saturated warning reds intact.
    vec3 base = clamp(linearColor,0.,1.);
    float luma = dot(base,vec3(.2126,.7152,.0722));
    float red = smoothstep(.18,.48,base.r-max(base.g,base.b));
    vec3 curve = uBalance.rgb + vec3(uBalance.w*(2.*luma-1.));
    linearColor += (1.-red)*curve*base*(1.-base);
    vec3 color = pow(clamp(linearColor, 0.0, 1.0), vec3(1.0 / 2.2));
    vec2 p = abs(vUv * 2.0 - 1.0);
    float edge = smoothstep(.62,1.12,max(p.x,p.y)+.12*min(p.x,p.y));
    fragmentColor = vec4(mix(color,vec3(.96,.08,.16),uDanger.z*edge),1.0);
}
