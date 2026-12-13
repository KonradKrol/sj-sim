in vec3 vPosition;in vec3 vNormal;in vec2 vUv;in float vOpen;flat in float vPrepared;
layout(location=0) out vec4 result;layout(location=1) out float away;

float line(float at,float centre,float width) {float w=max(fwidth(at),.01);return clamp((width*.5+w*.5-abs(at-centre))/w,0.,1.)*min(1.,width/w);}
float hash(vec2 p) {p=fract(p*vec2(.1031,.1030));p+=dot(p,p.yx+33.33);return fract((p.x+p.y)*p.x);}

float trackDepth(vec3 p) {
    if(track.w<=track.x||p.x<track.x||p.x>track.w)return 0.;
    float f=clamp((p.x-track.x)*track.y,0.,14.999);int i=int(f);
    float a=trackSide[i/4][i%4],b=trackSide[(i+1)/4][(i+1)%4],z=mix(a,b,f-float(i));
    float w=max(fwidth(p.z),.004);
    float d=min(abs(p.z-z-track.z),abs(p.z-z+track.z));
    return (clamp((.062+w-d)/w,0.,1.)*min(1.,.12/w))*smoothstep(0.,1.5,p.x-track.x); // the skis come down on the snow gradually
}

// Summer mats: overlapping rows of green plastic strands, combed down the hill and kept wet.
vec3 matting(float d,float z,float near_,out float tilt) {
    float row=d/.28,id=floor(row),f=fract(row);
    float piece=hash(vec2(id,floor(z+hash(vec2(id,3.7))*2.)));
    float strands=texture(noiseMap,vec2(z*9.,d*.50+id*.37)).r,thin=texture(noiseMap,vec2(z*31.,d*1.3+id*.71)).r;
    // The root of a row hides under the one above, its ends lie on the next one.
    float depth=mix(1.,mix(.60,1.20,smoothstep(0.,.8,f))*(1.-.55*smoothstep(.94,1.,f)),near_);
    tilt=(f-.4)*.22*near_;
    float worn=texture(noiseMap,vec2(d*.021,z*.13)).r;
    vec3 colour=mix(vec3(.013,.062,.046),vec3(.034,.112,.078),worn*.7+.3*piece);
    colour*=depth*(.55+.55*strands+.45*mix(.5,thin,near_));
    // A white row every few metres helps the jumpers to judge their height.
    float white=step(mod(id,18.),.5)*mix(.55,1.,near_);
    return mix(colour,vec3(.50,.56,.53)*depth*(.7+.5*strands),white*.80);
}
void main() {
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);
    float far=distance(camera.xyz,vPosition);
    bool prepared=vPrepared>.5;
    // Relief of the snow: wide drifts, wind ripples and grains.
    vec4 wide=texture(noiseMap,vPosition.xz*.031),fine=texture(noiseMap,vPosition.xz*.37+wide.rg*.04);
    // Where snow lies: everywhere on a hill in snow, beside it as much as chosen.
    float beside=abs(vPosition.z)-halfWidthAt(vPosition.x),mats=0.,snowy=1.;
    if(prepared){snowy=1.-nature.y;mats=nature.y*(1.-smoothstep(hillEnds.x+1.,hillEnds.x+1.6,vPosition.x));}
    else {
        snowy=nature.x>.9999?1.:nature.x<.0001?0.:snowLies(smoothstep(.24,.76,wide.r*.50+fine.r*.18+texture(noiseMap,vPosition.xz*.0087).r*.32));
        snowy=max(snowy,(1.-nature.y)*(1.-smoothstep(1.2,4.2,beside+(wide.r-.5)*5.))*step(0.,vPosition.x)*step(vPosition.x,hillEnds.y+4.));
    }
    vec2 slope=(wide.gb-.5)*(prepared?.035:.30)+(fine.gb-.5)*(prepared?.09:.22);
    float rake=0.;
    if(prepared) {
        // Fine grooves left by the preparation, running across the hill.
        float groove=sin(vUv.x*38.+fine.r*1.6),keep=1.-smoothstep(.05,.14,fwidth(vUv.x));
        rake=groove*keep;keep*=snowy;slope.x+=cos(vUv.x*38.+fine.r*1.6)*.055*keep;
        slope.x+=(texture(noiseMap,vec2(vUv.x*.21,vUv.y*.012)).g-.5)*.12;
    }
    float grooveDepth=prepared?trackDepth(vPosition)*snowy:0.;
    slope.y+=grooveDepth*.10*sin(vPosition.z*90.);
    normal=normalize(normal+vec3(slope.x,0.,slope.y));

    vec3 albedo=vec3(.86,.90,.96)*(.93+.10*fine.r+.02*rake);
    if(!prepared)albedo*=.90+.14*wide.r;
    else if(snowy>0.) {
        // Bands pressed across the hill and narrow tracks of earlier jumpers along it.
        float bands=texture(noiseMap,vec2(vUv.x*.145,vUv.y*.006)).r*.6+texture(noiseMap,vec2(vUv.x*.43,vUv.y*.011+.5)).r*.4;
        albedo*=.885+.20*bands;
        float used=smoothstep(marks.x*.62,marks.x*.80,vUv.x)*smoothstep(3.9,1.6,abs(vUv.y-.25)),thin=1.-smoothstep(.03,.12,fwidth(vUv.y));
        float lines=texture(noiseMap,vec2(vUv.x*.0045,vUv.y*.62)).r*texture(noiseMap,vec2(vUv.x*.011+.3,vUv.y*1.13)).r;
        float cut=smoothstep(.30,.42,lines)*used;used*=snowy;
        albedo*=1.-cut*.085;slope.y+=(texture(noiseMap,vec2(vUv.x*.0045,vUv.y*.62)).b-.5)*.22*used*thin;
    }
    if(snowy<.999) {
        // Grass, or the summer mats down to the end of the transition curve.
        float blades=texture(noiseMap,vPosition.xz*2.9).r,tufts=texture(noiseMap,mat2(.80,.60,-.60,.80)*vPosition.xz*.71).r*.55+texture(noiseMap,mat2(.28,.96,-.96,.28)*vPosition.xz*.163).r*.45;
        vec3 bare=meadow()*(.50+.55*blades+.45*tufts)*(.72+.56*wide.r);
        if(prepared)bare=mix(meadow(),vec3(.060,.135,.030),.55)*(.62+.42*blades+.34*tufts)*(.90+.20*step(0.,sin(vPosition.x*1.05)));
        else bare=mix(bare,vec3(.070,.058,.030)*(.6+.8*fine.r),smoothstep(.60,.72,tufts*.5+wide.a*.1+fine.r*.5)*.55);
        slope+=(vec2(texture(noiseMap,vPosition.xz*1.7).gb)-.5)*.55*(1.-snowy)*(1.-mats);
        if(mats>0.) {
            float tilt;float near_=1.-smoothstep(.07,.30,fwidth(vUv.x));
            bare=mix(bare,matting(vUv.x,vUv.y,near_,tilt),mats);slope.x+=tilt*mats;
            slope.y+=(texture(noiseMap,vec2(vUv.y*9.,vUv.x*.5)).g-.5)*.5*near_*mats;
        }
        bare*=1.-.30*nature.w*(1.-mats);
        albedo=mix(bare,albedo,snowy);normal=normalize(normalize(vNormal)+vec3(slope.x,0.,slope.y));
    }
    vec3 glow=vec3(0.);
    float half_=halfWidthAt(vPosition.x),edge=abs(vUv.y);
    if(prepared) {
        float d=vUv.x;
        float inside=1.-smoothstep(half_-.45,half_-.40,edge);
        // Side lines required by the rules: blue from P to K, red from K to the hill size.
        float side=line(edge,half_-.75,.28);
        vec3 blue=vec3(.035,.13,.50),red=vec3(.62,.035,.06);
        float first=step(marks.z,d)*step(d,marks.x),second=step(marks.x,d)*step(d,marks.y);
        albedo=mix(albedo,blue,side*first*.92);albedo=mix(albedo,red,side*second*.92);
        // Spruce twigs laid across every ten metres give the jumpers a sense of height.
        float ten=abs(fract(d*.1+.5)-.5)*10.;
        float twig=(1.-smoothstep(.02,.16,ten+.10*(fine.r-.5)))*smoothstep(.40,.56,texture(noiseMap,vPosition.xz*vec2(5.3,3.1)).r)*step(18.,d)*step(d,marks.y+6.);
        twig*=smoothstep(half_*.40,half_*.44,edge)*step(edge,half_-1.1)*snowy;
        albedo=mix(albedo,vec3(.030,.075,.045),twig*.85);
        // The construction point and the hill size: red lines across the whole landing area.
        albedo=mix(albedo,red,max(line(d,marks.x,.42),line(d,marks.y,.42))*inside*.95);
        if(hillEnds.w>0.)albedo=mix(albedo,mix(vec3(.036,.041,.056),vec3(.80),nature.y),line(d,hillEnds.w,.40)*inside*.95); // distance needed to advance
        if(marks.w>0.) { // projected line: distance needed for the lead
            float beat=line(d,marks.w,.30)*inside,halo=exp(-pow((d-marks.w)/.65,2.))*inside;
            albedo=mix(albedo,vec3(.04,.62,.16),beat);glow+=vec3(.10,1.,.28)*(beat*.75+halo*.10)*mix(1.25,1.,sunColour.w);
        }
        albedo*=1.-grooveDepth*.30;
    }
    // Snow dust carried by the wind just above the surface.
    vec4 blow=windAt(vPosition.x);float strength=blow.w;
    vec2 direction=normalize(blow.xz+vec2(1e-4)),across=vec2(-direction.y,direction.x);
    vec2 stream=vec2(dot(vPosition.xz,direction)*.055-hillEnds.z*.16,dot(vPosition.xz,across)*.42);
    float dust=0.;
    if(strength>.6&&nature.w<.5&&snowy>0.)dust=texture(noiseMap,stream+fine.rg*.02).r*texture(noiseMap,stream*vec2(2.3,1.7)+.37).r;
    dust=smoothstep(.22,.55,dust)*smoothstep(.6,4.5,strength)*exp(-far*.006)*snowy*(1.-nature.w);

    float open=vOpen*bodyOcclusion(vPosition,normal);
    float wet=max(mats*.75,nature.w*.6*(1.-snowy));
    Light light=floodlights(vPosition,normal,view,mix(.55,.34,wet),mix(.08,.22,snowy),true,.012);
    vec3 fill=ambient(vPosition,normal)*open;
    vec3 colour=albedo*(light.diffuse+fill)*(1.-dust*.35)+light.specular*mix(mix(.12,.80,wet),.55,snowy)+dust*.33*(light.diffuse+fill);
    if(wet>0.){float grazing=pow(1.-max(dot(normal,view),0.),4.);colour+=surroundings(vPosition,reflect(-view,normal))*grazing*.16*wet;}
    // Light leaking through the snow keeps shadows blue instead of black.
    colour+=vec3(.020,.045,.090)*light.diffuse*(1.-clamp(light.diffuse.g,0.,1.))*albedo*snowy;
    // Single crystals flashing as the view moves.
    float reach=1.-smoothstep(5.,26.,far);
    if(reach>0.&&snowy>.5) {
        vec2 cell=floor(vPosition.xz*150.);float pick=hash(cell);
        vec3 facet=normalize(vec3(hash(cell+7.1)-.5,.55,hash(cell+3.7)-.5));
        float flash=pow(max(0.,dot(reflect(-view,facet),normalize(vec3(sin(pick*6.28),1.1,cos(pick*6.28))))),90.);
        colour+=min(vec3(2.2),light.diffuse*flash*step(.80,pick)*reach*5.);
    }
    result=vec4(fogged(colour+glow,vPosition),far);
    away=farness(far);
}
