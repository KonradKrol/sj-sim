// Snow crystals and spray. Each quad is stretched along its motion seen by the camera.
layout(location=0) in vec2 corner;
layout(location=5) in vec4 place;    // xyz, size; negative: snow thrown up by the skis, lit like a thick cloud
layout(location=6) in vec4 motion;   // velocity relative to the camera, opacity
uniform vec4 lens;                   // width, height, shutter, pixel scale
uniform vec4 tint[16];               // sparks of fireworks, then confetti
uniform vec4 picture,window;         // window.z: part of the time between two pictures with the shutter open, w: that time
out vec2 vUv;out vec4 vColour;out float vFar;flat out float vRag;
void main() {
    vec4 a=viewProjection*vec4(place.xyz,1.),b=viewProjection*vec4(place.xyz-motion.xyz*lens.z,1.);a.xy-=shift.xy*a.w;b.xy-=shift.xy*b.w;vFar=0.;vRag=0.;
    vec4 nothing=vec4(0.,0.,-2.,1.);
    if(a.w<.12||b.w<.12){gl_Position=nothing;vColour=vec4(0.);vUv=corner;return;}
    vec2 sa=a.xy/a.w*lens.xy,sb=b.xy/b.w*lens.xy;
    int kind=motion.w<0.?int(-motion.w):-1;
    if(window.z>0.&&kind!=20) { // the way across the window since the last picture, with the turn of the camera
        vec4 c=previousViewProjection*vec4(place.xyz-motion.xyz*window.w-camera.xyz+cameraBefore.xyz,1.);
        if(c.w>.12)sb-=(sa-c.xy/c.w*lens.xy)*window.z;
    }
    if(kind==22) { // a rag of snow dragged over the ground: long, low and torn off in the direction of the wind
        vec4 tail=viewProjection*vec4(place.xyz-vec3(storm.y,.05,storm.z)*place.w*3.4,1.);tail.xy-=shift.xy*tail.w;if(tail.w<.12){gl_Position=nothing;vColour=vec4(0.);vUv=corner;return;}
        sb=tail.xy/tail.w*lens.xy;
    }
    vec2 line=sa-sb;float stretch=length(line);
    vec2 u=stretch>.01?line/stretch:vec2(1.,0.),v=vec2(-u.y,u.x);
    float radius=abs(place.w)*lens.w/a.w,shown=max(radius,.75);
    float fade=min(1.,radius*radius/(shown*shown)*1.6)*shown*2./(shown*2.+stretch);
    // Rain is seen as streaks, not as single drops.
    int code=motion.w<0.?int(-motion.w):-1;float opacity=code<0?motion.w:fract(-motion.w);
    if(code>=0)fade=min(1.,radius/shown*1.15);
    else if(nature.w>.5)fade=min(1.,radius/shown*.95)*smoothstep(.12,1.2,a.w)*min(1.,stretch/6.);
    vec2 at=(corner.x>0.?sa:sb)+(u*corner.x+v*corner.y)*shown;
    vUv=corner;gl_Position=vec4(at.x/lens.x*a.w,at.y/lens.y*a.w*picture.x,a.z,a.w);vFar=distance(camera.xyz,place.xyz);
    if(code>=0&&code<8){vColour=vec4(tint[code].rgb*(code==6?6.:5.),opacity*fade);return;} // they shine themselves
    // Powder passes light on: against the sun or a lamp it flares up, with the light behind the camera it is dull.
    vec3 ray=normalize(place.xyz-camera.xyz),light=ambient(place.xyz,vec3(0.,1.,0.))*1.3+sunColour.rgb*sunDirection.w*cloudGap(place.xyz)*(.34+1.5*pow(max(0.,dot(ray,sunDirection.xyz)),5.));int count=int(windGrid.w);
    for(int i=0;i<count;++i) {
        vec3 d=lightPosition[i].xyz-place.xyz;float l2=dot(d,d),range=lightPosition[i].w;if(l2>range*range)continue;
        vec3 l=d*inversesqrt(l2);float cone=smoothstep(lightDirection[i].w,lightColour[i].w,dot(-l,lightDirection[i].xyz)),edge=1.-l2*l2/(range*range*range*range);
        light+=lightColour[i].rgb*(cone*edge*edge/(l2+25.)*(.72+1.5*pow(max(0.,dot(ray,l)),4.)));
    }
    if(code==22){vColour=vec4(light*.86,opacity);vFar=-vFar;vRag=fract(float(gl_InstanceID)*.61803);return;}
    if(code==23){vColour=vec4(light*vec3(.52,.55,.61),opacity*min(1.,radius/shown)*(1.-fogTo(place.xyz)));vFar=-vFar;vRag=fract(float(gl_InstanceID)*.61803);return;} // smoke of a chimney, torn like a rag
    if(code==21){float flare=fract(-motion.w);vColour=vec4(light*(1.5+9.*flare*flare)+vec3(.02),fade);vUv*=.8;return;} // a crystal of ice turns its face to a lamp or to the sun
    if(code==20){vColour=vec4(light*.028+vec3(.0015),opacity*fade);vUv*=.5;return;} // a crow: every quad is a wing or the body
    vec3 own=vec3(1.15);if(place.w<0.){float lump=fract(sin(float(gl_InstanceID)*12.9898)*43758.5453);own=mix(vec3(.33,.39,.49),vec3(.74,.79,.86),lump*lump);} // lumps in the shade of the others
    vColour=vec4(light*(code<0?own:tint[min(code,15)].rgb),opacity*fade);if(code>=0)vUv*=.55; // confetti has edges
}
