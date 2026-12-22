#version 330 core
uniform mat4 uMatrix;
uniform vec3 uRight, uUp;
uniform vec4 uOrigin;
uniform float uTime;
uniform int uKind;
uniform bool uWind;
uniform sampler2DArray uShadows;
uniform mat4 uMoonMatrix;
uniform int uMoonSlot;
uniform vec3 uMoonRay;
out vec2 uv;
out vec4 tint;

// Instance IDs and the emitter location give each cycle a stable, repeatable phase.
float hash(float n) {
    vec3 p = fract(vec3(n)*vec3(.1031,.1030,.0973));
    p += dot(p,p.yzx+33.33);
    return fract((p.x+p.y)*p.z);
}
const float tau = 6.2831853;
void main() {
    uv = vec2(gl_VertexID & 1,gl_VertexID >> 1)*2.-1.;
    float i = float(gl_InstanceID);
    float seed = i+dot(uOrigin.xz,vec2(11.5,7.2));
    float a = hash(seed), b = hash(seed+47.), c = hash(seed+98.);
    float t = uTime, phase = tau*a;
    vec3 p = uOrigin.xyz;
    vec3 x = uRight, y = uUp;
    vec2 size = vec2(.01);
    if (uKind==0) {
        float age = uOrigin.w;
        float orbit = t-age;
        float angle = tau*i/3.+.48*phase+orbit*(1.37+b)+.55*sin(3.*orbit+phase);
        p += vec3(cos(angle)*(.32+.19*b),-.16+.19*sin(2.7*orbit+phase),
                  sin(angle)*.34+.13*sin(4.*orbit+phase));
        if (age>0.) {
            float heading = tau*i/3.+.42;
            float travel = 1.52*(1.-exp(-2.3*age));
            p.xz += vec2(cos(heading),sin(heading))*travel;
            p.y += -.44*travel+.10*sin(age*12.+phase)*smoothstep(0.,.12,age);
            angle = heading+age*5.;
        }
        float tilt = .65*sin(angle);
        x = uRight*cos(tilt)+uUp*sin(tilt);
        y = uUp*cos(tilt)-uRight*sin(tilt);
        size = vec2(.049*(.67+.33*sin(t*46.+phase)),.028);
        tint = vec4(mix(vec3(1.6,1.21,.64),vec3(.77,.57,.33),smoothstep(0.,.24,age)),
                    .94*(1.-smoothstep(.60,1.2,age)));
    } else if (uKind==1) {
        p += vec3(3.2*(a-.5)+.39*sin(.83*t+c*tau),.9*(b-.5)+.23*cos(1.3*t+phase),
                  3.4*(c-.5)+.25*cos(t+phase));
        float glow = .5+.5*sin(phase+t*(1.3+c));
        size = vec2(.065+.038*glow);
        tint = vec4(2.,2.6,.42,.2+.78*glow);
    } else if (uKind==2) {
        float life = fract(t*(.065+.035*c)+b);
        float r = sqrt(c)*(uOrigin.w>0. ? .72 : 1.55);
        p += vec3(r*cos(phase)+.14*sin(t+phase),1.8*(life-.5),r*sin(phase)+.13*cos(t+phase));
        size = vec2(.006+.009*a);
        tint = vec4(1.35,1.14,.79,(.14+.38*(1.-c))*sin(life*3.14159));
    } else if (uKind==3) {
        float life = fract(t*(.093+.032*b)+a);
        float fall = min(life/.72,1.);
        float angle = fall*(13.+5.*b)+phase;
        float rest = smoothstep(.66,.72,life);
        float period = 1./(.093+.032*b);
        vec2 drift = uWind ? leafDrift(p.xz,t-life*period,min(.72,life)*period) : vec2(.72*fall,0.);
        p.xz += drift;
        p += vec3((b-.5)*4.7+.59*sin(angle)+.14*smoothstep(.72,.8,life),
                  -1.585+(1.-fall)*(2.85+.78*c)+.09*sin(angle)*sin(3.14159*fall),
                  (c-.5)*2.55+.41*cos(angle));
        x = vec3(cos(angle),0.,sin(angle));
        float spin = mix(angle*1.61,0.,rest);
        y = vec3(-sin(angle)*cos(spin),sin(spin),cos(angle)*cos(spin));
        size = vec2(.083,.044)*(.82+.36*c);
        tint = vec4(mix(vec3(.23,.31,.055),vec3(.7,.29,.053),c),
                    smoothstep(0.,.08,life)*(1.-smoothstep(.88,1.,life)));
    } else if (uKind==8) {
        bool west = uOrigin.w>.5;
        float life = fract(c+t*(.056+.032*b));
        float across = (a-.5)*1.86+.052*sin(t+phase)+.013*sin(t*2.3+c*tau);
        p += west ? vec3(0.,(b-.5)*2.51,across*2.) : vec3(across*2.95,(b-.5)*1.31,0.);
        float drop = p.y-.12;
        p += uMoonRay*(life*drop/max(-uMoonRay.y,.001));
        vec4 clip = uMoonMatrix*vec4(p,1.);
        vec3 coord = clip.xyz/clip.w*.5+.5;
        float visible = 0.;
        if (all(greaterThan(coord,vec3(0.))) && all(lessThan(coord,vec3(1.)))) {
            vec2 texel = 1./vec2(textureSize(uShadows,0).xy);
            for (int k=0; k<4; ++k) {
                vec2 offset = (vec2(k&1,k>>1)-.5)*texel;
                float depth = textureLod(uShadows,vec3(coord.xy+offset,float(uMoonSlot)),0.).r;
                visible += .25*step(coord.z-.00015,depth);
            }
        }
        size = vec2(.007+.009*b);
        tint = vec4(.64,1.05,1.65,visible*sin(3.14159*life)*(.43+.17*cos(phase+t*1.7)));
    } else if (uKind==9) {
        float lift = smoothstep(.26,.94,uOrigin.w);
        float pull = smoothstep(1.,2.,uOrigin.w);
        float angle = tau*i/14.+.46*t+.6*a;
        float radius = (.33+.11*c)*(1.-pull);
        p.xz += radius*vec2(cos(angle),sin(angle));
        p.y += (1.-pull)*((b-.5)*.62+.072*sin(phase+1.64*t))+.13*pull;
        float glint = .5+.5*sin(phase+t*2.2);
        size = vec2(.017+.018*glint);
        vec3 hue = mix(vec3(.32,1.76,1.3),vec3(2.4,1.5,.41),step(.69,c));
        tint = vec4(hue,lift*(1.-pull)*(.35+.63*glint));
    } else if (uKind==7) {
        float life = uOrigin.w;
        p.xz += vec2(a-.5,c-.5)*(.09+.34*life);
        p.y += (.09+.16*b)*life;
        size = vec2(.065+.107*life,.04+.09*life);
        tint = vec4(.68,.49,.29,.23*smoothstep(0.,.13,life)*(1.-smoothstep(.2,1.,life)));
    } else {
        // The six upper and eight lower streams in author-fountain-water.js.
        float k = mod(i,14.);
        bool upper = k<6.;
        float angle = tau*(upper ? (k+.16)/6. : (k-6.+.32)/8.)-uOrigin.w;
        vec2 radial = vec2(cos(angle),sin(angle));
        p.xz += radial*(upper ? .262 : .447)*1.11/.7;
        p.y += ((upper ? .663 : .331)/.54-1.)*.72+.006;
        if (uKind==4) {
            float life = fract(t*(.61+.22*b)+a);
            p += vec3((b-.5)*.17+.08*life,.035+.18*life,(c-.5)*.17);
            size = vec2(.135+.125*life,.065+.082*life);
            tint = vec4(.33,.56,.71,.128*sin(3.14159*life));
        } else if (uKind==5) {
            float life = fract(t*(2.5+b)+a);
            p.xz += vec2(cos(tau*b),sin(tau*b))*.112*life;
            p.y += (.28+.29*c)*life*(1.-life);
            size = vec2(.008,.014);
            tint = vec4(.59,1.02,1.29,.72*(1.-life*life));
        } else {
            float life = fract(t*1.65+a);
            x = vec3(1,0,0);
            y = vec3(0,0,1);
            size = vec2(.018+.103*life);
            tint = vec4(.45,.89,1.22,.45*(1.-life));
        }
    }
    gl_Position = uMatrix*vec4(p+x*uv.x*size.x+y*uv.y*size.y,1.);
    tint.a *= smoothstep(.33,.85,gl_Position.w)*(1.-smoothstep(12.,19.,gl_Position.w));
}
