// How far everything is, at half of the resolution.
in vec2 uv;layout(location=0) out vec4 result;
uniform sampler2DMS depths;
void main() {float d=texelFetch(depths,ivec2(uv*vec2(textureSize(depths))),0).r;result=vec4(frustum.z*frustum.w/(frustum.w-d*(frustum.w-frustum.z)));}
