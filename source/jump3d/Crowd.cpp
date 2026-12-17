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
        part(1,{0,-.05f,0},{0,.80f,0},.13f,.17f,3);part(0,{0,.72f,0},{0,1.46f,0},.205f,.125f,4,.72f);
        part(2,{.01f,1.44f,0},{.01f,1.66f,0},.095f,.10f,4);part(3,{.01f,1.63f,0},{0,1.80f,0},.115f,.03f,4);
        for(int side=-1;side<=1;side+=2)part(side<0?4:5,{0,1.37f,side*.225f},{.06f,.77f,side*.25f},.066f,.042f,3);
        part(8,{0,0,0},{0,1,0},.016f,.012f,3);return m;
    }
    part(1,{0,-.05f,-.09f},{0,.86f,-.085f},.075f,.105f,detailed?6:3);part(1,{0,-.05f,.09f},{0,.86f,.085f},.075f,.105f,detailed?6:3);
    part(0,{0,.70f,0},{0,1.20f,0},.180f,.192f,round,.74f);part(0,{0,1.20f,0},{0,1.38f,0},.192f,.165f,round,.74f);part(0,{0,1.38f,0},{0,1.45f,0},.165f,.085f,round,.74f);
    part(9,{.01f,1.40f,0},{.01f,1.50f,0},.115f,.100f,round,.95f); // scarf
    part(2,{.01f,1.46f,0},{.015f,1.58f,0},.075f,.098f,round);part(2,{.015f,1.58f,0},{.01f,1.66f,0},.098f,.095f,round);
    part(3,{.01f,1.63f,0},{0,1.74f,0},.112f,.085f,round);part(3,{0,1.74f,0},{0,1.79f,0},.085f,.020f,round);
    if(detailed)part(16,{0,1.77f,0},{0,1.84f,0},.034f,.030f,6,1,true);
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
