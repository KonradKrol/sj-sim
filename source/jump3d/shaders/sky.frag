in vec2 uv;layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;
float hash(vec2 p) {p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
uniform sampler2D panorama;
uniform bool stylePortrait;
uniform vec4 panoramaRange; // lowest and highest tangent, z: how much of the sky is one grey layer
uniform sampler2D panoramaSun;uniform float panoramaShaded; // with a map: which slopes the real ridges hide from the sun
vec4 mountains(vec3 d) {
    float rise=d.y/max(1e-3,length(d.xz)),v=(rise-panoramaRange.x)/(panoramaRange.y-panoramaRange.x);
    if(v>=1.)return vec4(0.);
    vec2 at=vec2(atan(d.z,d.x)/(2.*PI),max(v,.002));at.x-=floor(at.x);
    vec4 t=textureLod(panorama,at,0.);
    // The crest runs smoothly between the points of the picture: each of nine around is sky or mountain.
    ivec2 size=textureSize(panorama,0);vec2 q=at*vec2(size),f=fract(q);ivec2 o=ivec2(floor(q));float shown=0.,far=0.;
    vec2 w[3];w[0]=.5*(1.-f)*(1.-f);w[2]=.5*f*f;w[1]=1.-w[0]-w[2];
    for(int y=0;y<3;++y)for(int x=0;x<3;++x) {
        float b=texelFetch(panorama,ivec2((o.x+x-1+size.x)%size.x,clamp(o.y+y-1,0,size.y-1)),0).b;
        if(b>.06){float k=w[x].x*w[y].y;shown+=k;far+=k*b;}
    }
    if(shown<.2)return vec4(0.);
    far=clamp((far/shown-.118)/.882,0.,1.);shown=smoothstep(.28,.72,shown);
    vec3 n;n.xz=t.rg*2.-1.;n.y=sqrt(max(.02,1.-dot(n.xz,n.xz)));
    vec4 fine=texture(noiseMap,vec2(at.x*61.,v*9.));
    n=normalize(n+vec3(fine.g-.5,0.,fine.b-.5)*.35);
    float rock=smoothstep(.74,.60,n.y+(fine.r-.5)*.20);
    // Below the snow line the slopes are green, or brown before and after the winter.
    float line=mix(nature.z<.5?.62:nature.z<1.5?.55:nature.z<2.5?1.12:.74,-.25,nature.x),high=smoothstep(-.07,.07,v+(fine.r-.5)*.30+(1.-n.y)*-.15-line);
    vec3 base=mix(mix(meadow()*.85,vec3(.86,.90,.96),high),vec3(.115,.115,.130),rock);
    vec3 wood;
    // Single crowns on the slopes that are near enough, then only the patches of leaves and needles.
    vec4 grove=texture(noiseMap,vec2(at.x*23.,v*3.1)),single=texture(noiseMap,vec2(at.x*173.+v*11.,v*29.-at.x*37.))*.5+texture(noiseMap,vec2(at.x*71.-v*19.,v*17.+at.x*59.))*.5;
    wood=crownColour(leafy(grove.r*.6+fine.r*.4,camera.y+rise*far*9500.),grove.b)*mix(1.,.40+1.2*single.r,1.-.6*smoothstep(.1,.6,far))*(.72+.56*fine.r);
    base=mix(base,mix(wood,mix(wood,vec3(.45,.49,.55),.28*smoothstep(.45,.75,single.g)),high),t.a*(.88+.12*fine.r));
    float lit=1.-.80*min(1.,skyHorizon.w*1.4)*smoothstep(.45,.56,textureLod(noiseMap,vec2(at.x*5.+time*.0011,v*1.1+time*.0004),1.).r); // clouds shade whole slopes
    if(panoramaShaded>0.)lit*=textureLod(panoramaSun,at,0.).r;
    // Alpenglow: with the sun low the summits it still reaches turn rose above the valley in the shade.
    vec3 sunlight=sunColour.rgb*mix(vec3(1.),vec3(1.,.70,.74),smoothstep(.30,.06,sunDirection.y));
    vec3 light=ambientAbove.rgb*(.75+.35*n.y)+sunlight*sunDirection.w*lit*max(0.,dot(n,sunDirection.xyz))*.80;
    // After sunset: a trace of moonlight keeps the crests readable.
    light+=(1.-sunDirection.w)*(vec3(.030,.046,.085)*max(0.,dot(n,normalize(vec3(-.35,.55,.75))))*1.6+skyGlow.rgb*.16*max(0.,dot(n,normalize(vec3(sunDirection.x,.25,sunDirection.z)))));
    // The same haze as over the hill: the further and the lower, the more of it; the summits stand above most.
    float reach=far*9500.,through=(reach*air.x+max(0.,reach-170.)*air.y)*aloft(camera.y,camera.y+rise*reach);
    vec3 airColour=skyColour(normalize(vec3(d.x,abs(rise)*.35+.02,d.z)))*mix(.92,1.15,sunColour.w);
    shown*=1.-panoramaRange.z*smoothstep(.20,.62,v+(textureLod(noiseMap,vec2(at.x*9.+time*.0009,v*1.6-time*.0006),0.).r-.5)*.55); // the summits stand in the clouds
    return vec4(mix(base*light,airColour,1.-exp(-through)),shown);
}
void main() {
    way=vec2(0.);
    if(stylePortrait) {
        // A fixed, diffuse sky keeps the silhouette readable at every orbit angle.
        vec2 p=uv*vec2(.13,.25);
        float mist=textureLod(noiseMap,p,4.).r+.36*textureLod(noiseMap,p*2.7,3.).r;
        float light=smoothstep(.03,1.08,1.-uv.y+.21*(mist-.65)+.12*uv.x);
        result=vec4(mix(vec3(.067,.18,.33),vec3(.54,.71,.88),light),900.);
        away=vec4(farness(900.),0.,0.,1.);
        return;
    }
    vec4 a=inverseViewProjection*vec4(uv*2.-1.-shift.xy,1.,1.);vec3 d=normalize(a.xyz/a.w-camera.xyz);
    vec3 colour=skyColour(d);
    if(d.y>.02) {
        float stars=skyZenith.w;
        vec2 plane=d.xz/(d.y+.16);
        // Thin high clouds touched by the light of the valley.
        float cloud=texture(noiseMap,plane*.055+time*.00035).r*.6+texture(noiseMap,plane*.16-time*.0005).r*.4;
        cloud=smoothstep(.50,.78,cloud)*smoothstep(.02,.22,d.y);
        // Stars on a direction grid.
        vec3 q=d*170.;vec3 cell=floor(q);vec2 id=cell.xy+cell.z*vec2(17.3,9.1);float star=hash(id);
        vec3 offset=fract(q)-.5;
        float point=step(.986,star)*exp(-dot(offset,offset)*34.)*(.35+.65*hash(id+3.1));
        point*=.75+.25*sin(time*(2.+5.*hash(id+1.7))+star*90.);
        colour+=vec3(.75,.85,1.)*point*1.1*stars*smoothstep(.04,.35,d.y)*(1.-cloud);
        vec3 lit=mix(skyHorizon.rgb*1.1,skyHorizon.rgb+sunColour.rgb*.16,smoothstep(-.2,1.,dot(d,sunDirection.xyz)));
        if(sunDirection.w>.5) {
            // By day they have a body: bright where the sun reaches them, grey and heavy below.
            vec2 drift=time*vec2(.0030,.0013)*(1.+2.2*storm.w),sun=normalize(sunDirection.xz+1e-4)*.32;
            float here=texture(noiseMap,plane*.085+drift).r*.62+texture(noiseMap,plane*.27+drift*1.7).r*.26+texture(noiseMap,plane*.83+drift*2.2).r*.12;
            float before=texture(noiseMap,(plane+sun)*.085+drift).r*.70+texture(noiseMap,(plane+sun)*.27+drift*1.7).r*.30;
            here+=.035*storm.w;before+=.035*storm.w;
            float body=smoothstep(.43,.54,here),thick=smoothstep(.46,.64,here),bright=clamp(.5+(here-before)*5.5,0.,1.);
            float grey=dot(skyHorizon.rgb,vec3(.3,.6,.1));
            lit=mix(vec3(grey)*vec3(.60,.63,.68),vec3(grey)*1.02+sunColour.rgb*(.10+.10*smoothstep(0.,1.,dot(d,sunDirection.xyz))),clamp(bright*.75+.45*(1.-thick),0.,1.));
            cloud=body*smoothstep(.02,.16,d.y)*min(1.,skyHorizon.w*1.25)/max(skyHorizon.w,.01);
        }
        colour=mix(colour,lit,min(1.,cloud*skyHorizon.w));
        // An overcast sky is never one even grey: ragged layers, darker where they are thick.
        if(panoramaRange.z>.01) {
            vec2 low=plane*vec2(.11,.16)+time*vec2(.0042,.0018);float layer=texture(noiseMap,low).r*.6+texture(noiseMap,low*2.9+.4).r*.28+texture(noiseMap,low*8.3).r*.12;
            colour*=1.+panoramaRange.z*smoothstep(.02,.25,d.y)*mix(.17,-.30,smoothstep(.38,.64,layer));
            if(panoramaRange.w>0.) {
                // Heavy clouds hang low: dark bellies, torn edges, and they move on quickly.
                vec2 under=plane*vec2(.21,.30)+time*vec2(.0095,.0042);float belly=texture(noiseMap,under).r*.55+texture(noiseMap,under*2.7+.21).r*.30+texture(noiseMap,under*7.1).r*.15;
                colour*=1.+panoramaRange.w*exp(-air.x*230.)*smoothstep(.02,.34,d.y)*mix(.34,-.58,smoothstep(.40,.60,belly));
            }
        }
    }
    if(sea.w>.001) {
        // Lightning: the clouds around it light up, the channel itself is thin and broken.
        vec3 flat_=normalize(vec3(bolt.x,0.,bolt.z)),right=vec3(-flat_.z,0.,flat_.x);float ahead=dot(d,flat_);
        float lump=texture(noiseMap,d.xz/(abs(d.y)+.2)*.33+bolt.w*.17).r;
        colour+=vec3(.60,.68,1.)*sea.w*(.10+1.2*exp(-dot(d-bolt.xyz,d-bolt.xyz)*5.))*(.35+1.3*lump)*(.25+.75*skyHorizon.g+.35*skyZenith.b);
        if(ahead>.3&&d.y>0.&&d.y<.75) {
            float high=d.y/ahead,side=dot(d,right)/ahead,at=bolt.w*.371;
            float path=(textureLod(noiseMap,vec2(high*.55,at),0.).r-.5)*.34+(textureLod(noiseMap,vec2(high*2.3,at+.3),0.).r-.5)*.11+(textureLod(noiseMap,vec2(high*8.,at+.6),0.).r-.5)*.035;
            float fork=path+(textureLod(noiseMap,vec2(high*1.4,at+.8),0.).r-.35)*.5*smoothstep(.42,.12,high);
            float width=max(.0011,fwidth(side)*.8),shine=exp(-pow((side-path)/width,2.))+.45*exp(-pow((side-fork)/(width*.7),2.))*step(high,.42)*step(.10,high);
            colour+=vec3(.82,.88,1.)*(shine*9.+.10*exp(-abs(side-path)*26.))*sea.w*smoothstep(.72,.40,high)*smoothstep(.12,.30,sea.w);
        }
    }
    if(weather.y>0.&&sunDirection.w>.5) {
        // Ice crystals in the air: a ring at 22 degrees around the sun, its two companions and a pillar.
        float near_=dot(d,sunDirection.xyz),angle=acos(clamp(near_,-1.,1.))*57.2958,off=angle-22.;
        vec3 ring=vec3(exp(-pow((off+.4)/.75,2.))+.30*smoothstep(0.,.8,off)*exp(-off*.16),exp(-pow((off-.15)/.85,2.))+.30*smoothstep(.2,1.,off)*exp(-off*.16),exp(-pow((off-.7)/1.0,2.))+.30*smoothstep(.5,1.4,off)*exp(-off*.16));
        vec2 flat2=normalize(d.xz),sun2=normalize(sunDirection.xz);float aside=acos(clamp(dot(flat2,sun2),-1.,1.))*57.2958*sqrt(max(.05,1.-sunDirection.y*sunDirection.y)),level=(asin(d.y)-asin(sunDirection.y))*57.2958;
        vec3 dogs=vec3(exp(-pow((aside-22.2)/1.3,2.)),exp(-pow((aside-22.9)/1.5,2.)),exp(-pow((aside-23.8)/2.1,2.)))*exp(-pow(level/1.7,2.));
        float pillar=exp(-pow(aside/.9,2.))*exp(-abs(level)*.10)*step(0.,d.y);
        colour+=sunColour.rgb*weather.y*smoothstep(-.02,.06,d.y)*(ring*.085+dogs*.55+pillar*.14);
    }
    float disc=1.;
    if(d.y<.62) {
        vec4 m=mountains(d);colour=mix(colour,m.rgb,m.a);disc=1.-m.a;
    }
    float toSun=max(0.,dot(d,sunDirection.xyz));
    // The air around the sun shines: a wide warm glow brightens the sky towards it even when the sun itself
    // is above or beside the picture. Clouds that dim the sun dim it as well.
    colour+=sunColour.rgb*sunDirection.w*(.045*pow(toSun,6.)+.11*pow(toSun,48.))*mix(1.,disc,.7);
    colour+=sunColour.rgb*sunDirection.w*disc*smoothstep(.99955,.99975,toSun)*9.;
    if(sea.z>0.){vec3 far_=camera.xyz+d*1500.;colour=mix(colour,seaColour(d),1.-exp(-seaBetween(far_,1500.)));}
    result=vec4(colour,900.);
    away=vec4(farness(900.),0.,0.,1.);
}
