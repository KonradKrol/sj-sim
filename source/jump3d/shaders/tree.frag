in vec2 vUv;centroid in vec3 vLight;centroid in vec3 vPosition;flat in float vCard;centroid in vec3 vBase;centroid in float vSnow;flat in float vKind;
#ifndef DEPTH
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;
#endif
uniform sampler2D needles;
void main() {
#ifndef DEPTH
    way=vec2(0.);
#endif
    vec4 branch=vCard>.5?texture(needles,vUv):vec4(sqrt(vBase),1.);
#ifdef DEPTH
    if(branch.a<.4)discard;
#else
    float sharp=vCard>.5?clamp((branch.a-.42)/max(span(branch.a),.0001)+.5,0.,1.):1.;
    if(sharp<.5)discard;
    vec3 base=branch.rgb*branch.rgb;
    // Old snow on the upper side of the branches.
    float patch_=texture(noiseMap,vPosition.xz*.6+vPosition.y*.31).r;
    // High up the trees stay white longer than down in the valley.
    float lying=smoothstep(.0,.16,nature.x*1.15+.45*clamp((vPosition.y-air.w)/650.,-.3,1.)*(1.-nature.x)-smoothstep(.22,.78,texture(noiseMap,vec2(vPosition.x+vPosition.z,vPosition.y)*.23).r*.6+patch_*.4));
    lying*=step(vKind,1.5); // the twigs of the fall line are fresh
    float twigs=vCard>.5?0.:texture(noiseMap,vec2((vPosition.x-vPosition.z)*3.1,vPosition.y*.34)).r*.5+texture(noiseMap,vec2((vPosition.x+vPosition.z)*7.3,vPosition.y*1.1)).r*.5;
    // Bare needles by the season; larches turn gold in autumn.
    vec3 needle=(nature.z<.5?vec3(.020,.044,.026):nature.z<1.5?vec3(.030,.068,.026):nature.z<2.5?vec3(.022,.056,.022):vec3(.027,.052,.022))*(.60+.85*patch_);
    if(vKind>1.5)needle=vec3(.030,.078,.034)*(.75+.6*patch_);
    if(vKind<.15&&nature.z>.5)needle=nature.z>2.5?vec3(.200,.118,.024)*(.65+.7*patch_):needle*vec3(1.6,1.45,1.);
    if(vCard>.5) {
        base=mix(vec3(dot(base,vec3(.3,.6,.1))),base,.80)*.90;
        // Snow painted on the branches gives way to needles.
        float painted=smoothstep(.05,.22,min(base.r,base.b)),green=1.-lying;
        base=mix(mix(base,needle*(.35+1.43*base.g/(base.g+.05)),green*(1.-painted)),mix(base,needle*1.35,1.-lying),painted);
    } else if(base.g>base.r) {
        // Inside of the crown: hanging twigs instead of a smooth cone.
        base=mix(base,needle*mix(.30,.95,smoothstep(.30,.70,twigs)),(1.-lying)*.9);
    }
    float white=vCard>.5?vSnow*smoothstep(.40,.62,patch_+.10):smoothstep(.36,.74,twigs)*.62;
    base=mix(base*1.15,vec3(.55,.58,.62),white*.66*lying);
    result=vec4(fogged(base*vLight*1.15,vPosition),1.);
    away=vec4(farness(distance(camera.xyz,vPosition)),.35*(1.-fogAmount(distance(camera.xyz,vPosition))),0.,1.);
#endif
}
