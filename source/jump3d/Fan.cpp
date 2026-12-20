// A spectator close to the camera: a face, hands with fingers, clothes that differ from person to person.
// Everybody shares this one body; the shader gives each of them a build, a hat, hair, a jacket and a pose.
#include "Crowd.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

namespace Jump3D {
namespace {
using V=QVector3D;
constexpr float pi=3.14159265f;
struct Ring {V middle;float deep,wide;}; // half sizes along x and z
using Carve=std::function<V(const V &,float,float)>; // point, angle (0 in front), way along the rings 0..1
float ease(float a,float b,float x) {x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}
float bump(float x,float width) {return std::exp(-x*x/(width*width));}

struct Builder {
    Mesh m;
    void surface(int kind,const QVector<V> &points,int rows,int columns,bool closed,const V *inside=nullptr) {
        const int first=int(m.vertices.size());QVector<V> normals(points.size());QVector<quint32> faces;
        for(int i=0;i+1<rows;++i)for(int j=0;j<columns-(closed?0:1);++j) {
            const quint32 a=quint32(i*columns+j),b=quint32(i*columns+(j+1)%columns),c=a+quint32(columns),d=b+quint32(columns);
            for(const auto &t:{std::array<quint32,3>{a,c,b},std::array<quint32,3>{b,c,d}}) {
                const V n=V::crossProduct(points[int(t[1])]-points[int(t[0])],points[int(t[2])]-points[int(t[0])]);for(const quint32 k:t){normals[int(k)]+=n;faces.append(k);}
            }
        }
        V middle;if(inside)middle=*inside;else{for(const auto &p:points)middle+=p;middle/=float(points.size());}
        double outward=0;for(int i=0;i<points.size();++i)outward+=V::dotProduct(normals[i],points[i]-middle);
        for(int i=0;i<points.size();++i)m.add(points[i],(outward<0?-normals[i]:normals[i]).normalized(),{float(kind),1},{});
        for(const quint32 k:faces)m.indices.append(quint32(first)+k);
    }
    // A skin over rings with smooth normals. gather: 0..1, how much closer the points lie in front than behind.
    void shape(int kind,const QVector<Ring> &rings,int sides,const Carve &carve={},float gather=0) {
        QVector<V> points;const int rows=int(rings.size());
        for(int i=0;i<rows;++i)for(int j=0;j<sides;++j) {
            const float t=float(j)/sides*2*pi,a=t-gather*std::sin(t);V p=rings[i].middle+V(std::cos(a)*rings[i].deep,0,std::sin(a)*rings[i].wide);
            points.append(carve?carve(p,a,float(i)/(rows-1)):p);
        }
        surface(kind,points,rows,sides,true);
    }
    // The same over a few rings with a soft curve between them.
    void smooth(int kind,const QVector<Ring> &keys,int rows,int sides,const Carve &carve={}) {
        QVector<Ring> rings;const int n=int(keys.size());
        for(int i=0;i<rows;++i) {
            const float at=float(i)/(rows-1)*(n-1);const int k=std::min(int(at),n-2);const float f=at-k;
            const auto key=[&](int q){return keys[std::clamp(q,0,n-1)];};const Ring a=key(k-1),b=key(k),c=key(k+1),d=key(k+2);
            const auto curve=[&](float p,float q,float r,float s){return q+.5f*f*(r-p+f*(2*p-5*q+4*r-s+f*(3*(q-r)+s-p)));};
            rings.append({{curve(a.middle.x(),b.middle.x(),c.middle.x(),d.middle.x()),curve(a.middle.y(),b.middle.y(),c.middle.y(),d.middle.y()),curve(a.middle.z(),b.middle.z(),c.middle.z(),d.middle.z())},
                          std::max(.0006f,curve(a.deep,b.deep,c.deep,d.deep)),std::max(.0006f,curve(a.wide,b.wide,c.wide,d.wide))});
        }
        shape(kind,rings,sides,carve);
    }
    void ball(int kind,const V &c,float deep,float high,float wide,int rows,int sides,const Carve &carve={},float gather=0) {
        QVector<Ring> rings;for(int i=0;i<=rows;++i){const float b=-pi/2+pi*i/rows;rings.append({c+V(0,std::sin(b)*high,0),std::max(.0004f,std::cos(b)*deep),std::max(.0004f,std::cos(b)*wide)});}
        shape(kind,rings,sides,carve,gather);
    }
    // A finger or a thin frame: a round rod through points.
    void rod(int kind,const QVector<V> &way,const QVector<float> &thick,int sides) {
        QVector<V> points;const int rows=int(way.size());V middle;for(const auto &p:way)middle+=p/float(rows);
        for(int i=0;i<rows;++i) {
            const V along=(way[std::min(i+1,rows-1)]-way[std::max(0,i-1)]).normalized();V side=V::crossProduct(along,std::abs(along.y())<.9f?V(0,1,0):V(1,0,0)).normalized();const V up=V::crossProduct(side,along);
            for(int j=0;j<sides;++j){const float a=float(j)/sides*2*pi;points.append(way[i]+(side*std::cos(a)+up*std::sin(a))*thick[i]);}
        }
        surface(kind,points,rows,sides,true,&middle);
    }
    // A piece of a ball, for the eyelids: up in degrees as a function of the place across, -1..1.
    void lid(int kind,const V &c,float r,const std::function<float(float)> &from,const std::function<float(float)> &to,int rows,int columns) {
        QVector<V> points;for(int i=0;i<rows;++i)for(int j=0;j<columns;++j) {
            const float across=-1+2.f*j/(columns-1),side=across*1.32f,up=(from(across)+(to(across)-from(across))*i/(rows-1))*pi/180;
            points.append(c+V(std::cos(up)*std::cos(side),std::sin(up),std::cos(up)*std::sin(side))*r);
        }
        surface(kind,points,rows,columns,false,&c);
    }
};
}

Mesh buildNeighbour(int detail)
{
    const float share=detail==0?1.f:detail==1?.56f:.36f;Builder b;const auto n=[&](int full){return std::max(full<8?3:5,int(std::lround(full*share)));};
    const V head(.012f,1.572f,0);
    // Trousers that fold over the knees and the boots.
    for(const float s:{-1.f,1.f}) {
        b.smooth(1,{{{.006f,.06f,s*.102f},.064f,.061f},{{.002f,.16f,s*.101f},.073f,.068f},{{-.004f,.32f,s*.099f},.078f,.071f},{{.012f,.47f,s*.096f},.074f,.069f},{{.012f,.60f,s*.092f},.085f,.080f},{{.0f,.76f,s*.085f},.101f,.095f},{{-.004f,.88f,s*.074f},.108f,.100f}},n(22),n(16),
                 [s](const V &p,float a,float t){const float folds=.0045f*std::sin(t*46+a*1.6f+s)*ease(.45f,.0f,t)+.0035f*std::sin(t*60-a*2)*bump(t-.48f,.12f);return p+V(std::cos(a),0,std::sin(a))*folds;});
        // Boots: a shaft, a foot with a flat sole.
        b.smooth(18,{{{.004f,.02f,s*.104f},.050f,.046f},{{.004f,.09f,s*.103f},.058f,.053f},{{.002f,.17f,s*.102f},.066f,.061f},{{.002f,.185f,s*.102f},.058f,.053f}},n(7),n(14));
        b.ball(18,{.050f,.040f,s*.108f},.142f,.060f,.052f,n(9),n(20),[s](const V &p,float,float){V q=p;q.setY(std::max(0.f,q.y()));const float toe=ease(.03f,.17f,q.x());q.setY(q.y()*(1-.22f*toe));q.setZ(s*.108f+(q.z()-s*.108f)*(1-.14f*bump(q.x()-.0f,.05f)));return q;});
    }
    // The jacket: hem, waist, chest and sloping shoulders.
    b.smooth(0,{{{.0f,.665f,0},.128f,.172f},{{.0f,.672f,0},.142f,.186f},{{.0f,.76f,0},.147f,.189f},{{.002f,.88f,0},.140f,.180f},{{.004f,1.00f,0},.138f,.176f},{{.006f,1.12f,0},.148f,.186f},{{.006f,1.23f,0},.152f,.197f},{{.002f,1.32f,0},.139f,.196f},{{-.004f,1.385f,0},.108f,.158f},{{-.006f,1.425f,0},.084f,.106f},{{-.004f,1.455f,0},.079f,.092f}},n(40),n(30),
             [](const V &p,float a,float t){const float side=std::abs(std::sin(a)),folds=.0050f*std::sin(p.y()*62+std::sin(a*2+.7f)*2.2f)*bump(p.y()-.93f,.16f)*side+.0035f*std::sin(p.y()*41-a*3)*bump(p.y()-1.17f,.10f)*side;Q_UNUSED(t)return p+V(std::cos(a),0,std::sin(a))*folds;});
    // A stand-up collar; a hood lies on the back of some jackets.
    b.smooth(21,{{{-.004f,1.425f,0},.086f,.100f},{{-.002f,1.455f,0},.087f,.094f},{{.002f,1.492f,0},.083f,.088f},{{.002f,1.496f,0},.076f,.081f},{{.0f,1.46f,0},.072f,.076f}},n(9),n(22));
    b.smooth(23,{{{-.070f,1.33f,0},.030f,.072f},{{-.086f,1.36f,0},.060f,.112f},{{-.088f,1.42f,0},.066f,.126f},{{-.080f,1.470f,0},.052f,.112f},{{-.072f,1.490f,0},.026f,.080f}},n(9),n(18));
    // A knitted scarf round the neck, its ends hanging down in front.
    b.shape(9,{{{.006f,1.398f,0},.080f,.086f},{{.008f,1.404f,0},.104f,.110f},{{.010f,1.428f,0},.115f,.115f},{{.012f,1.456f,0},.112f,.108f},{{.012f,1.478f,0},.100f,.096f},{{.012f,1.486f,0},.078f,.078f}},n(26),
            [](const V &p,float a,float t){return p+V(0,(.011f*std::sin(a*2+t*5)-.014f*std::cos(a))*(t>0 && t<1?1.f:.4f),0);});
    for(const auto &end:{std::array<float,3>{-.034f,.30f,.012f},std::array<float,3>{.036f,.39f,.0f}}) {
        QVector<Ring> way;constexpr int rows=9;for(int i=0;i<rows;++i){const float t=float(i)/(rows-1);way.append({{.126f+.034f*ease(0,.35f,t)+.010f*std::sin(t*5+end[0]*40)+end[2],1.425f-end[1]*t,end[0]*(1+.35f*t)},.0075f,.036f});}
        b.shape(9,way,n(12));
    }
    // The head: forehead, sockets of the eyes, nose, cheeks, lips and chin in one skin; more points in front.
    b.ball(2,head,.096f,.130f,.079f,n(34),n(46),[&](const V &p,float,float) {
        V q=p-head;const float front=std::clamp(q.x()/.085f,0.f,1.f),y=q.y(),z=q.z(),side=std::abs(z);
        float x=q.x();
        x+=front*(.0055f*bump(y-.034f,.013f)*bump(side-.026f,.030f)                        // ridge of the brows
            -.0135f*bump(y-.012f,.017f)*bump(side-.033f,.019f)                             // sockets
            +.0070f*bump(y-.010f,.030f)*bump(z,.0095f)                                      // bridge of the nose
            +.0210f*bump(y+.022f,.0165f)*bump(z,.0115f)                                     // its tip
            +.0085f*bump(y+.028f,.0085f)*bump(side-.0115f,.0065f)                           // and wings
            +.0040f*bump(y+.018f,.022f)*bump(side-.046f,.020f)                              // cheeks
            -.0030f*bump(y+.040f,.006f)*bump(z,.006f)                                       // groove over the lip
            +.0055f*bump(y+.056f,.014f)*bump(z,.026f)-.0040f*bump(y+.076f,.007f)*bump(z,.024f)
            +.0105f*bump(y+.094f,.018f)*bump(z,.024f));                                     // chin
        q.setX(x<0?x*(1+.10f*ease(-.05f,.05f,y)-.30f*ease(-.02f,-.11f,y)):x-.010f*ease(.055f,.12f,y)*front);
        q.setZ(z*(1-.26f*ease(-.028f,-.125f,y)*(.35f+.65f*front)+.05f*bump(y-.02f,.05f)*(1-front)));
        return head+q;
    },.52f);
    b.smooth(2,{{{-.012f,1.38f,0},.056f,.060f},{{-.010f,1.44f,0},.052f,.054f},{{-.006f,1.50f,0},.054f,.054f}},n(6),n(14));
    for(const float s:{-1.f,1.f}) {
        const V eye=head+V(.0665f,.0115f,s*.0320f);
        const int across=std::max(9,n(13));b.ball(10,eye,.0124f,.0124f,.0124f,std::max(9,n(12)),std::max(12,n(18)),{},.45f);
        const auto upper=[s](float a){const float out=a*s;return 21.f*std::sqrt(std::max(0.f,1-a*a*.96f))-1.5f*out;};
        const auto lower=[](float a){return -18.f*std::sqrt(std::max(0.f,1-a*a*.96f));};
        b.lid(2,eye,.0137f,upper,[](float){return 88.f;},std::max(4,n(6)),across);b.lid(2,eye,.0135f,[](float){return -88.f;},lower,std::max(4,n(6)),across);
        b.lid(11,eye,.0142f,[=](float a){return upper(a)-3.f;},[=](float a){return upper(a)+4.f*(1-.6f*a*a);},2,across); // lashes
        // Ears.
        b.ball(2,head+V(-.006f,-.002f,s*.0800f),.0185f,.0310f,.0085f,n(9),n(12),[s,&head](const V &p,float,float){V q=p-head;q.setZ(q.z()+s*.30f*(-.006f-q.x())*.5f);return head+q;});
        // Hands: a palm, four fingers a little bent and a thumb.
        const float z=s*.252f;const int hand=s<0?6:7;const V palm(.056f,.800f,z);
        b.ball(hand,palm,.0175f,.047f,.040f,n(9),n(12));
        for(int k=0;k<4;++k) {
            const float across=(k-1.5f)*.0185f,long_=std::array<float,4>{.060f,.071f,.068f,.052f}[std::size_t(k)];const V root=palm+V(.002f,-.032f,across);
            b.rod(hand,{root,root+V(.004f,-long_*.35f,across*.10f),root+V(.013f,-long_*.70f,across*.14f),root+V(.027f,-long_*.96f,across*.14f),root+V(.030f,-long_,across*.14f)},{.0098f,.0095f,.0088f,.0072f,.0012f},n(8));
        }
        b.rod(hand,{palm+V(.008f,.028f,-s*.026f),palm+V(.022f,.006f,-s*.044f),palm+V(.034f,-.016f,-s*.050f),palm+V(.040f,-.034f,-s*.047f),palm+V(.041f,-.038f,-s*.046f)},{.0130f,.0118f,.0100f,.0080f,.0012f},n(8));
        // Sleeves with folds in the elbow and a cuff.
        const int arm=s<0?4:5;QVector<Ring> sleeve;const int steps=n(30);
        sleeve.append({{-.002f,1.415f,s*.135f},.030f,.030f});sleeve.append({{-.001f,1.408f,s*.165f},.056f,.046f});sleeve.append({{.0f,1.392f,s*.188f},.066f,.056f});
        for(int i=0;i<=steps;++i) {
            const float t=float(i)/steps,folds=.0050f*std::sin(t*50)*bump(t-.50f,.13f)+.0030f*std::sin(t*44)*ease(.6f,.95f,t);
            sleeve.append({{.020f*std::min(1.f,t*1.9f)+.026f*std::max(0.f,t*2-1),1.370f-.530f*t,s*(.205f+.044f*std::min(1.f,t*1.8f))},.0660f-.0200f*t+folds,.0605f-.0165f*t+folds});
        }
        sleeve.append({{.046f,.834f,z},.0355f,.0340f});sleeve.append({{.048f,.846f,z},.0300f,.0290f});
        b.shape(arm,sleeve,n(16));
    }
    // Lips: the corners a little up; between them the open mouth, which the shader closes.
    const auto lips=[&](float y,float high,float thick,float bow){b.ball(12,head+V(.0885f,y,0),thick,high,.0245f,n(8),n(18),[&](const V &p,float,float){V q=p-head;const float z=q.z();q.setX(q.x()-z*z*15);q.setY(q.y()+z*z*12.f-.0012f-bow*bump(z,.0045f));return head+q;});};
    lips(-.0515f,.0034f,.0048f,.0012f);lips(-.0592f,.0044f,.0056f,0);
    b.ball(14,head+V(.0900f,-.0560f,0),.0040f,.0110f,.0205f,n(10),n(16),[&](const V &p,float,float){V q=p-head;const float z=q.z();q.setX(q.x()-z*z*15);q.setY(q.y()+z*z*10);return head+q;});
    // Short hair: close to the skull, down to the forehead, the ears and the neck.
    b.ball(17,head+V(-.004f,.006f,0),.103f,.133f,.0865f,n(20),n(34),[&](const V &p,float a,float) {
        V q=p-head;const float from=.5f+.5f*std::cos(a),line=-.078f+(.052f+.078f)*ease(.30f,.80f,from)+.006f*std::sin(a*9)*from;
        const float under=ease(line+.008f,line-.010f,q.y());q*=1-.20f*under;q+=q.normalized()*.0028f*std::sin(a*23+q.y()*31)*(1-under);return head+q;
    });
    // Long hair falls over the shoulders.
    b.smooth(20,{{head+V(-.030f,.055f,0),.070f,.080f},{head+V(-.034f,.0f,0),.076f,.0925f},{head+V(-.038f,-.07f,0),.074f,.0985f},{head+V(-.046f,-.14f,0),.070f,.104f},{head+V(-.056f,-.21f,0),.062f,.104f},{head+V(-.062f,-.255f,0),.040f,.086f},{head+V(-.062f,-.262f,0),.004f,.010f}},n(18),n(34),
             [](const V &p,float a,float t){V q=p;const float lock=.0050f*std::sin(a*13+t*5)+.0030f*std::sin(a*29-t*8);return q+V(std::cos(a),0,std::sin(a))*lock*(.3f+.7f*t);});
    { // A knitted hat with a rolled edge and a pompom.
        b.shape(3,{{{.004f,1.632f,0},.092f,.079f},{{.004f,1.624f,0},.108f,.094f},{{.004f,1.632f,0},.1145f,.0995f},{{.003f,1.652f,0},.1150f,.1000f},{{.002f,1.672f,0},.1125f,.0975f},{{.002f,1.678f,0},.1060f,.0915f}},n(34));
        QVector<Ring> rings;const int rows=n(16);for(int i=0;i<=rows;++i){const float e=pi/2*i/rows;rings.append({{.002f-.014f*std::sin(e),1.668f+.104f*std::sin(e),0},std::max(.001f,.1080f*std::pow(std::cos(e),.74f)),std::max(.001f,.0930f*std::pow(std::cos(e),.74f))});}
        b.shape(3,rings,n(34),[](const V &p,float a,float t){return p+V(std::cos(a),0,std::sin(a))*(.0026f*std::sin(a*3+t*7)*t*(1-t)*4);});
        b.ball(16,{-.012f,1.794f,0},.036f,.034f,.036f,n(12),n(18),[](const V &p,float a,float t){const V c(-.012f,1.794f,0);return c+(p-c)*(1+.07f*std::sin(a*7+t*23)+.05f*std::sin(a*11-t*31));});
        // The peak of a cap.
        QVector<V> peak;const int wide=n(16),deep=n(6);for(const float down:{0.f,.004f})for(int i=0;i<deep;++i){const float t=down>0?1-float(i)/(deep-1):float(i)/(deep-1);for(int j=0;j<wide;++j){const float a=-1.15f+2.3f*j/(wide-1),out=t*.078f*std::pow(std::max(0.f,std::cos(a*.98f)),.55f);peak.append({.004f+std::cos(a)*(.104f)+out,1.640f-.014f*t-.012f*std::pow(std::sin(a),2.f)-down,std::sin(a)*.094f});}}
        const V under(.10f,1.60f,0);b.surface(22,peak,2*deep,wide,false,&under);
    }
    // Glasses.
    for(const float s:{-1.f,1.f}) {
        const V c=head+V(.0905f,.0095f,s*.0335f);QVector<V> rim;QVector<float> thick;const int k=n(18);for(int i=0;i<=k;++i){const float a=2*pi*i/k;rim.append(c+V(-.0035f*std::abs(std::cos(a))*(std::cos(a)*s>0?3.f:.4f),std::sin(a)*.0185f,std::cos(a)*.0235f));thick.append(.0016f);}
        b.rod(19,rim,thick,5);b.rod(19,{c+V(-.010f,.004f,s*.0235f),head+V(.030f,.012f,s*.0800f),head+V(-.008f,.010f,s*.0850f)},{.0016f,.0018f,.0016f},5);
        QVector<V> glass;for(int i=0;i<3;++i)for(int j=0;j<=k;++j){const float a=2*pi*j/k,r=i/2.f;glass.append(c+V(.0012f-.0035f*std::abs(std::cos(a))*(std::cos(a)*s>0?3.f:.4f)*r,std::sin(a)*.0180f*r,std::cos(a)*.0230f*r));}
        const V behind=c-V(.05f,0,0);b.surface(24,glass,3,k+1,false,&behind);
    }
    b.rod(19,{head+V(.0905f,.0125f,-.0105f),head+V(.0945f,.0145f,0),head+V(.0905f,.0125f,.0105f)},{.0015f,.0015f,.0015f},5);
    // A phone, held before the face by those who film: its middle is put between the hands by the shader.
    b.m.box({0,0,0},{.0045f,0,0},{0,.0360f,0},{0,0,.0740f},{});for(int i=int(b.m.vertices.size())-24;i<b.m.vertices.size();++i){b.m.vertices[i].uv[0]=25;b.m.vertices[i].uv[1]=1;}
    { // A scarf held up with both hands: z -1..1 from hand to hand.
        QVector<V> cloth;const int wide=n(26);for(int i=0;i<5;++i)for(int j=0;j<wide;++j)cloth.append({0,-.17f*i/4,-1+2.f*j/(wide-1)});
        const V behind(-1,-.1f,0);b.surface(15,cloth,5,wide,false,&behind);
        const int strands=n(17);for(const float end:{-1.f,1.f})for(int i=0;i<strands;++i){const float y=-.17f*(i+.5f)/strands,half=.0032f*17/strands;b.surface(15,{{0,y+half,end},{0,y-half,end},{0,y+half*.8f,end*1.20f},{0,y-half*.8f,end*1.20f}},2,2,false,&behind);}
    }
    const int pole=int(b.m.vertices.size());b.m.tube({0,0,0},{0,1,0},.014f,.011f,8,{});for(int i=pole;i<b.m.vertices.size();++i){b.m.vertices[i].uv[0]=8;b.m.vertices[i].uv[1]=1;}
    // Where a surface closes in one point its normal comes from the triangles around it.
    auto &v=b.m.vertices;const auto at=[&](quint32 i){return V(v[int(i)].position[0],v[int(i)].position[1],v[int(i)].position[2]);};
    for(int i=0;i<v.size();++i) {
        const V own(v[i].normal[0],v[i].normal[1],v[i].normal[2]);if(own.length()>.5f)continue;
        V sum;for(int k=0;k+2<b.m.indices.size();k+=3)if(const quint32 x=b.m.indices[k],y=b.m.indices[k+1],z=b.m.indices[k+2];int(x)==i || int(y)==i || int(z)==i) {
            V face=V::crossProduct(at(y)-at(x),at(z)-at(x));V beside;for(const quint32 j:{x,y,z})beside+=V(v[int(j)].normal[0],v[int(j)].normal[1],v[int(j)].normal[2]);
            sum+=V::dotProduct(face,beside)<0?-face:face;
        }
        sum=sum.lengthSquared()>0?sum/sum.length():V(0,1,0);for(int c=0;c<3;++c)v[i].normal[c]=sum[c];
    }
    return b.m;
}

}
