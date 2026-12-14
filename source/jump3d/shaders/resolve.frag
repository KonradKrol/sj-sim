// Joins the samples of every point: bright lamps beside the dark forest keep smooth edges, and
// light from the surroundings does not reach corners and contacts.
in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2DMS colours,infos,depths;
uniform sampler2D occlusion;
uniform vec4 settings; // samples, strength
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy);float d=texelFetch(depths,p,0).r,z=frustum.z*frustum.w/(frustum.w-d*(frustum.w-frustum.z));
    vec3 near_=texture(occlusion,uv).rgb;vec2 open=near_.rg;
    if(abs(near_.b-z)>.015+z*.008) {
        // Beside an edge only the neighbours that lie on the same thing count.
        vec2 size=vec2(textureSize(occlusion,0)),at=uv*size-.5,f=fract(at);ivec2 q=ivec2(floor(at)),last=ivec2(size)-1;float all=0.;open=vec2(0.);
        for(int i=0;i<4;++i) {
            ivec2 o=ivec2(i&1,i>>1);vec3 s=texelFetch(occlusion,clamp(q+o,ivec2(0),last),0).rgb;
            vec2 b=mix(1.-f,f,vec2(o));float w=b.x*b.y*max(.001,1.-abs(s.b-z)/(.03+z*.02))+1e-5;open+=s.rg*w;all+=w;
        }
        open/=all;
    }
    float seen=mix(1.,open.r,settings.y);vec3 shade=vec3(seen,pow(seen,.90),pow(seen,.74)); // snow passes blue light on
    vec3 sum=vec3(0.);float total=0.,body=0.;int count=int(settings.x);
    // Inside of a surface all samples are the same: one is enough.
    vec3 first=texelFetch(colours,p,0).rgb,other=vec3(0.);
    for(int i=1;i<count;++i)other+=abs(texelFetch(colours,p,i).rgb-first);
    if(other==vec3(0.))count=1;
    for(int i=0;i<count;++i) {
        vec3 c=i==0?first:texelFetch(colours,p,i).rgb;vec4 info=texelFetch(infos,p,i);
        c*=max(vec3(0.),1.-info.g*(1.-shade)-info.b*(1.-open.g));body=max(body,1.-info.a);
        float w=1./(1.+max(c.r,max(c.g,c.b)));sum+=c*w;total+=w;
    }
    // The streaks of a following camera need the distance; the jumper, who stays sharp, has a negative one.
    float far=min(z*length(vec3((uv*2.-1.)*frustum.xy,1.)),900.);
    result=vec4(sum/total,body>.5?-far:far);
}
