#include "Programme.h"
#include "HillScene.h"
#include "Supporter.h"
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
using V=QVector3D;
float mix(double a,double b,double p) {return float(a+(b-a)*p);}
// Even speed, then slower and slower without a stop.
double going(double seconds) {
    constexpr double most=.86;const double t=seconds/Programme::usual;
    return t<1?t*most:most+(1-most)*(1-std::exp(-(t-1)*most/(1-most)));
}
}

void Programme::setScene(const HillScene *scene,const HillGeometry &hill)
{
    m_scene=scene;m_hill=hill;m_front.clear();if(!scene)return;
    for(const auto &stand:Supporter::stands(*scene,hill)) {
        if(stand.side==Supporter::Stand::SlopeLeft || stand.side==Supporter::Stand::SlopeRight || stand.seats.size()<40)continue;
        Group g;for(const int i:stand.seats)g.middle+=V(scene->seats[i].x,scene->seats[i].y,scene->seats[i].z)/float(stand.seats.size());
        g.toward=stand.side==Supporter::Stand::Middle?V(-1,0,0):V(0,0,g.middle.z()>0?-1:1);
        g.along=V(-g.toward.z(),0,g.toward.x());
        // Somebody in the front rows, near the middle.
        float best=1e9f,lowest=-1e9f;for(const int i:stand.seats){const auto &s=scene->seats[i];const V d=V(s.x,0,s.z)-V(g.middle.x(),0,g.middle.z());lowest=std::max(lowest,V::dotProduct(d,g.toward));g.wide=std::max(g.wide,std::abs(V::dotProduct(d,g.along)));}
        for(const int i:stand.seats){const auto &s=scene->seats[i];const V d=V(s.x,0,s.z)-V(g.middle.x(),0,g.middle.z());const float score=std::abs(lowest-1.5f-V::dotProduct(d,g.toward))*2+std::abs(V::dotProduct(d,g.along))*.5f;if(score<best){best=score;g.front=V(s.x,s.y,s.z);g.before=(g.toward+V(std::cos(s.turn),0,std::sin(s.turn))*.7f).normalized();}}
        m_front.append(g);
    }
}

float Programme::ground(float x,float z) const
{
    float y=m_scene?m_scene->height(x,z):0;const float half=m_scene?m_scene->halfWidth(std::max(0.f,x)):10;
    if(x>=0 && x<=m_hill.xEnd() && std::abs(z)<half+4)y=std::max(y,float(m_hill.landingY(x)));
    if(x<0 && x>m_hill.start().x()-6 && std::abs(z)<6)y=std::max(y,float(m_hill.inrun(m_hill.inrunLeftAt(std::max(double(x),m_hill.start().x()))).y()));
    return y;
}

View Programme::view(ProgrammeShot shot,quint32 seed,double seconds,const V *skier,bool calm) const
{
    if(calm)seconds=usual*.45;
    if(shot==ProgrammeShot::Flight)return flight(seed,seconds);
    const bool people=(shot==ProgrammeShot::Stands || shot==ProgrammeShot::Fans) && !m_front.isEmpty();if(!people && (shot==ProgrammeShot::Stands || shot==ProgrammeShot::Fans))shot=ProgrammeShot::Approach;
    return calmShot(shot,seed,people?(seed&1?1.f:-1.f):clearSide(shot,seed),going(std::max(0.,seconds)),skier);
}

float Programme::clearSide(ProgrammeShot shot,quint32 seed) const
{
    const float first=seed&1?1.f:-1.f;if(!m_scene)return first;
    const auto hidden=[&](float side) {
        float sum=0;
        for(int i=0;i<=8;++i) {
            const View v=calmShot(shot,seed,side,i/8.,nullptr);const V way=v.target-v.eye;const float length=std::max(1.f,std::hypot(way.x(),way.z()));
            for(const auto &lamp:m_scene->lights) {
                const float x=lamp.position.x()-v.eye.x(),z=lamp.position.z()-v.eye.z(),ahead=(x*way.x()+z*way.z())/length,aside=std::abs(x*way.z()-z*way.x())/length;
                if(ahead>1 && ahead<length && aside<1.5f+ahead*.07f && v.eye.y()+way.y()*ahead/length<lamp.position.y()+1)sum+=std::min(1.f,14/ahead);
            }
        }
        return sum;
    };
    return hidden(-first)+.4f<hidden(first)?-first:first;
}

View Programme::calmShot(ProgrammeShot shot,quint32 seed,float side,double p,const V *skier) const
{
    // A drone flies forward and looks where it flies, always along the hill. No two flights are quite the same:
    // the height, the distance from the middle, the part of the way and the lens change with the seed.
    View view;
    const float length=float(m_hill.xU()),end=float(m_hill.xEnd()),out=end-length,low=float(m_hill.yU()),edge=float(m_hill.landingY(0)),top=float(m_hill.start().x());
    const auto snow=[&](float x){return float(m_hill.landingY(std::clamp(double(x),0.,m_hill.xEnd())));};
    const auto above=[&](float x,float height,float z){return V(x,(x<0?float(m_hill.inrun(m_hill.inrunLeftAt(std::max(x,top))).y()):snow(x))+height,z);};
    const auto chance=[seed](int which){quint32 h=seed^(quint32(which)*2654435761u);h^=h>>15;h*=2246822519u;h^=h>>13;h*=3266489917u;h^=h>>16;return float(h%1000)/999.f;};
    const auto some=[&](int which,float from,float to){return from+(to-from)*chance(which);};
    const float lens=some(0,-4,4),high=some(1,.82f,1.25f),off=side*some(2,.25f,1);float least=3;
    switch(shot) {
    case ProgrammeShot::Down: { // glides over the landing hill towards the stadium
        const float from=some(3,.02f,.16f),x=mix(length*from,length*(from+.62f),p);view.eye=above(x,mix(15,10,p)*high,off*mix(5,2,p));view.target=above(std::min(end,x+48),mix(1,3,p),off*mix(3,1,p));view.fieldOfView=56+lens;break;
    }
    case ProgrammeShot::Up: { // from the outrun up to the table
        const float from=some(3,.25f,.55f),x=mix(length+out*from,length*some(4,.34f,.52f),p);view.eye=above(x,mix(7,14,p)*high,off*mix(5,3,p));view.target=V(mix(0,-12,p),edge+mix(1,6,p),0);view.fieldOfView=48+lens;break;
    }
    case ProgrammeShot::Table: { // slowly towards the edge of the table, from the front
        const float x=mix(some(3,52,66),some(4,24,32),p);view.eye=V(x,edge+mix(13,7,p)*high,off*mix(7,4,p));view.target=V(mix(-14,-8,p),edge+mix(7,3.5,p),0);view.fieldOfView=46+lens;least=6;break;
    }
    case ProgrammeShot::Inrun: { // what waits for the athletes, from the top
        const float x=mix(top*some(3,.9f,1),top*some(4,.35f,.55f),p);view.eye=above(x,mix(5.5,4,p)*high,off*1.6f);
        view.target=V(length+out*.1f,low,0);view.target=view.eye+(view.target-view.eye).normalized()*60;view.fieldOfView=58+lens;break;
    }
    case ProgrammeShot::Panorama: { // the whole hill from high over the stadium
        const float back=mix(some(3,.55f,.85f),some(4,.15f,.35f),p);view.eye=V(length+out*back,edge+mix(some(5,16,34),some(5,10,22),p),off*mix(26,18,p));
        view.target=V(length*.30f,snow(length*.30f)+mix(0,5,p),0);view.fieldOfView=50+lens;least=24;break;
    }
    case ProgrammeShot::Stands: case ProgrammeShot::Fans: {
        const auto &g=m_front[int((seed>>3)%quint32(m_front.size()))];
        if(shot==ProgrammeShot::Fans) { // they see themselves on the screen
            const float slide=mix(-1.2,1.2,p)*side;const V across(-g.before.z(),0,g.before.x());view.eye=g.front+g.before*mix(7.2,6.0,p)+across*slide+V(0,2.1f,0);view.target=g.front+across*slide*.35f+V(0,1.45f,0);view.fieldOfView=34;least=1.2f;break;
        }
        const float slide=off*std::min(8.f,g.wide*.4f);
        view.eye=g.middle+g.toward*(mix(22,14,p)+g.wide*.35f)+g.along*slide+V(0,mix(7,5,p),0);view.target=g.middle+g.along*slide*.6f+V(0,.5f,0);view.fieldOfView=46;break;
    }
    case ProgrammeShot::Forerunner: { // from far away and without zooming in
        view.eye=V(length+out*mix(.40,.36,p),low+mix(11,9.5,p),side*mix(13,11,p));const V hill(length*.34f,snow(length*.34f)+3,0);
        view.target=skier?hill+(*skier-hill)*.72f:hill;view.fieldOfView=31;break;
    }
    default: { // Approach: from the other end of the stadium
        const float x=length+out*mix(some(3,.90f,1.05f),some(4,.36f,.56f),p);view.eye=V(x,low+mix(24,12,p)*high,off*mix(15,3,p));view.target=V(length*.30f,snow(length*.30f)+5,0);view.fieldOfView=46+lens;least=5;break;
    }
    }
    if(m_scene)view.eye.setY(std::max(view.eye.y(),ground(view.eye.x(),view.eye.z())+least));
    return view;
}

View Programme::flight(quint32 seed,double seconds) const
{
    // One long flight: from behind the beam down the inrun, over the table and the landing hill, low over
    // the outrun and up over the stadium. The horizon stays level, the drone looks where it flies.
    struct Place {double time;V at;};
    const float length=float(m_hill.xU()),end=float(m_hill.xEnd()),out=end-length,top=float(m_hill.start().x()),side=(seed&1?1.f:-1.f)*(.4f+float((seed>>4)%7)*.1f);
    const auto over=[&](float x,float height,float z){return V(x,(x<0?float(m_hill.inrun(m_hill.inrunLeftAt(std::max(x,top))).y()):float(m_hill.landingY(std::min(x,end))))+height,z);};
    const Place way[]{{-1.6,over(top-22,20,side*7)},{0,over(top-10,14,side*4)},{1.8,over(top*.68f,6.5f,side*1.5f)},{3.3,over(top*.20f,5,0)},{4.6,over(length*.14f,8,side*-1)},
        {6.1,over(length*.46f,9,side*-2)},{7.6,over(length*.80f,7.5f,side*-1)},{9.2,over(length+out*.25f,7,side*2)},{11,over(length+out*.60f,12,side*3)},{13.5,over(length+out*.95f,21,side*4)},{16,over(length+out*1.2f,30,side*4)}};
    constexpr int last=int(sizeof(way)/sizeof(way[0]))-1;const double t=std::clamp(seconds/std::clamp(length/125.,1.,1.9),0.,way[last-1].time-.001); // a flying hill takes longer
    const auto at=[&](double s) {
        int i=1;while(i<last-1 && way[i+1].time<=s)++i;const double span=way[i+1].time-way[i].time,u=std::clamp((s-way[i].time)/span,0.,1.);
        // Hermite curve with the speeds of the neighbours.
        const auto curve=[&](double a,double b,double c,double d){const double m=(c-a)/(way[i+1].time-way[i-1].time)*span,n=(d-b)/(way[i+2].time-way[i].time)*span,u2=u*u,u3=u2*u;return (2*u3-3*u2+1)*b+(u3-2*u2+u)*m+(-2*u3+3*u2)*c+(u3-u2)*n;};
        V p;for(int k=0;k<3;++k)p[k]=float(curve(way[i-1].at[k],way[i].at[k],way[i+1].at[k],way[i+2].at[k]));return p;
    };
    View view;view.eye=at(t);V direction=(at(t+1.1)-view.eye).normalized();direction.setY(std::clamp(direction.y(),-.75f,.12f));direction.normalize();view.target=view.eye+direction*20;view.fieldOfView=62;
    view.eye.setY(std::max(view.eye.y(),ground(view.eye.x(),view.eye.z())+3));return view;
}

ProgrammeShot Programme::forCard(const QString &card,const QVector<ProgrammeShot> &used,quint32 seed,bool people,bool dark)
{
    // What suits the card only tips the scales: every picture may come, the ones seen lately hardly ever.
    using S=ProgrammeShot;S best=S::Approach;double score=-1;
    const auto tells=[&card](std::initializer_list<const char *> names){return std::any_of(names.begin(),names.end(),[&card](const char *n){return card==QLatin1String(n);});};
    for(const S shot:{S::Approach,S::Down,S::Up,S::Table,S::Inrun,S::Panorama,S::Stands,S::Fans}) {
        if((shot==S::Fans || shot==S::Stands) && !people)continue;
        if(shot==S::Stands && dark)continue; // the far stands have no light of their own
        double weight=shot==S::Fans?.5:shot==S::Stands?.6:shot==S::Table?.8:1;
        if(tells({"title","next"}))weight*=shot==S::Approach || shot==S::Panorama?5:shot==S::Fans || shot==S::Stands?0:1;
        else if(tells({"hill"}))weight*=shot==S::Fans || shot==S::Stands?.1:shot==S::Table || shot==S::Inrun || shot==S::Down?2:1;
        else if(tells({"person","fact","battle"}))weight*=shot==S::Fans?1.6:1;
        else if(tells({"starters","teams","pairs","rows","odds"}))weight*=shot==S::Fans?.4:1; // a long list needs a calm picture
        const int last=used.lastIndexOf(shot);const int age=last<0?9:int(used.size())-last;weight*=age<=1?0:age==2?.08:age==3?.35:age==4?.7:1;
        quint32 h=seed^(quint32(shot)+1)*2654435761u;h^=h>>15;h*=2246822519u;h^=h>>13;h*=3266489917u;h^=h>>16;
        const double lot=weight>0?std::pow((h%100000+1)/100001.,1/weight):-1;if(lot>score){score=lot;best=shot;}
    }
    return best;
}

}
