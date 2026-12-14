// Takes the pattern out of the occlusion, but does not cross the edges of things.
in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2D source;
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy),last=textureSize(source,0)-1;vec3 c=texelFetch(source,p,0).rgb;vec2 sum=vec2(0.);float all=0.;
    for(int y=-2;y<2;++y)for(int x=-2;x<2;++x) {
        vec3 s=texelFetch(source,clamp(p+ivec2(x,y),ivec2(0),last),0).rgb;float w=max(1e-3,1.-abs(s.b-c.b)/(.02+c.b*.012));sum+=s.rg*w;all+=w;
    }
    result=vec4(sum/all,c.b,1.);
}
