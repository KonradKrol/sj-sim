// Joins a small picture, taken every time from a slightly different place, with all the earlier ones:
// after a few of them every point of the window has been looked at many times. The jumper is left out.
in vec2 uv;layout(location=0) out vec4 result; // root of the colour folded into 0..1, a: how much has been seen so far in four steps
uniform sampler2D scene;  // the small picture
uniform sampler2D distances; // in it, negative on the jumper
uniform sampler2D before; // what the earlier ones gave
uniform sampler2D past;   // distances in the previous small picture
uniform sampler2D motion; // way of everything that moves on its own, apart from that of the camera
uniform vec4 sizes;       // of the small picture and of the window
uniform vec4 memory;      // whether there is something earlier, how much of it counts, place of the previous picture
// Four neighbours at once: the point, the one to the right, the one above it and the one above on the right.
#ifdef GL_ARB_texture_gather
vec4 square4(sampler2D map,ivec2 from) {return textureGather(map,(vec2(from)+1.)/sizes.xy).wzxy;}
#else
vec4 square4(sampler2D map,ivec2 from) {ivec2 m=ivec2(sizes.xy)-1;return vec4(texelFetch(map,clamp(from,ivec2(0),m),0).r,texelFetch(map,clamp(from+ivec2(1,0),ivec2(0),m),0).r,texelFetch(map,clamp(from+ivec2(0,1),ivec2(0),m),0).r,texelFetch(map,clamp(from+1,ivec2(0),m),0).r);}
#endif
// Two bits remember how often a point was seen; what lies between the steps is left to chance and right on average.
const vec4 steps_=vec4(.3,1.5,4.,10.);
float chance() {return fract(52.9829189*fract(dot(gl_FragCoord.xy+5.588238*shift.w,vec2(.06711056,.00583715))));}
float stored(float many) {
    float k=many<steps_.y?clamp((many-steps_.x)/(steps_.y-steps_.x),0.,1.):many<steps_.z?1.+(many-steps_.y)/(steps_.z-steps_.y):2.+min(1.,(many-steps_.z)/(steps_.w-steps_.z));
    return min(3.,floor(k+chance()))/3.;
}
vec3 fold(vec3 c) {return c/(1.+max(c.r,max(c.g,c.b)));} // a bright lamp must not outshine all the others
vec3 apart(vec3 c) {return vec3(dot(c,vec3(.25,.5,.25)),dot(c,vec3(.5,0.,-.5)),dot(c,vec3(-.25,.5,-.25)));} // brightness and two colours
vec3 together(vec3 c) {float t=c.x-c.z;return vec3(t+c.y,c.x+c.z,t-c.y);}
// The earlier picture between its points, with a bicubic filter in five readings: it stays sharp however often it is moved.
vec3 earlier(vec2 at) {
    vec2 size=sizes.zw,p=at*size,c=floor(p-.5)+.5,f=p-c;
    vec2 w0=f*(-.5+f*(1.-.5*f)),w1=1.+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2.-1.5*f)),w3=f*f*(-.5+.5*f),w12=w1+w2;
    vec2 a=(c-1.)/size,b=(c+w2/w12)/size,d=(c+2.)/size;
    vec3 sum=textureLod(before,b,0.).rgb*w12.x*w12.y+textureLod(before,vec2(a.x,b.y),0.).rgb*w0.x*w12.y+textureLod(before,vec2(d.x,b.y),0.).rgb*w3.x*w12.y+textureLod(before,vec2(b.x,a.y),0.).rgb*w12.x*w0.y+textureLod(before,vec2(b.x,d.y),0.).rgb*w12.x*w3.y;
    sum=clamp(sum/(w12.x*w12.y+(w0.x+w3.x)*w12.y+w12.x*(w0.y+w3.y)),0.,.9998);return sum*sum;
}
void main() {
    vec2 q=(uv+shift.xy*.5)*sizes.xy;ivec2 i=ivec2(floor(q)),last=ivec2(sizes.xy)-1;
    // How close the nine points around were looked at: once in points of the window, once in their own.
    vec2 own=fract(q)-.5,big=sizes.zw/sizes.xy;vec3 far3=vec3(-1.,0.,1.);
    vec3 dx=far3-own.x,dy=far3-own.y,sx=exp(-2.6*dx*dx*big.x*big.x),sy=exp(-2.6*dy*dy*big.y*big.y),wx=exp(-1.9*dx*dx),wy=exp(-1.9*dy*dy);
    vec3 sharp=vec3(0.),soft=vec3(0.),mean=vec3(0.),square=vec3(0.);float seen=0.,around=0.,count=0.,own_=0.;
    for(int y=0;y<3;++y)for(int x=0;x<3;++x) {
        vec3 c=texelFetch(scene,clamp(i+ivec2(x-1,y-1),ivec2(0),last),0).rgb;if(c.r>5e4)continue;c=apart(fold(c));
        float w=sx[x]*sy[y],v=wx[x]*wy[y];sharp+=c*w;seen+=w;soft+=c*v;around+=v;mean+=c;square+=c*c;count+=1.;if(x==1&&y==1)own_=c.x;
    }
    if(count<.5){result=vec4(0.);return;}
    vec3 now=soft/max(around,1e-4);float total=min(seen,.25);
    if(memory.x>.5) {
        // An edge moves with what is in front.
        ivec2 from=ivec2(floor(q-.5));vec4 far=square4(distances,from);far+=vec4(lessThan(far,vec4(0.)))*1e6;
        float near_=min(min(far.x,far.y),min(far.z,far.w));from+=near_==far.x?ivec2(0):near_==far.y?ivec2(1,0):near_==far.z?ivec2(0,1):ivec2(1);near_=min(near_,900.);
        vec3 way=cameFrom(uv,near_);vec2 old=way.xy-texelFetch(motion,clamp(from,ivec2(0),last),0).xy*.5;
        if(all(greaterThan(old,vec2(0.)))&&all(lessThan(old,vec2(1.)))) {
            // What was hidden behind something nearer a moment ago starts anew.
            vec2 o=(old+memory.zw*.5)*sizes.xy-.5;ivec2 c=ivec2(floor(o));float hidden=0.;
            if(memory.x>1.5){vec4 d=square4(past,c);hidden=dot(vec4(lessThan(d,vec4(way.z*.90-.15))),vec4(.25));}
            if(hidden<.8) {
                vec3 known=apart(earlier(old));float many=min(steps_[int(texelFetch(before,ivec2(old*sizes.zw),0).a*3.+.5)],memory.y)*(1.-hidden);
                // Colours that none of the neighbours comes near to are out of date.
                mean/=count;vec3 room=sqrt(max(square/count-mean*mean,vec3(0.)))*1.25+vec3(.0015),away=known-mean,over=abs(away)/room;float most=max(over.x,max(over.y,over.z));
                float lack=clamp((most-1.)*.5,0.,1.);if(most>1.){known=mean+away/most;many*=mix(1.,.45,lack);}
                // A crystal of snow flashes once: it is seen at once and then forgotten.
                if(own_>.78&&own_-mean.x>room.x*1.8)many*=.1;
                total=many+seen;now=(known*many+sharp+now*lack*.4)/(total+lack*.4);
            }
        }
    }
    result=vec4(sqrt(clamp(together(now),0.,.9995))+(chance()-.5)/1023.,stored(total));
}
