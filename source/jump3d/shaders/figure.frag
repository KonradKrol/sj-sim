// Joins the picture of the jumper with the earlier ones. It has every point of the window, so a few are enough.
layout(location=0) out vec4 result; // colour folded into 0..1 times a: how much of the point is covered
uniform sampler2D scene,before,motion,depths; // current figure (a: visibility), history, motion and depth
uniform vec4 sizes;  // of the window
uniform vec4 area;   // where the earlier one is valid, in points
uniform vec4 currentArea; // the only pixels cleared and drawn this frame
uniform vec4 memory; // how much the earlier ones count
vec4 fold(vec4 c) {return vec4(c.rgb/(1.+max(c.r,max(c.g,c.b)))*c.a,c.a);}
vec4 earlier(vec2 p) {
    vec2 size=sizes.xy,c=floor(p-.5)+.5,f=p-c;
    vec2 w0=f*(-.5+f*(1.-.5*f)),w1=1.+f*f*(-2.5+1.5*f),w2=f*(.5+f*(2.-1.5*f)),w3=f*f*(-.5+.5*f),w12=w1+w2;
    vec2 a=(c-1.)/size,b=(c+w2/w12)/size,d=(c+2.)/size;
    vec4 sum=textureLod(before,b,0.)*w12.x*w12.y+textureLod(before,vec2(a.x,b.y),0.)*w0.x*w12.y+textureLod(before,vec2(d.x,b.y),0.)*w3.x*w12.y+textureLod(before,vec2(b.x,a.y),0.)*w12.x*w0.y+textureLod(before,vec2(b.x,d.y),0.)*w12.x*w3.y;
    return sum/(w12.x*w12.y+(w0.x+w3.x)*w12.y+w12.x*(w0.y+w3.y));
}
void main() {
    vec2 q=gl_FragCoord.xy+shift.xy*.5*sizes.xy;ivec2 i=ivec2(floor(q)),last=ivec2(sizes.xy)-1,from=i;vec2 own=fract(q)-.5;vec3 far3=vec3(-1.,0.,1.);
    vec3 dx=far3-own.x,dy=far3-own.y,wx=exp(-2.6*dx*dx),wy=exp(-2.6*dy*dy);
    vec4 now=vec4(0.),mean=vec4(0.),square=vec4(0.);float near_=1e6;
    for(int y=0;y<3;++y)for(int x=0;x<3;++x) {
        ivec2 p=clamp(i+ivec2(x-1,y-1),ivec2(0),last);
        if(any(lessThan(vec2(p),currentArea.xy))||any(greaterThanEqual(vec2(p),currentArea.zw)))continue;
        vec4 s=texelFetch(scene,p,0),c=fold(s);
        now+=c*(wx[x]*wy[y]);mean+=c;square+=c*c;
        if(s.a>0.) {
            float depth=texelFetch(depths,p,0).r;
            if(depth<near_){near_=depth;from=p;}
        }
    }
    if(near_>1e5){result=vec4(0.);return;}
    float seen=(wx.x+wx.y+wx.z)*(wy.x+wy.y+wy.z);
    if(memory.x>0.) {
        vec2 old=gl_FragCoord.xy-texelFetch(motion,from,0).xy*.5*sizes.xy;
        if(all(greaterThan(old,area.xy))&&all(lessThan(old,area.zw))) {
            vec4 known=earlier(old);mean/=9.;vec4 room=sqrt(max(square/9.-mean*mean,vec4(0.)))*1.35+.002;
            now+=clamp(known,mean-room,mean+room)*memory.x;seen+=memory.x;
        }
    }
    result=clamp(now/seen,0.,1.);
}
