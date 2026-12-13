uniform sampler2DArrayShadow lightShadow;
uniform sampler2DArrayShadow skierShadow;
uniform sampler2DShadow sunShadow;

vec3 fogged(vec3 colour,vec3 position) {
    vec3 ray=position-camera.xyz;float distance=length(ray);
    float amount=1.-exp(-distance*air.x-max(0.,distance-170.)*air.y);
    return mix(colour,skyColour(normalize(vec3(ray.x,abs(ray.y)*.35+distance*.02,ray.z)))*mix(.92,1.15,sunColour.w),amount);
}
float hardwareTap(sampler2DArrayShadow map,vec3 uv,float layer,vec2 offset) {return texture(map,vec4(uv.xy+offset,layer,uv.z));}
float staticShadow(int i,vec3 position,vec3 normal) {
    vec4 p=lightMatrix[i]*vec4(position+normal*.14,1.);
    if(p.w<=0.)return 1.;
    vec3 uv=p.xyz/p.w*.5+.5;
    if(any(lessThan(uv.xy,vec2(.002)))||any(greaterThan(uv.xy,vec2(.998))))return 1.;
    uv.z-=.00022;
    const float t=1.1/1024.;
    return .25*(hardwareTap(lightShadow,uv,float(i),vec2(-t,-t*.4))+hardwareTap(lightShadow,uv,float(i),vec2(t*.4,-t))+hardwareTap(lightShadow,uv,float(i),vec2(t,t*.4))+hardwareTap(lightShadow,uv,float(i),vec2(-t*.4,t)));
}
float skierShadowAt(int slot,vec3 position,vec3 normal,float bias) {
    vec4 p=skierMatrix[slot]*vec4(position+normal*bias,1.);
    if(p.w<=0.)return 1.;
    vec3 uv=p.xyz/p.w*.5+.5;
    if(any(lessThan(uv.xy,vec2(.004)))||any(greaterThan(uv.xy,vec2(.996)))||uv.z>1.)return 1.;
    uv.z-=.0006;
    float sum=0.;const float t=1.25/768.;
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)sum+=hardwareTap(skierShadow,uv,float(slot),vec2(float(x),float(y))*t);
    return sum/9.;
}
// Contact shadow: the body hides part of the sky from the snow below it.
float bodyOcclusion(vec3 position,vec3 normal) {
    if(distance(position,skier.xyz)>skier.w-2.)return 1.;
    float open=1.;
    for(int i=0;i<6;++i) {
        vec3 d=occluder[i].xyz-position;float l2=dot(d,d),r=occluder[i].w;
        float hidden=clamp(dot(normal,d)/sqrt(l2),0.,1.)*clamp(r*r/l2,0.,1.);
        open*=1.-hidden*.8;
    }
    return open;
}
float ggx(float nh,float rough) {float a=rough*rough,a2=a*a,d=nh*nh*(a2-1.)+1.;return a2/(PI*d*d+1e-5);}

float sunVisible(vec3 position,vec3 normal) {
    vec4 p=sunMatrix*vec4(position+normal*.16,1.);vec3 uv=p.xyz*.5+.5;
    if(any(lessThan(uv.xy,vec2(.002)))||any(greaterThan(uv.xy,vec2(.998)))||uv.z>1.)return 1.;
    uv.z-=.0007;float sum=0.;const float t=1.15/4096.;
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)sum+=texture(sunShadow,vec3(uv.xy+vec2(float(x)+.3*float(y),float(y)-.3*float(x))*t,uv.z));
    return sum/9.;
}

// Shadow of the jumper from one light, the last one being the sun.
float bodyShadow(int light,vec3 position,vec3 normal,float bias) {
    ivec4 casting=ivec4(skierLight);
    for(int s=0;s<4;++s)if(casting[s]==light)return skierShadowAt(s,position,normal,bias);
    return 1.;
}
struct Light {vec3 diffuse,specular;};
// wrap softens the terminator, shine scales the highlight.
Light floodlights(vec3 position,vec3 normal,vec3 view,float rough,float wrap,bool receiveStatic,float skierBias) {
    Light sum=Light(vec3(0.),vec3(0.));
    bool close=distance(position,skier.xyz)<skier.w;
    float nv=max(dot(normal,view),.05);
    if(sunDirection.w>.5) {
        vec3 l=sunDirection.xyz;float facing=(dot(normal,l)+wrap)/(1.+wrap);
        if(facing>0.) {
            vec3 arriving=sunColour.rgb*(close?bodyShadow(MAX_LIGHTS,position,normal,skierBias):1.)*sunVisible(position,normal);
            vec3 h=normalize(l+view);float nl=max(dot(normal,l),0.);
            sum.diffuse+=arriving*facing;
            sum.specular+=arriving*nl*ggx(max(dot(normal,h),0.),rough)*.25/max(.12,mix(nl*nv,1.,.35))*(.04+.96*pow(1.-max(dot(view,h),0.),5.));
        }
    }
    int count=int(windGrid.w),lamps=lampsAt(position.x);
    for(int i=0;i<count;++i) {
        if((lamps&(1<<i))==0)continue;
        vec3 d=lightPosition[i].xyz-position;float l2=dot(d,d),range=lightPosition[i].w;
        if(l2>range*range)continue;
        vec3 l=d*inversesqrt(l2);
        float cone=smoothstep(lightDirection[i].w,lightColour[i].w,dot(-l,lightDirection[i].xyz));
        float facing=(dot(normal,l)+wrap)/(1.+wrap);
        if(cone<=.002||facing<=0.)continue;
        float edge=1.-l2*l2/(range*range*range*range);
        float power=cone*edge*edge/(l2+25.);
        if(power*lightColour[i].g<.004)continue;
        float visible=close?bodyShadow(i,position,normal,skierBias):1.;
        if(receiveStatic)visible*=staticShadow(i,position,normal);
        vec3 arriving=lightColour[i].rgb*(power*visible);
        sum.diffuse+=arriving*facing;
        vec3 h=normalize(l+view);float nl=max(dot(normal,l),0.);
        sum.specular+=arriving*nl*ggx(max(dot(normal,h),0.),rough)*.25/max(.12,mix(nl*nv,1.,.35))*(.04+.96*pow(1.-max(dot(view,h),0.),5.));
    }
    return sum;
}
vec3 ambient(vec3 position,vec3 normal) {
    float close=nearHill(position);
    vec3 above=ambientAbove.rgb+close*ambientAbove.w*vec3(.030,.036,.046);
    // Light thrown back by the snow of the hill: from below and from the axis.
    float inward=.5-.5*sign(position.z)*normal.z*smoothstep(4.,16.,abs(position.z));
    vec3 below=ambientBelow.rgb+close*ambientAbove.w*vec3(.36,.39,.45)*mix(1.,inward,.6);
    return mix(below,above,smoothstep(-1.,1.,normal.y));
}
// What a glossy surface sees: sky, dark forest line and lit snow.
vec3 surroundings(vec3 position,vec3 d) {
    float close=nearHill(position);
    vec3 forest=ambientAbove.rgb*.22,snow=ambientBelow.rgb*2.2+close*ambientAbove.w*vec3(.62,.68,.78);
    vec3 result=mix(forest,skyColour(d)*mix(1.,1.6,sunColour.w),smoothstep(.10,.26,d.y));
    return mix(snow,result,smoothstep(-.10,.03,d.y));
}
