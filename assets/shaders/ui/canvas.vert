#version 330 core
layout(location=0) in vec4 positionUv;
layout(location=1) in vec4 tint;
layout(location=2) in vec4 shape;
out vec2 uv;
out vec4 color;
flat out vec4 style;
void main() {
    gl_Position=vec4(positionUv.xy,0,1);
    uv=positionUv.zw;
    color=tint;
    style=shape;
}
