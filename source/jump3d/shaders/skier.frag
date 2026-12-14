in vec3 vPosition;in vec3 vNormal;in vec3 vRest;in vec3 vRestNormal;in vec3 vAlong;flat in float vPart;in vec2 vRegion;flat in vec4 vBent;
layout(location=0) out vec4 result;layout(location=1) out vec4 away;
uniform sampler2D atlas;
uniform sampler2D bib;
uniform vec4 flutter;
uniform vec3 accent;
// Slope of the creases across a joint: the fabric gathers on the side that closes.
float creases(float at,float reach,float spacing,float shift) {
    float phase=(at+shift)/spacing*6.2832;return (cos(phase)+.45*cos(phase*1.9+1.1))*exp(-at*at/(reach*reach));
}
float band(float x,float a,float b) {float w=fwidth(x)*.75+1e-5;return smoothstep(a-w,a+w,x)*(1.-smoothstep(b-w,b+w,x));}
float above(float x,float a) {float w=fwidth(x)*.75+1e-5;return smoothstep(a-w,a+w,x);}

void main() {
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);
    int part=int(vPart+.5);
    vec3 p=vRest,base=vec3(.5);
    // The head is modelled in a slightly larger scale.
    if(part>2&&part<6)p=vec3(.010,1.545,0.)+(p-vec3(.010,1.545,0.))/.93;
    float rough=.6,coat=0.,sheen=0.,open=1.;
    vec3 navy=vec3(.014,.034,.095),white=vec3(.80,.84,.90),lime=accent;
    if(part==0) {
        rough=.55;sheen=.6;
        float side=abs(p.z),arm=above(vRegion.x,.5),leg=vRegion.y;
        base=navy;
        // Torso: a light chevron rising to the shoulders.
        float chevron=p.y-1.285-side*.62;
        vec3 body=mix(navy,white,above(chevron,.0));body=mix(body,lime,band(chevron,-.030,.004));
        // Trousers: light outer seam, knee panel, darker seat.
        float outer=side-.095,seam=atan(p.x,outer);
        vec3 trousers=mix(navy,lime,band(seam,-.16,.16)*step(0.,outer));
        trousers=mix(trousers,white,band(p.y,.275,.345));trousers=mix(trousers,lime,band(p.y,.260,.273)+band(p.y,.347,.360));
        base=mix(body,trousers,above(leg,.45));
        // Sleeves.
        float along=dot(vec3(0.,p.y-1.435,side-.185),vec3(0.,-.766,.643));
        vec3 sleeve=mix(white,navy,above(along,.135));sleeve=mix(sleeve,lime,band(along,.115,.135)+band(along,.47,.50));
        base=mix(base,sleeve,arm);
        base=mix(base,navy*1.6,above(p.y,1.482)*(1.-arm)); // collar
        // Start number.
        float vest=(1.-arm)*band(p.y,1.045,1.405)*(1.-above(side,.150))*step(.18,abs(vRestNormal.x));
        if(vest>0.) {
            vec2 uv=vec2(.5+(vRestNormal.x>0.?-p.z:p.z)/.30,1.-(p.y-1.045)/.36);
            
            vec4 t=texture(bib,uv);base=mix(base,t.rgb*t.rgb*(1.-.35*band(abs(uv.y-.5),.483,.487)),vest);rough=mix(rough,.5,vest);sheen*=1.-vest;
        }
        // The folds follow the body: along a limb and around it.
        vec3 t1=normalize(vAlong-normal*dot(vAlong,normal)),t2=cross(normal,t1);
        float down=mix(1.45-p.y,along,arm),front=smoothstep(-.03,.045,p.x),back=1.-front;
        float turned=arm>.5?atan(p.x,side-.185-along*.643):atan(p.x,leg>.5?side-.095:p.z);
        vec2 cloth=vec2(turned*.16+arm*.37,down*1.1+(p.z<0.?.43:0.));
        // Long soft folds drift with the air, short ones tremble, the weave itself stays.
        vec4 a=texture(noiseMap,cloth*vec2(1.7,.75)-vec2(0.,time*.35*flutter.x)),b=texture(noiseMap,cloth*vec2(3.1,1.9)-vec2(0.,time*.9*flutter.x)),c=texture(noiseMap,cloth*vec2(31.,27.));
        vec2 slope=(a.bg-.5)*vec2(.80,1.25)*(.75+.6*flutter.y)+(b.bg-.5)*vec2(.45,.60)+(c.bg-.5)*.12;
        float wild=(a.r-.5)*.030+turned*.0035;
        // Knees and elbows gather the fabric behind the joint, the hips in front, the cuffs always.
        float knee=p.y-.552,hip=p.y-.925+.30*max(0.,side-.05),cloak=1.-arm;
        float behind=mix(back,1.,.25*smoothstep(.1,.5,vBent.x));
        slope.x+=cloak*creases(knee,.085,.027,wild)*behind*(.14+1.10*vBent.x);
        slope.x+=cloak*creases(hip,.070,.031,wild)*front*(.06+.80*vBent.y)*step(.80,p.y);
        slope.x+=cloak*creases(p.y-.235,.055,.024,wild)*.42;
        slope.x+=cloak*creases(p.y-1.045,.045,.026,wild)*front*.55*vBent.y*(1.-above(p.y,1.05));
        slope.x+=arm*creases(along-.290,.062,.023,wild)*mix(.35,1.,front)*(.22+1.15*vBent.z);
        slope.x+=arm*creases(along-.470,.040,.021,wild)*.34;
        // Over a bent knee and a bent back the suit is stretched smooth.
        float tight=cloak*(smoothstep(.12,.02,abs(knee))*front*vBent.x+smoothstep(.16,.04,abs(p.y-.93))*back*vBent.y);
        slope*=1.-.75*tight;
        slope=clamp(slope,-.95,.95);
        normal=normalize(normal+t1*slope.x+t2*slope.y);
        open=(.80+.40*a.r)*(1.-.30*min(1.,abs(slope.x)));
        // Panels are sewn together: a groove with a row of stitches beside it.
        float seams=band(abs(fract(atan(p.z,p.x)/1.5708)-.5),.492,.5)*cloak*(1.-leg);
        float sewn=leg*cloak,edge=abs(abs(seam)-.22),inner=abs(seam)>2.2?abs(abs(seam)-2.9):1.,yoke=abs(p.y-.905+.22*max(0.,-p.x));
        float groove=max(sewn*max(band(edge,-.02,.022)*step(0.,outer),band(inner,-.02,.030)),cloak*band(yoke,-.003,.0022)*back);
        float panel=cloak*leg*front*band(max(abs(p.y-.555)/.105,abs(seam-1.5708)/.95),.975,1.010);
        groove=max(groove,max(panel,arm*band(abs(turned+1.5708),-.02,.03)));
        float close=smoothstep(.0022,.0007,fwidth(down));
        float stitch=close*step(.45,fract(down*190.))*(sewn*step(0.,outer)*band(edge,.045,.075)+.4*cloak*back*band(yoke,.0050,.0066));
        base=mix(base*(1.-.55*groove),white*.55,stitch*.8);
        base*=1.-.35*seams;
        // Zip from the collar to the belt, visible below and above the number.
        float zip=cloak*step(.0,p.x)*step(.90,p.y)*(1.-vest),teeth=step(.5,fract(p.y*260.));
        base=mix(base,mix(vec3(.02),vec3(.45,.47,.50),teeth*close),zip*band(abs(p.z),-.01,.0032));
        base*=1.-.45*zip*band(abs(p.z),.0032,.0075);
        base*=1.-.22*smoothstep(.06,0.,abs(side-.17))*step(1.25,p.y)*step(p.y,1.42); // armpit
    } else if(part==1) {
        base=mix(vec3(.75,.80,.87),vec3(.025,.035,.06),above(p.y,.085)*(1.-above(p.y,.12))+above(.030,p.y));
        base=mix(base,vec3(.02,.03,.05),step(p.x,-.072));
        // Straps with their buckles.
        for(int i=0;i<3;++i) {
            float at=p.y-(i==0?.105:i==1?.140:.182),strap=band(at,-.0085,.0085)*above(p.x,-.012);
            base=mix(base,vec3(.022,.028,.042),strap);
            base=mix(base,vec3(.42,.45,.50),strap*above(abs(abs(p.z)-.095),.034)*band(p.x,.004,.036));
        }
        // Tongue, the edge of the shell, the padded collar and the welt above the sole.
        float across=abs(abs(p.z)-.095);
        base*=1.-.55*band(across,.020,.0235)*step(.0,p.x)*step(.062,p.y);
        base=mix(base,vec3(.020,.026,.040),above(p.y,.214)*(1.-above(p.y,.236)));
        base=mix(base,lime,band(p.y,.2085,.2125));
        base*=1.-.5*band(p.y,.0295,.0335);
        if(p.y<.028)base*=.75+.5*step(.5,fract(p.x*70.)); // tread of the sole
        rough=p.y<.030||p.y>.212?.75:.28;coat=p.y<.030||p.y>.212?.05:.6;
    } else if(part==2) {
        base=mix(vec3(.018,.022,.032),lime,band(dot(vec3(0.,p.y-1.435,abs(p.z)-.185),vec3(0.,-.766,.643)),.50,.545));
        vec4 knit=texture(noiseMap,vec2(p.x*5.+p.z*3.,p.y*7.));
        vec3 t1=normalize(cross(normal,vec3(.31,.83,.46)));normal=normalize(normal+t1*(knit.g-.5)*.35+cross(normal,t1)*(knit.b-.5)*.35);
        rough=.55;sheen=.2;
    } else if(part==3) {
        float z=abs(p.z),crown=p.y-1.66;
        base=mix(white,navy*1.2,above(z,.052)*(1.-above(z,.074)));
        base=mix(base,lime,1.-above(z,.022));
        base=mix(base,vec3(.02,.03,.05),above(1.588,p.y));
        // Strap of the goggles.
        base=mix(base,vec3(.015,.02,.03),band(crown+p.x*.05,-.030,.012)*step(p.x,.075));
        base=mix(base,lime,band(crown+p.x*.05,-.0115,-.0065)*step(p.x,.075));
        // Openings for the air beside the stripe.
        base=mix(base,vec3(.006),band(abs(z-.037),-.01,.0042)*band(fract((p.x+.11)*14.),.18,.62)*step(.085,crown)*band(p.x,-.075,.067));
        rough=.16;coat=1.;
        vec3 inside=vec3(.015);base=mix(base,inside,step(dot(vRestNormal,p-vec3(.012,1.655,0.)),0.));
    } else if(part==4) {
        float rim=max(abs(p.y-1.655)/.052,abs(p.z)/.092);
        base=mix(vec3(.010,.012,.020),vec3(.012),above(rim,.90));
        rough=above(rim,.90)>.5?.5:.045;coat=above(rim,.90)>.5?.2:2.;
    } else if(part==5) {
        base=mix(vec3(.55,.33,.23),vec3(.016,.022,.036),max(above(p.y,1.70),above(1.580,p.y)));
        base=mix(base,vec3(.40,.15,.12),band(p.y,1.590,1.600)*step(.09,p.x)*step(abs(p.z),.022));
        rough=.5;
    } else if(part==6) {
        if(vRestNormal.y>.5) {
            float f=(p.x+1.05)/2.42;
            base=texture(atlas,vec2(.5+clamp(f,.004,.996)*.5,.25+(.5+clamp(p.z/.112,-.48,.48))*.03125)).rgb;base*=base;
        } else if(vRestNormal.y<-.5) {
            base=mix(vec3(.03,.045,.08),lime*.9,band(p.x,.30,.95)*step(abs(p.z),.050));
            base*=1.-.6*band(abs(p.z),.0,.004);
        } else base=vec3(.55,.58,.62);
        rough=.22;coat=.8;
    } else if(vRegion.x>.5){base=vec3(.016,.018,.024);rough=.6;} // cords and rubber
    else {base=vRegion.y>.5?lime*.8:vec3(.32,.35,.40);rough=.30;coat=.6;}

    Light light=floodlights(vPosition,normal,view,max(rough,.07),vec3(part==0||part==2?.16:.06),false,.018);
    float nv=max(dot(normal,view),0.);
    vec3 fill=ambient(vPosition,normal)*open;
    // A television camera is exposed for the athlete: far shots at night lift the jumper from the dark forest.
    float exposed=1.+.85*smoothstep(14.,50.,distance(camera.xyz,vPosition))*(1.-sunColour.w);
    light.diffuse*=exposed;fill*=exposed;
    vec3 colour=base*(light.diffuse+fill);
    colour+=light.specular*(part==4?2.2:1.);
    colour+=sheen*pow(1.-nv,3.)*(light.diffuse*.16+fill*.45);
    if(coat>0.) {
        vec3 r=reflect(-view,normal);float fresnel=.04+.96*pow(1.-nv,5.);
        vec3 seen=surroundings(vPosition,r);
        // The lens is mirrored: violet to amber, like real goggles.
        vec3 tint=part==4?mix(vec3(.95,.52,.18),vec3(.35,.45,1.),smoothstep(.1,.9,nv+.35*normal.y)):vec3(1.);
        colour+=seen*tint*(part==4&&rough<.1?max(fresnel,.55):fresnel*min(coat,1.));
    }
    result=vec4(fogged(colour,vPosition),-distance(camera.xyz,vPosition));
    away=account(vPosition,colour,base*fill,vec3(0.));
}
