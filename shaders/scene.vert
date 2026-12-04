#version 330 core
layout(location=0) in vec3 aPosition;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec2 aUV;
layout(location=3) in float aMaterial;
uniform mat4 viewProjection;
out vec3 position;
out vec3 normal;
out vec2 uv;
flat out int material;
void main() {
    position=aPosition; normal=aNormal; uv=aUV; material=int(aMaterial+0.5);
    gl_Position=viewProjection*vec4(aPosition,1.0);
}
