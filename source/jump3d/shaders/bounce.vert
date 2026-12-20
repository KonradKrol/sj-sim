layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=4) in vec4 material;
uniform mat4 depthMatrix;
out vec3 vPosition;out vec3 vNormal;flat out float vPrepared;
void main() {vPosition=position;vNormal=normal;vPrepared=material.a;gl_Position=depthMatrix*vec4(position,1.);}
