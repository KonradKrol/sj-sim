in vec2 vUv;in vec4 vColour;layout(location=0) out vec4 result;
void main() {float r=dot(vUv,vUv);float a=vColour.a*smoothstep(1.,.15,r);if(a<.003)discard;result=vec4(vColour.rgb*a,a*.6);}
