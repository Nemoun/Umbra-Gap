#version 330 core
in vec2 uv;
in vec4 color;
flat in vec4 style;
uniform sampler2D uAtlas;
out vec4 fragmentColor;

float ink(float d) {
    float aa=max(fwidth(d)*.55,.0001);
    return 1.-smoothstep(-aa,aa,d);
}

float segment(vec2 p, vec2 a, vec2 b) {
    vec2 d=b-a;
    return length(p-a-d*clamp(dot(p-a,d)/dot(d,d),0.,1.));
}

void main() {
    int mode=int(style.w);
    vec2 p=uv*2.-1.;
    float r=length(p);
    vec4 c=color;
    if (mode==0) {
        vec2 q=(abs(p)-1.)*.5*style.xy+style.z;
        c.a*=ink(length(max(q,0.))+min(max(q.x,q.y),0.)-style.z);
    } else if (mode==1) {
        c.a*=texture(uAtlas,uv).r;
    } else if (mode==2) {
        float edge=1.-smoothstep(.22,.96,uv.x*style.x/style.z);
        c.rgb=mix(vec3(.036,.056,.115),vec3(.105,.135,.25),1.-uv.y);
        float shade=.51*smoothstep(.48,.95,uv.y)*(1.-smoothstep(.50,.85,uv.x));
        c.a*=max(edge,shade);
    } else if (mode==3) {
        c.a*=ink(max(r-.91,.79-length(p-vec2(.36,-.29))));
    } else if (mode==4) {
        c.a*=ink(sqrt(abs(p.x))+sqrt(abs(p.y))-1.);
    } else if (mode==5) {
        c.a*=ink(max(-p.x-.56,abs(p.y)+p.x*.59-.47));
    } else if (mode==6) {
        float gear=.78+.135*smoothstep(-.3,.35,cos(8.*atan(p.y,p.x)));
        c.a*=ink(max(r-gear,.32-r));
    } else if (mode==7) {
        c.a*=ink(max(max(abs(p.x)-.91,abs(p.y+.26*abs(p.x)-.12)-.62),.065-abs(p.x)));
    } else if (mode==8) {
        c.a*=ink(min(max(abs(r-.70)-.121,-p.y-abs(p.x)*1.32),max(abs(p.x)-.119,abs(p.y+.53)-.44)));
    } else if (mode==9) {
        vec2 pixel=1./vec2(textureSize(uAtlas,0));
        float fill=texture(uAtlas,uv).r;
        float rim=fill;
        for(int i=0;i<12;++i) {
            float a=float(i)*.5235988;
            rim=max(rim,texture(uAtlas,uv+vec2(cos(a),sin(a))*pixel*2.25).r);
        }
        vec2 g=fract(uv/pixel/128.);
        float cut=g.y+.36*g.x;
        vec3 face=mix(c.rgb,vec3(.99,.76,.37),smoothstep(.61,.97,cut)*.72);
        face=mix(face,vec3(1.,.77,.23),1.-smoothstep(.009,.018,abs(cut-.656)));
        c.rgb=mix(vec3(.053,.068,.137),face,fill);
        c.a*=rim;
    } else if (mode==10) {
        // A curved terminator sweeps across the lunar disc.
        float threshold=(2.*style.z-1.)*sqrt(max(0.,.94*.94-p.y*p.y));
        float lit=smoothstep(-.028,.028,p.x+threshold);
        c.rgb=mix(vec3(.21,.24,.39),c.rgb,lit);
        c.rgb=mix(c.rgb,color.rgb,smoothstep(.84,.89,r)*.88);
        c.a*=ink(r-.94);
    } else if (mode==11) {
        float angle=atan(p.x,-p.y)/6.2831853;
        float turn=fract(angle);
        c.a*=ink(abs(r-.88)-.076)*step(turn,style.z);
    } else if (mode==12) {
        float lid=abs(p.y)+.58*p.x*p.x-.55;
        c.a*=ink(min(abs(lid)-.085,r-.255));
    } else if (mode==13) {
        float d=min(segment(p,vec2(-.7,0),vec2(-.21,.48)),
                    segment(p,vec2(-.21,.48),vec2(.72,-.56)));
        c.a*=ink(d-.155)*step(p.x,2.*style.z-1.);
    } else if (mode==14) {
        float body=length((p-vec2(0,.17))*vec2(1.,.95))-.63;
        float neck=max(abs(p.x)-.26,abs(p.y+.53)-.28);
        float lip=max(abs(p.x)-.38,abs(p.y+.78)-.09);
        c.a*=ink(min(min(body,neck),lip));
    } else if (mode==15) {
        vec2 axis=vec2(cos(style.z),sin(style.z));
        vec2 q=vec2(dot(p,axis),dot(p,vec2(-axis.y,axis.x)));
        float chevron=segment(vec2(q.x,abs(q.y)),vec2(-.36,.58),vec2(.4,0));
        c.a*=ink(chevron-.20);
    } else if (mode==16) {
        c.a*=ink(abs(abs(p.x)+abs(p.y)-.81)-mix(.16,.082,style.z));

    }
    fragmentColor=c;
}
