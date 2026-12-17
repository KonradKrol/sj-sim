// Spectators: simple figures whose arms, flags and jumps follow the noise on the stands.
layout(location=0) in vec3 position; // FLAG: 0..1 along the cloth, 0..1 down the pole
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;       // x: part of the body
layout(location=5) in vec4 place;    // xyz, size
layout(location=6) in vec4 look;     // turn, seed, country, 1: carries a flag
uniform vec4 mood;                   // noise 0..1, share of movement, country of the jumper, clock of the movement
uniform vec4 applause;               // x: 0 before the landing: arms go up, but nobody claps; y: last step of the clock; z: who is nearer to the camera is left out; w: how loud the fan is whose eyes it has
uniform vec4 sight;                  // what the camera looks at: flags in front of it are lowered, w: people turn after it, 2: it is the camera itself, they greet it
uniform vec4 team[24];               // two colours for every country
out vec2 vWay;out vec3 vPosition;out vec3 vShade;out vec3 vColour;out vec2 vUv;flat out float vTeam;
float any(float n) {return fract(sin(look.y*917.3+n*37.71)*43758.5453);}
float joy() {
    float own=look.z>=0.&&abs(look.z-mood.z)<.5?1.:0.;
    float near_=applause.w*smoothstep(11.,2.5,distance(camera.xyz,place.xyz)); // the neighbours of a fan who makes noise join in
    return clamp(max(mood.x*(.62+.62*any(1.)+.30*own),near_*(.45+.60*any(33.))),0.,1.);
}
float raised(float clock) { // angle of the arms: hanging, clapping, thrown up
    float e=joy();return .18+.10*any(2.)+1.05*smoothstep(.22,.42,e)*(.15+.85*applause.x)+1.45*smoothstep(.50,.85,e)+mood.y*.30*e*sin(clock*7.5+any(3.)*6.28);
}
const vec3 shoulder=vec3(0.,1.37,.225);
vec3 handAt() {float a=2.15;return shoulder+vec3(sin(a)*.58,-cos(a)*.58,.03);}
float lowered() {
    vec3 a=camera.xyz,way=sight.xyz-a,c=place.xyz+vec3(0.,2.7,0.)-a;
    return 1.-smoothstep(1.5,3.4,length(c-way*clamp(dot(c,way)/max(dot(way,way),.01),0.,1.)));
}
vec3 poleAt(float clock) {
    float e=joy(),swing=(.16+.62*e)*mood.y,phase=clock*(2.6+1.2*any(4.))+any(5.)*6.28;
    vec3 up=normalize(vec3(.22+.16*sin(phase*2.+.8)*swing,1.,swing*sin(phase)+.10*(any(6.)-.5)));
    return normalize(mix(up,vec3(1.,-.35,.2*(any(6.)-.5)),lowered()));
}
// Everybody follows the jumper: the head all the way, the shoulders half of it, the feet stay.
float facing;
float turned(float share,float most) {
    bool greets=sight.w>1.5;if(greets){share=min(1.,share+.50);most=2.6;}
    float d=atan(sight.z-place.z,sight.x-place.x)-look.x;d-=6.2831853*floor(d/6.2831853+.5);
    return look.x+clamp(d*share,-most,most)*(greets?1.:smoothstep(3.1,2.2,abs(d))*sight.w);
}
vec3 toWorld(vec3 p) {float c=cos(facing),s=sin(facing);return vec3(c*p.x-s*p.z,p.y,s*p.x+c*p.z);}
vec3 lit(vec3 world,vec3 n,float wrap) {
    vec3 light=ambient(world,n);
    if(sight.w>1.5){vec3 d=camera.xyz+vec3(0.,.6,0.)-world;float l=dot(d,d);light+=vec3(.86,.80,.72)*max(0.,(dot(n,d)/sqrt(l)+.35)/1.35)/(1.+l*.022);} // the lamp of the camera
    if(sunDirection.w>.5)light+=sunColour.rgb*cloudGap(world)*max(0.,(dot(n,sunDirection.xyz)+wrap)/(1.+wrap));
    int count=int(windGrid.w),lamps=lampsAt(world.x);
    for(int i=0;i<count;++i) {
        if((lamps&(1<<i))==0)continue;
        vec3 d=lightPosition[i].xyz-world;float l2=dot(d,d),range=lightPosition[i].w;if(l2>range*range)continue;
        vec3 l=d*inversesqrt(l2);float edge=1.-l2*l2/(range*range*range*range);
        light+=lightColour[i].rgb*smoothstep(lightDirection[i].w,lightColour[i].w,dot(-l,lightDirection[i].xyz))*edge*edge/(l2+25.)*max(0.,(dot(n,l)+wrap)/(1.+wrap));
    }
    return light;
}
float hopAt(float clock) {return mood.y*.20*smoothstep(.45,1.,joy())*max(0.,sin(clock*(6.2+1.4*any(7.))+any(8.)*6.28));}
float leanAt(float clock) {return mood.y*(.035*sin(clock*1.7+any(13.)*6.28)+.05*joy()*sin(clock*3.1+any(14.)*6.28));}
#ifdef FLAG
// The cloth follows the pole with a delay and streams away from its movement and with the wind.
vec3 cloth(float clock,out vec3 n) {
    float u=position.x,v=position.y,size=(.95+.75*any(9.)*any(9.))*(1.-.7*lowered()),wide=size*.73;
    vec3 hand=handAt(),now=poleAt(clock),before=poleAt(clock-.11);float tall=1.55+.5*any(10.);
    vec3 stream=toWorld((before-now)*tall)*5.5+airAt(place.x).xyz*.30+vec3(0.,-.75,0.)+toWorld(vec3(-.25,0.,.15));
    vec3 direction=normalize(stream),side=normalize(cross(direction,vec3(0.,1.,0.))+vec3(1e-4));
    vec3 p=toWorld(hand+poleAt(clock-.16*u)*(tall-v*wide))+direction*u*size;
    float run=u*7.-clock*8.+any(11.)*6.28;p+=side*sin(run+v*1.6)*.075*u*size;p.y-=.05*u*u*size;
    n=normalize(cross(direction,vec3(0.,1.,0.)+side*cos(run+v*1.6)*.5*u));
    return place.xyz+vec3(0.,hopAt(clock),0.)+p*place.w;
}
#endif
void main() {
    facing=turned(.50+.25*any(31.),.95);
#ifndef FLAG
    if(uv.x>.5&&uv.x<1.5)facing=turned(.12,.25);else if(uv.x>1.5&&uv.x<3.5)facing=turned(.85+.2*any(32.),1.45);
#endif
    float clock=mood.w,e=joy(),hop=hopAt(clock);
    float close=distance(camera.xyz,place.xyz+vec3(0.,1.2,0.));
    vUv=position.xy;vTeam=look.z;
#ifdef FLAG
    vec3 n,m;vec3 world=cloth(clock,n),old=cloth(clock-applause.y,m);if(dot(n,camera.xyz-place.xyz)<0.)n=-n;
    vColour=vec3(1.);vShade=lit(world,n,.75);
#else
    int part=int(uv.x+.5);vec3 p=position,n=normal;
    if(part>=4&&part<=7) {
        bool right=part==5||part==7;vec3 pivot=vec3(shoulder.xy,right?shoulder.z:-shoulder.z);
        float clap=smoothstep(.16,.34,e)*(1.-smoothstep(.46,.62,e))*applause.x,angle=raised(clock);
        bool waves=sight.w>1.5&&any(40.)<.72;float sway=0.; // one hand high, from side to side
        if(waves){clap=0.;angle=right?2.55+.25*any(41.):.22+.2*any(42.);if(right)sway=.12+.50*mood.y*sin(clock*(8.+2.5*any(43.))+any(44.)*6.28);}
        if(right&&look.w>.5){angle=2.15;clap=sway=0.;}
        vec3 q=p-pivot;float c=cos(angle),s=sin(angle);
        q=vec3(q.x*c-q.y*s,q.x*s+q.y*c,q.z);n=vec3(n.x*c-n.y*s,n.x*s+n.y*c,n.z);
        float reach=length(q);
        q.z+=(right?-1.:1.)*reach*clap*(.30+.16*mood.y*sin(clock*11.+any(12.)*6.28));
        q.z+=(right?1.:-1.)*reach*.28*smoothstep(.5,.9,e)*(waves?0.:1.)+reach*sway;
        p=pivot+q;
    }
    if(part==8) {
        vec3 pole=poleAt(clock),across=normalize(cross(pole,vec3(1.,0.,0.)));
        p=look.w>.5?handAt()+pole*(p.y*(1.75+.5*any(10.))-.20)+(vec3(1.,0.,0.)*p.x+across*p.z):vec3(0.);
    }
    vec3 q0=p;if(part!=1){float high=max(0.,p.y-.7);p.z+=leanAt(clock)*high;q0.z+=leanAt(clock-applause.y)*high;}
    vec3 world=place.xyz+(toWorld(p)+vec3(0.,hop,0.))*place.w,old=place.xyz+(toWorld(q0)+vec3(0.,hopAt(clock-applause.y),0.))*place.w;n=toWorld(n);
    // Clothes: winter jackets in many colours, hats and scarves in the colours of a country.
    float pick=any(20.);vec3 jacket=pick<.22?vec3(.020,.026,.045):pick<.38?vec3(.16,.020,.028):pick<.52?vec3(.018,.060,.17):pick<.62?vec3(.20,.21,.23):pick<.71?vec3(.24,.14,.018):pick<.80?vec3(.022,.095,.060):pick<.88?vec3(.10,.030,.13):vec3(.050,.055,.062);
    jacket*=.75+.6*any(21.);
    bool warm=nature.z>1.5&&nature.z<2.5; // light clothes and no hats in summer
    if(warm)jacket=mix(jacket,vec3(.42,.40,.36),.45*any(22.));
    int country=int(look.z+.5);vec3 one=jacket*1.3,two=jacket*.6;
    if(look.z>=0.){one=team[country*2].rgb;two=team[country*2+1].rgb;if(any(23.)<.35){vec3 s=one;one=two;two=s;}
        one*=.72;two*=.72;if(any(29.)<.30){one=jacket*1.5;two=vec3(.05);}} // not everybody dresses up
    vec3 skin=mix(vec3(.50,.30,.21),vec3(.16,.085,.05),any(24.)*any(24.)),hair=any(25.)<.5?vec3(.035,.022,.014):vec3(.16,.10,.045);
    vec3 colour=jacket;
    if(part==1)colour=any(26.)<.7?vec3(.022,.026,.036):vec3(.06,.055,.05);
    else if(part==2)colour=normal.x>-.25?skin:hair;
    else if(part==3)colour=warm?hair:position.y>1.70?two:one;
    else if(part==9)colour=warm?jacket:one;
    else if(part==6||part==7)colour=warm||any(27.)<.3?skin:vec3(.03);
    else if(part==8)colour=vec3(.45,.46,.48);
    else if(part==10)colour=vec3(.62,.60,.57);else if(part==11)colour=any(34.)<.4?vec3(.05,.08,.10):vec3(.030,.018,.012);else if(part==12)colour=skin*vec3(.86,.62,.60);else if(part==13)colour=hair;
    else if(part==0&&look.z>=0.&&any(28.)<.22)colour=one*.8; // in the shirt of the team
    vColour=colour;
    vShade=lit(world,normalize(mix(n,vec3(0.,1.,0.),.12)),.30)*mix(.45,1.,smoothstep(.0,1.3,position.y));
    // Now and then somebody takes a picture.
    float shot=step(.9992-.0012*mood.x,fract(sin(look.y*311.7+floor(time*9.))*24634.63));
    if(part==6)vColour+=vec3(9.)*shot*(1.-sunColour.w*.0)*step(.3,ambientAbove.w);
#endif
    vPosition=world;
    vWay=wayFrom(old,viewProjection*vec4(world,1.));
    gl_Position=close<applause.z?vec4(0.,0.,-2.,1.):viewProjection*vec4(world,1.); // nobody stands in front of the camera
}
