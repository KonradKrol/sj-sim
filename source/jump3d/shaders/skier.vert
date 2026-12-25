layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 bones;
layout(location=3) in vec4 weights;
layout(location=4) in vec4 info; // part, arm, leg
uniform mat4 bone[24];
#ifndef DEPTH
uniform mat4 boneBefore[24];
out vec3 vHere;out vec3 vBefore; // where this point of the body is in the picture and where it was
#endif
uniform vec4 bend;               // tips of the left and the right ski bent up, then their tails, metres
uniform vec4 airflow;            // direction of the air that meets the jumper, its pressure 0..1.2
uniform vec4 pose;               // how far knees (left, right) and hips (left, right) are bent, 0..1
uniform vec4 arms;               // how far the elbows are bent, 0..1; quick shaking of the skis, metres; 1: the skis are in the hand
uniform vec4 swing;              // the loose suit swings after an impact, metres in the world
uniform vec4 flutter;            // airspeed 0..1, turbulence 0..1, hide head, hide all but the skis
out vec3 vPosition;out vec3 vNormal;out vec3 vRest;out vec3 vRestNormal;out vec3 vAlong;flat out float vPart;out vec2 vRegion;flat out vec4 vBent;
#ifdef DEPTH
uniform mat4 depthMatrix;
#endif
// How loose the suit is here: tight at the collar, the cuffs and over the shoulders.
float loose(vec3 p,float arm,float along) {
    float body=smoothstep(.20,.36,p.y)*(1.-smoothstep(1.34,1.46,p.y))*mix(1.,.80,smoothstep(.14,.0,abs(p.y-.56)));
    return mix(body,smoothstep(.06,.16,along)*(1.-smoothstep(.44,.52,along))*.75,arm);
}
// The air pulls the fabric tight along the limb: its waves are long folds that run down the leg or
// the sleeve and wander slowly around it, never rings across. Metres.
float waves(float down,float around,float gust) {
    float a=sin(around*2.+down*5.-time*9.),b=sin(around*3.-down*8.-time*17.+1.7),c=sin(around*5.+down*11.-time*31.);
    return a*.60+b*.40+c*.28*gust;
}
void main() {
    mat4 m=bone[int(bones.x)]*weights.x+bone[int(bones.y)]*weights.y+bone[int(bones.z)]*weights.z+bone[int(bones.w)]*weights.w;
    vec3 p=position;
    vec3 n=normal;float side=position.z<0.?-1.:1.,arm=step(127.,info.y);
    vec3 line=arm>.5?vec3(0.,-.766,.643*side):vec3(0.,-1.,0.); // from the body towards the hand or the foot
    bool vest=info.x>7.5&&info.x<8.5;float slack_=0.;
    if(info.x<.5||vest) {
        // The air presses the suit against the body where it hits it and lifts it behind: there it
        // is filled like a sail and the free fabric flutters.
        vec3 world=normalize(mat3(m)*normal);float facing=dot(world,airflow.xyz),q=airflow.w;
        float along=dot(position-vec3(0.,1.435,.185*side),line),slack=loose(position,arm,along);
        float behind=smoothstep(-.25,.75,facing),down=arm>.5?along:1.45-position.y,around=atan(position.x,(position.z-side*(arm>.5?.185+along*.643:.095))*side);
        float size=q*slack*(.0008+.0016*behind)*(1.+.9*flutter.y),e=.006,turn=.06;
        float filled=q*slack*(.0100*behind-.0030*smoothstep(.2,.9,-facing));
        float here=waves(down,around,flutter.y);
        // Air across a sleeve or lower leg fills it more than flow along it.
        float axial=dot(normalize(mat3(m)*line),airflow.xyz);
        float joint=arm>.5?along-.29:position.y-.54;
        float flex=arm>.5?(side<0.?arms.x:arms.y):(side<0.?pose.x:pose.y);
        float crease=flex*(1.-smoothstep(.0,.092,abs(joint)));
        float inside=smoothstep(-.032,.032,position.x*(arm>.5?1.:-1.));
        float folds=inside*(.001+.0032*sin(118.*joint+1.6*normal.z))+.0015*(1.-inside);
        filled*=1.+.22*(1.-axial*axial)-.34*crease;
        p+=normal*(filled+size*here+crease*folds);
        n-=line*(crease*inside*.20*cos(118.*joint+1.6*normal.z));
        // Thick cloth cut wide stands in slanted folds on the arms and the legs; the wind pulls most of them flat. The same as in skier.frag.
        float limb=max(arm*smoothstep(.05,.14,along)*(1.-smoothstep(.40,.50,along)),(1.-arm)*smoothstep(.90,.80,position.y)*smoothstep(.17,.27,position.y));
        if(limb>0.&&!vest)p+=normal*(textureLod(noiseMap,vec2(around*.21+down*.34+(position.z<0.?.37:0.)+arm*.19,down*.62-around*.10),1.5).r-.47)*.034*limb*(1.-.45*min(1.,q));
        // Bent hips pull the seat of the trousers flat, from the waist straight to the thighs.
        float hips=side<0.?pose.z:pose.w,low=(position.y-.925)/.085;
        p-=normal*hips*.030*exp(-low*low)*smoothstep(.0,-.055,position.x)*(1.-arm);
        slack_=slack*(.45+.55*smoothstep(-.6,.6,dot(world,normalize(vec3(0.,-1.,0.)))));
        // The bib hangs free at the waist: the air lifts its hem more than the suit below.
        if(vest)p+=normal*q*smoothstep(1.24,1.06,position.y)*(.0035+.0075*behind+.0035*(1.+here));
        // The light shows the waves better than the outline does.
        vec3 across=vec3(cos(around),0.,-sin(around)*side);
        n=normalize(n-line*clamp((waves(down+e,around,flutter.y)-here)/e*size*1.6,-.4,.4)-across*clamp((waves(down,around+turn,flutter.y)-here)/(turn*.055)*size*1.3,-.4,.4));
    }
    if(info.x>5.5&&info.x<6.5) { // the ski is stiff at the binding and soft towards both ends
        float along=p.x>0.?max(0.,p.x-.15)/1.22:max(0.,-p.x-.15)/.90;
        bool right=bones.x>16.5;
        p.y+=(p.x>0.?(right?bend.y:bend.x):(right?bend.w:bend.z))*along*along;
        p.y+=arms.z*sin(p.x*9.+time*160.)*smoothstep(.15,.9,abs(p.x)); // chatter of the ski on the hard track
    }
    vec4 world=m*vec4(p,1.);world.xyz+=swing.xyz*slack_;
    vPosition=world.xyz;vNormal=mat3(m)*n;vAlong=mat3(m)*line;vBent=side<0.?vec4(pose.x,pose.z,arms.x,0.):vec4(pose.y,pose.w,arms.y,0.);vRest=position;vRestNormal=normal;vPart=info.x;vRegion=info.yz/255.;
    bool hidden=flutter.z>.5&&(info.x>2.5&&info.x<5.5||info.x>7.5||info.x<.5&&position.y>.98&&info.y<40.)||flutter.w>.5&&(info.x<.5||info.x>1.5&&info.x<5.5||info.x>7.5);
    bool loose_=arms.w>.5&&info.x>6.5&&info.x<7.5&&info.w>127.; // the cords between the boots and the skis
#ifdef DEPTH
    gl_Position=loose_?vec4(0.,0.,-2.,1.):depthMatrix*world;
#else
    vec4 now=viewProjection*world,old=(boneBefore[int(bones.x)]*weights.x+boneBefore[int(bones.y)]*weights.y+boneBefore[int(bones.z)]*weights.z+boneBefore[int(bones.w)]*weights.w)*vec4(p,1.);
    old.xyz+=swing.xyz*slack_;old=previousViewProjection*old;vHere=now.xyw;vBefore=old.xyw;
    gl_Position=hidden||loose_?vec4(0.,0.,-2.,1.):now;
#endif
}
