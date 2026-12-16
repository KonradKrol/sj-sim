in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2D scene;   // what all the pictures so far have shown of the world, as roots of colours folded into 0..1
uniform sampler2D distant; // how far away everything is, negative on the jumper
uniform sampler2D figure;  // the jumper alone, a: how much of a point
uniform vec4 area;         // where the jumper is
uniform sampler2D bloom;
uniform vec4 settings;     // shutter, exposure, vignette, sharpening
uniform vec4 texel;        // x: the picture is smaller than the window, z, w: its size
uniform vec4 focus;        // x: blur of what is far behind the jumper in points, y: distance of the jumper
uniform sampler2D meter;   // one point: the exposure that the camera has chosen
vec3 unfold(vec3 c) {return c/max(1.-max(c.r,max(c.g,c.b)),1e-3);}
vec3 seen(vec2 at) {vec3 c=texture(scene,at).rgb;return c*c;}
// Enlarging with a bicubic filter in five readings: edges stay clean where a linear one would blur them.
vec3 enlarged(vec2 at) {
    vec2 size=texel.zw,p=at*size,c=floor(p-.5)+.5,f=p-c;
    vec2 w0=f*(-.5+f*(1.-.5*f)),w1=1.+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2.-1.5*f)),w3=f*f*(-.5+.5*f),w12=w1+w2;
    vec2 a=(c-1.)/size,b=(c+w2/w12)/size,d=(c+2.)/size;vec3 m=seen(b),l=seen(vec2(a.x,b.y)),r=seen(vec2(d.x,b.y)),u=seen(vec2(b.x,a.y)),v=seen(vec2(b.x,d.y));
    vec3 sum=(m*w12.x*w12.y+l*w0.x*w12.y+r*w3.x*w12.y+u*w12.x*w0.y+v*w12.x*w3.y)/(w12.x*w12.y+(w0.x+w3.x)*w12.y+w12.x*(w0.y+w3.y));
    vec3 low=min(m,min(min(l,r),min(u,v))),high=max(m,max(max(l,r),max(u,v)));
    return clamp(sum+(sum-(l+r+u+v)*.25)*settings.w*.8,max(low-(high-low)*.08,0.),min(high+(high-low)*.08,.995));
}
vec3 crisp(vec2 at,vec3 c) {
    if(texel.x>.5)return enlarged(at);
    vec2 t=1./texel.zw;
    vec3 a=seen(at+vec2(t.x,0.)),b=seen(at-vec2(t.x,0.)),d=seen(at+vec2(0.,t.y)),e=seen(at-vec2(0.,t.y));
    vec3 low=min(c,min(min(a,b),min(d,e))),high=max(c,max(max(a,b),max(d,e))),room=(high-low)*.12;
    return clamp(c+(c-(a+b+d+e)*.25)*settings.w*1.6,max(low-room,0.),min(high+room,.995));
}
// Drops on the glass of the camera: each bends the picture behind it, some run down.
vec2 glass(vec2 at,out float shine) {
    shine=0.;vec2 moved=vec2(0.);float wide=texel.z/texel.w;
    for(int layer=0;layer<2;++layer) {
        float n=layer==0?5.:11.;vec2 p=at*vec2(wide,1.)*n;vec2 cell=floor(p);
        float seed=dot(cell,vec2(12.71,41.37))+float(layer)*7.7,h=fract(sin(seed)*43758.5453),t=time*(.10+.10*h)+h*17.,age=fract(t),turn=floor(t);
        float own=fract(sin(seed*1.7+turn*3.13)*24634.63);if(own>(layer==0?.34:.52)*weather.w)continue;
        vec2 place=vec2(fract(own*57.3+h),fract(own*91.7+h*3.));float size=(layer==0?.17:.15)*(.5+.5*fract(own*133.7))*smoothstep(0.,.03,age)*smoothstep(1.,.72,age);
        float runs=layer==0&&fract(own*311.)<.6?smoothstep(.25,.95,age)*.8:0.;
        vec2 q=p-cell-mix(vec2(.24),vec2(.76),place)+vec2(0.,.30-runs);q.y*=q.y<0.&&runs>0.?.55:.88;
        float r=length(q)/max(size,.001);if(r>=1.)continue;
        // Too close to be sharp: soft rims and only a hint of the world turned upside down.
        float edge=smoothstep(1.,.45,r);
        moved-=q/vec2(wide,1.)/n*1.35*edge;shine+=edge*(.07*q.y/size+.07*smoothstep(.5,.1,length(q/size+vec2(.25,-.30))));
    }
    return moved;
}
// The sun in the picture and nothing in front of it: light scattered in the glass of the lens lies over
// everything around it, as a broadcast lens shows it.
vec3 sunInLens(vec2 at) {
    if(sunDirection.w<.5||weather.w>0.)return vec3(0.);
    vec4 s=viewProjection*vec4(camera.xyz+sunDirection.xyz*4000.,1.);if(s.w<=0.)return vec3(0.);
    vec2 spot=vec2(s.x/s.w*.5+.5,.5-s.y/s.w*.5),wide=vec2(texel.z/texel.w,1.);
    if(any(lessThan(spot,vec2(-.15)))||any(greaterThan(spot,vec2(1.15))))return vec3(0.);
    ivec2 size=textureSize(distant,0);float open=0.;
    for(int i=0;i<5;++i) {
        vec2 o=i==0?vec2(0.):vec2(i<3?(i==1?-1.:1.):0.,i>2?(i==3?-1.:1.):0.)*.006;
        vec2 q=clamp(spot+o,vec2(0.),vec2(1.));open+=texelFetch(distant,clamp(ivec2((q+shift.xy*.5)*vec2(size)),ivec2(0),size-1),0).r>890.?.2:0.;
    }
    open*=smoothstep(-.15,.02,min(spot.x,spot.y))*smoothstep(-.15,.02,min(1.-spot.x,1.-spot.y));
    if(open<=0.)return vec3(0.);
    vec3 tint=sunColour.rgb/max(sunColour.r,1e-3);
    float d=length((at-spot)*wide);
    vec3 light=tint*(.10*exp(-d*7.)+.035*exp(-d*2.2));
    return light*open;
}
bool within(vec2 at) {return all(greaterThan(at,area.xy))&&all(lessThan(at,area.zw));}
vec4 jumper(vec2 at) {
    if(!within(at))return vec4(0.);
    vec4 c=texture(figure,at);
    // Sharpen only texture detail. Changes in coverage at the edge would create a halo.
    if(c.a<.999)return c;
    vec2 t=1./texel.zw;
    vec4 a=texture(figure,at+vec2(t.x,0.)),b=texture(figure,at-vec2(t.x,0.)),d=texture(figure,at+vec2(0.,t.y)),e=texture(figure,at-vec2(0.,t.y));
    if(min(min(a.a,b.a),min(d.a,e.a))<.999)return c;
    c.rgb=clamp(c.rgb+(c.rgb-(a+b+d+e).rgb*.25)*settings.w*1.6,min(c.rgb,min(min(a,b),min(d,e)).rgb),max(c.rgb,max(max(a,b),max(d,e)).rgb));return c;
}
void main() {
    vec2 at=vec2(uv.x,1.-uv.y); // rows of the image run downwards
    float shine=0.;
    if(weather.w>0.)at=clamp(at+glass(at,shine),vec2(.002),vec2(.998));
    if(weather.z>0.) {
        // Hot air rises from the ground: whatever is further away trembles.
        ivec2 size=textureSize(distant,0);float far=abs(texelFetch(distant,clamp(ivec2((at+shift.xy*.5)*vec2(size)),ivec2(0),size-1),0).r);
        float hot=smoothstep(14.,150.,far)*(far>700.?.35:1.)*smoothstep(.0,.35,at.y);
        vec2 up=at*vec2(21.,34.)+vec2(0.,time*2.1);
        at+=vec2(sin(up.x*2.1+sin(up.y*.9+time*1.3)*1.8+up.y)+.6*sin(up.x*4.7-up.y*1.9),.7*sin(up.y*1.6+sin(up.x*1.3)*2.1))*hot*weather.z*.00115;
        at=clamp(at,vec2(.001),vec2(.999));
    }
    vec3 centre=seen(at),colour=vec3(0.);vec4 front=jumper(at);
    bool streaks=false;
    if((settings.x>0.||focus.x>0.)&&front.a<.99) {
        // Background streaks of a following camera; the jumper stays sharp.
        vec2 size=vec2(textureSize(distant,0));ivec2 q=ivec2((at+shift.xy*.5)*size),last=ivec2(size)-1;
        float far=texelFetch(distant,clamp(q,ivec2(0),last),0).r;bool covered=far<0.;if(covered)far=60.; // behind the jumper nothing is known
        vec2 move=(at-cameFrom(at,far).xy)*settings.x;
        float long_=length(move*texel.zw);move*=min(1.,46./max(long_,1e-4));
        float soft=focus.x*abs(1.-focus.y/max(far,.5));soft=soft>.75?min(soft,focus.x*1.5):0.; // sharp is only what is as far as the jumper
        if(long_>.7||soft>0.) {
            int count=int(clamp(max(long_*.38+2.,soft>0.?soft*1.3+4.:0.),3.,10.));
            float jitter=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5,total=covered?.02:1.;colour=unfold(centre)*total;
            if(soft>0.)for(int i=0;i<count;++i) {
                float part=(float(i)+.5)/float(count),r=soft*sqrt(part),a=float(i)*2.39996+jitter*6.28319;
                vec2 o=at+move*(part+jitter*.7/float(count)-.5)+vec2(cos(a),sin(a))*r/texel.zw;
                float w=within(o)?max(0.,1.-texture(figure,o).a*4.):1.;colour+=unfold(seen(o))*w;total+=w;
            } else for(int i=0;i<count;++i) {
                vec2 o=at+move*((float(i)+.5+jitter*.7)/float(count)-.5);
                float w=within(o)?max(0.,1.-texture(figure,o).a*4.):1.;colour+=unfold(seen(o))*w;total+=w;
            }
            colour/=total;streaks=true;
        }
    }
    colour=streaks?colour/(1.+max(colour.r,max(colour.g,colour.b))):crisp(at,centre);
    if(settings.w>0. && !streaks) {
        // Colour fringes of the lens: red and blue land a little apart towards the edges. Not where the picture
        // is smeared by motion: red and blue from the sharp picture beside a smeared green drew green ghosts.
        vec2 c=(at-.5)*vec2(texel.z/texel.w,1.),o=(at-.5)*dot(c,c)*.0024; // at most about a pixel and a half in the corners
        if(dot(o*texel.zw,o*texel.zw)>.09){colour.r=mix(colour.r,seen(clamp(at+o,vec2(0.),vec2(1.))).r,.85);colour.b=mix(colour.b,seen(clamp(at-o,vec2(0.),vec2(1.))).b,.85);}
    }
    colour=unfold(colour*(1.-front.a)+front.rgb);
    colour+=texture(bloom,at).rgb*.085;colour*=1.+shine;
    colour*=settings.y*texelFetch(meter,ivec2(0),0).r;
    colour+=sunInLens(at);
    vec2 c=at-.5;c.x*=texel.z/texel.w;
    colour=shown(colour*(1.-settings.z*smoothstep(.25,1.05,length(c))));
    float grain=fract(sin(dot(gl_FragCoord.xy+fract(time)*61.,vec2(12.9898,78.233)))*43758.5453)-.5;
    // Noise of the sensor, most of it where there is little light.
    float lit=dot(colour,vec3(.3,.6,.1));colour+=grain*mix(8.5,3.2,smoothstep(.10,.75,lit))/255.;
    result=vec4(colour,1.);
}
