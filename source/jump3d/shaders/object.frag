in vec3 vPosition;in vec3 vNormal;in vec2 vUv;in vec4 vColour;in vec4 vMaterial;
layout(location=0) out vec4 result;
uniform sampler2D atlas;
void main() {
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);
    if(!gl_FrontFacing)normal=-normal;
    vec3 base=vColour.rgb;base*=base;
    if(vMaterial.a>.5){vec3 t=texture(atlas,vUv).rgb;base=t*t;}
    vec4 grain=texture(noiseMap,vPosition.xy*.9+vPosition.z*.9);
    base*=.88+.24*grain.r;
    float rough=max(.10,vMaterial.r),metal=vMaterial.g,glow=vMaterial.b*vMaterial.b*46.;
    Light light=floodlights(vPosition,normal,view,rough,.05,true,.03);
    vec3 reflection=surroundings(vPosition,reflect(-view,normal));
    float fresnel=.04+.96*pow(1.-max(dot(normal,view),0.),5.)*(1.-rough);
    vec3 colour=base*(1.-metal*.7)*(light.diffuse+ambient(vPosition,normal)*vColour.a);
    colour+=light.specular*mix(vec3(1.),base*9.,metal)+reflection*mix(vec3(fresnel),base,metal*(1.-rough)*.9)*(1.-rough*.8);
    colour+=(vMaterial.a>.5?base*base:vColour.rgb*vColour.rgb)*glow;
    if(vMaterial.b>.95&&vMaterial.a<.5)colour*=mix(.02,1.,sunColour.w); // lamps follow the time of day
    result=vec4(fogged(colour,vPosition),distance(camera.xyz,vPosition));
}
