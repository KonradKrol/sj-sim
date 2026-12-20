// r: how much of the surroundings a point sees (horizon search, GTAO), g: whether something small
// nearby hides the sun, b: distance for the filter.
in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2D distanceMap;
uniform vec4 sunAhead; // towards the sun as the camera sees it, w: 1 when it shines
const int slices=DETAIL>1?2:1,steps=4;
vec3 place(vec2 at,float z) {return vec3((at*2.-1.)*frustum.xy*z,-z);}
float angle(float c) {return acos(clamp(c,-1.,1.));}
void main() {
    vec2 size=vec2(textureSize(distanceMap,0)),t=1./size;float z=textureLod(distanceMap,uv,0.).r;
    if(z>400.){result=vec4(1.,1.,z,1.);return;}
    vec3 p=place(uv,z);
    float l=textureLod(distanceMap,uv-vec2(t.x,0.),0.).r,r=textureLod(distanceMap,uv+vec2(t.x,0.),0.).r,d=textureLod(distanceMap,uv-vec2(0.,t.y),0.).r,u=textureLod(distanceMap,uv+vec2(0.,t.y),0.).r;
    vec3 dx=abs(l-z)<abs(r-z)?p-place(uv-vec2(t.x,0.),l):place(uv+vec2(t.x,0.),r)-p,dy=abs(d-z)<abs(u-z)?p-place(uv-vec2(0.,t.y),d):place(uv+vec2(0.,t.y),u)-p;
    vec3 n=normalize(cross(dx,dy)),v=normalize(-p);
    ivec2 q=ivec2(gl_FragCoord.xy)&3;float turn=fract(float((((q.x^q.y)<<2)|(q.x&3)))/16.+shift.w*.618034),push=fract(float(((q.y-q.x)&3))*.25+.125+shift.w*.754878);
    // A hand's breadth around an athlete, a few metres around stands and trees.
    float reach=clamp(z*.050,.40,3.2),wide=min(reach/(z*frustum.y)*.5*size.y,110.),open=0.;
    if(wide<1.5)open=1.;
    else for(int s=0;s<slices;++s) {
        float a=(float(s)+turn)*PI/float(slices);vec2 way=vec2(cos(a),sin(a));
        vec3 along=vec3(way,0.),side=along-dot(along,v)*v,axis=normalize(cross(side,v)),flat_=n-axis*dot(n,axis);
        float length_=length(flat_),cosine=clamp(dot(flat_,v)/max(length_,1e-4),-1.,1.),bend=sign(dot(side,flat_))*acos(cosine),sine=sin(bend);
        vec2 horizon=vec2(cos(bend+PI*.5),cos(bend-PI*.5)),floor_=horizon;
        for(int i=0;i<steps;++i) {
            float f=(float(i)+push)/float(steps),far=max(f*f*wide,1.2+float(i));vec2 o=way*far*t;float level=clamp(log2(far)-3.3,0.,4.);
            for(int k=0;k<2;++k) {
                vec2 at=k<1?uv+o:uv-o;if(any(lessThan(at,vec2(0.)))||any(greaterThan(at,vec2(1.))))continue;
                vec3 w=place(at,textureLod(distanceMap,at,level).r)-p;float m=length(w),c=dot(w,v)/max(m,1e-4),near_=clamp(1.-m*m/(reach*reach*1.4),0.,1.);
                horizon[k]=max(horizon[k],mix(floor_[k],c,near_));
            }
        }
        float h0=-angle(horizon.y),h1=angle(horizon.x);
        open+=length_*(cosine+2.*h0*sine-cos(2.*h0-bend)+cosine+2.*h1*sine-cos(2.*h1-bend))*.25;
    }
    open=wide<1.5?1.:clamp(open/float(slices),0.,1.);
    float lit=1.;
    if(sunAhead.w>.5&&dot(n,sunAhead.xyz)>0.&&z<130.) {
        const int marks_=DETAIL>1?9:7;float length_=clamp(z*.045,.35,2.6);vec3 from=p+n*(.004+z*.0016);
        for(int i=0;i<marks_;++i) {
            vec3 w=from+sunAhead.xyz*length_*(float(i)+push+.3)/float(marks_);if(w.z>-frustum.z)break;
            vec2 at=w.xy/(-w.z*frustum.xy)*.5+.5;if(any(lessThan(at,vec2(0.)))||any(greaterThan(at,vec2(1.))))break;
            float ahead=-w.z-textureLod(distanceMap,at,0.).r;
            if(ahead>.006+z*.0011&&ahead<.16+z*.012){lit=smoothstep(.55,1.,(float(i)+push)/float(marks_));break;}
        }
    }
    result=vec4(open,lit,z,1.);
}
