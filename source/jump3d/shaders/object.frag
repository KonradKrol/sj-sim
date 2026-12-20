in vec3 vPosition;in vec3 vNormal;in vec2 vUv;in vec4 vColour;in vec4 vMaterial;
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;
uniform sampler2D atlas;
#ifdef HELD
in vec2 vWay;
#endif
void main() {
    way=vec2(0.);
#ifdef HELD
    way=vWay;
#endif
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);
    if(!gl_FrontFacing)normal=-normal;
    castShadows(vPosition,normal,.03);
    vec3 base=vColour.rgb;base*=base;
    if(vMaterial.a>.5){vec3 t=texture(atlas,vUv).rgb;base=t*t;}
    float rough=max(.10,vMaterial.r),metal=vMaterial.g,glow=vMaterial.b*vMaterial.b*46.;
    if(vMaterial.a>.05&&vMaterial.a<.15){float on=smoothstep(.05,.8,sunColour.w);glow*=on*mix(1.,.55,nature.y);base=vMaterial.a<.115?base*mix(.45,1.,on):mix(vec3(.018,.024,.032),base,on);} // by day a strip is dull plastic and a window dark glass
    if(vMaterial.a>.15&&vMaterial.a<.45&&nature.y>.5) {
        // Without snow: bare roofs and steps, and the summer track of ceramic studs between rubber mesh.
        if(vMaterial.a<.25){base=mix(vec3(.052,.056,.064),base,snowLies(.25+.5*texture(noiseMap,vPosition.xz*.21).r));rough=.6;}
        else {
            vec2 cell=vUv*vec2(26.,26.);cell.x+=.5*mod(floor(cell.y),2.);float shown=1.-smoothstep(.25,.9,max(span(cell.x),span(cell.y)));
            vec2 q=fract(cell)-.5;float round_=dot(q,q);
            if(vMaterial.a<.35)base=vec3(.030,.034,.038)*mix(.85,mix(.35,1.35,smoothstep(.06,.16,round_)),shown); // holes of the mesh
            else {
                // Porcelain greyed by skis and water, darker where the dirt stays between the studs.
                float dirt=texture(noiseMap,vUv*vec2(.11,2.3)).r*.6+texture(noiseMap,vUv*vec2(.9,5.)).r*.4;
                base=vec3(.235,.250,.252)*mix(.86,mix(1.12,.40,smoothstep(.10,.20,round_)),shown)*mix(.66,1.18,smoothstep(.36,.64,dirt));rough=.38;}
        }
    }
    vec4 grain=texture(noiseMap,vPosition.xy*.9+vPosition.z*.9);
    base*=.88+.24*grain.r;
    if(vMaterial.b<.5&&distance(camera.xyz,vPosition)<150.) {
        // Weather leaves its marks: water has run down the walls and the boards, frost sits on the steel, snow was thrown against the boards.
        float upright=1.-smoothstep(.35,.8,abs(normal.y)),along=abs(normal.x)>abs(normal.z)?vPosition.z:vPosition.x;
        float run=texture(noiseMap,vec2(along*.83,vPosition.y*.045)).r*.65+texture(noiseMap,vec2(along*2.9,vPosition.y*.13)).r*.35,patch_=texture(noiseMap,vec2(along,vPosition.y)*.21).r;
        base*=1.-upright*(.42*smoothstep(.47,.66,run)+.22*smoothstep(.46,.64,patch_))*vec3(.92,1.,1.08);
        bool printed=vMaterial.a>.5;
        if(printed)base=mix(vec3(dot(base,vec3(.3,.6,.1))),base,.86);
        if(nature.y<.5&&nature.x>.3) {
            float rare=texture(noiseMap,mat2(.83,.56,-.56,.83)*vec2(along,vPosition.y)*.047+.31).r; // so that the same patches do not come back every few metres
            float rime=smoothstep(.52,.70,patch_*.30+rare*.40+grain.g*.30)*(printed?.22:.42*(1.-.5*metal));
            if(printed&&vUv.x<.251&&vUv.y>.249&&vUv.y<.439)rime=max(rime,.85*smoothstep(.86,.97,fract((vUv.y-.25)*8.)+(texture(noiseMap,vec2(along*.19,.3)).r-.5)*.55+(grain.r-.5)*.16)); // the lower edge of the boards
            base=mix(base,vec3(.66,.70,.75),rime);rough=mix(rough,.85,rime);
        }
    }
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
