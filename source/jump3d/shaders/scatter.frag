// Haze glowing in the beams of the floodlights, at half resolution.
in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2DMS distances;
void main() {
    vec4 a=inverseViewProjection*vec4(uv*2.-1.,1.,1.);vec3 d=normalize(a.xyz/a.w-camera.xyz);
    float far=min(exp2(texelFetch(distances,ivec2(uv*vec2(textureSize(distances))),0).r*8.1),260.);
    float jitter=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
    vec3 sum=vec3(0.);int count=int(windGrid.w);
    for(int i=0;i<count;++i) {
        // Equi-angular steps concentrate samples around the lamp.
        vec3 toLight=lightPosition[i].xyz-camera.xyz;float closest=dot(toLight,d),h=max(.35,length(toLight-d*closest));
        if(h>120.)continue; // hardly a hundredth of the light nearby
        float from=atan(-closest,h),to=atan(far-closest,h);
        const int steps=6;vec3 part=vec3(0.);
        for(int n=0;n<steps;++n) {
            float t=h*tan(mix(from,to,(float(n)+jitter)/float(steps)));
            vec3 p=camera.xyz+d*(closest+t),l=lightPosition[i].xyz-p;float l2=dot(l,l);
            float cosine=dot(-l*inversesqrt(l2),lightDirection[i].xyz);
            float cone=smoothstep(lightDirection[i].w,lightColour[i].w,cosine);
            part+=(cone+.035)*exp(-l2*.00022);
        }
        sum+=lightColour[i].rgb*part*(to-from)/(float(steps)*h);
    }
    result=vec4(sum*.00052*ambientBelow.w,1.);
}
