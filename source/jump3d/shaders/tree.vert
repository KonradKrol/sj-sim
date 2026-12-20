layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 colour;
layout(location=4) in vec4 material;
layout(location=5) in vec4 place;
layout(location=6) in vec4 look; // turn, lean, shade, kind
out vec2 vUv;centroid out vec3 vLight;centroid out vec3 vPosition;flat out float vCard;centroid out vec3 vBase;centroid out float vSnow;flat out float vKind;flat out float vSimple;
invariant gl_Position; // the places found first have to be met again exactly
uniform float bare; // broadleaved trees that have lost their leaves
#ifdef DEPTH
uniform mat4 depthMatrix;
#else
// What stands between this twig and the sun: the upper side of a forest is bright, its inside dark.
float treeSun(vec3 world) {
    vec3 uv=(sunMatrix*vec4(world+sunDirection.xyz*1.5,1.)).xyz*.5+.5;
    return any(lessThan(uv,vec3(.002)))||any(greaterThan(uv,vec3(.998)))?1.:textureLod(sunShadow,vec3(uv.xy,uv.z-.0004),0.);
}
#endif
float hash(vec2 q) {return fract(sin(dot(q,vec2(127.1,311.7)))*43758.5453);}
float lumps(vec2 q) {vec2 i=floor(q),f=fract(q);f=f*f*(3.-2.*f);return mix(mix(hash(i),hash(i+vec2(1.,0.)),f.x),mix(hash(i+vec2(0.,1.)),hash(i+vec2(1.,1.)),f.x),f.y);}
void main() {
    float c=cos(look.x),s=sin(look.x);mat2 turn=mat2(c,s,-s,c);
    vec3 p=position,n=normal;
    if(material.a>.5) {
        // No two spruces alike: the whorls reach further on one side, here and there they are short or
        // nearly gone and the dark core shows, and some crowns hang lower than others.
        float r=length(p.xz),seed=look.w*97.;vec2 d=p.xz/max(r,1e-4);
        float lump=lumps(d*1.8+vec2(seed,p.y*11.)),gap=lumps(d*2.6+vec2(seed*.7+9.,p.y*19.));
        float k=(.80+.42*lump)*(.90+.20*(.5+.5*dot(d,vec2(cos(seed),sin(seed)))))*mix(.50,1.,smoothstep(.22,.40,gap));
        p.xz*=k;p.y-=r*r*1.1*fract(seed*.37);
    }
    p.xz=turn*p.xz;n.xz=turn*n.xz;
    float height=p.y;
    p.x+=look.y*height;
    vec3 world=place.xyz+p*place.w;
#ifndef DEPTH
    vec4 blow=airAt(world.x);
    // The crown bends with the mean wind and swings in its gusts; branches tremble.
    float phase=time*(1.5+.5*look.w)+look.w*40.+world.x*.11;
    float bend=height*height*place.w;
    world+=blow.xyz*bend*(.0065+.0050*sin(phase)+.0025*sin(phase*2.3+1.7));
    world.y+=sin(time*5.1+position.x*31.+position.z*27.+look.w*50.)*blow.w*.006*place.w*.06*vec3(1.).x*step(.5,material.a);
#ifdef PLACES
    vLight=vec3(0.);
#else
    vec3 light=ambient(world,normalize(mix(n,vec3(0.,1.,0.),.25)));
    if(sunDirection.w>.5) {
        // Against the sun the light comes through needles and even more through leaves.
        float through=pow(max(0.,dot(normalize(world-camera.xyz),sunDirection.xyz)),3.)*(look.w>=1.&&look.w<2.?.75:.28)*step(.5,material.a);
        light+=sunColour.rgb*cloudGap(world)*treeSun(world)*(max(0.,(dot(n,sunDirection.xyz)+.30)/1.30)+through);
    }
    int count=material.a<.5&&distance(camera.xyz,place.xyz)>150.?0:lampCount(),lamps=lampsAt(world.x); // the lamps do not reach the far slopes
    for(int i=0;i<count;++i) {
        if((lamps&(1<<i))==0)continue;
        vec3 d=lightPosition[i].xyz-world;float l2=dot(d,d),range=lightPosition[i].w;
        if(l2>range*range)continue;
        vec3 l=d*inversesqrt(l2);
        float cone=smoothstep(lightDirection[i].w,lightColour[i].w,dot(-l,lightDirection[i].xyz));
        float edge=1.-l2*l2/(range*range*range*range);
        light+=lightColour[i].rgb*cone*edge*edge/(l2+25.)*max(0.,(dot(n,l)+.45)/1.45);
    }
    vLight=light*colour.a*look.z;
#endif
#else
    vLight=vec3(0.);
#endif
    vPosition=world;vKind=look.w;vSimple=step(.5,material.y);vUv=vec2(uv.x,(uv.y+(look.w>=1.&&look.w<2.&&material.a>.5?(fract(look.w*7.31)<bare?2.:1.):0.))/3.);vCard=material.a;vBase=colour.rgb;vSnow=smoothstep(.0,.75,n.y)*(.75+.5*fract(look.w));
#ifdef DEPTH
    gl_Position=depthMatrix*vec4(world,1.);
#else
    gl_Position=viewProjection*vec4(world,1.);
#endif
}
