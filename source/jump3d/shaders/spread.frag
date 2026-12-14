// Widens it by as much as the softest edge reaches. Where nothing is left, no light is hidden by the jumper.
layout(location=0) out vec4 result;
uniform sampler2D source;
void main() {
    ivec2 p=ivec2(gl_FragCoord.xy);int size=textureSize(source,0).y,first=p.x/size*size;float most=0.;
    for(int y=-4;y<5;++y)for(int x=-4;x<5;++x)if(x*x+y*y<25) {
        ivec2 q=p+ivec2(x,y);if(q.x>=first&&q.x<first+size&&q.y>=0&&q.y<size)most=max(most,texelFetch(source,q,0).r);
    }
    result=vec4(most);
}
