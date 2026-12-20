// Flags of the best on the masts behind the podium, seen from the outrun.
layout(location=0) in vec2 position; // 0..1 along the cloth, 0..1 down the mast
layout(location=5) in vec4 place;    // top of the hoisted flag, width
layout(location=6) in vec4 look;     // 0..1 hoisted, seed, layer, way to the top
out vec2 vWay;out vec3 vPosition;out vec3 vShade;out vec3 vColour;out vec2 vUv;flat out float vTeam;
uniform vec4 mood;                   // clock of the movement in w, its last step in x
vec3 cloth(vec2 at,float clock) {
    float u=at.x,run=u*6.2-clock*3.4+look.y*6.28,tall=place.w*.75;
    vec3 p=place.xyz-vec3(0.,(1.-look.x)*look.w+at.y*tall,0.);
    p.z-=u*place.w*.95;
    p.x+=(sin(run+at.y*1.1)*.13+.05*sin(run*1.9+1.))*u*place.w;
    p.y-=(.10*u*u+.035*u*sin(run*.8))*place.w;
    return p;
}
void main() {
    vec3 p=cloth(position,mood.w),n=normalize(cross(cloth(position+vec2(.03,0.),mood.w)-p,cloth(position+vec2(0.,.03),mood.w)-p));
    if(dot(n,camera.xyz-p)<0.)n=-n;
    vec3 light=ambient(p,n);
    if(sunDirection.w>.5)light+=sunColour.rgb*max(0.,(dot(n,sunDirection.xyz)+.6)/1.6);
    int count=int(windGrid.w),lamps=lampsAt(p.x);
    for(int i=0;i<count;++i) {
        if((lamps&(1<<i))==0)continue;
        vec3 d=lightPosition[i].xyz-p;float l2=dot(d,d),range=lightPosition[i].w;if(l2>range*range)continue;
        vec3 l=d*inversesqrt(l2);float edge=1.-l2*l2/(range*range*range*range);
        light+=lightColour[i].rgb*smoothstep(lightDirection[i].w,lightColour[i].w,dot(-l,lightDirection[i].xyz))*edge*edge/(l2+25.)*max(0.,(dot(n,l)+.6)/1.6);
    }
    vPosition=p;vShade=light;vColour=vec3(1.);vUv=position;vTeam=look.z;gl_Position=viewProjection*vec4(p,1.);vWay=wayFrom(cloth(position,mood.w-mood.x),gl_Position);
}
