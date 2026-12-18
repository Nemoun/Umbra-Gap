#version 330 core
in vec3 n;
in vec3 local;
out vec4 fragmentColor;
void main() {
    vec3 normal=normalize(n);
    vec3 light=normalize(vec3(-.65,.8,.65));
    float diffuse=max(dot(normal,light),0.);
    float rim=pow(1.-abs(normal.z),3.);
    float gloss=pow(max(dot(normal,normalize(light+vec3(0,0,1))),0.),48.);
    float a=atan(local.x,local.z);
    float line=abs(local.y-.04-.105*sin(a*4.));
    vec3 glaze=mix(vec3(.16,.58,.55),vec3(.65,.96,.82),diffuse);
    glaze=mix(glaze,vec3(.07,.32,.38),1.-smoothstep(.012,.024,line));
    if(abs(local.y-.88)<.025 || abs(local.y+.76)<.022) glaze=vec3(1.,.75,.33);
    fragmentColor=vec4(glaze*(.64+.43*diffuse)+.34*rim+.7*gloss,1.);
}
