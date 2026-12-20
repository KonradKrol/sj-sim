layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 colour;
layout(location=4) in vec4 material;
out vec3 vPosition;out vec3 vNormal;out vec2 vUv;out vec4 vColour;out vec4 vMaterial;
#ifdef HELD
uniform mat4 heldBefore;out vec2 vWay; // in the hands of the viewer: it moved together with the camera
#endif
invariant gl_Position;
void main() {
    vPosition=position;vNormal=normal;vUv=uv;vColour=colour;vMaterial=material;
    gl_Position=viewProjection*vec4(position,1.);
#ifdef HELD
    vWay=wayFrom((heldBefore*vec4(position,1.)).xyz,gl_Position);
#endif
}
