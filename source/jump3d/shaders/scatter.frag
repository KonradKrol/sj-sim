// Haze glowing in the beams of the floodlights, at half resolution.
in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2D distances;
#if DETAIL>0
const int steps=4;
// Trees, towers and masts cut the beams.
float beam(int i,vec3 p) {vec4 q=lightMatrix[i]*vec4(p,1.);vec3 u=q.xyz/max(q.w,.01)*.5+.5;return q.w<=0.||any(lessThan(u.xy,vec2(.002)))||any(greaterThan(u.xy,vec2(.998)))?1.:texture(lightShadow,vec4(u.xy,float(i),u.z-.0002));}
float density(vec3 p) {return .45+1.1*textureLod(noiseMap,p.xz*.011+vec2(time*.006,p.y*.017),0.).r;}
#else
const int steps=6;
float beam(int i,vec3 p) {return 1.;}
float density(vec3 p) {return 1.;}
#endif
void main() {
    vec4 a=inverseViewProjection*vec4(uv*2.-1.,1.,1.);vec3 d=normalize(a.xyz/a.w-camera.xyz);
    float far=min(exp2(texelFetch(distances,ivec2(uv*vec2(textureSize(distances,0))),0).r*8.1),260.);
    // Sixteen neighbours start at sixteen depths, the next pass joins them, and every picture starts elsewhere.
    ivec2 q=ivec2(gl_FragCoord.xy)&3;int x=q.x^q.y;float jitter=(float((x&1)*8+(q.y&1)*4+(x>>1)*2+(q.y>>1))+.5)/16.;jitter=fract(jitter+shift.w*.618034);
    vec3 sum=vec3(0.);int count=ambientBelow.w*sunColour.w>.0005?lampCount():0;
    for(int i=0;i<count;++i) {
        // Equi-angular steps concentrate samples around the lamp.
        vec3 toLight=lightPosition[i].xyz-camera.xyz;float closest=dot(toLight,d),h=max(.35,length(toLight-d*closest));
        if(h>120.)continue; // hardly a hundredth of the light nearby
        float from=atan(-closest,h),to=atan(far-closest,h);
        int many=h<30.?3:h<60.?2:1; // far from a lamp its light changes slowly along the way
        float part=0.;vec3 middle=camera.xyz+d*closest;
        for(int n=0;n<many;++n) {
            float t=h*tan(mix(from,to,(float(n)+jitter)/float(many)));
            vec3 p=camera.xyz+d*(closest+t),l=lightPosition[i].xyz-p;float l2=dot(l,l);
            float cosine=dot(-l*inversesqrt(l2),lightDirection[i].xyz);
            float cone=smoothstep(lightDirection[i].w,lightColour[i].w,cosine);
            part+=(cone*(cone>.01?beam(i,p):1.)+.035)*exp(-l2*.00022);if(n==many/2)middle=p;
        }
        sum+=lightColour[i].rgb*part*density(middle)*(to-from)/(float(many)*h); // the air changes over tens of metres: one look at it is enough
    }
    sum*=.00052*ambientBelow.w;
#if DETAIL>0
    if(sunDirection.w>.5) {
        // Shafts of the sun between the trees.
        float reach=min(far,150.),lit=0.;
        for(int n=0;n<steps*2;++n) {
            vec3 p=camera.xyz+d*reach*(float(n)+jitter)/float(steps*2),u=(sunMatrix*vec4(p,1.)).xyz*.5+.5;
            lit+=(any(lessThan(u.xy,vec2(.002)))||any(greaterThan(u.xy,vec2(.998)))?1.:texture(sunShadow,vec3(u.xy,u.z-.0005)))*density(p)*(storm.w>0.?mix(1.,cloudGap(p),storm.w):1.)*mountainGap(p);
        }
        // Looking into the sun the snow and the haze glow, but the peak is held down: a camera facing the sun
        // through falling snow still sees the hill.
        float c=dot(d,sunDirection.xyz),phase=.06+.94*min(.19/pow(1.81-1.8*c,1.5)*.28,1.4);
        sum+=sunColour.rgb*lit/float(steps*2)*reach*phase*(.00045+air.x*.55)*(1.+.9*storm.w+.8*weather.y);
    }
#endif
    if(weather.y>0.&&sunColour.w>.2) {
        // Ice crystals float flat in the calm cold air and mirror every lamp: pillars of light stand above the floodlights.
        vec2 flat_=normalize(d.xz+1e-6);float rise=d.y/max(.02,length(d.xz));
        for(int i=0;i<lampCount();++i) {
            vec3 to=lightPosition[i].xyz-camera.xyz;float reach=length(to.xz);if(reach<6.||far<min(reach-4.,220.))continue;
            vec2 way=to.xz/reach;if(dot(way,flat_)<.5)continue;
            float aside=way.x*flat_.y-way.y*flat_.x,above=rise-to.y/reach,width=.0030+.34/reach;
            sum+=lightColour[i].rgb*(exp(-aside*aside/(width*width))*exp(-abs(above)*(above>0.?5.2:15.))*smoothstep(-.10,.0,above)/(reach+26.))*.021*weather.y;
        }
    }
    result=vec4(sum,1.);
}
