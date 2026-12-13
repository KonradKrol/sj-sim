in float vSide;in vec4 vTint;layout(location=0) out vec4 result;
void main() {float core=1.-abs(vSide);float a=vTint.a*(core*core*.65+smoothstep(.72,1.,core)*.5);result=vec4(vTint.rgb*a*1.5,a*.15);}
