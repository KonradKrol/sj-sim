out vec2 uv;
flat out vec3 sunGlare;flat out vec2 sunSpot; // how much of the sun the lens sees and where: the same for the whole picture
uniform sampler2D distant;
void lookAtSun() {
    sunGlare=vec3(0.);sunSpot=vec2(0.);
    if(sunDirection.w<.5||weather.w>0.)return;
    vec4 s=viewProjection*vec4(camera.xyz+sunDirection.xyz*4000.,1.);if(s.w<=0.)return;
    vec2 spot=vec2(s.x/s.w*.5+.5,.5-s.y/s.w*.5);
    if(any(lessThan(spot,vec2(-.15)))||any(greaterThan(spot,vec2(1.15))))return;
    ivec2 size=textureSize(distant,0);float open=0.;
    for(int i=0;i<5;++i) {
        vec2 o=i==0?vec2(0.):vec2(i<3?(i==1?-1.:1.):0.,i>2?(i==3?-1.:1.):0.)*.006;
        vec2 q=clamp(spot+o,vec2(0.),vec2(1.));open+=texelFetch(distant,clamp(ivec2((q+shift.xy*.5)*vec2(size)),ivec2(0),size-1),0).r>890.?.2:0.;
    }
    open*=smoothstep(-.15,.02,min(spot.x,spot.y))*smoothstep(-.15,.02,min(1.-spot.x,1.-spot.y));
    sunSpot=spot;sunGlare=sunColour.rgb/max(sunColour.r,1e-3)*max(open,0.);
}
void main() {vec2 p=vec2(float((gl_VertexID<<1)&2),float(gl_VertexID&2));uv=p;gl_Position=vec4(p*2.-1.,.99999,1.);lookAtSun();}
