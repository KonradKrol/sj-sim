in vec2 vUv;centroid in vec3 vLight;centroid in vec3 vPosition;flat in float vCard;centroid in vec3 vBase;centroid in float vSnow;flat in float vKind;
#ifndef DEPTH
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;
#endif
uniform sampler2D needles;uniform float bare;
uniform sampler2D softNoise; // the same noise without its finest copies: on needles they would be read from all over the memory
flat in float vSimple;
void main() {
#if !defined(DEPTH)&&!defined(PLACES)
    if(vSimple>.5&&vBase.g>vBase.r&&!(vKind>=1.)) {
        // A spruce far away on a slope: one look at the noise is enough.
        // Each reads its own place of it: with one place for all, the same heights would be white in the whole forest, like a weave.
        way=vec2(0.);vec3 q=vPosition;float own=fract(vKind*13.7),n=texture(softNoise,vec2((q.x-q.z)*.31+own*7.3,q.y*.11+fract(vKind*61.3))).r;
        vec3 c=crownColour(0.,own)*(.45+1.1*n)*1.1;float lying=smoothstep(.0,.16,nature.x*1.15+.45*clamp((q.y-air.w)/650.,-.3,1.)*(1.-nature.x)-smoothstep(.22,.78,n));
        c=mix(c,vec3(.55,.58,.62),lying*(.16+.40*vSnow)*smoothstep(.3,.6,n));float d=distance(camera.xyz,q);
        result=vec4(fogged(c*vLight*1.15,q),1.);away=vec4(farness(d),.35*(1.-fogAmount(d)),0.,1.);return;
    }
#endif
#ifndef DEPTH
    way=vec2(0.);
#endif
    vec4 branch=vCard>.5?texture(needles,vUv):vec4(sqrt(vBase),1.);
#ifdef DEPTH
    if(branch.a<.4)discard;
#else
    branch.a*=1.+.8*clamp(log2(max(span(vUv.x)*shift.z*300.,1.)),0.,5.); // the smaller copies of the picture lose their gaps evenly, not their needles; as dense with few points as with many
    float sharp=vCard>.5?clamp((branch.a-.42)/max(span(branch.a),.0001)+.5,0.,1.):1.;
    if(sharp<.5)discard;
    float twigs=0.;
    if(vCard<.5)twigs=vSimple>.5?texture(softNoise,vec2((vPosition.x-vPosition.z)*1.1,vPosition.y*.21)+vec2(vKind*97.,vKind*61.3)).r:texture(noiseMap,vec2((vPosition.x-vPosition.z)*1.9,vPosition.y*.9)).r*.5+texture(noiseMap,vec2((vPosition.x+vPosition.z)*4.3,vPosition.y*2.7)).r*.5;
    bool leaves=vKind>=1.&&vKind<2.,leafless=leaves&&fract(vKind*7.31)<bare;
    if(leafless&&vCard<.5&&vBase.g>vBase.r&&texture(noiseMap,vec2((vPosition.x-vPosition.z)*.9,vPosition.y*.23)).r+.35*twigs<.70)discard; // bare crowns from far away: one sees through them
#ifdef PLACES
    // Only where the nearest branches are: hidden ones are never coloured.
    result=vec4(0.);away=vec4(0.);
#else
    vec3 base=branch.rgb*branch.rgb;
    // Old snow on the upper side of the branches.
    float patch_=texture(softNoise,vPosition.xz*.6+vPosition.y*.31).r;
    // High up the trees stay white longer than down in the valley.
    float lying=smoothstep(.0,.16,nature.x*1.15+.45*clamp((vPosition.y-air.w)/650.,-.3,1.)*(1.-nature.x)-smoothstep(.22,.78,texture(softNoise,vec2(vPosition.x+vPosition.z,vPosition.y)*.23+vec2(vKind*31.7,vKind*61.3)).r*.6+patch_*.4));
    lying*=step(vKind,1.999); // the twigs of the fall line are fresh
    // Bare needles by the season; larches turn gold in autumn.
    vec3 needle=(nature.z<.5?vec3(.020,.044,.026):nature.z<1.5?vec3(.030,.068,.026):nature.z<2.5?vec3(.022,.056,.022):vec3(.027,.052,.022))*(.60+.85*patch_);
    if(vKind>=2.)needle=vec3(.030,.078,.034)*(.75+.6*patch_);
    float own=fract(vKind*13.7);
    if(leaves)needle=crownColour(1.,own)*(.60+.85*patch_)*1.15;else if(vKind<2.)needle*=mix(vec3(.80,.90,1.06),vec3(1.32,1.18,.84),own); // no two trees of the same green
    if(vKind<.15&&nature.z>.5)needle=nature.z>2.5?vec3(.200,.118,.024)*(.65+.7*patch_):needle*vec3(1.6,1.45,1.);
    if(leaves) {
        bool crown=vCard>.5||vBase.g>vBase.r;
        if(!crown||leafless)base=vec3(.085,.072,.060)*(.6+.8*patch_);
        else base=needle*(vCard>.5?.20+1.35*base.g/(base.g+.035):mix(.45,1.25,smoothstep(.32,.68,twigs)));
    } else if(vCard>.5) {
        base=mix(vec3(dot(base,vec3(.3,.6,.1))),base,.80)*.90;
        // Snow painted on the branches gives way to needles.
        float painted=smoothstep(.05,.22,min(base.r,base.b)),green=1.-lying;
        base=mix(mix(base,needle*(.35+1.43*base.g/(base.g+.05)),green*(1.-painted)),mix(base,needle*1.35,1.-lying),painted);
    } else if(vKind<1.&&vBase.g<=vBase.r)base=vec3(.060,.046,.036)*(.6+.8*patch_); // bark
    else if(base.g>base.r) {
        // Inside of the crown: hanging twigs instead of a smooth cone.
        base=mix(base,needle*mix(.30,.95,smoothstep(.30,.70,twigs)),(1.-lying)*.9);
    }
    float white=leaves?vSnow*(leafless?.62:.8)*smoothstep(.36,.62,patch_+.06):vCard>.5?vSnow*smoothstep(.40,.62,patch_+.10):smoothstep(.36,.74,twigs)*.62;
    base=mix(base*1.15,vec3(.55,.58,.62),white*.66*lying);
    result=vec4(fogged(base*vLight*1.15,vPosition),1.);
    away=vec4(farness(distance(camera.xyz,vPosition)),.35*(1.-fogAmount(distance(camera.xyz,vPosition))),0.,1.);
#endif
#endif
}
