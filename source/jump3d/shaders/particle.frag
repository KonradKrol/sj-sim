in vec2 vUv;in vec4 vColour;in float vFar;flat in float vRag;layout(location=0,index=0) out vec4 result;layout(location=0,index=1) out vec4 kept; // what is added and how much of the picture stays
uniform vec4 picture,window; // which way up, exposure (0: into the glow), how far the small picture is moved; size of a point
uniform sampler2D distances;  // of the things in the small picture
void over(vec3 colour,float a,float cover,float far) {
    // Whatever is nearer hides it, softly.
    vec2 at=gl_FragCoord.xy*window.xy;if(picture.x<0.)at.y=1.-at.y;
    ivec2 size=textureSize(distances,0);float other=abs(texelFetch(distances,clamp(ivec2((at+picture.zw)*vec2(size)),ivec2(0),size-1),0).r);
    a*=far<0.?clamp((other+far)*.9+.25,0.,1.):clamp((other-far)*8.+.5,0.,1.); // big rags fade into the groundif(a<.003)discard;
    colour*=a;float through=1.-a*cover;
    if(picture.y<=0.){result=vec4(colour,1.);kept=vec4(through);return;}
    // The finished picture has the curve of the film already. Over black and over bright snow the result
    // is the same as if the light had been added before it, in between it is very close.
    const float snow=.8;vec3 black=shown(colour*picture.y),white=shown(colour*picture.y+snow*through);
    result=vec4(black,1.);kept=vec4(clamp((white-black)/shown(vec3(snow)),0.,1.),1.);
}
void main() {
    float r=dot(vUv,vUv),a=smoothstep(1.,.15,r);
    if(vFar<0.) { // torn by the wind: no rag has an outline
        float torn=texture(noiseMap,vec2(vUv.x*.055-time*.11,vUv.y*.085)+vRag*vec2(7.3,3.1)).r;a=pow(max(0.,1.-r),1.6)*smoothstep(.36,.66,torn)*1.5;
        if(vColour.a*a<.004)discard;
    }
    over(vColour.rgb,vColour.a*a,.9,vFar);
}
