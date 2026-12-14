in vec3 vPosition;in vec3 vShade;in vec3 vColour;in vec2 vUv;flat in float vTeam;
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;in vec2 vWay;
#ifdef FLAG
uniform sampler2DArray nations;
#endif
void main() {
    way=vWay;
    vec3 base=vColour;
#ifdef FLAG
    base=texture(nations,vec3(vUv,floor(vTeam+.5)),log2(min(shift.z,1.))-.9).rgb;base*=base;
#endif
    float far=distance(camera.xyz,vPosition);
    result=vec4(fogged(base*vShade*1.1,vPosition),far);away=vec4(farness(far),.45*(1.-fogAmount(far)),0.,1.);
}
