// The shadows of the jumper seen very coarsely, four lights side by side: whether anything stands in the way here.
layout(location=0) out vec4 result;
uniform vec4 layer; // x: lights in use, y: points of the shadow in one point here, z: 1/size of the shadow, w: size here
void main() {
    vec2 at=floor(gl_FragCoord.xy);float slot=floor(at.x/layer.w),hidden=0.;at.x-=slot*layer.w;
    if(slot<layer.x)for(float y=1.;y<layer.y;y+=2.)for(float x=1.;x<layer.y;x+=2.)hidden+=1.-texture(skierShadow,vec4((at*layer.y+vec2(x,y))*layer.z,slot,.99999));
    result=vec4(hidden>0.?1.:0.);
}
