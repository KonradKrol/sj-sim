in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2D scene,bloom,haze;
uniform vec4 settings; // shutter, exposure, vignette, sharpening
uniform vec4 texel;
uniform vec4 modes; // the picture is enlarged, there is haze (2: smooth already)
vec3 film(vec3 x) {x*=.82;return clamp((x*(2.51*x+.03))/(x*(2.43*x+.59)+.14),0.,1.);}
vec3 fold(vec3 c) {return c/(1.+max(c.r,max(c.g,c.b)));} // bright lamps must not ring
vec3 unfold(vec3 c) {return c/max(1.-max(c.r,max(c.g,c.b)),1e-3);}
vec3 crisp(vec2 at,vec3 centre) {
    vec2 t=1./texel.zw;
    vec3 c=fold(centre),a=fold(texture(scene,at+vec2(t.x,0.)).rgb),b=fold(texture(scene,at-vec2(t.x,0.)).rgb),d=fold(texture(scene,at+vec2(0.,t.y)).rgb),e=fold(texture(scene,at-vec2(0.,t.y)).rgb);
    vec3 low=min(c,min(min(a,b),min(d,e))),high=max(c,max(max(a,b),max(d,e))),room=(high-low)*.12;
    return unfold(clamp(c+(c-(a+b+d+e)*.25)*settings.w*1.6,max(low-room,0.),min(high+room,.995)));
}
// Enlarging with a bicubic filter in nine readings: edges stay clean where a linear one would blur them.
vec3 enlarged(vec2 at) {
    vec2 size=texel.zw,p=at*size,c=floor(p-.5)+.5,f=p-c;
    vec2 w0=f*(-.5+f*(1.-.5*f)),w1=1.+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2.-1.5*f)),w3=f*f*(-.5+.5*f),w12=w1+w2;
    vec2 a=(c-1.)/size,b=(c+w2/w12)/size,d=(c+2.)/size;
    vec3 m=fold(texture(scene,b).rgb),l=fold(texture(scene,vec2(a.x,b.y)).rgb),r=fold(texture(scene,vec2(d.x,b.y)).rgb),u=fold(texture(scene,vec2(b.x,a.y)).rgb),v=fold(texture(scene,vec2(b.x,d.y)).rgb);
    vec3 sum=m*w12.x*w12.y+l*w0.x*w12.y+r*w3.x*w12.y+u*w12.x*w0.y+v*w12.x*w3.y;
    float total=w12.x*w12.y+(w0.x+w3.x)*w12.y+w12.x*(w0.y+w3.y);
    vec3 low=min(m,min(min(l,r),min(u,v))),high=max(m,max(max(l,r),max(u,v))),c2=sum/total;
    c2+=(c2-(l+r+u+v)*.25)*settings.w*.8;
    return unfold(clamp(c2,max(low-(high-low)*.08,0.),min(high+(high-low)*.08,.995)));
}
void main() {
    vec2 at=vec2(uv.x,1.-uv.y); // rows of the image run downwards
    vec4 centre=texture(scene,at);
    vec3 colour=modes.x>.5?enlarged(at):crisp(at,centre.rgb);
    if(settings.x>0.&&centre.a>0.) {
        // Background streaks of a following camera; the jumper (negative distance) stays sharp.
        vec4 p=inverseViewProjection*vec4(at*2.-1.,1.,1.);
        float far=centre.a;
        vec2 t=1.5/texel.zw;vec4 near_=vec4(texture(scene,at+vec2(t.x,0.)).a,texture(scene,at-vec2(t.x,0.)).a,texture(scene,at+vec2(0.,t.y)).a,texture(scene,at-vec2(0.,t.y)).a);
        if(far<1.5) { // soft edge of a tree: ask the neighbours
            far=max(max(near_.x,near_.y),max(near_.z,near_.w));if(far<1.5)far=60.;
        }
        if(min(min(near_.x,near_.y),min(near_.z,near_.w))<0.)far=1e5; // keep the smooth outline of the jumper
        vec4 q=previousViewProjection*vec4(camera.xyz+normalize(p.xyz/p.w-camera.xyz)*far,1.);
        vec2 move=(at-(q.xy/q.w*.5+.5))*settings.x;
        float size=length(move*texel.zw);move*=min(1.,46./max(size,1e-4));
        if(size>.7) {
            colour=centre.rgb;
            float jitter=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5,total=1.;
            for(int i=0;i<10;++i) {
                vec4 s=texture(scene,at+move*((float(i)+.5+jitter)/10.-.5));
                float w=s.a>0.?1.:0.;colour+=s.rgb*w;total+=w;
            }
            colour/=total;
        }
    }
    vec3 mist=vec3(0.);
    vec2 h=texel.xy*2.2;
    if(modes.y>1.5)mist=texture(haze,at).rgb; // joined already
    else if(modes.y>.5)mist=(texture(haze,at).rgb+texture(haze,at+vec2(h.x,h.y)).rgb+texture(haze,at+vec2(-h.x,h.y)).rgb+texture(haze,at+vec2(h.x,-h.y)).rgb+texture(haze,at-vec2(h.x,h.y)).rgb)*.2;
    colour+=mist+texture(bloom,at).rgb*.16;
    colour*=settings.y;
    vec2 c=at-.5;c.x*=texel.z/texel.w;
    colour*=1.-settings.z*smoothstep(.25,1.05,length(c));
    colour=film(colour);
    // Cool shadows, slightly warm highlights.
    float l=dot(colour,vec3(.2126,.7152,.0722));
    colour=mix(colour*vec3(.95,.99,1.08),colour*vec3(1.02,1.,.975),smoothstep(.05,.7,l));
    colour=mix(vec3(l),colour,1.10);
    colour=pow(clamp(colour,0.,1.),vec3(1./2.2));
    float grain=fract(sin(dot(gl_FragCoord.xy+fract(time)*61.,vec2(12.9898,78.233)))*43758.5453)-.5;
    colour+=grain*(1.4/255.);
    result=vec4(colour,1.);
}
