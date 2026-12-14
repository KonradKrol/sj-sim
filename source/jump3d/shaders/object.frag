in vec3 vPosition;in vec3 vNormal;in vec2 vUv;in vec4 vColour;in vec4 vMaterial;
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;
uniform sampler2D atlas;
void main() {
    way=vec2(0.);
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);
    if(!gl_FrontFacing)normal=-normal;
    castShadows(vPosition,normal,.03);
    vec3 base=vColour.rgb;base*=base;
    if(vMaterial.a>.5){vec3 t=texture(atlas,vUv).rgb;base=t*t;}
    float rough=max(.10,vMaterial.r),metal=vMaterial.g,glow=vMaterial.b*vMaterial.b*46.;
    if(vMaterial.a>.15&&vMaterial.a<.45&&nature.y>.5) {
        // Without snow: bare roofs and steps, and the summer track of ceramic studs between rubber mesh.
        if(vMaterial.a<.25){base=mix(vec3(.052,.056,.064),base,snowLies(.25+.5*texture(noiseMap,vPosition.xz*.21).r));rough=.6;}
        else {
            vec2 cell=vUv*vec2(26.,26.);cell.x+=.5*mod(floor(cell.y),2.);float shown=1.-smoothstep(.25,.9,max(span(cell.x),span(cell.y)));
            vec2 q=fract(cell)-.5;float round_=dot(q,q);
            if(vMaterial.a<.35)base=vec3(.030,.034,.038)*mix(.85,mix(.35,1.35,smoothstep(.06,.16,round_)),shown); // holes of the mesh
            else {base=vec3(.50,.55,.57)*mix(.92,mix(1.10,.62,smoothstep(.10,.20,round_)),shown);rough=.22;}
        }
    }
    vec4 grain=texture(noiseMap,vPosition.xy*.9+vPosition.z*.9);
    base*=.88+.24*grain.r;
    Light light=floodlights(vPosition,normal,view,rough,vec3(.05),true);
    vec3 reflection=surroundings(vPosition,reflect(-view,normal));
    float fresnel=.04+.96*pow(1.-max(dot(normal,view),0.),5.)*(1.-rough);
    vec3 fill=base*(1.-metal*.7)*ambient(vPosition,normal)*vColour.a,colour=base*(1.-metal*.7)*light.diffuse+fill;
    colour+=light.specular*mix(vec3(1.),base*9.,metal)+reflection*mix(vec3(fresnel),base,metal*(1.-rough)*.9)*(1.-rough*.8);
    colour+=(vMaterial.a>.5?base*base:vColour.rgb*vColour.rgb)*glow;
    if(vMaterial.b>.95&&vMaterial.a<.5)colour*=mix(.02,1.,sunColour.w); // lamps follow the time of day
    result=vec4(fogged(colour,vPosition),distance(camera.xyz,vPosition));
    away=account(vPosition,colour,fill,base*(1.-metal*.7)*light.sun);
}
