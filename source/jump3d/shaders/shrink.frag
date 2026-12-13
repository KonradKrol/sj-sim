in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2D source;uniform vec4 texel; // size of a source texel, first pass
vec3 at(vec2 o) {vec3 c=min(texture(source,uv+o*texel.xy).rgb,vec3(24.));if(texel.z>.5){float l=max(c.r,max(c.g,c.b));c*=smoothstep(.9,2.6,l)/(1.+l*.04);}return c;}
void main() {
    if(texel.z>.5) {
        // Four readings between the texels already cover the same square of sixteen.
        result=vec4((at(vec2(-1.,-1.))+at(vec2(1.,-1.))+at(vec2(-1.,1.))+at(vec2(1.,1.)))*.25,1.);return;
    }
    vec3 c=at(vec2(0.))*.125;
    c+=(at(vec2(-1.,-1.))+at(vec2(1.,-1.))+at(vec2(-1.,1.))+at(vec2(1.,1.)))*.125;
    c+=(at(vec2(-2.,0.))+at(vec2(2.,0.))+at(vec2(0.,-2.))+at(vec2(0.,2.)))*.0625;
    c+=(at(vec2(-2.,-2.))+at(vec2(2.,-2.))+at(vec2(-2.,2.))+at(vec2(2.,2.)))*.03125;
    result=vec4(c,1.);
}
