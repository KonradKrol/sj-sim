uniform sampler2DArrayShadow lightShadow;
uniform sampler2DArrayShadow skierShadow;
uniform sampler2D skierCover; // the four lights side by side: zero where the jumper hides nothing at all
uniform sampler2DShadow sunShadow;

#if DETAIL>0&&!defined(VERTEX)
#define SOFT
// The same shadow maps without the comparison: how far away the thing in front of the lamp is.
uniform sampler2DArray lightDepth;
uniform sampler2DArray skierDepth;
uniform sampler2D sunDepth;
// Points spread evenly over a circle, turned differently in every pixel and in every picture.
float speckle() {return fract(52.9829189*fract(dot(gl_FragCoord.xy+5.588238*shift.w,vec2(.06711056,.00583715))));}
vec2 disc(int i,int count,float turn) {float r=sqrt((float(i)+.5)/float(count)),a=float(i)*2.39996+turn*6.28319;return r*vec2(cos(a),sin(a));}
#endif
float fogAmount(float distance) {return 1.-exp(-distance*air.x-max(0.,distance-170.)*air.y);}
// The fog in the valley has a top like a sea: from above a white surface, from below a grey ceiling.
float seaTop(vec2 p) {return sea.x+(textureLod(noiseMap,p*.0041+time*vec2(.0021,.0009),2.).r-.5)*15.+(textureLod(noiseMap,p*.016-time*vec2(.0030,.0017),1.).r-.5)*4.5;}
float seaBetween(vec3 position,float far) {
    vec2 h=clamp(vec2(camera.y-seaTop(camera.xz),position.y-seaTop(position.xz))/sea.y,-40.,40.),s=-log(1.+exp(-h));float d=h.y-h.x;
    return far*sea.z*(abs(d)<.02?1./(1.+exp(h.x)):clamp((s.y-s.x)/d,0.,1.));
}
vec3 seaColour(vec3 ray) {
    float below=smoothstep(0.,26.,sea.x-camera.y),shade=1.;
    if(ray.y<-.01&&below<1.){vec2 q=camera.xz+ray.xz*((sea.x-camera.y)/ray.y);q=clamp(q,-2500.,2500.);shade=.62+.50*textureLod(noiseMap,q*.0041+time*vec2(.0021,.0009),1.).r+.26*textureLod(noiseMap,q*.016-time*vec2(.0030,.0017),1.).r;}
    vec3 lit=ambientAbove.rgb*1.5+sunColour.rgb*(.16+.40*max(0.,sunDirection.y)+.30*pow(max(0.,dot(ray,sunDirection.xyz)),6.));
    lit+=ambientAbove.w*vec3(.055,.062,.078);
    return lit*mix(mix(shade,1.,below),.62,below);
}
// Cold mist lies in the valley: thin at the table, thicker with every metre down to the outrun.
float fogTo(vec3 position) {
    float far=distance(camera.xyz,position),a=max(camera.y-air.w,0.),b=max(position.y-air.w,0.),m=(a+b)*.5;
    vec3 thin=1./(1.+vec3(a,m,b)*vec3(a,m,b)*.0075); // at both ends and in the middle of the way
    return 1.-exp(-(far*air.x+max(0.,far-170.)*air.y)*aloft(camera.y,position.y)-far*air.z*dot(thin,vec3(.17,.66,.17))-(sea.z>0.?seaBetween(position,far):0.));
}
vec3 fogged(vec3 colour,vec3 position) {
    vec3 ray=position-camera.xyz;float distance=length(ray);
    float amount=fogTo(position);vec3 haze=skyColour(normalize(vec3(ray.x,abs(ray.y)*.35+distance*.02,ray.z)))*mix(.92,1.15,sunColour.w);
    if(sea.z>0.)haze=mix(haze,seaColour(ray/max(distance,.01)),clamp((1.-exp(-seaBetween(position,distance)))/max(amount,.001),0.,1.));
    return mix(colour,haze,amount);
}
float hardwareTap(sampler2DArrayShadow map,vec3 uv,float layer,vec2 offset) {return texture(map,vec4(uv.xy+offset,layer,uv.z));}
float staticShadow(int i,vec3 position,vec3 normal) {
    vec4 p=lightMatrix[i]*vec4(position+normal*.14,1.);
    if(p.w<=0.)return 1.;
    vec3 uv=p.xyz/p.w*.5+.5;
    if(any(lessThan(uv.xy,vec2(.002)))||any(greaterThan(uv.xy,vec2(.998))))return 1.;
    uv.z-=.00022;
#if DETAIL>1&&defined(SOFT)
    // The further the pole or the tree is from the snow, the softer its shadow.
    float turn=speckle(),range=lightPosition[i].w,here=2.*range/(range-uv.z*(range-2.)),sum=0.,before=0.,found=0.;
    for(int n=0;n<4;++n){float d=texture(lightDepth,vec3(uv.xy+disc(n,4,turn)*.0075,float(i))).r;if(d<uv.z){before+=2.*range/(range-d*(range-2.));found+=1.;}}
    if(found<.5)return 1.;
    float soft=clamp(1.5*(here*found/before-1.)/(1.4*here),.0011,.0075);
    for(int n=0;n<4;++n)sum+=hardwareTap(lightShadow,uv,float(i),disc(n,4,turn)*soft);
    return sum*.25; // every picture asks elsewhere: ten of them know more than all the questions at once
#elif defined(SOFT)
    float turn=speckle(),sum=0.;for(int n=0;n<3;++n)sum+=hardwareTap(lightShadow,uv,float(i),disc(n,3,turn)*.0021);
    return sum/3.;
#endif
    const float t=1.1/1024.;
    return .25*(hardwareTap(lightShadow,uv,float(i),vec2(-t,-t*.4))+hardwareTap(lightShadow,uv,float(i),vec2(t*.4,-t))+hardwareTap(lightShadow,uv,float(i),vec2(t,t*.4))+hardwareTap(lightShadow,uv,float(i),vec2(-t*.4,t)));
}
float skierShadowAt(int slot,vec3 position,vec3 normal,float bias) {
    vec4 p=skierMatrix[slot]*vec4(position+normal*bias,1.);
    if(p.w<=0.)return 1.;
    vec3 uv=p.xyz/p.w*.5+.5;
    if(any(lessThan(uv.xy,vec2(.004)))||any(greaterThan(uv.xy,vec2(.996)))||uv.z>1.||texture(skierCover,vec2((uv.x+float(slot))*.25,uv.y)).r<=0.)return 1.;
    uv.z-=.0006;
    float sum=0.;
#ifdef SOFT
    // Sharp at the skis, soft under an athlete high above the snow.
    const int looks=DETAIL>1?6:5,taps=DETAIL>1?8:6;vec4 range=skierRange[slot];float turn=speckle(),before=0.,found=0.;
    bool sun=range.z<=0.;float here=sun?mix(range.x,range.y,uv.z):range.x*range.y/(range.y-uv.z*(range.y-range.x));
    for(int n=0;n<looks;++n){float d=texture(skierDepth,vec3(uv.xy+disc(n,looks,turn)*.055,float(slot))).r;if(d<uv.z){before+=sun?mix(range.x,range.y,d):range.x*range.y/(range.y-d*(range.y-range.x));found+=1.;}}
    if(found<.5)return 1.;
    before/=found;float wide=(sun?(here-before)*.016:range.z*(here-before)/before)*range.w;
    wide=clamp(wide,.0019,.055);
    for(int n=0;n<taps;++n)sum+=hardwareTap(skierShadow,uv,float(slot),disc(n,taps,turn)*wide);
    return sum/float(taps);
#endif
    const float t=1.25/768.;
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

float sunMapped(vec3 position,vec3 normal,out float inside) {
    vec4 p=sunMatrix*vec4(position+normal*.16,1.);vec3 uv=p.xyz*.5+.5,rim=min(uv,1.-uv);
    inside=smoothstep(.002,.05,min(rim.x,min(rim.y,rim.z)));if(inside<=0.)return 1.;
    uv.z-=.00048;float sum=0.;
#ifdef SOFT
    const int looks=DETAIL>1?5:4,taps=DETAIL>1?6:5;float turn=speckle(),before=0.,found=0.;
    for(int n=0;n<looks;++n){float d=texture(sunDepth,uv.xy+disc(n,looks,turn)*.0021).r;if(d<uv.z-.00028){before+=d;found+=1.;}}
    if(found<.5)return 1.;
    float metre=length(vec3(sunMatrix[0][0],sunMatrix[1][0],sunMatrix[2][0]))*.5,wide=clamp((uv.z-before/found)*990.*.0055*metre+.00010,.00022,.0021);
    for(int n=0;n<taps;++n)sum+=texture(sunShadow,vec3(uv.xy+disc(n,taps,turn)*wide*vec2(1.,1.6),uv.z));
    return sum/float(taps);
#endif
    const float t=1.15/4096.;
    for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)sum+=texture(sunShadow,vec3(uv.xy+vec2(float(x)+.3*float(y),float(y)-.3*float(x))*t,uv.z));
    return sum/9.;
}

// Further away only the great shadows are known: those of the mountains and of the forests on them.
float sunVisible(vec3 position,vec3 normal) {
    float inside=0.,seen=sunMapped(position,normal,inside);
    return inside>=1.||valley.z<=0.?seen:mix(textureLod(valleyLight,(position.xz-valley.xy)*valley.zw,0.).g,seen,inside);
}

// Shadows that are asked for once, at the beginning of a shader: in the middle of it, between all the
// numbers of the material, the same questions take the card twice as long.
vec4 bodyShade=vec4(1.);float sunShade=1.;
void castShadows(vec3 position,vec3 normal,float bias) {
    if(distance(position,skier.xyz)<skier.w)for(int s=0;s<4;++s)if(skierLight[s]>-.5)bodyShade[s]=skierShadowAt(s,position,normal,bias);
    if(sunDirection.w>.5)sunShade=sunVisible(position,normal)*cloudGap(position);
}
// Shadow of the jumper from one light, the last one being the sun.
float bodyShadow(int light) {return 1.-dot(vec4(equal(ivec4(skierLight),ivec4(light))),1.-bodyShade);}
struct Light {vec3 diffuse,specular,sun,glint;};
// Crystals of the snow: facets that flash when they mirror a lamp into the camera.
#ifdef SNOW
vec3 facet,finer;float facetShare=0.,finerShare=0.;
// The fewer points a picture has, the more of the crystals flash in each of them: their number in sight stays the same.
float flashes(vec3 h) {float k=clamp(1.6/(shift.z*shift.z),1.,6.);return facetShare*smoothstep(1.-.0035*k,1.-.0002*k,dot(facet,h))+finerShare*smoothstep(1.-.0030*k,1.-.0002*k,dot(finer,h));}
#endif
// wrap softens the terminator, in snow blue light gets further than red.
Light floodlights(vec3 position,vec3 normal,vec3 view,float rough,vec3 wrap,bool receiveStatic) {
    Light sum=Light(vec3(0.),vec3(0.),vec3(0.),vec3(0.));
    float nv=max(dot(normal,view),.05);
    if(sunDirection.w>.5) {
        vec3 l=sunDirection.xyz,facing=max((dot(normal,l)+wrap)/(1.+wrap),0.);
        if(facing.b>0.) {
            vec3 arriving=sunColour.rgb*bodyShadow(MAX_LIGHTS)*sunShade;
            vec3 h=normalize(l+view);float nl=max(dot(normal,l),0.);
            sum.diffuse+=arriving*facing;sum.sun=sum.diffuse;
#ifdef SNOW
            sum.glint+=arriving*flashes(h);
#endif
            sum.specular+=arriving*nl*ggx(max(dot(normal,h),0.),rough)*.25/max(.12,mix(nl*nv,1.,.35))*(.04+.96*pow(1.-max(dot(view,h),0.),5.));
        }
    }
    int count=lampCount(),lamps=lampsAt(position.x);
    for(int i=0;i<count;++i) {
        if((lamps&(1<<i))==0)continue;
        vec3 d=lightPosition[i].xyz-position;float l2=dot(d,d),range=lightPosition[i].w;
        if(l2>range*range)continue;
        vec3 l=d*inversesqrt(l2);
        float cone=smoothstep(lightDirection[i].w,lightColour[i].w,dot(-l,lightDirection[i].xyz));
        vec3 facing=max((dot(normal,l)+wrap)/(1.+wrap),0.);
        if(cone<=.002||facing.b<=0.)continue;
        float edge=1.-l2*l2/(range*range*range*range);
        float power=cone*edge*edge/(l2+25.);
        if(power*lightColour[i].g<.004)continue;
        float visible=bodyShadow(i);
        if(receiveStatic)visible*=staticShadow(i,position,normal);
        vec3 arriving=lightColour[i].rgb*(power*visible);
        sum.diffuse+=arriving*facing;
        vec3 h=normalize(l+view);float nl=max(dot(normal,l),0.);
#ifdef SNOW
        sum.glint+=arriving*flashes(h);
#endif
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
    // Over the hill it is known how bright the ground is: the higher, the wider the piece that shines from below.
    vec2 at=vec2((position.x-bounceArea.x)*bounceArea.y,position.z*bounceArea.z+.5),edge=min(at,1.-at)/bounceArea.yz;
    float known=smoothstep(0.,6.,min(edge.x,edge.y))*smoothstep(-7.,1.,position.x);
    if(known>0.) {
        vec4 ground=textureLod(bounceMap,at,1.);
        float high=max(.35,position.y-ground.a);
        float lod=log2(1.+high*bounceArea.w*1.6);
        vec2 toward=normal.xz*high*bounceArea.yz;
        vec3 seen=textureLod(bounceMap,clamp(at+toward*.8,vec2(0.),vec2(1.)),lod).rgb;
        // The near field fills the underside. Vertical surfaces see a wider patch
        // farther down the slope, including lit snow beyond the spectator bank.
        float snow=max(nature.x,1.-nature.y)*(1.-smoothstep(.2,.85,normal.y));
        if(snow>0.) {
            float side=1.-abs(normal.y);
            vec2 farPatch=at+normal.xz*(2.2*high+2.)*bounceArea.yz;
            vec3 wide=textureLod(bounceMap,clamp(farPatch,vec2(0.),vec2(1.)),lod+1.6).rgb;
            vec3 reflected=mix(seen,wide,.24+.35*side);
            reflected=mix(reflected,ground.rgb,.28*(1.-side)/(1.+high*.35));
            // The moving body masks a small part of the reflected hemisphere near contact.
            vec2 offset=position.xz-occluder[1].xz;
            float contact=.18*max(0.,-normal.y)/(1.+dot(offset,offset)*2.+high*high);
            seen=mix(seen,reflected*(1.+.14*side-contact),snow);
        }
        below=mix(below,seen,known);
    }
    return mix(below,above,smoothstep(-1.,1.,normal.y));
}
// What a glossy surface sees: sky, dark forest line and lit snow.
vec3 surroundings(vec3 position,vec3 d) {
    float close=nearHill(position);
    vec3 forest=ambientAbove.rgb*.22,snow=ambientBelow.rgb*2.2+close*ambientAbove.w*vec3(.62,.68,.78);
    vec3 result=mix(forest,skyColour(d)*mix(1.,1.6,sunColour.w),smoothstep(.10,.26,d.y));
    return mix(snow,result,smoothstep(-.10,.03,d.y));
}
// For the passes after the picture: distance and how much of this colour came from everywhere or from the sun.
vec4 account(vec3 position,vec3 total,vec3 around,vec3 sun) {
    float d=distance(camera.xyz,position);
    float clear=1.-fogTo(position),all=max(dot(total,vec3(.3,.6,.1)),1e-4);
    return vec4(farness(d),clear*clamp(dot(around,vec3(.3,.6,.1))/all,0.,1.),clear*clamp(dot(sun,vec3(.3,.6,.1))/all,0.,1.),1.);
}
#if DETAIL>0&&defined(CONTACTS)
// Light from the surroundings that does not reach a point this far in front of the camera.
uniform sampler2D occlusion;
vec3 darkened(vec2 open,vec4 info) {vec3 shade=pow(vec3(open.r),vec3(1.,.90,.74));return max(vec3(0.),1.-info.g*(1.-shade)-info.b*(1.-open.g));} // snow passes blue light on
vec3 contact(vec2 uv,float z,vec4 info) {
    vec3 near_=texture(occlusion,uv).rgb;if(abs(near_.b-z)<=.015+z*.008)return darkened(near_.rg,info);
    // Beside an edge only the neighbours that lie on the same thing count.
    vec2 size=vec2(textureSize(occlusion,0)),at=uv*size-.5,f=fract(at),open=vec2(0.);ivec2 q=ivec2(floor(at)),last=ivec2(size)-1;float all=0.;
    for(int i=0;i<4;++i) {
        ivec2 o=ivec2(i&1,i>>1);vec3 s=texelFetch(occlusion,clamp(q+o,ivec2(0),last),0).rgb;
        vec2 b=mix(1.-f,f,vec2(o));float w=b.x*b.y*max(.001,1.-abs(s.b-z)/(.03+z*.02))+1e-5;open+=s.rg*w;all+=w;
    }
    return darkened(open/all,info);
}
#endif
