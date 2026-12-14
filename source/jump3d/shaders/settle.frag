// Joins the sixteen neighbours that looked at sixteen depths of the haze.
in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2D source;
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy),last=textureSize(source,0)-1;vec3 sum=vec3(0.);
    for(int y=-2;y<2;++y)for(int x=-2;x<2;++x)sum+=texelFetch(source,clamp(p+ivec2(x,y),ivec2(0),last),0).rgb;
    result=vec4(sum/16.,1.);
}
