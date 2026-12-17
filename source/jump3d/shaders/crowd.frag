in vec3 vPosition;in vec3 vShade;in vec3 vColour;in vec2 vUv;flat in float vTeam;
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;in vec2 vWay;
#ifdef FLAG
uniform sampler2DArray nations;
#endif
#ifdef FACES
in vec3 vRest,vNormal,vBeam,vTowards;flat in vec3 vSecond;flat in vec4 vOwn;flat in int vPart;
uniform vec4 team[24];
float stripe(float x,float half_) {float w=span(x)+1e-5;return 1.-smoothstep(half_-w*.5,half_+w*.5,abs(x));}
// One person close to the camera: cloth, wool, skin and eyes are drawn from the place on the resting body.
vec3 person() {
    vec3 p=vRest,n=normalize(vNormal),view=normalize(camera.xyz-vPosition),c=vColour,bump=vec3(0.);float gloss=0.,sharp=20.,wrap=.30,open=1.,seed=vOwn.x;
    float side=abs(p.z),fineness=length(fwidth(p))*shift.z;
    if(vPart==0||vPart==4||vPart==5||vPart==21||vPart==23) {
        // Jackets: quilted, with a yoke of another colour, or plain; a zip, pockets and creases.
        bool arm=vPart==4||vPart==5;float kind=vOwn.y;vec3 at=p+seed;
        vec2 fold=(texture(noiseMap,vec2(atan(p.z,p.x+.001)*.21+seed,p.y*.75)).gb-.5)*.85+(texture(noiseMap,at.zy*2.3).gb-.5)*.45;
        if(kind>1.5){ // a shirt
            if(kind>10.)kind-=10.;if(arm&&kind<2.72){float end=stripe(p.y-1.180,.0016);if(p.y<1.179){c=vSecond;fold*=.15;gloss=.03;}open*=1.-.45*end;}
            if(vPart==0&&fract(seed*6.1)<.30){c=mix(c,vec3(.50,.50,.49),step(0.,sin(p.y*150.))*.75*(1.-smoothstep(.01,.03,fineness)));}
        } else if(kind<.46&&vPart!=21){float q=p.y/.078+.35*sin(p.z*9.+seed)*.12,f=fract(q)-.5,keep=1.-smoothstep(.012,.05,fineness);bump.y+=f*1.25*keep;open*=1.-.42*smoothstep(.36,.5,abs(f))*keep;fold*=.8;gloss=.11;sharp=16.;}
        else if(kind<.74){if(p.y>1.235&&vPart!=23||vPart==21)c=vSecond;open*=1.-.5*stripe(p.y-1.235,.0022)*(vPart==21?0.:1.);gloss=.05;}
        else gloss=.03;
        bump+=vec3(fold.x*.3,fold.y,fold.x)*.55;
        if(vPart==0&&p.x>0.&&kind<1.5) {
            open*=1.-.62*stripe(p.z,.0035)-.25*stripe(p.z-.016,.0016);bump.z+=.5*stripe(p.z-.009,.006)*sign(p.z-.009);
            open*=1.-.55*stripe(side-.112+(p.y-.93)*.35,.0022)*step(abs(p.y-.93),.072);
            if(fract(seed*3.7)<.5)c=mix(c,vec3(.55,.56,.58),stripe(p.z+.072,.020)*stripe(p.y-1.205,.0065)*.85); // a small badge
        }
        if(arm&&kind<1.5)open*=1.-.40*stripe(p.y-.872,.002);
        if(kind<1.5&&fract(seed*5.1)<.16)c=mix(c,vec3(.55,.60,.62),stripe(p.y-(arm?1.06:1.02),.013)*.9); // a reflecting band
    } else if(vPart==1) {
        vec2 fold=(texture(noiseMap,vec2(atan(p.z,p.x)*.2+seed,p.y*.9)).gb-.5);bump+=vec3(fold.x*.3,fold.y,fold.x)*.65;c*=.82+.36*texture(noiseMap,p.zy*7.+seed).r;open*=1.-.3*smoothstep(.10,.02,p.y);
        if(vOwn.y>10.&&p.y<.499){c=vSecond*(.94+.1*texture(noiseMap,p.zy*9.).r);bump*=.1;wrap=.42;open*=1.-.4*smoothstep(.470,.499,p.y);} // shorts
    } else if(vPart==3||vPart==16||vPart==9||vPart==15) {
        // Wool: ribs, stripes, knots.
        float keep=1.-smoothstep(.0016,.0060,fineness);
        if(vPart==15) {
            vec2 u=vec2(p.z,-p.y/.17);c=u.y<.5?vColour:vSecond;c=mix(c,u.y<.5?vSecond:vColour,stripe(abs(u.x)-.74,.020)+stripe(abs(u.x)-.66,.012));
            open*=.86+.14*cos(p.z*340.)*keep;n*=sign(dot(n,view));
        } else if(vPart==9) {
            float along=p.y<1.385&&p.x>.10?p.y*13.:atan(p.z,p.x)*2.6+p.y*3.;float band=smoothstep(-.12,.12,sin(along*2.4+seed));c=mix(vColour,vSecond,fract(seed*2.3)<.62?band:0.);
            float rib=vPart==9&&p.y<1.385&&p.x>.10?p.z*520.:p.y*420.;open*=1.-.25*keep*(.5+.5*cos(rib));
        } else if(vPart==3) {
            float a=atan(p.z/.094,p.x/.108),rib=cos(a*58.);bump+=vec3(-sin(a),0.,cos(a))*sin(a*58.)*.45*keep;open*=1.-.22*keep*(.5-.5*rib);
            float kind=fract(seed*7.9);
            if(kind<.35)c=mix(c,vSecond,stripe(p.y-1.690,.0055)+stripe(p.y-1.706,.0030));
            else if(kind<.55&&p.y>1.682&&p.y<1.716)c=mix(c,vSecond,step(0.,sin(a*18.)*.012-(p.y-1.699)));
            open*=1.-.40*stripe(p.y-1.6765,.0030);
        } else {vec4 tuft=texture(noiseMap,p.zy*5.+p.x*4.);bump+=(tuft.gbr-.5)*1.5;open*=.70+.55*tuft.r;}
        wrap=.45;
    } else if(vPart==2) {
        // Skin: cheeks red from the cold, shade under the hat, stubble, colours of the country on the cheeks.
        float lower=p.y-1.572,front=smoothstep(.02,.07,p.x);
        float cold=exp(-dot(vec2(lower+.018,side-.047),vec2(lower+.018,side-.047))*1400.)+.8*exp(-dot(vec2(lower+.024,p.z),vec2(lower+.024,p.z))*9000.)+.5*smoothstep(.074,.086,side);
        c*=mix(vec3(1.),vec3(1.06,.70,.68),min(1.,cold)*.62*front+.35*smoothstep(.076,.088,side));
        c*=.93+.14*texture(noiseMap,p.zy*9.+seed).r;
        float beard=smoothstep(.45,.62,vOwn.z),edge=smoothstep(.004,-.016,lower+.030-.55*max(0.,side-.030)+.010*(texture(noiseMap,p.zy*16.).r-.5))*smoothstep(1.440,1.465,p.y)*smoothstep(-.02,.02,p.x);
        edge*=1.-.75*exp(-pow((lower+.0555)/.0085,2.)-pow(p.z/.022,2.));
        if(beard>0.)c=mix(c,vec3(.035,.024,.018)*(.6+.8*texture(noiseMap,p.zy*40.).r),edge*(vOwn.z>.80?.86:.34)*beard);
        if(vOwn.w>.5){vec2 q=vec2(side-.048,lower+.019);float inside=stripe(q.x,.0115)*stripe(q.y,.0090);int country=int(vTeam+.5);c=mix(c,(q.y>0.?team[country*2].rgb:team[country*2+1].rgb)*.8,inside*.88);}
        open*=1.-.55*smoothstep(1.478,1.448,p.y)-.30*smoothstep(1.606,1.622,p.y)*step(.0,p.x);
        open*=1.-.35*exp(-pow((lower-.0115)/.012,2.)-pow((side-.018)/.010,2.)); // corners of the eyes
        open*=1.-.55*exp(-pow((lower+.0325)/.0035,2.)-pow((side-.007)/.0042,2.)); // nostrils
        // Eyebrows and the lines of a smile.
        float arch=lower-.0365+12.*(side-.0310)*(side-.0310);float brow=smoothstep(.0052,.0020,abs(arch)*(1.+12.*max(0.,side-.036)))*smoothstep(.009,.014,side)*smoothstep(.051,.043,side)*step(.0,p.x);
        c=mix(c,vSecond,brow*(.70+.5*(texture(noiseMap,p.zy*38.).r-.5)));
        open*=1.-.22*exp(-pow((side-.0285+(lower+.045)*.35)/.0028,2.))*smoothstep(-.066,-.050,lower)*smoothstep(-.024,-.034,lower);
        wrap=.42;gloss=.045;sharp=14.;
    } else if(vPart==10) {
        vec2 q=vec2(p.y-1.5835,side-.0320);float r=length(q),turn_=fract(seed*4.3);vec3 iris=turn_<.40?vec3(.060,.032,.014):turn_<.72?vec3(.085,.16,.24):vec3(.075,.12,.070);
        c*=1.-.30*smoothstep(.008,.013,abs(q.y)+.4*abs(q.x));c=mix(c,iris*(.6+90.*r),stripe(r,.0060));c=mix(c,vec3(.004),stripe(r,.0029)+.55*(stripe(r,.0062)-stripe(r,.0053)));
        open*=mix(.55,1.,smoothstep(.0055,-.001,q.y));gloss=.9;sharp=180.;n=normalize(vNormal);
    } else if(vPart==12){gloss=.12;sharp=30.;}
    else if(vPart==14){float v=(p.y-1.516-p.z*p.z*10.)/.011;c=mix(c,vec3(.52,.49,.44),smoothstep(.02,.14,v)*smoothstep(.0205,.0165,side));open*=.55+.45*smoothstep(.95,.5,v);gloss=.10;}
    else if(vPart==17||vPart==20) {
        float strand=texture(noiseMap,vec2(atan(p.z,p.x+.02)*3.1+seed,p.y*.55)).r*.65+texture(noiseMap,vec2(atan(p.z,p.x+.02)*8.3,p.y*1.3)).r*.35;c*=.35+1.3*strand;
        bump+=vec3(0.,0.,(strand-.5)*1.2);gloss=.10;sharp=12.;if(vPart==20)open*=.75+.25*smoothstep(1.35,1.6,p.y);
    } else if(vPart==18){if(p.y<.018)c=vec3(.018);open*=1.-.5*stripe(p.y-.019,.002);c=mix(c,vec3(.5,.5,.48)*length(vColour)*3.+.04,stripe(fract(p.y*34.)-.5,.10)*step(.06,p.y)*step(p.y,.15)*step(.04,p.x)*step(side-.104,.018)*step(-.018,side-.104)*.6);gloss=.10;}
    else if(vPart==24) {
        return c*vShade+surroundings(vPosition,reflect(-view,n))*(.10+.7*pow(1.-max(dot(n,view),0.),3.));
    } else if(vPart==19){gloss=.5;sharp=60.;}
    else if(vPart==25){gloss=.6;sharp=90.;float lens=length(vec2(p.y-.022,p.z-.060));c=mix(c,vec3(.10,.11,.13),stripe(lens-.0075,.0016));}
    n=normalize(n+bump*(1.-smoothstep(.02,.09,fineness)));if(dot(n,view)<0.&&vPart!=15)n=normalize(n-view*dot(n,view)*1.02);
    float facing_=dot(n,vTowards),sky=.80+.20*n.y;vec3 light=vShade*sky*open+vBeam*max(0.,(facing_+wrap)/(1.+wrap))*mix(1.,open,.6);
    if(vPart==2)light*=mix(vec3(1.),vec3(1.10,.96,.90),smoothstep(.5,.0,facing_)*smoothstep(-.5,.0,facing_)*.8); // light that comes through the skin
    vec3 seen=c*light,half_=normalize(vTowards+view);
    seen+=vBeam*gloss*pow(max(dot(n,half_),0.),sharp)*step(0.,facing_)+vShade*(gloss*.5+.02)*pow(1.-max(dot(n,view),0.),3.);
    return seen;
}
#endif
void main() {
    way=vWay;float far=distance(camera.xyz,vPosition);
#ifdef FACES
    vec3 seen=person();seen=mix(vec3(dot(seen,vec3(.3,.59,.11))),seen,.86)*.94;
    result=vec4(fogged(seen*1.1,vPosition),far);
#else
    vec3 base=mix(vec3(dot(vColour,vec3(.3,.59,.11))),vColour,.72)*.88; // winter jackets that have been worn
#ifdef FLAG
    base=texture(nations,vec3(vUv,floor(vTeam+.5)),log2(min(shift.z,1.))-.9).rgb;base*=base;
#endif
    result=vec4(fogged(base*vShade*1.1,vPosition),far);
#endif
    away=vec4(farness(far),.45*(1.-fogAmount(far)),0.,1.);
#ifndef FLAG
    away.a=vUv.x>.5?.90:.72; // for the camera that measures the light, see meter.frag
#endif
}
