in vec3 vPosition;in vec3 vNormal;in vec3 vRest;in vec3 vRestNormal;flat in float vPart;in vec2 vRegion;
layout(location=0) out vec4 result;layout(location=1) out float away;
uniform sampler2D atlas;
uniform sampler2D bib;
uniform vec4 flutter;
uniform vec3 accent;
float band(float x,float a,float b) {float w=fwidth(x)*.75+1e-5;return smoothstep(a-w,a+w,x)*(1.-smoothstep(b-w,b+w,x));}
float above(float x,float a) {float w=fwidth(x)*.75+1e-5;return smoothstep(a-w,a+w,x);}

void main() {
    vec3 view=normalize(camera.xyz-vPosition),normal=normalize(vNormal);
    int part=int(vPart+.5);
    vec3 p=vRest,base=vec3(.5);
    // The head is modelled in a slightly larger scale.
    if(part>2&&part<6)p=vec3(.010,1.545,0.)+(p-vec3(.010,1.545,0.))/.93;
    float rough=.6,coat=0.,sheen=0.,open=1.;
    vec3 navy=vec3(.012,.030,.085),white=vec3(.80,.84,.90),lime=accent;
    if(part==0) {
        rough=.62;sheen=.35;
        float side=abs(p.z),arm=above(vRegion.x,.5),leg=vRegion.y;
        base=navy;
        // Torso: a light chevron rising to the shoulders.
        float chevron=p.y-1.285-side*.62;
        vec3 body=mix(navy,white,above(chevron,.0));body=mix(body,lime,band(chevron,-.030,.004));
        // Trousers: light outer seam, knee panel, darker seat.
        float outer=side-.095,seam=atan(p.x,outer);
        vec3 trousers=mix(navy,lime,band(seam,-.16,.16)*step(0.,outer));
        trousers=mix(trousers,white,band(p.y,.275,.345));trousers=mix(trousers,lime,band(p.y,.260,.273)+band(p.y,.347,.360));
        base=mix(body,trousers,above(leg,.45));
        // Sleeves.
        float along=dot(vec3(0.,p.y-1.435,side-.185),vec3(0.,-.766,.643));
        vec3 sleeve=mix(white,navy,above(along,.135));sleeve=mix(sleeve,lime,band(along,.115,.135)+band(along,.47,.50));
        base=mix(base,sleeve,arm);
        base=mix(base,navy*1.6,above(p.y,1.482)*(1.-arm)); // collar
        // Start number.
        float vest=(1.-arm)*band(p.y,1.045,1.405)*(1.-above(side,.150))*step(.18,abs(vRestNormal.x));
        if(vest>0.) {
            vec2 uv=vec2(.5+(vRestNormal.x>0.?-p.z:p.z)/.30,1.-(p.y-1.045)/.36);
            
            vec4 t=texture(bib,uv);base=mix(base,t.rgb*t.rgb,vest);rough=mix(rough,.5,vest);sheen*=1.-vest;
        }
        // Folds: woven texture plus creases moving in the airflow.
        vec2 cloth=vec2(atan(p.z,p.x)*.35+p.z*1.3,p.y*1.1);
        vec4 a=texture(noiseMap,cloth*vec2(1.6,.9)+vec2(0.,time*.55*flutter.x)),b=texture(noiseMap,cloth*vec2(5.1,2.2)+vec2(0.,time*1.3*flutter.x));
        vec2 bend=(a.gb-.5)*(.34+.35*flutter.y)+(b.gb-.5)*.16;
        vec3 t1=normalize(cross(normal,vec3(.31,.83,.46))),t2=cross(normal,t1);
        normal=normalize(normal+t1*bend.x+t2*bend.y);
        open=.82+.36*a.r;
        float seams=band(abs(fract(atan(p.z,p.x)/1.5708)-.5),.492,.5)*(1.-arm)*(1.-leg);
        base*=1.-.35*seams;
        base*=1.-.22*smoothstep(.06,0.,abs(side-.17))*step(1.25,p.y)*step(p.y,1.42); // armpit
    } else if(part==1) {
        base=mix(vec3(.75,.80,.87),vec3(.025,.035,.06),above(p.y,.085)*(1.-above(p.y,.12))+above(.030,p.y));
        base=mix(base,vec3(.02,.03,.05),step(p.x,-.072));
        rough=.28;coat=.6;
    } else if(part==2) {
        base=mix(vec3(.018,.022,.032),lime,band(dot(vec3(0.,p.y-1.435,abs(p.z)-.185),vec3(0.,-.766,.643)),.50,.545));
        rough=.55;sheen=.2;
    } else if(part==3) {
        float z=abs(p.z),crown=p.y-1.66;
        base=mix(white,navy*1.2,above(z,.052)*(1.-above(z,.074)));
        base=mix(base,lime,1.-above(z,.022));
        base=mix(base,vec3(.02,.03,.05),above(1.588,p.y));
        // Strap of the goggles.
        base=mix(base,vec3(.015,.02,.03),band(crown+p.x*.05,-.030,.012)*step(p.x,.075));
        base=mix(base,lime,band(crown+p.x*.05,-.0115,-.0065)*step(p.x,.075));
        rough=.16;coat=1.;
        vec3 inside=vec3(.015);base=mix(base,inside,step(dot(vRestNormal,p-vec3(.012,1.655,0.)),0.));
    } else if(part==4) {
        float rim=max(abs(p.y-1.655)/.052,abs(p.z)/.092);
        base=mix(vec3(.010,.012,.020),vec3(.012),above(rim,.90));
        rough=above(rim,.90)>.5?.5:.045;coat=above(rim,.90)>.5?.2:2.;
    } else if(part==5) {
        base=mix(vec3(.55,.33,.23),vec3(.016,.022,.036),max(above(p.y,1.70),above(1.580,p.y)));
        base=mix(base,vec3(.40,.15,.12),band(p.y,1.590,1.600)*step(.09,p.x)*step(abs(p.z),.022));
        rough=.5;
    } else if(part==6) {
        if(vRestNormal.y>.5) {
            float f=(p.x+1.05)/2.42;
            base=texture(atlas,vec2(.5+clamp(f,.004,.996)*.5,.25+(.5+clamp(p.z/.112,-.48,.48))*.03125)).rgb;base*=base;
        } else if(vRestNormal.y<-.5) {
            base=mix(vec3(.03,.045,.08),lime*.9,band(p.x,.30,.95)*step(abs(p.z),.050));
            base*=1.-.6*band(abs(p.z),.0,.004);
        } else base=vec3(.55,.58,.62);
        rough=.22;coat=.8;
    } else {base=vec3(.32,.35,.40);rough=.35;coat=.5;}

    Light light=floodlights(vPosition,normal,view,max(rough,.07),part==0||part==2?.16:.06,false,.018);
    float nv=max(dot(normal,view),0.);
    vec3 fill=ambient(vPosition,normal)*open;
    // A television camera is exposed for the athlete: far shots at night lift the jumper from the dark forest.
    float exposed=1.+.85*smoothstep(14.,50.,distance(camera.xyz,vPosition))*(1.-sunColour.w);
    light.diffuse*=exposed;fill*=exposed;
    vec3 colour=base*(light.diffuse+fill);
    colour+=light.specular*(part==4?2.2:1.);
    colour+=sheen*pow(1.-nv,3.)*(light.diffuse*.16+fill*.45);
    if(coat>0.) {
        vec3 r=reflect(-view,normal);float fresnel=.04+.96*pow(1.-nv,5.);
        vec3 seen=surroundings(vPosition,r);
        // The lens is mirrored: violet to amber, like real goggles.
        vec3 tint=part==4?mix(vec3(.95,.52,.18),vec3(.35,.45,1.),smoothstep(.1,.9,nv+.35*normal.y)):vec3(1.);
        colour+=seen*tint*(part==4&&rough<.1?max(fresnel,.55):fresnel*min(coat,1.));
    }
    result=vec4(fogged(colour,vPosition),-distance(camera.xyz,vPosition));
    away=farness(distance(camera.xyz,vPosition));
}
