layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 colour;
layout(location=4) in vec4 material;
layout(location=5) in vec4 place;
layout(location=6) in vec4 look; // turn, lean, shade, kind
out vec2 vUv;centroid out vec3 vLight;centroid out vec3 vPosition;flat out float vCard;centroid out vec3 vBase;centroid out float vSnow;flat out float vKind;
#ifdef DEPTH
uniform mat4 depthMatrix;
#endif
void main() {
    float c=cos(look.x),s=sin(look.x);mat2 turn=mat2(c,s,-s,c);
    vec3 p=position,n=normal;p.xz=turn*p.xz;n.xz=turn*n.xz;
    float height=p.y;
    p.x+=look.y*height;
    vec3 world=place.xyz+p*place.w;
#ifndef DEPTH
    vec4 blow=windAt(world.x);
    // The crown bends with the mean wind and swings in its gusts; branches tremble.
    float phase=time*(1.5+.5*look.w)+look.w*40.+world.x*.11;
    float bend=height*height*place.w;
    world+=blow.xyz*bend*(.0065+.0050*sin(phase)+.0025*sin(phase*2.3+1.7));
    world.y+=sin(time*5.1+position.x*31.+position.z*27.+look.w*50.)*blow.w*.006*place.w*.06*vec3(1.).x*step(.5,material.a);
    vec3 light=ambient(world,normalize(mix(n,vec3(0.,1.,0.),.25)));
    if(sunDirection.w>.5)light+=sunColour.rgb*cloudGap(world)*max(0.,(dot(n,sunDirection.xyz)+.30)/1.30);
    int count=int(windGrid.w),lamps=lampsAt(world.x);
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
#else
    vLight=vec3(0.);
#endif
    vPosition=world;vKind=look.w;vUv=uv;vCard=material.a;vBase=colour.rgb;vSnow=smoothstep(.0,.75,n.y)*(.75+.5*fract(look.w));
#ifdef DEPTH
    gl_Position=depthMatrix*vec4(world,1.);
#else
    gl_Position=viewProjection*vec4(world,1.);
#endif
}
