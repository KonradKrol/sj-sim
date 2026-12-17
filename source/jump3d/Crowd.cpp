#include "Crowd.h"
#include <QHash>
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <random>

namespace Jump3D {
namespace {
double ease(double a,double b,double x) {x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);}
float wave(float x,float y) // slow pattern over the stands, 0..1
{
    const float v=std::sin(x*.173f+std::sin(y*.31f)*1.7f)+std::sin(x*.067f+2.1f+y*.11f)+.6f*std::sin(x*.411f+y*.53f+.7f);
    return std::clamp(.5f+v*.21f,0.f,.999f);
}
}

Turnout turnout(int level)
{
    const double l=std::clamp(level,0,100);
    if(l<=60)return {0,std::pow(l/60,1.7)};
    if(l<=80)return {1,.70+.30*(l-60)/20};
    if(l<=90)return {2,.72+.28*(l-80)/10};
    return {3,.78+.22*(l-90)/10};
}

int usualTurnout(const QString &country,double hs,bool summer)
{
    static const QHash<QString,int> people{{"POL",84},{"SVN",74},{"DEU",72},{"AUT",72},{"NOR",64},{"CZE",50},{"CHE",48},{"ITA",42},{"FIN",40},{"SWE",38},{"JPN",38},{"USA",36},{"FRA",34},{"RUS",34},{"SVK",34},{"ROU",24},{"KOR",22},{"CHN",22},{"TUR",20},{"KAZ",20}};
    // Everybody wants to see the long flights; small hills are visited by the families of the jumpers.
    const double level=people.value(country.toUpper(),30)+(hs>=185?14:0)-30*(1-ease(45,110,hs));
    return int(std::lround(std::clamp(level*(summer?.80:1),8.,96.)));
}

QVector<Spectator> seatAudience(const QVector<Seat> &seats,const Audience *audience)
{
    QVector<Spectator> people;people.reserve(seats.size());std::mt19937 random(77);std::uniform_real_distribution<float> unit(0,1);
    const int teams=audience?std::min<int>(Audience::most,std::min(audience->flags.size(),audience->shares.size())):0;
    float total=0;for(int i=0;i<teams;++i)total+=audience->shares[i];
    // Blocks of one country in the order of the pattern, with a few guests between them.
    QVector<float> places;for(const auto &s:seats)places.append(wave(s.x,s.z));
    QVector<float> sorted=places;std::sort(sorted.begin(),sorted.end());
    const auto team=[&](float share){share*=total;for(int i=0;i<teams;++i){if(share<audience->shares[i])return i;share-=audience->shares[i];}return teams-1;};
    for(int i=0;i<seats.size();++i) {
        const auto &s=seats[i];Spectator p;p.x=s.x;p.y=s.y;p.z=s.z;p.turn=s.turn+(unit(random)-.5f)*.5f;p.size=.90f+.18f*unit(random);p.seed=unit(random);
        const float rank=float(std::lower_bound(sorted.begin(),sorted.end(),places[i])-sorted.begin())/std::max(1.f,float(seats.size()));
        const float guest=unit(random),chance=unit(random),flag=unit(random);
        if(total>0 && chance<.86f){p.team=float(team(guest<.16f?unit(random):rank));p.carries=flag<.13f?1.f:0.f;}
        people.append(p);
    }
    return people;
}

std::pair<QVector3D,QVector3D> mainColours(const QImage &flag)
{
    // The most common colour and the most common one that clearly differs from it.
    struct Tone {QVector3D sum;int count=0;};QVector<Tone> tones(512);
    const QImage image=flag.convertToFormat(QImage::Format_RGBA8888);
    for(int y=0;y<image.height();++y){const auto *row=image.constScanLine(y);for(int x=0;x<image.width();++x){const auto *c=row+x*4;if(c[3]<128)continue;auto &t=tones[(c[0]>>5)*64+(c[1]>>5)*8+(c[2]>>5)];t.sum+=QVector3D(c[0],c[1],c[2])/255.f;++t.count;}}
    const auto colour=[](const Tone &t){return t.count?t.sum/float(t.count):QVector3D(.5f,.5f,.5f);};
    const auto first=*std::max_element(tones.begin(),tones.end(),[](const Tone &a,const Tone &b){return a.count<b.count;});
    const QVector3D a=colour(first);QVector3D b=a;int best=0;
    for(const auto &t:tones)if(t.count>best && (colour(t)-a).length()>.45f){best=t.count;b=colour(t);}
    return {a*a,b*b}; // linear
}

Mesh buildNeighbour()
{
    Mesh m;using V=QVector3D;
    struct Ring {V middle;float deep,wide;}; // half sizes along x and z
    // A skin over rings, with smooth normals; the ends are closed.
    const auto shape=[&](int kind,const QVector<Ring> &rings,int sides,const std::function<V(const V &,float,float)> &carve={}) {
        const int first=int(m.vertices.size()),rows=int(rings.size());QVector<V> points,normals;
        for(int i=0;i<rows;++i)for(int j=0;j<sides;++j) {
            const float a=float(j)/sides*6.2831853f;V p=rings[i].middle+V(std::cos(a)*rings[i].deep,0,std::sin(a)*rings[i].wide);
            if(carve)p=carve(p,a,float(i)/(rows-1));points.append(p);
        }
        normals.fill(V(),points.size());QVector<quint32> faces;
        for(int i=0;i+1<rows;++i)for(int j=0;j<sides;++j) {
            const quint32 a=i*sides+j,b=i*sides+(j+1)%sides,c=a+sides,d=b+sides;
            for(const auto &t:{std::array<quint32,3>{a,c,b},std::array<quint32,3>{b,c,d}}) {
                const V n=V::crossProduct(points[t[1]]-points[t[0]],points[t[2]]-points[t[0]]);for(const quint32 k:t){normals[k]+=n;faces.append(k);}
            }
        }
        V middle;for(const auto &p:points)middle+=p;middle/=float(points.size());double outward=0;for(int i=0;i<points.size();++i)outward+=V::dotProduct(normals[i],points[i]-middle);
        for(int i=0;i<points.size();++i)m.add(points[i],(outward<0?-normals[i]:normals[i]).normalized(),{float(kind),0},{});
        for(const quint32 k:faces)m.indices.append(quint32(first)+k);
    };
    const auto ball=[&](int kind,const V &c,float deep,float high,float wide,int rows,int sides,const std::function<V(const V &,float,float)> &carve={}) {
        QVector<Ring> rings;for(int i=0;i<=rows;++i){const float b=-1.5707963f+3.1415927f*i/rows;rings.append({c+V(0,std::sin(b)*high,0),std::max(.0006f,std::cos(b)*deep),std::max(.0006f,std::cos(b)*wide)});}
        shape(kind,rings,sides,carve);
    };
    const auto bump=[](float x,float width){return std::exp(-x*x/(width*width));};
    for(const float s:{-1.f,1.f})shape(1,{{{.01f,-.05f,s*.10f},.070f,.066f},{{.0f,.25f,s*.098f},.076f,.072f},{{.012f,.48f,s*.094f},.080f,.078f},{{0,.70f,s*.088f},.098f,.096f},{{0,.88f,s*.080f},.110f,.108f}},14);
    { // a padded jacket: cushions between the seams, a collar
        QVector<Ring> rings;
        const float y0=.70f,y1=1.36f;constexpr int steps=42;
        for(int i=0;i<=steps;++i) {
            const float t=float(i)/steps,y=y0+(y1-y0)*t,pad=.010f*std::pow(std::abs(std::sin(t*3.1415927f*6)),.55f),round=std::pow(std::max(0.f,(t-.80f)/.20f),2.2f);
            rings.append({{.005f-.012f*std::sin(t*3.f),y,0},.150f+.016f*std::sin(t*3.1f)+pad-.045f*round,.205f+.018f*t+pad-.055f*round});
        }
        rings.append({{-.005f,1.395f,0},.088f,.125f});rings.append({{0,1.425f,0},.074f,.084f});
        shape(0,rings,26);
    }
    shape(9,{{{.004f,1.385f,0},.076f,.080f},{{.006f,1.392f,0},.104f,.106f},{{.008f,1.42f,0},.114f,.112f},{{.010f,1.45f,0},.108f,.106f},{{.010f,1.475f,0},.094f,.094f},{{.010f,1.485f,0},.070f,.072f}},22,
          [](const V &p,float a,float t){return p+V(0,.010f*std::sin(a*2+t*5),0)*(t>0 && t<1?1.f:0.f);});
    // The head: forehead, nose, cheeks and chin, all in one skin.
    const V head(.012f,1.572f,0);
    ball(2,head,.098f,.128f,.080f,26,34,[&](const V &p,float,float) {
        V q=p-head;const float front=std::clamp(q.x()/.09f,0.f,1.f),y=q.y(),z=q.z();
        q.setX(q.x()+front*(.026f*bump(z,.014f)*bump(y+.012f,.030f)*(y<-.012f?1.1f:.9f)+.006f*bump(y-.036f,.016f)-.009f*bump(y-.014f,.015f)*bump(std::abs(z)-.033f,.016f)
            +.007f*bump(y+.056f,.013f)*bump(z,.026f)+.008f*bump(y+.094f,.020f)*bump(z,.024f)));
        if(y<-.03f)q.setZ(z*(1-.22f*std::clamp((-y-.03f)/.09f,0.f,1.f))); // the jaw is narrower
        return head+q;
    });
    shape(2,{{{0,1.40f,0},.052f,.052f},{{.002f,1.48f,0},.054f,.052f}},14);
    for(const float s:{-1.f,1.f}) {
        ball(10,head+V(.0755f,.013f,s*.032f),.0090f,.0080f,.0150f,8,12);ball(11,head+V(.0815f,.013f,s*.0315f),.0042f,.0068f,.0068f,8,12);
        ball(13,head+V(.0875f,.036f,s*.034f),.0055f,.0032f,.0175f,6,10);ball(2,head+V(.0f,.0f,s*.080f),.020f,.030f,.009f,8,10);
    }
    ball(12,head+V(.0935f,-.055f,0),.0065f,.0058f,.0215f,8,14);
    { // a knitted hat with a rolled edge and a pompom
        shape(3,{{{.006f,1.612f,0},.094f,.080f},{{.006f,1.606f,0},.110f,.096f},{{.006f,1.622f,0},.117f,.102f},{{.006f,1.645f,0},.117f,.102f},{{.005f,1.660f,0},.109f,.095f}},30,
              [](const V &p,float a,float){return p*1.f+V(std::cos(a),0,std::sin(a))*.0014f*std::sin(a*30);});
        QVector<Ring> rings;for(int i=0;i<=12;++i){const float b=1.5707963f*i/12;rings.append({{.004f-.012f*std::sin(b),1.652f+.135f*std::sin(b),0},std::max(.001f,.108f*std::pow(std::cos(b),.72f)),std::max(.001f,.094f*std::pow(std::cos(b),.72f))});}
        shape(3,rings,30,[](const V &p,float a,float t){return p+V(std::cos(a),0,std::sin(a))*.0014f*std::sin(a*30)*(1-t);});
        ball(3,{-.008f,1.808f,0},.033f,.031f,.033f,10,14,[](const V &p,float a,float t){const V c(-.008f,1.808f,0);return c+(p-c)*(1+.10f*std::sin(a*7+t*23));});
    }
    for(int side=-1;side<=1;side+=2) {
        const float z=side*.225f;const int arm=side<0?4:5;QVector<Ring> sleeve;constexpr int steps=26;
        sleeve.append({{0,1.405f,z*.80f},.030f,.040f});sleeve.append({{0,1.398f,z*.90f},.060f,.058f});
        for(int i=0;i<=steps;++i) {
            const float t=float(i)/steps,pad=.007f*std::pow(std::abs(std::sin(t*3.1415927f*5)),.6f);
            sleeve.append({{.02f*std::min(1.f,t*1.9f)+.03f*std::max(0.f,t*2-1),1.37f-.51f*t,z*(1+.12f*std::min(1.f,t*1.8f))},.066f-.018f*t+pad,.062f-.016f*t+pad});
        }
        sleeve.append({{.052f,.855f,z*1.12f},.034f,.034f});shape(arm,sleeve,14);
        const V palm(.056f,.800f,z*1.12f);ball(arm+2,palm,.036f,.062f,.024f,10,12);ball(arm+2,palm+V(.030f,.016f,0),.013f,.030f,.013f,8,8); // a mitten with a thumb
    }
    const int pole=int(m.vertices.size());m.tube({0,0,0},{0,1,0},.014f,.011f,8,{});for(int i=pole;i<m.vertices.size();++i){m.vertices[i].uv[0]=8;m.vertices[i].uv[1]=0;}
    return m;
}

Mesh buildSpectator(int detail)
{
    Mesh m;using V=QVector3D;const bool detailed=detail==0;const int round=detailed?8:4;
    const auto part=[&](int kind,const V &a,const V &b,float ra,float rb,int sides,float flatness=1,bool caps=false) {
        const int first=int(m.vertices.size());m.tube(a,b,ra,rb,sides,{},caps);
        for(int i=first;i<m.vertices.size();++i) {
            auto &v=m.vertices[i];v.uv[0]=float(kind);v.uv[1]=0;
            const float middle=a.x()+(b.x()-a.x())*.5f;v.position[0]=middle+(v.position[0]-middle)*flatness; // a body is wider than deep
        }
    };
    if(detail==2) { // the great mass far away: the same parts with as few sides as possible
        part(1,{0,-.05f,0},{0,.80f,0},.13f,.17f,3);part(0,{0,.72f,0},{0,1.46f,0},.225f,.14f,4,.68f);
        part(2,{.01f,1.44f,0},{.01f,1.66f,0},.095f,.10f,4);part(3,{.01f,1.63f,0},{0,1.80f,0},.115f,.03f,4);
        for(int side=-1;side<=1;side+=2)part(side<0?4:5,{0,1.37f,side*.225f},{.06f,.77f,side*.25f},.066f,.042f,3);
        part(8,{0,0,0},{0,1,0},.016f,.012f,3);return m;
    }
    part(1,{0,-.05f,-.09f},{0,.86f,-.085f},.075f,.105f,detailed?6:3);part(1,{0,-.05f,.09f},{0,.86f,.085f},.075f,.105f,detailed?6:3);
    part(0,{0,.72f,0},{0,1.16f,0},.215f,.225f,round,.68f);part(0,{0,1.16f,0},{0,1.44f,0},.225f,.100f,round,.68f);
    part(9,{.01f,1.40f,0},{.01f,1.50f,0},.115f,.100f,round,.95f); // scarf
    part(2,{.01f,1.46f,0},{.015f,1.58f,0},.075f,.098f,round);part(2,{.015f,1.58f,0},{.01f,1.66f,0},.098f,.095f,round);
    part(3,{.01f,1.63f,0},{0,1.74f,0},.112f,.085f,round);part(3,{0,1.74f,0},{0,1.79f,0},.085f,.020f,round);
    if(detailed)part(3,{0,1.78f,0},{0,1.85f,0},.040f,.030f,6,1,true);
    for(int side=-1;side<=1;side+=2) {
        const float z=side*.225f;const int arm=side<0?4:5;
        part(arm,{0,1.37f,z},{.02f,1.08f,z*1.12f},.068f,.056f,detailed?6:3);part(arm,{.02f,1.08f,z*1.12f},{.05f,.84f,z*1.12f},.056f,.045f,detailed?6:3);
        part(arm+2,{.05f,.85f,z*1.12f},{.06f,.75f,z*1.12f},.048f,.036f,detailed?6:3,1,detailed);
    }
    part(8,{0,0,0},{0,1,0},.014f,.011f,3); // pole of a flag, put into the right hand by the shader
    return m;
}

bool applauds(const JumpAnimation *animation,const Frame &frame)
{
    if(!animation || (frame.phase!=Phase::Landed && frame.phase!=Phase::Finished))return false;
    return frame.time>=(animation->script().landing==Landing::Fall?animation->standstill()+1:animation->landing()+.1);
}

double excitement(const JumpAnimation *animation,const Frame &frame,double toBeat)
{
    if(!animation)return .14;
    const auto &a=*animation;const auto &s=a.script();const double t=frame.time;
    switch(frame.phase) {
    case Phase::Waiting:return .12;
    case Phase::Inrun:return .14+.18*ease(a.departure(),a.takeoff(),t);
    case Phase::Flight:return .30+.62*ease(.72*s.k,s.hs,frame.distance);
    default:break;
    }
    const double since=t-a.landing();
    // Silence after a fall, then relief when the athlete gets up.
    if(s.landing==Landing::Fall)return since<.5?.45*(1-since):.04+.40*ease(a.standstill()-a.landing()+1,a.standstill()-a.landing()+2.4,since);
    const bool lead=toBeat>0 && s.distance>=toBeat;const double length=std::clamp((s.distance-.80*s.k)/std::max(1.,s.hs-.80*s.k),0.,1.1);
    const double peak=lead?1.:.20+.66*length;
    return .13+(peak-.13)*std::exp(-std::max(0.,since-(lead?1.6:.5))/(lead?6.5:2.8));
}

}
