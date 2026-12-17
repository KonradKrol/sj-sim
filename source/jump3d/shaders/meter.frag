// The exposure follows the picture a little: less light with a frame full of snow, more before the dark
// forest. The camera measures all of it into one point that settles slowly. On a hill that lies in the shade
// of its mountain the operator opens the lens and sets the white balance for the shade: snow stays white there,
// and whatever is still in the sun behind it burns out a little, as in every broadcast of a winter afternoon.
layout(location=0) out vec4 result;
uniform sampler2D source; // roots of colours folded into 0..1
uniform sampler2D infos;  // g: share of the light from everywhere, b: of the light of the sun
uniform vec4 fair;        // x: how clear the sunny day is, 0 by night and under clouds
uniform vec4 pace;        // x: how much of the new measurement counts, yz: moves the places that are asked, w: usual brightness of this hour
void main() {
    float sum=0.,all=0.,shade=0.,known=0.;
    for(int y=0;y<7;++y)for(int x=0;x<12;++x) {
        vec2 at=(vec2(x,y)+pace.yz)/vec2(12.,7.),c=at-.5;float weight=1.-.9*dot(c,c)*2.; // the middle counts most
        vec3 s=texture(source,at).rgb;s*=s;s/=max(1.-max(s.r,max(s.g,s.b)),1e-2);
        sum+=log(dot(s,vec3(.2126,.7152,.0722))+.004)*weight;all+=weight;
        vec4 from=texture(infos,at);
        if(from.a>.6&&from.a<.97){known+=weight;if(from.a<.82)shade+=weight;} // people tell whether they stand in the sun
        else if(from.g+from.b>.5){shade+=weight*from.g/(from.g+from.b);known+=weight;} // trees do not tell
    }
    float open=fair.x*smoothstep(.62,.94,shade/max(known,.01))*smoothstep(.06,.24,known/all);
    result=vec4(clamp(pow(pace.w/exp(sum/all),.28),.82,mix(1.20,1.36,fair.x))*mix(vec3(1.),vec3(2.85,2.64,2.36),open),pace.x);
}
