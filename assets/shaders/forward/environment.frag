#version 330 core
uniform sampler2D uDepth;
uniform vec2 uClip;
uniform int uKind;
in vec2 uv;
in vec4 tint;
out vec4 color;

void main() {
    float z = texelFetch(uDepth,ivec2(gl_FragCoord.xy),0).r;
    float gap = uClip.x*uClip.y/mix(uClip.y,uClip.x,z)-1./gl_FragCoord.w;
    if (gap <= 0.) discard;
    float r = length(uv);
    float mask = 1.-smoothstep(.2,1.,r);
    vec3 rgb = tint.rgb;
    if (uKind==0) {
        vec2 wing = vec2(abs(uv.x),uv.y);
        mask = 1.-smoothstep(.86,1.,length((wing-vec2(.48,.48*wing.x-.12))*vec2(2.,1.45)));
        if (abs(uv.x)<.105 && abs(uv.y)<.64) {
            mask = 1.;
            rgb *= .23;
        }
    } else if (uKind==1) {
        mask = .81*(1.-smoothstep(.07,.23,r))+.19*exp(-4.*r*r);
    } else if (uKind==3) {
        mask = 1.-smoothstep(.88,1.,abs(uv.y)+uv.x*uv.x);
        rgb *= uv.y>0. ? .73 : 1.;
    } else if (uKind==4) {
        mask *= mask;
    } else if (uKind==9) {
        vec2 a = abs(uv);
        float star = 1.-smoothstep(.69,.95,max(a.x,a.y)+3.6*min(a.x,a.y));
        mask = star+.22*exp(-4.*r*r);
    } else if (uKind==6) {
        mask = 1.-smoothstep(.025,.13,abs(r-.84));
    }
    float softness = uKind==4 ? .12 : (uKind==2 || uKind==7 || uKind==8) ? .055 : .004;
    color = vec4(rgb,tint.a*mask*smoothstep(0.,softness,gap));
}
