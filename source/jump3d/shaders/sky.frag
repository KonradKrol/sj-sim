in vec2 uv;layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;
float hash(vec2 p) {p=fract(p*vec2(123.34,456.21));p+=dot(p,p+45.32);return fract(p.x*p.y);}
uniform sampler2D panorama;
uniform vec4 panoramaRange; // lowest and highest tangent, z: how much of the sky is one grey layer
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
    vec3 wood=nature.z<.5?vec3(.030,.045,.048):nature.z<2.5?vec3(.020,.042,.022):mix(vec3(.026,.040,.020),vec3(.120,.070,.016),smoothstep(.52,.64,fine.a*.2+fine.r*.8));
    base=mix(base,mix(wood,vec3(.030,.045,.048),high),t.a*(.80+.2*fine.r));
    float lit=1.-.80*min(1.,skyHorizon.w*1.4)*smoothstep(.45,.56,textureLod(noiseMap,vec2(at.x*5.+time*.0011,v*1.1+time*.0004),1.).r); // clouds shade whole slopes
    vec3 light=ambientAbove.rgb*(.75+.35*n.y)+sunColour.rgb*sunDirection.w*lit*max(0.,dot(n,sunDirection.xyz))*.80;
    // After sunset: a trace of moonlight keeps the crests readable.
    light+=(1.-sunDirection.w)*(vec3(.030,.046,.085)*max(0.,dot(n,normalize(vec3(-.35,.55,.75))))*1.6+skyGlow.rgb*.16*max(0.,dot(n,normalize(vec3(sunDirection.x,.25,sunDirection.z)))));
    vec3 air=skyColour(normalize(vec3(d.x,.03,d.z)));
    shown*=1.-panoramaRange.z*smoothstep(.20,.62,v+(textureLod(noiseMap,vec2(at.x*9.+time*.0009,v*1.6-time*.0006),0.).r-.5)*.55); // the summits stand in the clouds
    return vec4(mix(base*light,air,clamp(.06+far*.50+(1.-v)*.14+air.x*55.-.044-.044*skyZenith.w,0.,1.)),shown);
}
void main() {
    way=vec2(0.);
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
            vec2 drift=time*vec2(.0030,.0013),sun=normalize(sunDirection.xz+1e-4)*.32;
            float here=texture(noiseMap,plane*.085+drift).r*.62+texture(noiseMap,plane*.27+drift*1.7).r*.26+texture(noiseMap,plane*.83+drift*2.2).r*.12;
            float before=texture(noiseMap,(plane+sun)*.085+drift).r*.70+texture(noiseMap,(plane+sun)*.27+drift*1.7).r*.30;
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
        }
    }
    float disc=1.;
    if(d.y<.62) {
        vec4 m=mountains(d);colour=mix(colour,m.rgb,m.a);disc=1.-m.a;
    }
    colour+=sunColour.rgb*sunDirection.w*disc*smoothstep(.99955,.99975,dot(d,sunDirection.xyz))*9.;
    result=vec4(colour,900.);
    away=vec4(farness(900.),0.,0.,1.);
}
