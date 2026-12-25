in vec3 vPosition;in vec3 vNormal;in vec3 vRest;in vec3 vRestNormal;in vec3 vAlong;flat in float vPart;in vec2 vRegion;flat in vec4 vBent;
in vec3 vHere;in vec3 vBefore;
const float fogFadeStart=.65,fogFadeEnd=.88;
#ifdef SMALL
// Only the place of the jumper in the small picture: the colours come later, with all the points of the window.
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;
void main() {
    // Keep the background behind the jumper once the separate figure layer starts fading.
    if(fogTo(vPosition)>=fogFadeStart)discard;
    result=vec4(0.);
    away=vec4(farness(distance(camera.xyz,vPosition)),0.,0.,0.);
    way=vec2(0.);
}
#else
layout(location=0) out vec4 result;layout(location=1) out vec2 way; // a: visibility
uniform sampler2D ahead,haze;uniform vec4 window; // distances in the small picture; size of a point, there is haze
uniform sampler2D atlas;
uniform sampler2D bib;
uniform vec4 flutter;
uniform vec3 accent;
// What the jumper wears; ownSkis: 0 keeps the printed top sheet of the usual skis.
uniform vec3 legBackColour,sleeveBackColour;
uniform vec3 leaderBib;
uniform vec3 skiColour,bootColour,strapColour,legColour,sleeveColour,gloveColour,helmetColour;uniform float ownSkis;
// Letters stay readable: light on dark colours, dark on light ones.
vec3 letters(vec3 under,vec3 light,vec3 dark,float middle) {return mix(light,dark,smoothstep(middle-.03,middle+.03,dot(under,vec3(.2126,.7152,.0722))));}
uniform vec4 snowed; // snow on the clothes after a fall, on the legs after the landing, on everything that looks up in heavy snowfall
// Slope of the creases across a joint: the fabric gathers on the side that closes.
float creases(float at,float reach,float spacing,float shift) {
    float phase=(at+shift)/spacing*6.2832;return (cos(phase)+.45*cos(phase*1.9+1.1))*exp(-at*at/(reach*reach));
}
float band(float x,float a,float b) {float w=span(x)*.75+1e-5;return smoothstep(a-w,a+w,x)*(1.-smoothstep(b-w,b+w,x));}
float above(float x,float a) {float w=span(x)*.75+1e-5;return smoothstep(a-w,a+w,x);}
// Direction along the surface; any one where the surface faces the end of the limb.
vec3 aside(vec3 along,vec3 normal) {vec3 t=along-normal*dot(along,normal);float size=length(t);return size>.05?t/size:normalize(cross(normal,vec3(.31,.83,.46)));}
// Lettering of the suit, the helmet and the skis: the right half of the picture with the number.
// at: metres from the middle, to the right and down, as the reader sees it.
const vec4 wordmark=vec4(.5,0.,.5,.3047),sign_=vec4(.5,.3125,.3125,.3770),author=vec4(.5,.7031,.5,.1367);
float lettering(vec2 at,vec2 size,vec4 area) {
    vec2 uv=at/size+.5;vec2 inside=step(vec2(0.),uv)*step(uv,vec2(1.));
    return texture(bib,area.xy+clamp(uv,.004,.996)*area.zw).a*inside.x*inside.y;
}

void main() {
    // Trees, flags and people between the camera and the jumper.
    vec2 at=gl_FragCoord.xy*window.xy;float far=distance(camera.xyz,vPosition),other=texelFetch(ahead,ivec2(at*vec2(textureSize(ahead,0))),0).r;
    if(other>0.&&other<far-.12)discard;
    float visibility=1.-smoothstep(fogFadeStart,fogFadeEnd,fogTo(vPosition));
    if(visibility<=0.)discard;
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);castShadows(vPosition,normal,.018);
    int part=int(vPart+.5);
    vec3 p=vRest,base=vec3(.5);
    // The head is modelled in a slightly larger scale.
    if(part>2&&part<6)p=vec3(.010,1.545,0.)+(p-vec3(.010,1.545,0.))/.93;
    float rough=.6,coat=0.,sheen=0.,open=1.;
    vec3 navy=vec3(.014,.034,.095),white=vec3(.80,.84,.90),lime=accent;
    if(part==0) {
        rough=.66;sheen=.5;
        float side=abs(p.z),arm=above(vRegion.x,.5),leg=vRegion.y;
        // Cut the fabric in the rest pose so the seams stay on the suit as the athlete moves.
        float panelFront=above(p.x,0.);
        vec3 upper=mix(sleeveBackColour,sleeveColour,panelFront);
        vec3 lower=mix(legBackColour,legColour,panelFront);
        vec3 cloth_=mix(upper,lower,smoothstep(.42,.58,leg)*(1.-arm)),dark=cloth_*.79;
        float outer=side-.095,seam=atan(p.x,outer),hand=p.z<0.?-1.:1.;
        float along=dot(vec3(0.,p.y-1.435,side-.185),vec3(0.,-.766,.643));
        float around=atan(p.x,dot(vec2(p.y-1.435,side-.185),vec2(.643,.766))); // of the arm: 0 outside, 90 degrees in front
        float inner=leg*above(abs(seam),2.30+.35*smoothstep(.75,.95,p.y));
        base=mix(cloth_,dark,max(inner*(1.-arm),arm*above(abs(around),2.35)));
        base=mix(base,dark,max(arm*above(along,.505),above(p.y,1.492)*(1.-arm))); // cuffs of the sleeves and the collar
        // Lettering down the shins, on the thighs and along the sleeves.
        float shin=(1.02-seam)*.062;
        float word=lettering(vec2((.405-p.y)*hand,shin),vec2(.215,.0655),wordmark)*leg*(1.-arm);
        float patch_=lettering(vec2(-hand*(1.35-seam)*.070,.735-p.y),vec2(.082,.0495),sign_)*leg*(1.-arm);
        float name_=lettering(vec2(hand*(along-.400),(.55-around)*.044),vec2(.175,.0250),author)*arm;
        float badge=lettering(vec2(hand*(along-.155),(.45-around)*.048),vec2(.130,.0397),wordmark)*arm;
        base=mix(base,letters(cloth_,white,navy,.18),max(max(word,patch_),max(name_,badge)));
        // The folds follow the body: along a limb and around it.
        vec3 t1=aside(vAlong,normal),t2=cross(normal,t1);
        float down=mix(1.45-p.y,along,arm),front=smoothstep(-.03,.045,p.x),back=1.-front;
        float turned=arm>.5?atan(p.x,side-.185-along*.643):atan(p.x,leg>.5?side-.095:p.z);
        vec2 cloth=vec2(turned*.16+arm*.37,down*1.1+(p.z<0.?.43:0.));
        // Long soft folds drift with the air, short ones tremble, the weave itself stays.
        vec4 a=texture(noiseMap,cloth*vec2(1.7,.75)-vec2(0.,time*.35*flutter.x)),b=texture(noiseMap,cloth*vec2(3.1,1.9)-vec2(0.,time*.9*flutter.x)),c=texture(noiseMap,cloth*vec2(31.,27.));
        vec2 slope=(a.bg-.5)*vec2(.28,.44)*(.75+.6*flutter.y)+(b.bg-.5)*vec2(.14,.20)+(c.bg-.5)*.07;
        float wild=(a.r-.5)*.030+turned*.0035;
        // Knees and elbows gather the fabric behind the joint, the hips in front, the cuffs always.
        float knee=p.y-.552,hip=p.y-.925+.30*max(0.,side-.05),cloak=1.-arm;
        float behind=mix(back,1.,.25*smoothstep(.1,.5,vBent.x));
        slope.x+=cloak*creases(knee,.075,.052,wild)*behind*(.02+.93*vBent.x);
        slope.x+=cloak*creases(hip,.075,.058,wild)*front*(.04+.74*vBent.y)*step(.80,p.y);
        slope.x+=cloak*creases(p.y-.215,.045,.044,wild)*(.10+.22*vBent.x);
        slope.x+=cloak*creases(p.y-.835,.040,.060,wild)*back*.22*(1.-vBent.y);
        slope.x+=arm*creases(along-.290,.060,.046,wild)*mix(.35,1.,front)*(.08+.92*vBent.z);
        slope.x+=arm*creases(along-.480,.035,.038,wild)*.24;
        // The suit is cut wide: slanted folds hang from the shoulder to the elbow, from the hip to the knee and over the calf,
        // sharper at one edge than at the other, as thick foam cloth falls.
        vec4 hang=texture(noiseMap,vec2(turned*.21+down*.34+(p.z<0.?.37:0.)+arm*.19,down*.62-turned*.10));
        float loose=(arm*smoothstep(.05,.14,along)*(1.-smoothstep(.40,.50,along))+cloak*leg*(1.-.6*smoothstep(.10,.02,abs(knee)))+cloak*(1.-leg)*.55*(1.-vBent.y));
        float ply=smoothstep(.50,.60,hang.r)-smoothstep(.60,.80,hang.r);slope+=((hang.bg-.5)*vec2(.66,.88)+vec2(0.,(ply-.4)*.24))*loose;
        // Over a bent knee and a bent back the suit is stretched smooth.
        float tight=cloak*(smoothstep(.12,.02,abs(knee))*front*vBent.x+smoothstep(.16,.04,abs(p.y-.93))*back*vBent.y);
        slope*=1.-.75*tight;
        slope=clamp(slope,-.95,.95);
        normal=normalize(normal+t1*slope.x+t2*slope.y);
        // Shade the folds without painting large patches of grey on light fabric.
        open=(.97+.06*a.r)*(1.-.12*abs(slope.x))*(1.-loose*.12*(1.-smoothstep(.36,.58,hang.r)));
        // From very close: the weave of the cloth and the stitches along the seams.
        float knitted=smoothstep(.0011,.0004,span(down));
        if(knitted>0.){vec2 k=vec2(turned*(arm>.5?.058:.085),down)*620.;open*=1.-.09*knitted*(1.-abs(sin(k.x+.5*step(.5,fract(k.y*.1592))*3.14)*sin(k.y)));}
        // Panels are sewn together: a groove along the inner side of the legs and under the arms.
        float groove=leg*cloak*band(abs(abs(seam)-2.20-.35*smoothstep(.75,.95,p.y)),-.02,.022);
        groove=max(groove,arm*band(abs(abs(around)-2.35),-.02,.03));
        float close=smoothstep(.0022,.0007,span(down));
        base*=1.-.5*groove;base*=1.-.35*knitted*groove*step(.5,fract(down*210.));
        // Zip from the collar to the belt, visible below and above the number.
        float zip=cloak*step(.0,p.x)*step(.93,p.y)*step(p.y,1.07),teeth=step(.5,fract(p.y*260.));
        base=mix(base,mix(vec3(.02),vec3(.45,.47,.50),teeth*close),zip*band(abs(p.z),-.01,.0032));
        base*=1.-.45*zip*band(abs(p.z),.0032,.0075);
    } else if(part==1) {
        base=mix(bootColour,strapColour*1.15,above(p.y,.085)*(1.-above(p.y,.12)));base=mix(base,vec3(.025,.035,.06),above(.030,p.y));
        base=mix(base,strapColour*1.1,step(p.x,-.072));
        // Straps with their buckles.
        for(int i=0;i<3;++i) {
            float at=p.y-(i==0?.105:i==1?.140:.182),strap=band(at,-.0085,.0085)*above(p.x,-.012);
            base=mix(base,strapColour,strap);
            base=mix(base,vec3(.42,.45,.50),strap*above(abs(abs(p.z)-.095),.034)*band(p.x,.004,.036));
        }
        // Tongue, the edge of the shell, the padded collar and the welt above the sole.
        float across=abs(abs(p.z)-.095);
        base*=1.-.55*band(across,.020,.0235)*step(.0,p.x)*step(.062,p.y);
        base=mix(base,strapColour*.93,above(p.y,.214)*(1.-above(p.y,.236)));
        base=mix(base,lime,band(p.y,.2085,.2125));
        base*=1.-.5*band(p.y,.0295,.0335);
        if(p.y<.028)base*=.75+.5*step(.5,fract(p.x*70.)); // tread of the sole
        rough=p.y<.030||p.y>.212?.75:.28;coat=p.y<.030||p.y>.212?.05:.6;
    } else if(part==2) {
        base=mix(gloveColour,lime,band(dot(vec3(0.,p.y-1.435,abs(p.z)-.185),vec3(0.,-.766,.643)),.50,.545));
        vec4 knit=texture(noiseMap,vec2(p.x*5.+p.z*3.,p.y*7.));
        vec3 t1=normalize(cross(normal,vec3(.31,.83,.46)));normal=normalize(normal+t1*(knit.g-.5)*.35+cross(normal,t1)*(knit.b-.5)*.35);
        rough=.55;sheen=.2;
    } else if(part==3) {
        float z=abs(p.z),crown=p.y-1.662,hand=p.z<0.?-1.:1.,rise=atan(crown,p.x);
        vec3 royal=sleeveColour,ink=letters(helmetColour,white,navy,.18);
        // White shell, blue sides that sweep up to the nape.
        float sweep=crown+.030+.55*p.x+.9*max(0.,-p.x-.02);
        base=mix(helmetColour,royal,above(-sweep,.0));
        base=mix(base,lime,band(sweep,.0,.006));
        base=mix(base,ink,lettering(vec2(-p.z,(.80-rise)*.142),vec2(.112,.0675),sign_)*step(0.,p.x+.05));
        base=mix(base,ink,lettering(vec2(hand*(p.x+.008),1.7130-p.y),vec2(.118,.0360),wordmark)*above(z,.045)*step(.0,sweep));
        base=mix(base,vec3(.02,.03,.05),above(1.556,p.y));
        // Openings for the air on the crown.
        base=mix(base,vec3(.006),band(abs(z-.046),-.01,.0040)*band(fract((p.x+.11)*13.),.22,.60)*step(.095,crown)*band(p.x,-.095,.045));
        rough=.16;coat=1.;
        // Padding inside.
        float lining=above(-dot(normalize(vRestNormal),normalize(p-vec3(.002,1.650,0.))),.12);base=mix(base,vec3(.013,.015,.020),lining);rough=mix(rough,.9,lining);coat*=1.-lining;
    } else if(part==4) {
        base=vec3(.010,.012,.020);rough=.045;coat=2.;
    } else if(part==9) {
        // White frame, foam behind it, dark elastic strap with lettering.
        float hand=p.z<0.?-1.:1.,strap=above(.088,p.x);
        base=mix(white,vec3(.012,.016,.028),strap);
        base=mix(base,white,strap*max(lettering(vec2(hand*(p.x+.012),1.6520-p.y+.05*min(0.,p.x)),vec2(.086,.0235),wordmark),lettering(vec2(p.z,1.6465-p.y),vec2(.086,.0235),wordmark)*step(p.x,-.10)));
        rough=mix(.28,.7,strap);coat=mix(.7,0.,strap);
    } else if(part==5) {
        float z=abs(p.z);
        base=vec3(.56,.335,.235);
        // Frost on the cheeks and the nose, lips.
        base=mix(base,vec3(.60,.235,.17),.55*smoothstep(.030,.008,distance(p,vec3(.086,1.616,p.z<0.?-.040:.040)))+.5*smoothstep(.024,.006,distance(p,vec3(.140,1.612,0.))));
        base=mix(base,vec3(.43,.185,.155),.66*smoothstep(1.12,.80,length(vec2((p.y-1.5805)/.0118,z/.0235)))*step(.085,p.x));
        base*=1.-.6*smoothstep(.0016,.0004,abs(p.y-1.5805+.10*z*z/.025))*step(z,.022)*step(.095,p.x);
        // Pores, a shadow of stubble, the groove over the lip, the hollow under it and the nostrils.
        vec4 pores=texture(noiseMap,p.zy*19.+p.x*7.);base*=.90+.20*pores.r;
        float stubble=smoothstep(1.603,1.590,p.y+.18*max(0.,z-.030))*step(.02,p.x)*(1.-smoothstep(1.15,.95,length(vec2((p.y-1.5805)/.0125,z/.0245))));
        base=mix(base,base*vec3(.62,.60,.62),stubble*(.16+.40*texture(noiseMap,p.zy*47.).r));
        open*=1.-.30*smoothstep(.0055,.0020,length(vec2((p.y-1.5660)*.8,z*.28)));open*=1.-.16*smoothstep(.0040,.0010,z)*band(p.y,1.5905,1.6020);
        open*=1.-.60*smoothstep(.0046,.0022,length(vec2(p.y-1.6035,z-.0085)))*step(.09,p.x);
        vec3 grain=normalize(cross(normal,vec3(.31,.83,.46)));normal=normalize(normal+(grain*(pores.g-.5)+cross(normal,grain)*(pores.b-.5))*.16);
        // Dark balaclava below the jaw and the strap that holds the helmet.
        float jaw=p.y-1.5415+.17*(p.x-.02);
        base=mix(base,vec3(.014,.018,.030),max(above(.018,p.x),above(-jaw,0.)));
        base=mix(base,vec3(.010,.012,.018),band(dot(vec2(p.x-.030,p.y-1.572),vec2(.80,.60)),-.0065,.0065)*step(.016,z));
        rough=.48;
    } else if(part==6) {
        if(vRestNormal.y>.5) {
            float f=(p.x+1.05)/2.42;
            if(ownSkis>.5) {
                // The chosen colour darkens a little towards the tail and brightens a little at the tip.
                vec3 c=mix(skiColour*.55,skiColour,smoothstep(0.,.45,f));c=mix(c,min(skiColour*1.22+.015,vec3(1.)),.6*smoothstep(.8,1.,f));
                float word=max(lettering(vec2(p.x-.70,p.z),vec2(.66,.094),wordmark),lettering(vec2(p.x+.53,p.z),vec2(.53,.076),wordmark));
                base=mix(c,letters(c,white,navy,.18),word);
            } else {base=texture(atlas,vec2(.5+clamp(f,.004,.996)*.5,.25+(.5+clamp(p.z/.112,-.48,.48))*.03125)).rgb;base*=base;}
        } else if(vRestNormal.y<-.5) {
            // Black running base, coloured towards the tip with the name in large letters.
            vec3 tip=(ownSkis>.5?skiColour:vec3(.451,.479,.238))*.42;base=mix(vec3(.016,.020,.030),tip,above(p.x,.24));
            float hand=vRest.z<0.?-1.:1.;
            base=mix(base,letters(tip,white*.7,navy*.6,.08),lettering(vec2(p.x-.62,p.z),vec2(.62,.088),wordmark));
            base*=1.-.6*band(abs(p.z),.0,.004);
        } else base=vec3(.55,.58,.62);
        rough=.22;coat=.8;
    } else if(part==8) {
        // The bib: thin shiny fabric, printed on both sides.
        bool front=p.x>-.006;vec2 uv=vec2(.5+(front?-p.z:p.z)/.330,1.-(p.y-1.056)/.424);
        vec2 flat_=vec2(p.z/.660,p.y/.424);
        vec4 t=textureGrad(bib,vec2(clamp(uv.x,.004,.996)*.5,clamp(uv.y,.004,.996)),dFdx(flat_)*shift.z,dFdy(flat_)*shift.z);base=t.rgb*t.rgb;
        // Keep the sponsor panel. Recolour the cloth behind the number and keep the ink legible.
        if(leaderBib.r>=0. && uv.y>234./512.) {
            float cloth=clamp((t.r-.05)/.85,0.,1.);
            vec3 ink=dot(leaderBib,vec3(.2126,.7152,.0722))>.18 ? vec3(.005,.01,.025) : vec3(.97);
            base=mix(ink,leaderBib,cloth);
        }
        vec4 a=texture(noiseMap,vec2(p.z*1.9+(front?0.:.4),p.y*1.3-time*.4*flutter.x)),b=texture(noiseMap,vec2(p.z*4.3+(front?.3:.7),p.y*2.1-time*.9*flutter.x));
        vec3 t1=aside(vAlong,normal),t2=cross(normal,t1);
        vec2 slope=(a.bg-.5)*vec2(.62,1.05)*(.7+.8*flutter.y)+(b.bg-.5)*vec2(.30,.44);
        float bow=(p.y-1.13)+.10*abs(p.z);slope.x+=creases(bow,.055,.050,(a.r-.5)*.04)*.55*vBent.y*(front?1.:.1);
        slope=clamp(slope,-.8,.8);normal=normalize(normal+t1*slope.x+t2*slope.y);open=.82+.36*a.r;
        base*=1.-.35*band(p.y,1.0715,1.0735); // hem
        rough=.42;sheen=.25;
    } else if(vRegion.x>.5){base=vec3(.016,.018,.024);rough=.6;} // cords and rubber
    else {base=vRegion.y>.5?lime*.8:vec3(.32,.35,.40);rough=.30;coat=.6;}

    // Things in use: washed-out fabric where it bends, scratches and dull spots on everything hard.
    vec4 spots=texture(noiseMap,p.xy*1.7+p.z*vec2(1.3,.9)),dots=texture(noiseMap,p.yz*6.1+p.x*vec2(3.7,5.3));
    if(part==8) {
        float used=smoothstep(.44,.66,spots.r*.7+dots.r*.3)*.5;
        base=mix(base,vec3(dot(base,vec3(.3,.6,.1)))*1.5+.006,used*.30);
    } else if(part==1||part==3||part==6) {
        float scratch=part==6?smoothstep(.60,.74,texture(noiseMap,vec2(p.x*.55,p.z*9.)).r*.7+dots.r*.3):smoothstep(.58,.74,dots.r*.6+spots.g*.4);
        base=mix(base*(.90+.20*spots.r),vec3(.46,.47,.48)*(.4+dot(base,vec3(.4))),scratch*(part==3?.16:.30));rough=mix(rough,.5,.30+.45*scratch);coat*=1.-.45*scratch;
    }
    // Snow sticks in lumps: on the side that slid, in the folds, on the boots and the shins.
    float stuck=max(snowed.x,snowed.y*(part==6?.45:smoothstep(.72,.10,p.y)))*(part==4||part==5?.35:1.);
    if(snowed.z>0.)stuck=max(stuck,snowed.z*smoothstep(.35,.9,normalize(vNormal).y)*(part==4?0.:1.));
    if(stuck>.01) {
        float lump=spots.b*.50+dots.g*.32+texture(noiseMap,p.zy*17.+p.x*11.).r*.18,cover=smoothstep(.64-.28*stuck,.74-.24*stuck,lump);
        base=mix(base,vec3(.60,.64,.69),cover*.86);rough=mix(rough,.85,cover);coat*=1.-cover;sheen*=1.-cover;open*=1.-.12*cover*(1.-dots.r);
    }

    if(part==5)sheen=.10;
    Light light=floodlights(vPosition,normal,view,max(rough,.07),vec3(part==0||part==2||part==8?.16:.06),false);
    float nv=max(dot(normal,view),0.);
    vec3 fill=ambient(vPosition,normal)*open;
    if(sunDirection.w>.5)fill*=1.+.30*dot(normal,normalize(vec3(sunDirection.x,.3,sunDirection.z))); // also in the shade the sky is brighter on the side of the sun
    vec3 colour=base*(light.diffuse+fill);
    colour+=light.specular*(part==4?2.2:1.);
    colour+=sheen*pow(1.-nv,3.)*(light.diffuse*.16+fill*.45);
    if(coat>0.) {
        vec3 r=reflect(-view,normal);float fresnel=.04+.96*pow(1.-nv,5.);
        vec3 seen=surroundings(vPosition,r);
        if(part==4 && rough<.1) {
            // Moving reflection on the convex visor. Use incident light so the glint
            // disappears behind the tower, in shade and in fog.
            float alignment=max(0.,dot(r,sunDirection.xyz));
            float sunSpot=pow(alignment,720.)+.18*pow(alignment,105.);
            colour+=light.diffuse*sunSpot*3.2*sunDirection.w;
            colour+=light.specular*sunColour.w*1.6;
        }
        // The lens is mirrored: violet to amber, like real goggles.
        vec3 tint=part==4?mix(vec3(.95,.52,.18),vec3(.35,.45,1.),smoothstep(.1,.9,nv+.35*normal.y)):vec3(1.);
        colour+=seen*tint*(part==4&&rough<.1?max(fresnel,.55):fresnel*min(coat,1.));
    }
#if DETAIL>0
    vec4 info=account(vPosition,colour,base*fill,vec3(0.));
    // Contact shadows affect the jumper's surface, not the fog in front of it.
    colour*=contact(at,vHere.z,info);
#endif
    colour=fogged(colour,vPosition);
    if(window.z>.5)colour+=texture(haze,at).rgb;
    result=vec4(colour,visibility);
    way=vHere.xy/vHere.z-shift.xy-vBefore.xy/vBefore.z;
}
#endif
