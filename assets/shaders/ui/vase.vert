#version 330 core
layout(location=0) in vec3 position;
layout(location=2) in vec3 normal;
uniform float angle;
out vec3 n;
out vec3 local;
void main() {
    float c=cos(angle), s=sin(angle);
    mat3 yaw=mat3(c,0,-s, 0,1,0, s,0,c);
    mat3 pitch=mat3(1,0,0, 0,.985,.173, 0,-.173,.985);
    vec3 scale=vec3(.74,.89,.74);
    vec3 p=pitch*yaw*(position*scale);
    n=pitch*yaw*(normal/scale);
    local=position;
    gl_Position=vec4(p.xy,-p.z*.7,1.-p.z*.09);
}
