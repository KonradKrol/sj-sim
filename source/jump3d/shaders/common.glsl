#define MAX_LIGHTS 16
#define PI 3.14159265
layout(std140) uniform Frame {
    mat4 viewProjection;
    mat4 previousViewProjection;
    mat4 inverseViewProjection;
    vec4 camera;            // xyz, seconds
    vec4 lightPosition[MAX_LIGHTS];  // xyz, range
    vec4 lightDirection[MAX_LIGHTS]; // xyz, cosine of the outer edge
    vec4 lightColour[MAX_LIGHTS];    // rgb, cosine of the inner edge
    mat4 lightMatrix[MAX_LIGHTS];
    mat4 skierMatrix[4];
    vec4 skierLight;        // lights that cast the jumper's shadows
    vec4 skier;             // xyz of the jumper, radius of the shadow
    vec4 occluder[6];       // spheres standing in for the body, for contact shadows
    vec4 wind[32];          // world wind along the hill, w: strength
    vec4 windGrid;          // first x, 1/step, gustiness, number of lights
    vec4 marks;             // K, HS, P and distance to beat (<0: none)
    vec4 hill;              // half width at 0, at K, at U; x of K
    vec4 hillEnds;          // x of U, x of the end, drift phase, distance to advance (<0: none)
    mat4 sunMatrix;
    vec4 sunDirection;      // towards the sun, w: 1 when it casts shadows
    vec4 sunColour;         // w: power of the floodlights 0..1
    vec4 skyZenith;         // w: stars
    vec4 skyHorizon;        // w: clouds
    vec4 skyGlow;           // w: shape of the gradient
    vec4 ambientAbove;      // w: light of the hill floodlights thrown upwards
    vec4 ambientBelow;      // w: haze in the beams
    vec4 track;             // first x, 1/step, half spacing, last x (tracks of the skis)
    vec4 trackSide[64]; // centre, half width, sideways skid, speed factor
    vec4 nature;            // snow around the hill 0..1, summer mats 0/1, season 0..3 from winter, wetness
    vec4 air;               // density of the air nearby, further away, of the mist on the outrun, height of the outrun
    vec4 lightsAt[8];       // lamps reaching each of 32 sections along the hill, one bit each
    vec4 bounceArea;        // picture of the light thrown back by the ground: first x, 1/length, 1/width, texels in a metre
    vec4 frustum;             // half of the picture one metre away, nearest and furthest distance
    vec4 skierRange[4];     // shadows of the jumper: nearest, furthest, size of the lamp (0: sun), 1/width
    vec4 shift;             // how far this picture is moved, points of it in one point of the window, its number 0..63
    vec4 cameraBefore;      // place and clock of the picture before
    mat4 backwards;         // from the space in front of this camera straight into the picture before: exact where nothing moves
    vec4 storm;             // wind that belongs to the weather: its strength, its direction along and across; depth of the shadows of single clouds
    vec4 weather;           // snow running over the ground, crystals in the air, heat, rain on the lens: 0..1 each
    vec4 sea;               // fog lying in the valley: height of its top, softness of it, density (0: none); w: lightning at this moment
    vec4 bolt;              // where the lightning is, its number
    vec4 valley;            // shade of the real mountains: x and z of its corner, 1/length, 1/width; z=0: none
    vec4 snowLie;           // x and z towards the midday sun; share of broadleaved trees in the valley and the height above which none grow
};
uniform sampler2D noiseMap;
uniform sampler2D bounceMap; // a: height of the ground
uniform sampler2D valleyLight; // how much of the sun the real mountains around let through
#define time camera.w
// Details are drawn for the points of the window, also when a single picture has fewer of them.
#define span(x) (fwidth(x)*shift.z)
#ifdef VERTEX
// How far a thing that moves on its own has come through the picture since the last one.
vec2 wayFrom(vec3 before,vec4 now) {vec4 old=viewProjection*vec4(before,1.);return now.w>.1&&old.w>.1?now.xy/now.w-old.xy/old.w:vec2(0.);}
#endif
// Distance in one byte for the haze: every step is two percent of it.
float farness(float metres) {return log2(max(metres,1.))/8.1;}

// Curve of a camera beside a real hill (AgX): bright snow and floodlights roll off into white without
// bending the colours, shadows stay deep, colours sober with hardly any tint.
vec3 shown(vec3 x) {
    const mat3 inset=mat3(.842479062253094,.0423282422610123,.0423756549057051,.0784335999999992,.878468636469772,.0784336,.0792237451477643,.0791661274605434,.879142973793104);
    const float low=-12.47393,high=4.026069;
    x=inset*max(x*1.75,vec3(1e-10));
    x=(clamp(log2(x),low,high)-low)/(high-low);
    vec3 x2=x*x,x4=x2*x2;
    x=15.5*x4*x2-40.14*x4*x+31.96*x4-6.868*x2*x+.4298*x2+.1191*x-.00232; // already for the screen
    x=pow(max(x,vec3(0.)),vec3(1.35)); // a little more bite, as a broadcast camera has
    float k=dot(x,vec3(.2126,.7152,.0722)),strong=max(x.r,max(x.g,x.b))-min(x.r,min(x.g,x.b));
    // Keep snow whites neutral. Open shade sees the blue sky, low direct sun warms midtones.
    float clear=(1.-clamp(skyHorizon.w,0.,1.))*(1.-clamp(sunColour.w,0.,1.));
    float lowSun=clear*(1.-smoothstep(.08,.44,sunDirection.y));
    x*=vec3(1.)+vec3(-.026,.002,.048)*(1.-smoothstep(.14,.66,k))*(.55+.45*clear)
        +vec3(.035,.005,-.032)*lowSun*smoothstep(.22,.6,k)*(1.-smoothstep(.72,.96,k));
    x=mix(vec3(k),x,1.06-.14*smoothstep(.15,.75,strong)); // the loudest colours lose most
    x=clamp(x,0.,1.);
    return mix(x,x*x*(3.-2.*x),.39); // deep shadows and clean snow, as on a broadcast
}
// Where a point that is this far from the camera was in the picture before, z: how far it was then.
vec3 cameFrom(vec2 uv,float metres) {
    vec3 v=vec3((uv*2.-1.)*frustum.xy,1.);v*=metres/length(v);vec4 b=backwards*vec4(v.xy,-v.z,1.);b.w=max(b.w,1e-3);b.xy/=b.w;
    return vec3(b.xy*.5+.5,b.w*length(vec3(b.xy*frustum.xy,1.)));
}
// Most of the haze lies low in the valley: a way that climbs above the outrun passes through less of it.
float aloft(float a,float b) {a=max(a-air.w,0.)/350.;b=max(b-air.w,0.)/350.;float d=b-a;return abs(d)<.01?exp(-a):(exp(-a)-exp(-b))/d;}
vec3 skyColour(vec3 d) {
    float up=clamp(d.y,0.,1.);
    vec3 sky=mix(skyHorizon.rgb,skyZenith.rgb,pow(up,skyGlow.w));
    // Light around the sun, or the last light behind the valley.
    vec3 flat_=normalize(vec3(d.x,0.,d.z)+1e-5),sunFlat=normalize(vec3(sunDirection.x,0.,sunDirection.z));
    float towards=max(0.,dot(flat_,sunFlat));
    sky+=skyGlow.rgb*pow(towards,3.)*exp(-up*7.);
    float near_=max(0.,dot(d,sunDirection.xyz));
    sky+=sunColour.rgb*(pow(near_,24.)*.035+pow(near_,240.)*.16);
    return sky;
}
// Lamps that are switched off are not asked at all.
int lampCount() {return sunColour.w>.002?int(windGrid.w):0;}
int lampsAt(float x) {int i=int(clamp((x-windGrid.x)*windGrid.y+.5,0.,31.));return int(lightsAt[i/4][i%4]);}
vec4 windAt(float x) {
    float p=clamp((x-windGrid.x)*windGrid.y,0.,30.999);int i=int(p);
    return mix(wind[i],wind[i+1],p-float(i));
}
// The same with the wind of a storm: for whatever only shows the weather.
vec4 airAt(float x) {vec4 w=windAt(x);w.xz+=storm.yz*storm.x;w.w=length(w.xyz);return w;}
// Colour of the open ground: old grass in winter, fresh in spring, deep in summer, brown in autumn.
vec3 meadow() {
    vec3 grass=nature.z<.5?vec3(.105,.098,.052):nature.z<1.5?vec3(.088,.148,.034):nature.z<2.5?vec3(.076,.128,.036):vec3(.140,.118,.042);
    return mix(grass,vec3(.168,.146,.080),.60*weather.z); // burnt by the sun
}
// The crowns of a far forest seen as one surface, by the season; leaf: 0 needles, 1 leaves.
vec3 crownColour(float leaf,float own) {
    vec3 needle=(nature.z<.5?vec3(.020,.034,.028):nature.z<1.5?vec3(.024,.050,.022):nature.z<2.5?vec3(.019,.045,.019):vec3(.024,.042,.020))*mix(vec3(.82,.90,1.05),vec3(1.25,1.15,.85),own);
    vec3 leaves=nature.z<.5?vec3(.070,.060,.052):nature.z<1.5?vec3(.066,.130,.030):nature.z<2.5?mix(vec3(.026,.066,.020),vec3(.044,.084,.028),own):mix(vec3(.205,.135,.022),vec3(.215,.072,.016),smoothstep(.25,.95,own));
    return mix(needle,leaves,leaf);
}
// Where leaves grow in a far forest: in patches, fewer with every metre up the mountain.
float leafy(float place,float y) {float share=snowLie.z*(1.-smoothstep(snowLie.w-600.,snowLie.w,y));return smoothstep(-.10,.10,share*1.1-place);}
// Whether snow lies on a place with this noise (0..1, even distribution): the share of nature.x.
float snowLies(float place) {return smoothstep(-.035,.035,nature.x*1.15-.075-place);}
// Where snow stays longest when only part of the land is white: high up, on slopes turned away from the
// midday sun and on gentle ground. It goes first from the sunny meadows down in the valley and from steep
// slopes. Lower is whiter; noise of 0..1 keeps the edges ragged.
float snowPlace(float noise,vec3 position,vec3 normal) {
    float above=clamp((position.y-air.w)/650.,-.3,1.4);
    float sunny=dot(normal.xz,snowLie.xy)*smoothstep(.995,.85,normal.y),steep=smoothstep(.80,.55,normal.y);
    return noise*.55+.30-.60*above+.45*sunny+.30*steep;
}
float halfWidthAt(float x) {
    return x<0.?hill.x:x<hill.w?mix(hill.x,hill.y,x/hill.w):mix(hill.y,hill.z,clamp((x-hill.w)/(hillEnds.x-hill.w),0.,1.));
}
// The mats end a little behind the transition curve, after the line that a jumper has to pass on the feet.
float fallLine() {return hillEnds.x+3.;}
float matsEnd() {return hillEnds.x+14.;}
// Clouds pass in front of the sun and their shadows travel over the hill: how much of its light gets through.
float mountainGap(vec3 p) {return valley.z>0.?textureLod(valleyLight,(p.xz-valley.xy)*valley.zw,0.).r:1.;}
float cloudGap(vec3 p) {
    vec2 at=(p.xz-sunDirection.xz*(p.y/max(.2,sunDirection.y)))*mix(.0019,.0026,storm.w)+time*vec2(.0105,.0047)*(1.+2.*storm.w);
    float cloud=textureLod(noiseMap,at,2.).r*.68+textureLod(noiseMap,at*2.7+.31,2.).r*.32;
    float gap=1.-mix(.66,.93,storm.w)*min(1.,skyHorizon.w*1.4)*smoothstep(mix(.46,.475,storm.w),mix(.565,.535,storm.w),cloud);
    gap*=mountainGap(p);
    return sea.z>0.?gap*mix(.07,1.,smoothstep(-16.,3.,p.y-sea.x)):gap; // little sun comes through the fog in the valley
}
// How close a point is to the brightly lit snow of the hill, 0..1.
float nearHill(vec3 p) {
    float side=max(0.,abs(p.z)-halfWidthAt(p.x)-2.);
    float along=max(max(0.,-p.x-95.),p.x-hillEnds.y-8.);
    return exp(-side*.062-along*.05);
}
