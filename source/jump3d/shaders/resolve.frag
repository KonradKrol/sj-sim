// Puts one small picture together: light from the surroundings does not reach corners and contacts,
// the haze glows in front of everything, and each point remembers how far away it is.
in vec2 uv;layout(location=0) out vec4 result; // far too bright where the jumper is: nothing is known about the world there
layout(location=1) out float metres; // negative on the jumper
uniform sampler2D colours,infos,depths,haze;
uniform vec4 settings; // there is haze
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy);float d=texelFetch(depths,p,0).r,z=frustum.z*frustum.w/(frustum.w-d*(frustum.w-frustum.z));
    vec3 colour=texelFetch(colours,p,0).rgb;vec4 info=texelFetch(infos,p,0);
#if DETAIL>0
    colour*=contact(uv,z,info);
#endif
    if(settings.x>.5)colour+=texture(haze,uv).rgb;
    float far=min(z*length(vec3((uv*2.-1.-shift.xy)*frustum.xy,1.)),900.);
    result=vec4(info.a<.5?vec3(6e4):colour,1.);metres=info.a<.5?-far:far;
}
