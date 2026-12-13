in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2D source;uniform vec4 texel;
void main() {
    vec2 t=texel.xy;
    vec3 c=texture(source,uv).rgb*.25;
    c+=(texture(source,uv+vec2(t.x,0.)).rgb+texture(source,uv-vec2(t.x,0.)).rgb+texture(source,uv+vec2(0.,t.y)).rgb+texture(source,uv-vec2(0.,t.y)).rgb)*.125;
    c+=(texture(source,uv+t).rgb+texture(source,uv-t).rgb+texture(source,uv+vec2(t.x,-t.y)).rgb+texture(source,uv+vec2(-t.x,t.y)).rgb)*.0625;
    result=vec4(c*texel.z,1.);
}
