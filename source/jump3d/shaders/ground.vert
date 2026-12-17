layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 colour;
layout(location=4) in vec4 material;
out vec3 vPosition;out vec3 vNormal;out vec2 vUv;out float vOpen;out float vCanopy;flat out float vPrepared;
invariant gl_Position;
void main() {
    vPosition=position;vNormal=normal;vUv=uv;vOpen=colour.a;vCanopy=colour.r;vPrepared=material.a;
    gl_Position=viewProjection*vec4(position,1.);
}
