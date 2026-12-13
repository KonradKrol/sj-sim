in vec2 vUv;in vec3 vLight;in vec3 vPosition;in float vCard;in vec3 vBase;in float vSnow;
#ifndef DEPTH
layout(location=0) out vec4 result;
#endif
uniform sampler2D needles;
void main() {
    vec4 branch=vCard>.5?texture(needles,vUv):vec4(sqrt(vBase),1.);
#ifdef DEPTH
    if(branch.a<.4)discard;
#else
    float sharp=vCard>.5?clamp((branch.a-.42)/max(fwidth(branch.a),.0001)+.5,0.,1.):1.;
    if(sharp<.02)discard;
    vec3 base=branch.rgb*branch.rgb;
    // Old snow on the upper side of the branches.
    float patch_=texture(noiseMap,vPosition.xz*.6+vPosition.y*.31).r;
    float white=vCard>.5?vSnow*smoothstep(.40,.62,patch_+.10):smoothstep(.46,.58,texture(noiseMap,vec2(vPosition.x+vPosition.z,vPosition.y*1.6)*.85).r)*.85;
    base=mix(base*1.35,vec3(.60,.66,.74),white*.80);
    // Alpha below one softens the edge; solid parts carry their distance like everything else.
    result=vec4(fogged(base*vLight*1.15,vPosition),sharp<1.?sharp*.99:max(1.5,distance(camera.xyz,vPosition)));
#endif
}
