// Cloth pinned to a pole, shaped only by the wind at its place on the hill.
layout(location=0) in vec2 corner; // 0..1 along the flag, 0..1 down the pole
layout(location=5) in vec4 place;  // xyz, size
layout(location=6) in vec4 look;   // hue, phase
out vec2 vWay;out vec3 vPosition;out vec3 vNormal;out vec2 vUv;flat out float vHue;
void shape(vec2 at,float clock,out vec3 p) {
    vec4 blow=windAt(place.x);float strength=blow.w;
    vec3 direction=normalize(blow.xyz+vec3(.0008,0.,.0006));
    float lift=1.-exp(-strength*strength*.16); // hangs in calm air
    float along=at.x*place.w,width=place.w*.62;
    vec3 away=normalize(mix(vec3(direction.x*.18,-1.,direction.z*.18),vec3(direction.x,-.10+direction.y,direction.z),lift));
    vec3 side=normalize(vec3(-direction.z,.0,direction.x));
    float speed=3.+strength*1.9,wave=at.x*(5.2+strength*.25)-clock*speed+look.y;
    float ripple=at.x*(.045+.055*smoothstep(.3,3.5,strength))*(1.-.35*smoothstep(4.,9.,strength));
    p=place.xyz+away*along-vec3(0.,at.y*width*mix(.45,1.,lift),0.);
    p+=side*(sin(wave)+.45*sin(wave*1.9+at.y*2.4+1.3))*ripple*place.w;
    p.y+=sin(wave*1.1+at.y*3.)*ripple*.35*place.w;
    p+=side*at.y*(1.-lift)*.14*sin(at.x*9.+look.y)*place.w;
}
void main() {
    vec3 p,a,b,old;shape(corner,time,p);shape(corner+vec2(.04,0.),time,a);shape(corner+vec2(0.,.04),time,b);shape(corner,cameraBefore.w,old);
    vPosition=p;vNormal=normalize(cross(a-p,b-p));vUv=corner;vHue=look.x;
    gl_Position=viewProjection*vec4(p,1.);vWay=wayFrom(old,gl_Position);
}
