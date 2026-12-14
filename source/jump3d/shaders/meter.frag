// The exposure follows the picture a little: less light with a frame full of snow, more before the dark
// forest. The camera measures all of it into one point that settles slowly.
layout(location=0) out vec4 result;
uniform sampler2D source; // roots of colours folded into 0..1
uniform vec4 pace;        // x: how much of the new measurement counts, yz: moves the places that are asked, w: usual brightness of this hour
void main() {
    float sum=0.,all=0.;
    for(int y=0;y<7;++y)for(int x=0;x<12;++x) {
        vec2 at=(vec2(x,y)+pace.yz)/vec2(12.,7.),c=at-.5;float weight=1.-.9*dot(c,c)*2.; // the middle counts most
        vec3 s=texture(source,at).rgb;s*=s;s/=max(1.-max(s.r,max(s.g,s.b)),1e-2);
        sum+=log(dot(s,vec3(.2126,.7152,.0722))+.004)*weight;all+=weight;
    }
    result=vec4(vec3(clamp(pow(pace.w/exp(sum/all),.28),.82,1.20)),pace.x);
}
