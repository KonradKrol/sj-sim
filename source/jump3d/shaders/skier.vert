layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 bones;
layout(location=3) in vec4 weights;
layout(location=4) in vec4 info; // part, arm, leg
uniform mat4 bone[24];
uniform vec4 bend;               // tips of the left and the right ski bent up, metres
uniform vec4 flutter;            // airspeed 0..1, turbulence 0..1, hide head, hide all but the skis
out vec3 vPosition;out vec3 vNormal;out vec3 vRest;out vec3 vRestNormal;flat out float vPart;out vec2 vRegion;
#ifdef DEPTH
uniform mat4 depthMatrix;
#endif
void main() {
    mat4 m=bone[int(bones.x)]*weights.x+bone[int(bones.y)]*weights.y+bone[int(bones.z)]*weights.z+bone[int(bones.w)]*weights.w;
    vec3 p=position;
    if(info.x<.5) {
        // Air pressing on the loose suit: fast ripples travelling towards the feet.
        float ripple=sin(p.y*46.+time*58.+p.z*21.)*sin(p.y*17.-time*37.+p.x*40.+p.z*33.);
        p+=normal*ripple*(.0012+.0022*flutter.y)*flutter.x;
    }
    if(info.x>5.5&&info.x<6.5) { // the ski is stiff at the binding and soft towards both ends
        float along=p.x>0.?max(0.,p.x-.15)/1.22:max(0.,-p.x-.15)/.90*.55;
        p.y+=(bones.x>16.5?bend.y:bend.x)*along*along;
    }
    vec4 world=m*vec4(p,1.);
    vPosition=world.xyz;vNormal=mat3(m)*normal;vRest=position;vRestNormal=normal;vPart=info.x;vRegion=info.yz/255.;
    bool hidden=flutter.z>.5&&(info.x>2.5&&info.x<5.5||info.x<.5&&position.y>.98&&info.y<40.)||flutter.w>.5&&(info.x<.5||info.x>1.5&&info.x<5.5);
#ifdef DEPTH
    gl_Position=depthMatrix*world;
#else
    gl_Position=hidden?vec4(0.,0.,-2.,1.):viewProjection*world;
#endif
}
