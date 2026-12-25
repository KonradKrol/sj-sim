// The ground seen from above: the light it throws back at everything over it, and its height.
in vec3 vPosition;in vec3 vNormal;flat in float vPrepared;
layout(location=0) out vec4 result;
void main() {
    vec3 normal=normalize(vNormal),light=vec3(0.);
    if(sunDirection.w>.5)light+=sunColour.rgb*max(0.,dot(normal,sunDirection.xyz))*sunVisible(vPosition,normal);
    int count=lampCount();
    for(int i=0;i<count;++i) {
        vec3 d=lightPosition[i].xyz-vPosition;float l2=dot(d,d),range=lightPosition[i].w;if(l2>range*range)continue;
        vec3 l=d*inversesqrt(l2);float cone=smoothstep(lightDirection[i].w,lightColour[i].w,dot(-l,lightDirection[i].xyz)),edge=1.-l2*l2/(range*range*range*range);
        light+=lightColour[i].rgb*cone*edge*edge/(l2+25.)*max(0.,dot(normal,l))*staticShadow(i,vPosition,normal);
    }
    light+=ambientAbove.rgb+nearHill(vPosition)*ambientAbove.w*vec3(.030,.036,.046);
    float snowy=vPrepared>.5?1.-nature.y:max(nature.x,(1.-nature.y)*(1.-smoothstep(1.2,4.2,abs(vPosition.z)-halfWidthAt(vPosition.x)))*step(0.,vPosition.x)*step(vPosition.x,hillEnds.y+4.));
    vec3 bare=vPrepared>.5&&vPosition.x<matsEnd()?vec3(.028,.095,.066):meadow();
    // Dry powder scatters more light than a wet or glazed surface.
    vec3 snowReflectance=mix(vec3(.84,.875,.92),vec3(.56,.62,.68),nature.w);
    result=vec4(light*mix(bare,snowReflectance,snowy),vPosition.y);
}
