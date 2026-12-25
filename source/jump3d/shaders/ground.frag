in vec3 vPosition;in vec3 vNormal;in vec2 vUv;in float vOpen;in float vCanopy;flat in float vPrepared;
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;

float line(float at,float centre,float width) {float w=max(span(at),.01);return clamp((width*.5+w*.5-abs(at-centre))/w,0.,1.)*min(1.,width/w);}
float hash(vec2 p) {p=fract(p*vec2(.1031,.1030));p+=dot(p,p.yx+33.33);return fract((p.x+p.y)*p.x);}

uniform sampler2D trackMap; // traces of the earlier jumpers and of the people who prepared the hill
uniform vec4 trackArea;     // 1/width, 1/length
vec4 skiPath(float x) {
    float f=clamp((x-track.x)*track.y,0.,62.9999);
    int i=int(f);
    return mix(trackSide[i],trackSide[i+1],fract(f));
}
// Trough of the skis with the snow pushed out to its sides; tilt: slope of the walls.
float trackDepth(vec3 p,out float tilt) {
    tilt=0.;
    if(track.w<=track.x||p.x<track.x||p.x>track.w)return 0.;
    vec4 path=skiPath(p.x);
    float w=max(span(p.z),.004),across=p.z-path.x;
    float e=across-sign(across)*path.y,d=abs(e);
    float slide=smoothstep(.08,.72,abs(path.z));
    float shown=min(1.,.11/w)*smoothstep(0.,2.,p.x-track.x)*(1.-.91*slide);
    float wall=(smoothstep(.030,.055,d)-smoothstep(.055,.085,d))*1.1-(smoothstep(.085,.105,d)-smoothstep(.105,.16,d))*.55;
    tilt=-sign(e)*wall*shown*(1.-smoothstep(.02,.08,w));
    // A skier braking across the slope brushes a broad, shallow fan into the snow.
    float brush=1.-smoothstep(.15,.35+.86*abs(path.z),abs(across));
    return clamp((.05+w-d)/w,0.,1.)*shown*.66+brush*slide*(.12+.22*path.w);
}

uniform sampler2D coverMap; // what covers the land of a hill with a map: r road, g forest, b water
uniform vec4 coverArea;    // x and z of its corner, 1/length and 1/width; z=0: no map
uniform sampler2D photoMap; // the aerial photograph of the land near a hill
uniform vec4 photoU,photoV; // where a point falls on it: u=dot(photoU.xyz,(x,z,1)), v likewise; photoU.w=0: none
uniform vec4 torn; // strength of the blow at the landing, x where a fallen body begins its furrow and where that ends
// Where the skis struck the snow and where a fallen body ploughed it. x: pressed, y: dug out, z: crumbs thrown around, w: slope of the edges.
vec4 broken(vec3 p,float coarse,float fine) {
    if(torn.x<=0.||p.x<track.x-2.5||p.x>torn.z+1.||track.w<=track.x)return vec4(0.);
    float a=p.z-skiPath(p.x).x,s=p.x-track.x,w=max(span(p.z),.02),side=abs(a);
    if(side>2.6)return vec4(0.);
    float hit=torn.x*exp(-pow((s-.5)/(s<.5?.9:2.1),2.)),ragged=(coarse-.5)*.34+(fine-.5)*.20;
    float dent=hit*(1.-smoothstep(track.z+.02,track.z+.16+w,side+ragged)),crumbs=hit*(1.-smoothstep(.35,1.5,side));
    float run=smoothstep(torn.y,torn.y+3.,p.x)*(1.-smoothstep(torn.z-.3,torn.z+.3,p.x)),wide=.40+.5*(coarse-.3);
    float furrow=run*(1.-smoothstep(wide-.10-w,wide+.07+w,side+ragged*.6)),bank=run*exp(-pow((side+ragged*.6-wide-.10)/(.10+w),2.));
    crumbs=max(crumbs,run*(1.-smoothstep(wide,wide+.9,side))*.9);
    return vec4(max(dent*.8,furrow*.75),max(dent*.9,furrow*.62*(.6+.8*fine)),crumbs,sign(a)*(bank*.75-run*exp(-pow((side+ragged*.6-wide+.05)/(.07+w),2.))*.8));
}

// Summer mats: overlapping rows of green plastic strands, combed down the hill and kept wet.
vec3 matting(float d,float z,float half_,float near_,out float tilt) {
    float row=d/.28,id=floor(row),f=fract(row);
    float piece=hash(vec2(id,floor(z+hash(vec2(id,3.7))*2.)));
    float strands=texture(noiseMap,vec2(z*9.,d*.50+id*.37)).r,thin=texture(noiseMap,vec2(z*31.,d*1.3+id*.71)).r;
    // The root of a row hides under the one above, its ends lie on the next one.
    float depth=mix(1.,mix(.60,1.20,smoothstep(0.,.8,f))*(1.-.55*smoothstep(.94,1.,f)),near_);
    tilt=(f-.4)*.22*near_;
    float worn=texture(noiseMap,vec2(d*.021,z*.13)).r;
    vec3 colour=mix(vec3(.013,.062,.046),vec3(.034,.112,.078),worn*.7+.3*piece);
    colour*=depth*(.55+.55*strands+.45*mix(.5,thin,near_));
    // Short white rows in the middle, five metres apart, help the jumpers to judge their height.
    // They begin some way above the construction point and end just behind the hill size.
    float five=floor(d/5.+.5)*5.,marked=step(marks.x*.625,five)*step(five,marks.y+5.5)*step(abs(floor(five/.28)-id),.5);
    float side=max(span(z),.02),ragged=half_*.335+(piece-.5)*.10;
    float white=marked*clamp((ragged-abs(z))/side+.5,0.,1.)*mix(.75,1.,near_);
    return mix(colour,vec3(.50,.56,.53)*depth*(.7+.5*strands),white*.80);
}
// Spruces of a distant forest, drawn on its surface: each covers the ground behind it as a cone would for this eye.
// x brightness, y snow, z how much of this point they cover, w the shade of green.
vec4 distantTrees(vec3 p,vec3 n,vec3 view,float thick) {
    const float cell=6.6;
    float wide=max(length(dFdx(p.xz)),.05)*shift.z,shown=1.-smoothstep(1.6,4.2,wide);vec4 mean=vec4(.62,.17,.80,.5);
    if(shown<=0.)return mean;
    vec2 away_=-view.xz/max(length(view.xz),1e-3),aside=vec2(-away_.y,away_.x);
    float rise=max(view.y/max(length(view.xz),1e-3)-dot(n.xz,away_)/max(n.y,.2),.75); // how fast the sight comes down to the ground behind a tree
    float left=1.;vec3 sum=vec3(0.);
    for(int i=int(clamp(ceil((16./rise-4.)/8.6),0.,2.));i>=0&&left>.12;--i) { // from the nearest to the eye
        vec2 base=floor((p.xz-away_*(float(i)*8.6+1.))/cell-.5);
        for(int k=0;k<4;++k) {
            vec2 at=base+vec2(k&1,k>>1);float own=hash(at+19.7);
            if(fract(own*17.3)>thick*1.15)continue;
            float other=fract(own*91.7);
            vec2 d=p.xz-(at+.5+(vec2(own,other)-.5)*.95)*cell;
            float tall=10.5+6.*own,up=dot(d,away_)*rise/tall,side=dot(d,aside);
            if(up<-.12||up>1.)continue;
            float half_=(1.75+.9*other)*(1.-max(up,0.))*(.82+.36*fract(up*(5.+4.*own)+other)); // whorls
            float cover=clamp((half_-abs(side))/wide+.5,0.,1.)*left;
            if(cover<=0.)continue;
            float lit=side/max(half_,.2)*dot(aside,sunDirection.xz)*sunDirection.w;
            sum+=cover*vec3((.30+.72*max(up,0.))*(.75+.5*other)*(1.+.45*lit),smoothstep(.15,.9,up+.5*fract(up*(5.+4.*own)+other)-.25)*(.22+.40*own),other);left-=cover;
        }
    }
    float all=1.-left;vec4 seen=all>.001?vec4(sum/all,0.).xyzw:vec4(0.);
    return mix(mean,vec4(seen.xy,all,seen.z),shown);
}
void main() {
    way=vec2(0.);
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);
    float far=distance(camera.xyz,vPosition);
    bool prepared=vPrepared>.5;castShadows(vPosition,normal,.012);
    // Relief of the snow: wide drifts, wind ripples and grains.
    vec4 wide=texture(noiseMap,vPosition.xz*.031),fine=texture(noiseMap,vPosition.xz*.37+wide.rg*.04);
    // Far away the eye takes in many copies of that picture at once: there two wider, turned ones take its place.
    float distant=prepared?0.:smoothstep(90.,300.,far);
    if(distant>0.)wide=mix(wide,texture(noiseMap,mat2(.79,.61,-.61,.79)*vPosition.xz*.0113)*.5+texture(noiseMap,mat2(.37,-.93,.93,.37)*vPosition.xz*.0037)*.5,distant);
    // Where snow lies: everywhere on a hill in snow, beside it as much as chosen.
    float beside=abs(vPosition.z)-halfWidthAt(vPosition.x),mats=0.,snowy=1.;
    if(prepared){snowy=1.-nature.y;mats=nature.y*(1.-smoothstep(matsEnd()-.2,matsEnd()+.2,vPosition.x));}
    else {
        // The edge of a patch is as soft as one point of the picture, so that far away it does not break into steps.
        float place=snowPlace(smoothstep(.24,.76,wide.r*.30+fine.r*.12+texture(noiseMap,vPosition.xz*.0087).r*.58),vPosition,normal),edge=max(.035,fwidth(place)*1.5);
        snowy=nature.x>.9999?1.:nature.x<.0001?0.:smoothstep(-edge,edge,nature.x*1.15-.075-place);
        snowy=max(snowy,(1.-nature.y)*(1.-smoothstep(1.2,4.2,beside+(wide.r-.5)*5.))*step(0.,vPosition.x)*step(vPosition.x,hillEnds.y+4.));
    }
    vec4 cover=vec4(0.);float road=0.,canopy=vCanopy;
    if(!prepared&&coverArea.z>0.) {
        vec2 on=(vPosition.xz-coverArea.xy)*coverArea.zw;cover=texture(coverMap,on);
        // The far slopes lie outside that map: their woods come with the surface and get natural edges.
        float mapped=smoothstep(.01,.05,min(min(on.x,on.y),min(1.-on.x,1.-on.y)));
        if(mapped<1.) {
            float ragged=texture(noiseMap,vPosition.xz*.0062).g*.4+texture(noiseMap,mat2(.91,.42,-.42,.91)*vPosition.xz*.0173).r*.3+wide.g*.3;
            canopy=mix(smoothstep(.34,.60,vCanopy+(ragged-.5)*.5),vCanopy,mapped);cover=mix(vec4(0.,canopy,0.,0.),cover,mapped);
        }
        // Roads are ploughed down to the asphalt or packed, streams stay open.
        road=smoothstep(.22,.55,cover.r+(fine.r-.5)*.25)*(1.-canopy);
        snowy*=(1.-.78*road*mix(.40,1.,smoothstep(.75,.95,cover.r)))*(1.-cover.b*(nature.x>.6?.45:1.)*(1.-canopy)); // asphalt is cleared, the rest packed
    }
    vec2 footprint=max(abs(dFdx(vPosition.xz)),abs(dFdy(vPosition.xz)))*shift.z;float grainy=max(footprint.x,footprint.y);
    vec2 slope=(wide.gb-.5)*(prepared?.12:.36)+(fine.gb-.5)*(prepared?.16:.28);
    if(!prepared&&snowy>0.) {
        // Wind carves long ridges into the snow that nobody treads.
        vec2 blown=mat2(.94,.34,-.34,.94)*vPosition.xz;slope+=(texture(noiseMap,blown*vec2(.055,.21)+wide.rg*.05).gb-.5)*.34*(1.-.85*distant);
    }
    float rake=0.,pressed=0.,sunken=0.,crumbs=0.,ice=0.;
    if(prepared&&snowy>0.) {
        vec4 worn=texture(trackMap,vec2(vUv.y*trackArea.x+.5,vUv.x*trackArea.y));
        // Some tracks remain even just after grooming. Repeated passages pack the
        // main corridor and leave narrower blue shadows in the ruts.
        float traffic=mix(.22,1.,smoothstep(0.,1.,torn.w));
        slope+=(worn.gr*2.-1.)*vec2(.75,1.)*snowy*traffic;
        pressed=worn.b*snowy*traffic;sunken=worn.a*snowy*traffic;
        vec4 b=broken(vPosition,wide.r,fine.r);pressed=max(pressed,b.x*snowy);sunken=max(sunken,b.y*snowy);crumbs=b.z;slope.y+=b.w*snowy;
        // Ice where the skis and the wind have polished the snow, and soft places between.
        ice=smoothstep(.52,.70,texture(noiseMap,mat2(.81,.59,-.59,.81)*vPosition.xz*vec2(.029,.071)).r*.70+wide.b*.30)*snowy*(1.-crumbs);
    }
    // Snow broken by skis and frozen again: lumps of every size with flat snow between them.
    float lumps=0.,hollow=0.;
    float shownLumps=snowy*(1.-smoothstep(.022,.085,grainy))*(1.-.5*nature.w);
    if(shownLumps>0.) {
        float many=prepared?.30+.55*smoothstep(.40,.64,wide.r)+.45*smoothstep(.04,.5,pressed*.6+sunken)+.55*crumbs-.35*ice:.12+.35*smoothstep(.50,.70,wide.r);
        // Two turned layers, so that the pattern never repeats in sight.
        vec4 big=texture(noiseMap,mat2(.87,.49,-.49,.87)*vPosition.xz*.57+wide.rg*.9),other=texture(noiseMap,mat2(.42,-.91,.91,.42)*vPosition.xz*.171+wide.gb*.7);
        float h=big.r*.44+other.r*.56,from=.665-.20*many,at=clamp((h-from)/.11,0.,1.),edge=at*(1.-at)*46.;
        lumps=at*at*(3.-2.*at);slope-=(mat2(.87,-.49,.49,.87)*(big.gb*2.-1.)*.72+mat2(.42,.91,-.91,.42)*(other.gb*2.-1.)*.20)*edge*.23*shownLumps;
        hollow=(1.-lumps)*smoothstep(from-.18,from,h);
#if DETAIL>0
        float crumbly=snowy*(1.-smoothstep(.010,.035,grainy));
        if(crumbly>0.) {
            vec4 small=texture(noiseMap,mat2(.96,.28,-.28,.96)*vPosition.zx*1.31+fine.rg*.30+other.gb*.35);float f2=.66-.20*many-.10*lumps+(big.r-.5)*.34,a2=clamp((small.r-f2)/.15,0.,1.);
            slope-=(small.bg*2.-1.)*a2*(1.-a2)*40.*.13*crumbly;hollow=max(hollow,(1.-a2)*smoothstep(f2-.2,f2,small.r)*.7*crumbly);
            slope+=(texture(noiseMap,vPosition.xz*6.3).gb-.5)*.22*crumbly;
        }
#endif
    }
    if(prepared) {
        // Fine grooves left by the preparation, running across the hill.
        // They break off where skis have crossed them.
        float at=vUv.x*27.+fine.r*2.6+wide.r*5.,broken=texture(noiseMap,vec2(vUv.x*.34,vUv.y*.085)).r,keep=1.-smoothstep(.07,.20,span(vUv.x));
        float strong=keep*snowy*smoothstep(.36,.62,broken)*(1.-.7*pressed)*(1.-.6*lumps);
        rake=sin(at)*strong;slope.x+=(cos(at)+.45*cos(at*2.+.6))*.15*strong;
        slope.x+=(texture(noiseMap,vec2(vUv.x*.21,vUv.y*.012)).g-.5)*.16;
    }
    float walls=0.,grooveDepth=prepared?trackDepth(vPosition,walls)*snowy*(1.-smoothstep(torn.y-1.,torn.y+3.,vPosition.x)*step(.001,torn.x)):0.;
    slope.y+=walls*snowy;
    normal=normalize(normal+vec3(slope.x,0.,slope.y));

    vec3 albedo=vec3(.84,.87,.905)*(.90+.15*fine.r+.03*rake);
    // Old snow: dust of the forest and of the salt, ice where it was polished.
    float stained=smoothstep(.46,.74,texture(noiseMap,vPosition.xz*.083+wide.rg*.11).r*.62+fine.b*.38)*snowy*(1.-.8*distant);albedo*=1.-vec3(.10,.095,.085)*stained;
    if(!prepared)albedo*=.84+.24*wide.r;
    else if(snowy>0.) {
        // Bands pressed across the hill and narrow tracks of earlier jumpers along it.
        float bands=texture(noiseMap,vec2(vUv.x*.145,vUv.y*.006)).r*.6+texture(noiseMap,vec2(vUv.x*.43,vUv.y*.011+.5)).r*.4;
        albedo*=(.80+.33*bands)*(1.-vec3(.105,.070,.038)*ice);
        albedo*=1.-vec3(.135,.095,.055)*pressed-sunken*.10; // pressed snow is bluer
    }
    if(snowy<.999) {
        // Grass, or the summer mats down to the end of the transition curve.
        float blades=texture(noiseMap,vPosition.xz*2.9).r,tufts=texture(noiseMap,mat2(.80,.60,-.60,.80)*vPosition.xz*.71).r*.55+texture(noiseMap,mat2(.28,.96,-.96,.28)*vPosition.xz*.163).r*.45;
        vec3 bare=meadow()*(.50+.55*blades+.45*tufts)*(.72+.56*wide.r);
        if(prepared)bare=mix(meadow(),vec3(.060,.135,.030),.55)*(.62+.42*blades+.34*tufts)*(.90+.20*step(0.,sin(vPosition.x*1.05)));
        else bare=mix(bare,vec3(.070,.058,.030)*(.6+.8*fine.r),smoothstep(.60,.72,tufts*.5+wide.a*.1+fine.r*.5)*.55);
        slope+=(vec2(texture(noiseMap,vPosition.xz*1.7).gb)-.5)*.55*(1.-snowy)*(1.-mats);
        if(mats>0.) {
            float tilt;float near_=1.-smoothstep(.07,.30,span(vUv.x));
            bare=mix(bare,matting(vUv.x,vUv.y,halfWidthAt(vPosition.x),near_,tilt),mats);slope.x+=tilt*mats;
            slope.y+=(texture(noiseMap,vec2(vUv.y*9.,vUv.x*.5)).g-.5)*.5*near_*mats;
        }
        if(coverArea.z>0.) {
            // Needles and moss under the trees, asphalt and gravel on the roads, dark water in the streams.
            bare=mix(bare,vec3(.030,.031,.017)*(.6+.8*fine.r),cover.g*.80);
            vec3 surface=mix(vec3(.115,.102,.083),vec3(.052,.054,.058),smoothstep(.62,.90,cover.r))*(.78+.36*fine.r+.12*wide.r);
            bare=mix(bare,surface,road);bare=mix(bare,vec3(.010,.017,.019),cover.b*(1.-canopy));
        }
        if(photoU.w>0.&&!prepared) {
            // The aerial photograph gives every meadow, field, path and patch of gravel near the hill its own colour.
            vec2 at=vec2(dot(photoU.xyz,vec3(vPosition.xz,1.)),dot(photoV.xyz,vec3(vPosition.xz,1.)));
            float inside=smoothstep(0.,.06,min(min(at.x,at.y),min(1.-at.x,1.-at.y)));
            if(inside>0.) {
                vec3 seen=pow(texture(photoMap,at).rgb,vec3(2.2));
                float bright=max(dot(seen,vec3(.2126,.7152,.0722)),1e-4),green=max(smoothstep(.02,.18,(seen.g-max(seen.r,seen.b))/bright),smoothstep(.075,.035,bright)); // dark: crowns of the woods
                green=max(green,smoothstep(.16,.42,(max(seen.r,seen.g)-seen.b)/bright)*(1.-road));green=max(green,.6*(1.-road)*(1.-smoothstep(.24,.36,bright))); // pale and brown: taken before the spring
                // Grass and fields keep the colour of the game and of its season; the photograph tells only how
                // bright they are, field by field. Roads, gravel and car parks take its colour, which is shown bright
                // for the eye: held down to that of concrete, without the blue of the sky in the shade.
                vec3 grass=meadow()*1.15*pow(bright/.16,.65);
                seen.b=min(seen.b,max(seen.r,seen.g)*1.02);
                vec3 other=mix(vec3(bright),seen,.40)*(.105*(1.-exp(-bright/.105))/bright);
                seen=mix(other,grass,green)*(.80+.40*(blades*.45+tufts*.55));
                bare=mix(bare,seen,inside*(1.-.75*cover.g)*(1.-mats));
            }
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
        // On the mats only their ends are painted, beside the jumpers' way.
        float across=inside*mix(1.,smoothstep(half_*.66,half_*.67,edge),nature.y);
        albedo=mix(albedo,red,max(line(d,marks.x,.42),line(d,marks.y,.42))*across*.95);
        albedo=mix(albedo,vec3(.72,.76,.74),line(vPosition.x,fallLine(),.34)*inside*mats*.9);
        // Needles and the shade under the twigs of the fall line.
        float fallen=texture(noiseMap,vPosition.xz*vec2(2.1,1.3)).r;
        albedo=mix(albedo,vec3(.040,.085,.048),line(vPosition.x+(fallen-.5)*.22,fallLine(),.17)*inside*snowy*smoothstep(.30,.58,fallen)*.78);
        if(hillEnds.w>0.)albedo=mix(albedo,mix(vec3(.036,.041,.056),vec3(.86,.43,.03),nature.y),line(d,hillEnds.w,.40)*inside*.95); // distance needed to advance
        if(marks.w>0.) { // projected line: distance needed for the lead
            float beat=line(d,marks.w,.30)*inside,halo=exp(-pow((d-marks.w)/.65,2.))*inside;
            albedo=mix(albedo,vec3(.04,.62,.16),beat);glow+=vec3(.10,1.,.28)*(beat*.75+halo*.10)*mix(1.25,1.,sunColour.w);
        }
        albedo*=1.-vec3(.30,.25,.18)*grooveDepth;
    }
    // Snow dust carried by the wind just above the surface.
    vec4 blow=windAt(vPosition.x);float strength=blow.w;
    vec2 direction=normalize(blow.xz+vec2(1e-4)),across=vec2(-direction.y,direction.x);
    vec2 stream=vec2(dot(vPosition.xz,direction)*.055-hillEnds.z*.16,dot(vPosition.xz,across)*.42);
    float dust=0.;
    if(strength>.6&&nature.w<.5&&snowy>0.)dust=texture(noiseMap,stream+fine.rg*.02).r*texture(noiseMap,stream*vec2(2.3,1.7)+.37).r;
    dust=smoothstep(.22,.55,dust)*smoothstep(.6,4.5,strength)*exp(-far*.006)*snowy*(1.-nature.w);
    float ropes=0.,bare=0.;
    if(weather.x>0.&&snowy>0.) {
        // Snow runs over the ground in long ropes that meander, join and tear, gust after gust.
        vec2 to=storm.yz,aside=vec2(-to.y,to.x);float along=dot(vPosition.xz,to),beside_=dot(vPosition.xz,aside),run=hillEnds.z;
        beside_+=(texture(noiseMap,vec2(along*.013-run*.0125,beside_*.011)).r-.5)*5.;
        float thin=texture(noiseMap,vec2(along*.030-run*.05,beside_*.31)).r*.58+texture(noiseMap,vec2(along*.085-run*.12,beside_*.93+.3)).r*.42;
        float lee=texture(noiseMap,vec2((along+.35)*.030-run*.05,(beside_+.12)*.31)).r;
        float gusts=smoothstep(.36,.62,texture(noiseMap,vec2(along*.0071-run*.0125,beside_*.0093+.6)).r);
        bare=weather.x*snowy*exp(-far*.004)*(.55+.45*gusts)*smoothstep(.66,.40,thin);
        ropes=weather.x*smoothstep(.40,.60,thin+.06*gusts)*(.34+.66*gusts)*snowy*smoothstep(.02,.18,max(dot(view,normal),.02))*exp(-far*.0035);
        slope=vec2(lee-thin)*ropes*3.;normal=normalize(normal+vec3(to.x*slope.x,0.,to.y*slope.x));
    }

    float open=vOpen*bodyOcclusion(vPosition,normal)*(1.-.45*sunken-.35*grooveDepth);
    float wet=max(mats*.75,nature.w*.6*(1.-snowy));
    if(coverArea.z>0.) {
        wet=max(wet,cover.b*.95*(1.-snowy)*(1.-canopy));
        albedo*=1.-.16*cover.g*snowy; // needles and bark on the snow of the forest
        if(canopy>.01) {
            // Crowns of a distant forest, with snow caught on them in the winter.
            // The shade and the lower branches between the trees that stand on it.
            float leaf=leafy(texture(noiseMap,vPosition.xz*.0046).r*.5+.25*wide.r+.12,vPosition.y);vec4 grove=distantTrees(vPosition,normalize(vNormal),view,vCanopy);
            vec3 wood=crownColour(leaf,grove.w)*mix(.20+.12*fine.r,grove.x,grove.z);
            wood=mix(wood,vec3(.60,.64,.70),nature.x*mix(.16,grove.y,grove.z));
            canopy=mix(canopy,max(canopy,smoothstep(0.,.35,canopy)),grove.z); // the edge of a forest is made of whole trees
            albedo=mix(albedo,wood,canopy);
            open*=1.-.40*canopy;wet*=1.-canopy;snowy*=1.-.85*canopy;
        }
    }
    // Each square of the snow as big as a pixel hides one crystal.
    float shine=snowy*(1.-smoothstep(.022,.085,grainy))*(1.-.6*nature.w);
    if(shine>0.) {
        float size=exp2(ceil(log2(max(grainy*.62,.0022))));vec2 cell=floor(vPosition.xz/size),other=floor(vPosition.xz/size*.71+.3);
        facet=normalize(vec3(hash(cell+7.1)-.5,.40,hash(cell+3.7)-.5));finer=normalize(vec3(hash(other+1.9)-.5,.44,hash(other+6.3)-.5));
        float seen=.35+.65*hash(cell+8.8);facetShare=shine*step(.45,hash(cell))*3.4*seen;finerShare=shine*step(.72,hash(other+4.4))*4.2*seen;
    }
    float packedSnow=clamp(sunken*.65+pressed*.55,0.,1.);
    albedo*=vec3(1.)-packedSnow*vec3(.068,.042,.016);
    facetShare*=1.-.44*packedSnow;
    finerShare*=1.-.52*packedSnow;
    Light light=floodlights(vPosition,normal,view,mix(mix(mix(.55,.34,wet),.42-.10*wet,pressed),.27,ice*.8),mix(vec3(.08),vec3(.15,.21,.34),snowy),true);
    // The hollows between the lumps show in the sun and under the lamps; in the even light of the shade snow has hardly any marks.
    float hollows=hollow*shownLumps*mix(.22,1.,clamp(light.diffuse.g*2.5,0.,1.));albedo*=1.-vec3(.13,.10,.06)*hollows;
    vec3 fill=ambient(vPosition,normal)*open*(1.-.20*hollows);
    vec3 colour=albedo*(light.diffuse+fill)*(1.-dust*.35)+light.specular*mix(mix(.12,.80,wet),.55,snowy)+dust*.33*(light.diffuse+fill);
    if(bare>0.)colour=mix(colour*(1.-bare*mix(vec3(.30,.25,.19),vec3(.62,.55,.44),clamp(sunDirection.w,0.,1.))),vec3(.93,.94,.96)*(light.diffuse*.86+fill*1.15),min(.92,ropes)); // polished by the wind between the ropes
    if(wet>0.){float grazing=pow(1.-max(dot(normal,view),0.),4.);colour+=surroundings(vPosition,reflect(-view,normal))*grazing*.16*wet;}
    // Light leaking through the snow keeps shadows blue instead of black.
    colour+=vec3(.018,.032,.054)*light.diffuse*(1.-clamp(light.diffuse.g,0.,1.))*albedo*snowy;
    colour+=min(light.glint*(2.4+3.4*weather.y)*(1.-ropes),vec3(9.)); // a crystal flashes in some of the joined pictures only
    // Against a low sun the snow glows.
    colour+=light.sun*albedo*pow(max(dot(-view,sunDirection.xyz),0.),5.)*.55*snowy;
    if(coverArea.z>0.)colour+=albedo*vec3(1.,.64,.34)*cover.a*smoothstep(.05,.8,sunColour.w)*.80; // pools of the street lamps in the evening
    result=vec4(fogged(colour+glow,vPosition),far);
    away=account(vPosition,colour+glow,albedo*fill,albedo*light.sun);
}
