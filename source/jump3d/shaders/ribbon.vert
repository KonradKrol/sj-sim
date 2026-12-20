layout(location=0) in vec4 place; // xyz, side -1..1
layout(location=1) in vec4 ahead; // direction of the trail, width
layout(location=2) in vec4 tint;
uniform vec4 picture;
out float vSide;out vec4 vTint;out float vFar;
void main() {
    vec3 view=camera.xyz-place.xyz;float far=length(view);
    vec3 side=normalize(cross(ahead.xyz,view));
    vec3 p=place.xyz+side*place.w*ahead.w*(1.+far*.018);
    vSide=place.w;vTint=tint;vTint.a*=smoothstep(2.5,7.,far);gl_Position=viewProjection*vec4(p,1.);gl_Position.xy-=shift.xy*gl_Position.w;gl_Position.y*=picture.x;vFar=far;
}
