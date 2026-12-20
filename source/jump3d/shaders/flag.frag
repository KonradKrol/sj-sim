in vec3 vPosition;in vec3 vNormal;in vec2 vUv;flat in float vHue;
layout(location=0) out vec4 result;layout(location=1) out vec4 away;layout(location=2) out vec2 way;in vec2 vWay;
void main() {
    way=vWay;
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);if(dot(normal,view)<0.)normal=-normal;castShadows(vPosition,normal,.1);
    vec3 base=vHue<.5?vec3(.66,.86,.16):vec3(.82,.88,.98);
    float w=span(vUv.y)+1e-4;
    vec3 other=vHue<.5?vec3(.012,.045,.13):vec3(.70,.05,.08);
    base=mix(base,other,smoothstep(.34-w,.34,vUv.y)*(1.-smoothstep(.66,.66+w,vUv.y)));
    Light front=floodlights(vPosition,normal,view,.7,vec3(.2),false),back=floodlights(vPosition,-normal,view,.7,vec3(.2),false);
    vec3 fill=base*ambient(vPosition,normal),colour=base*(front.diffuse+back.diffuse*.45)+fill;
    result=vec4(fogged(colour,vPosition),distance(camera.xyz,vPosition));
    away=account(vPosition,colour,fill,vec3(0.));
}
