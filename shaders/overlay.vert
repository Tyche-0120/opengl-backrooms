#version 330 core
layout(location=0) in vec2 aPosition;
layout(location=1) in vec4 aColor;
uniform vec2 resolution;
out vec4 tint;
void main() {
    gl_Position=vec4(aPosition.x/resolution.x*2.0-1.0,1.0-aPosition.y/resolution.y*2.0,0,1);
    tint=aColor;
}
