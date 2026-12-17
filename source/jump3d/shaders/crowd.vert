// Spectators: simple figures whose arms, flags and jumps follow the noise on the stands.
layout(location=0) in vec3 position; // FLAG: 0..1 along the cloth, 0..1 down the pole
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;       // x: part of the body, y: 1 for the people close to the camera, see Fan.cpp
layout(location=5) in vec4 place;    // xyz, size
layout(location=6) in vec4 look;     // turn, seed, country, 1: carries a flag
uniform vec4 mood;                   // noise 0..1, share of movement, country of the jumper, clock of the movement
uniform vec4 applause;               // x: 0 before the landing: arms go up, but nobody claps; y: last step of the clock; z: who is nearer to the camera is left out; w: how loud the fan is whose eyes it has
uniform vec4 sight;                  // what the camera looks at: flags in front of it are lowered, w: people turn after it, 2: it is the camera itself, they greet it
uniform vec4 team[24];               // two colours for every country
out vec2 vWay;out vec3 vPosition;out vec3 vShade;out vec3 vColour;out vec2 vUv;flat out float vTeam;
#ifdef FACES
out vec3 vRest,vNormal,vBeam,vTowards;flat out vec3 vSecond;flat out vec4 vOwn;flat out int vPart; // the body at rest; light from one side and where it comes from; second colour; seed, kind of jacket, beard, paint on the cheeks
#endif
float any(float n) {return fract(sin(look.y*917.3+n*37.71)*43758.5453);}
float joy() {
    float own=look.z>=0.&&abs(look.z-mood.z)<.5?1.:0.;
    float near_=applause.w*smoothstep(11.,2.5,distance(camera.xyz,place.xyz)); // the neighbours of a fan who makes noise join in
    return clamp(max(mood.x*(.62+.62*any(1.)+.30*own),near_*(.45+.60*any(33.))),0.,1.);
}
const vec3 shoulder=vec3(0.,1.37,.205);
// How a person is built and what they wear and do; the same for the same person from every distance.
bool warm() {return nature.z>1.5&&nature.z<2.5;} // light clothes and no hats in summer
bool child() {return place.w<.82;}
bool woman() {return any(51.)<.42;}
float broad() {return (woman()?.91:1.02)+.12*(any(50.)-.5);}
int hat() {float h=any(30.);return warm()?(h<.26?3:0):h<.50?1:h<.82?2:h<.88?3:0;} // 1 with a pompom, 2 without, 3 a cap
bool greeting() {return sight.w>1.5;}
bool carries() {return look.w>.5;}
bool films() {return !carries()&&(greeting()?any(40.)>.34&&any(40.)<.43:any(48.)<.05);}
bool holdsScarf(float e) {return !carries()&&look.z>=0.&&!warm()&&!films()&&(greeting()?any(40.)>.43&&any(40.)<.53:e>.62&&any(49.)<.08);}
// The arm: raised forward, bent in the elbow, held apart, turned inwards.
vec4 arms(bool right,float clock,float e) {
    if(right&&carries())return vec4(2.15,.0,.0,.0);
    if(films())return vec4(1.02+.03*sin(clock*1.3+any(5.)*6.),1.56,.0,.66);
    if(holdsScarf(e))return vec4(2.60+.10*mood.y*sin(clock*2.1+any(5.)*6.28),.30,.24,.0);
    float own=any(right?61.:62.),way=any(45.),up=smoothstep(.50,.85,e);
    vec4 rest=way<.36?vec4(.02+.12*own,.20+.30*own,.09,.10):way<.74?vec4(-.34,1.16,.16,.60):way<.88?vec4(.08,1.02,.06,.78):vec4(.40,1.70,.08,1.12);
    vec4 clap=vec4(.46+.20*own*any(47.),1.46,.05,.60+.25*mood.y*sin(clock*11.+any(12.)*6.28));
    float beat=mood.y*sin(clock*7.5+any(3.)*6.28);vec4 high=vec4(2.50+.35*own,.55+.45*any(46.)+.42*beat,.26,.08);
    if(greeting()) {
        float what=any(40.);
        if(what<.34||what>.86) { // one hand high, from side to side, or a fist
            bool mine=right==(any(41.)<.78);if(!mine)return rest;
            return what<.34?vec4(2.28+.25*any(42.),.50+.25*any(43.),.16+.42*mood.y*sin(clock*(8.+2.5*any(43.))+any(44.)*6.28),.0):vec4(2.10+.35*beat,1.25-.75*beat,.12,.1);
        }
        return what<.71?high:clap;
    }
    if(any(47.)<.30)up=0.; // some rather clap
    vec4 now=mix(rest,clap,smoothstep(.18,.36,e)*applause.x);
    return mix(now,high,up);
}
// Hands in the pockets are not seen.
float pocketed(bool right,float e) {
    float way=any(45.);if(way<.36||way>=.74||films()||right&&carries()||holdsScarf(e))return 0.;
    if(greeting()){float what=any(40.);return (what<.34||what>.86)&&right!=(any(41.)<.78)?1.:0.;}
    return 1.-max(smoothstep(.18,.30,e)*applause.x,any(47.)<.30?0.:smoothstep(.50,.62,e));
}
void turn(inout vec2 v,float a) {float c=cos(a),s=sin(a);v=vec2(v.x*c-v.y*s,v.x*s+v.y*c);}
void bend(inout vec3 p,inout vec3 n,bool right,vec4 pose) {
    float side=right?1.:-1.;vec3 q=p-vec3(shoulder.xy,side*shoulder.z),elbow=vec3(.018,-.262,side*.030);
    float low=smoothstep(-.205,-.325,q.y),down=mix(.50,1.,smoothstep(.02,-.12,q.y));
    q-=elbow;turn(q.xy,pose.y*low);turn(n.xy,pose.y*low);q+=elbow;
    turn(q.xz,-side*pose.w);turn(n.xz,-side*pose.w);
    vec2 v=q.yz;turn(v,-side*pose.z*down);q.yz=v;v=n.yz;turn(v,-side*pose.z*down);n.yz=v;
    turn(q.xy,pose.x*down);turn(n.xy,pose.x*down);
    p=vec3(shoulder.xy,side*shoulder.z*broad())+q;
}
vec3 handOf(bool right,float clock,float e) {vec3 p=vec3(.060,.745,right?.252:-.252),n=vec3(0.,1.,0.);bend(p,n,right,arms(right,clock,e));return p;}
vec3 handAt() {float a=2.15;return vec3(shoulder.xy,shoulder.z*broad())+vec3(sin(a)*.58+.056*cos(a),-cos(a)*.58+.056*sin(a),.045);}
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
#ifdef FACES
// The light of all lamps and of the sun as one beam, so that every pixel can work out its own light.
vec3 beams(vec3 world,out vec3 towards) {
    vec3 sum=vec3(0.),way=vec3(0.);
    if(greeting()){vec3 d=camera.xyz+vec3(0.,.6,0.)-world;float l=dot(d,d);vec3 c=vec3(.86,.80,.72)/(1.+l*.022);sum+=c;way+=normalize(d)*c.g;} // the lamp of the camera
    if(sunDirection.w>.5){vec3 c=sunColour.rgb*cloudGap(world);sum+=c;way+=sunDirection.xyz*c.g;}
    int count=int(windGrid.w),lamps=lampsAt(world.x);
    for(int i=0;i<count;++i) {
        if((lamps&(1<<i))==0)continue;
        vec3 d=lightPosition[i].xyz-world;float l2=dot(d,d),range=lightPosition[i].w;if(l2>range*range)continue;
        vec3 l=d*inversesqrt(l2);float edge=1.-l2*l2/(range*range*range*range);
        vec3 c=lightColour[i].rgb*smoothstep(lightDirection[i].w,lightColour[i].w,dot(-l,lightDirection[i].xyz))*edge*edge/(l2+25.);sum+=c;way+=l*c.g;
    }
    float strong=length(way);towards=strong>1e-5?way/strong:vec3(0.,1.,0.);return sum*clamp(strong/max(sum.g,1e-5),0.,1.);
}
#endif
bool onHead(int part) {return part==2||part==3||(part>=10&&part<=14)||part==16||part==17||part==19||part==20||part==22||part==24;}
void main() {
    int part=0;facing=turned(.50+.25*any(31.),.95);
#ifndef FLAG
    part=int(uv.x+.5);if(part==1||part==18)facing=turned(.12,.25);else if(onHead(part))facing=turned(.85+.2*any(32.),1.45);
#endif
    float clock=mood.w,e=joy(),hop=hopAt(clock);
    float close=distance(camera.xyz,place.xyz+vec3(0.,1.2,0.));
    vUv=position.xy;vTeam=look.z;
#ifndef FLAG
    vUv=vec2(sunDirection.w>.5?mountainGap(place.xyz):1.,0.); // whether these people stand in the sun
#endif
#ifdef FLAG
    vec3 n,m;vec3 world=cloth(clock,n),old=cloth(clock-applause.y,m);if(dot(n,camera.xyz-place.xyz)<0.)n=-n;
    vColour=vec3(1.);vShade=lit(world,n,.75);
#else
    vec3 p=position,n=normal;bool person=uv.y>.5,hidden=false,hot=warm(),paired=look.z>=0.;int covers=hat();float width=broad(),glad=smoothstep(.22,.60,e)*(.55+.45*any(57.)),shouts=smoothstep(.45,.85,e)*step(any(78.),.16);
    bool scarf=any(53.)<(hot?.06:.62),spectacles=any(55.)<.17,shades=!spectacles&&sunDirection.w>.5&&any(56.)<.15,locks=woman()&&any(52.)<.72||any(52.)>.95;
    if(person) {
        // Everybody has the same body; what somebody does not wear is left out.
        hidden=part==9&&!scarf||part==23&&(hot||any(54.)>.38)||part==16&&covers!=1||part==3&&covers==0||part==22&&covers!=3||part==20&&!locks||part==19&&!spectacles&&!shades||part==24&&!shades||part==25&&!films()||part==15&&!holdsScarf(e);
        if(hidden){gl_Position=vec4(0.,0.,-2.,1.);return;}
        float tall=p.y;
        if(part==0||part==21||part==23||part==9) {
            float lower=smoothstep(1.02,.67,tall);p.xz*=vec2(mix(1.,width,.8),mix(width,1.,smoothstep(1.36,1.45,tall)));
            if(hot){p.xz*=mix(vec2(.76,.82),vec2(.88,.91),smoothstep(.86,1.22,tall));p.y+=.075*lower;if(part==21)p.y=min(p.y,any(83.)<.3?1.470:1.440);} // a shirt
            else if(any(58.)<.30){p.y-=.21*lower;p.xz*=1.+.09*lower;} // a coat
            if(part==9&&tall<1.39&&p.x>.10){float down=1.39-tall;if(p.z<0.&&any(75.)<.30)p.y=1.39-down*.05;p.z+=down*(any(76.)-.5)*.35;p.y+=down*(p.z<0.?.30:-.25)*(any(77.)-.5);}
            if(part==0&&any(59.)<.25)p.x+=.034*max(0.,normal.x)*smoothstep(.70,.95,tall)*smoothstep(1.28,1.0,tall); // well fed
        } else if(part==1||part==18){p.z*=mix(1.,width,.6);if(hot&&part==18&&tall>.08){p.x*=.80;p.z=sign(p.z)*.103+(p.z-sign(p.z)*.103)*.80;p.y=mix(.08,tall,.35);}
            if(hot&&part==1){float middle=sign(p.z)*(.102-.012*smoothstep(.1,.7,tall));p.xz=vec2(p.x*.86,middle+(p.z-middle)*.86);if(any(80.)<.36&&tall<.50)p.xz=vec2(p.x*.80,middle+(p.z-middle)*.80);p.xz*=mix(vec2(1.),vec2(.80,.83),smoothstep(.58,.72,tall));}}
        else if(hot&&(part==4||part==5)) { // short sleeves and bare arms
            float middle=(part==5?1.:-1.)*(.205+.044*clamp((1.37-tall)/.53*1.8,0.,1.)),bare=any(81.)<.72?smoothstep(1.185,1.175,tall):0.,ahead=.020*clamp((1.37-tall)/.53*1.9,0.,1.)+.026*max(0.,(1.37-tall)/.53*2.-1.);
            float thin=mix(.84,.70,bare)*step(tall,1.372)+step(1.372,tall);p.x=ahead+(p.x-ahead)*thin;p.z=middle+(p.z-middle)*thin;
        }
        else if(part==3&&covers==3&&tall>1.655)p.y=1.655+(tall-1.655)*.80;
        if(part==3&&covers==2)p.y=tall+.022*smoothstep(1.70,1.775,tall)*(any(63.)-.3);
        if(part==2||part==12||part==14) {
            // A smile: wide, the corners up, the cheeks raised, the eyes a little closed; a few shout.
            float across=min(1.,abs(p.z)/.0245),hollow=1.-across*across,gap=(.0035+.0075*any(79.))*smoothstep(.35,.8,glad)*(1.-shouts)+.0165*shouts;
            if(part==14) {
                float v=clamp((tall-1.516-p.z*p.z*10.)/.011,-1.,1.)*.5+.5;
                p.y=mix(1.5135-gap*hollow*1.05,1.5195,v)+p.z*p.z*11.;p.x-=.0016*(1.-smoothstep(.0,.004,gap));
            } else if(part==12){if(tall-p.z*p.z*12.<1.5155)p.y-=gap*hollow;}
            else {
                float side=abs(p.z),jaw=smoothstep(1.517,1.5115,tall)*smoothstep(1.36,1.46,tall)*smoothstep(-.01,.05,p.x);p.y-=gap*.9*jaw;
                float cheek=exp(-dot(vec2(tall-1.549,side-.042),vec2(tall-1.549,side-.042))*3200.)*step(.03,p.x);p.x+=.0052*glad*cheek;p.y+=.0030*glad*cheek;
                if(p.x>.070&&tall<1.5835&&tall>1.569&&abs(side-.032)<.0138)p.y+=.0016*glad;
            }
            if(part!=2){p.y+=.0062*glad*across*across;p.x-=.0030*glad*across*across;p.z*=1.+.24*glad*(1.-shouts)-.10*shouts+.08*(any(64.)-.5);}
        }
        if(onHead(part)) {
            if(child()){p=vec3(0.,1.44,0.)+(p-vec3(0.,1.44,0.))*1.17;}
            p.z*=woman()?.955:1.;p.y+=.006*(any(65.)-.5)*smoothstep(1.50,1.44,tall);
        }
    }
    if(!person&&part==16&&covers!=1)p=vec3(0.,1.7,0.);
    if(part>=4&&part<=7) {
        bool right=part==5||part==7;
        if(person&&part>=6&&(carries()&&right||e>.5&&any(40.)>.80)&&p.y<.772)p=mix(p,vec3(.075,.775,p.z),.62); // a fist
        if(person&&part>=6)p=mix(p,vec3(.050,.850,right?.252:-.252),pocketed(right,e));
        bend(p,n,right,arms(right,clock,e));
    }
    if(person&&(part==15||part==25)) {
        vec3 one=handOf(false,clock,e),two=handOf(true,clock,e);
        if(part==25)p=(one+two)*.5+vec3(.030,.012,0.)+p;
        else {float u=clamp(p.z*.5+.5,0.,1.),wave=sin(p.z*5.+clock*3.+any(66.)*6.)*.018*(-p.y/.17);p=mix(one,two,u)+vec3(wave,p.y+.02-.055*(1.-p.z*p.z),(p.z>0.?1.:-1.)*(.10*smoothstep(.86,1.,abs(p.z))+.35*max(0.,abs(p.z)-1.)));n=vec3(1.,0.,0.);}
    }
    if(part==8) {
        vec3 pole=poleAt(clock),across=normalize(cross(pole,vec3(1.,0.,0.)));
        p=carries()?handAt()+pole*(p.y*(1.75+.5*any(10.))-.20)+(vec3(1.,0.,0.)*p.x+across*p.z):vec3(0.);
    }
    vec3 q0=p;if(part!=1&&part!=18){float high=max(0.,p.y-.7);p.z+=leanAt(clock)*high;q0.z+=leanAt(clock-applause.y)*high;}
    vec3 world=place.xyz+(toWorld(p)+vec3(0.,hop,0.))*place.w,old=place.xyz+(toWorld(q0)+vec3(0.,hopAt(clock-applause.y),0.))*place.w;n=toWorld(n);
    // Clothes: winter jackets in many colours, hats and scarves in the colours of a country.
    float pick=any(20.);vec3 jacket=pick<.22?vec3(.020,.026,.045):pick<.36?vec3(.16,.020,.028):pick<.49?vec3(.018,.060,.17):pick<.58?vec3(.20,.21,.23):pick<.66?vec3(.24,.14,.018):pick<.74?vec3(.022,.095,.060):pick<.80?vec3(.10,.030,.13):pick<.86?vec3(.085,.060,.038):pick<.91?vec3(.035,.13,.15):vec3(.050,.055,.062);
    jacket*=.75+.6*any(21.);
    if(hot)jacket=mix(jacket*1.25,vec3(.46,.45,.42),.75*step(.52,any(22.))*any(82.));
    int country=int(look.z+.5);vec3 one=jacket*1.3,two=jacket*.6;
    if(paired){one=team[country*2].rgb;two=team[country*2+1].rgb;if(any(23.)<.35){vec3 s=one;one=two;two=s;}
        one*=.72;two*=.72;if(any(29.)<.30){one=jacket*1.5;two=vec3(.05);}} // not everybody dresses up
    float tan_=any(24.);vec3 skin=mix(vec3(.53,.325,.235),vec3(.16,.085,.05),tan_*tan_*tan_);float shade=any(25.);vec3 hair=shade<.40?vec3(.030,.019,.012):shade<.66?vec3(.085,.048,.024):shade<.84?vec3(.22,.14,.062):shade<.91?vec3(.13,.042,.016):vec3(.24,.235,.225);
    if(tan_>.80)hair=vec3(.016,.012,.010);
    vec3 colour=jacket,second=any(67.)<.5?jacket*.42+.004:jacket*.35+vec3(.16);
    if(part==1)colour=any(26.)<.55?vec3(.022,.026,.036):any(26.)<.80?vec3(.035,.055,.10):vec3(.075,.065,.052);
    else if(part==2){colour=person||normal.x>-.25?skin:hair;second=mix(hair,vec3(.03,.02,.015),.45);}
    if(hot&&(part==4||part==5||part==1))second=skin;
    else if(part==3||part==16||part==22) {
        colour=person?(part==16||position.y>1.715?two:one):covers==0?hair:position.y>1.70?two:one;second=part==22?one*.8:two;
    }
    else if(part==9||part==15){colour=one;second=two;if(distance(one,two)<.08)second=one*.35+vec3(.10);}
    else if(part==6||part==7)colour=hot||any(27.)<.3?skin:any(27.)<.5?one*.8:vec3(.03);
    else if(part==8)colour=vec3(.45,.46,.48);
    else if(part==10)colour=vec3(.60,.575,.55);else if(part==11)colour=vec3(.018,.013,.011);else if(part==12)colour=skin*(woman()&&any(68.)<.5?vec3(.80,.36,.36):vec3(.84,.58,.55));
    else if(part==14)colour=vec3(.055,.014,.013);else if(part==17||part==20)colour=hair;
    else if(part==18)colour=any(69.)<.45?vec3(.016,.016,.018):any(69.)<.75?vec3(.085,.048,.024):vec3(.13,.13,.14);
    else if(part==19)colour=shades?vec3(.012):any(70.)<.6?vec3(.015):vec3(.14,.075,.035);else if(part==24)colour=vec3(.012,.014,.018);else if(part==25)colour=vec3(.014,.015,.018);
    else if(part==0&&paired&&any(28.)<.22)colour=one*.8; // in the shirt of the team
    if((part==4||part==5||part==21||part==23)&&paired&&any(28.)<.22)colour=one*.8;
    if(!person&&(part==1)&&position.y<.12)colour=vec3(.020);
    vColour=colour;
    float crowdedIn=mix(.45,1.,smoothstep(.0,1.3,position.y));
#ifdef FACES
    vRest=position;vNormal=n;vPart=part;vSecond=second;vOwn=vec4(look.y*61.+any(71.),part==9?any(74.):hot?2.+any(81.)+(any(80.)<.36?10.:0.):any(60.),woman()||child()?0.:any(72.),paired&&any(73.)<.14?1.:0.);
    vShade=ambient(world,normalize(mix(n,vec3(0.,1.,0.),.12)))*crowdedIn;vBeam=beams(world,vTowards)*crowdedIn;
#else
    vShade=lit(world,normalize(mix(n,vec3(0.,1.,0.),.12)),.30)*crowdedIn;
#endif
    // Now and then somebody takes a picture.
    float shot=step(.9992-.0012*mood.x,fract(sin(look.y*311.7+floor(time*9.))*24634.63));
    if(part==6)vColour+=vec3(9.)*shot*(1.-sunColour.w*.0)*step(.3,ambientAbove.w);
#endif
    vPosition=world;
    vWay=wayFrom(old,viewProjection*vec4(world,1.));
    gl_Position=close<applause.z?vec4(0.,0.,-2.,1.):viewProjection*vec4(world,1.); // nobody stands in front of the camera
}
