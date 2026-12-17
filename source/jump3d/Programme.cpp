#include "Programme.h"
#include "HillScene.h"
#include "Supporter.h"
#include <QQuaternion>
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
    if(shot==ProgrammeShot::Tricks)return tricks(seed,seconds);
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
    View view;
    const float length=float(m_hill.xU()),end=float(m_hill.xEnd()),out=end-length,low=float(m_hill.yU()),edge=float(m_hill.landingY(0));
    const auto snow=[&](float x){return float(m_hill.landingY(std::clamp(double(x),0.,m_hill.xEnd())));};
    const auto above=[&](float x,float height,float z){return V(x,snow(x)+height,z);};
    float least=3;
    switch(shot) {
    case ProgrammeShot::Down: { // glides over the landing hill towards the stadium
        const float x=mix(length*.04,length*.74,p);view.eye=above(x,mix(15,9,p),side*mix(6,-4,p));view.target=above(std::min(end,x+46),mix(1,3,p),0);view.fieldOfView=56;break;
    }
    case ProgrammeShot::Up: {
        const float x=mix(length+out*.42,length*.40,p);view.eye=above(x,mix(8,15,p),side*mix(-5,6,p));view.target=V(mix(0,-12,p),edge+mix(1,6,p),0);view.fieldOfView=48;break;
    }
    case ProgrammeShot::Table: { // round the edge of the table
        const double turn=mix(27,-21,p)*.01745329252;const float reach=mix(32,22,p); // in front of the masts beside the table
       
        view.eye=V(2+reach*float(std::cos(turn)),edge+mix(14,7,p),side*reach*float(std::sin(turn)));view.target=V(-4,edge+1.5f,0);view.fieldOfView=44;least=6;break;
    }
    case ProgrammeShot::Inrun: { // what waits for the athletes, from the top
        const float top=float(m_hill.start().x()),x=mix(top*.96,top*.42,p);view.eye=V(x,float(m_hill.inrun(m_hill.inrunLeftAt(x)).y())+mix(5.5,4,p),side*1.6f);
        view.target=V(length+out*.1f,low,0);view.target=view.eye+(view.target-view.eye).normalized()*60;view.fieldOfView=58;break;
    }
    case ProgrammeShot::Panorama: {
        const double turn=mix(64,36,p)*.01745329252;const float reach=length*.95f+25;
        view.eye=V(length*.42f+reach*float(std::cos(turn)),edge+mix(34,22,p),side*reach*float(std::sin(turn)));view.target=V(length*.40f,snow(length*.40f)-2,0);view.fieldOfView=50;least=30;break;
    }
    case ProgrammeShot::Stands: case ProgrammeShot::Fans: {
        const auto &g=m_front[int((seed>>3)%quint32(m_front.size()))];
        if(shot==ProgrammeShot::Fans) { // they see themselves on the screen
            const float slide=mix(-1.6,1.6,p)*side;const V across(-g.before.z(),0,g.before.x());view.eye=g.front+g.before*6.4f+across*slide+V(0,2.1f,0);view.target=g.front+across*slide*.35f+V(0,1.45f,0);view.fieldOfView=34;least=1.2f;break;
        }
        const float slide=mix(-1,1,p)*side*std::min(14.f,g.wide*.6f);
        view.eye=g.middle+g.toward*(16+g.wide*.35f)+g.along*slide+V(0,5.5f,0);view.target=g.middle+g.along*slide*.45f+V(0,.5f,0);view.fieldOfView=46;break;
    }
    case ProgrammeShot::Forerunner: { // from far away and without zooming in
        view.eye=V(length+out*mix(.40,.36,p),low+mix(11,9.5,p),side*mix(13,11,p));const V hill(length*.34f,snow(length*.34f)+3,0);
        view.target=skier?hill+(*skier-hill)*.72f:hill;view.fieldOfView=31;break;
    }
    default: { // Approach: from the other end of the stadium
        const float x=length+out*mix(1.02,.46,p);view.eye=V(x,low+mix(24,12,p),side*mix(17,3,p));view.target=V(length*.30f,snow(length*.30f)+5,0);view.fieldOfView=46;least=5;break;
    }
    }
    if(m_scene)view.eye.setY(std::max(view.eye.y(),ground(view.eye.x(),view.eye.z())+least));
    return view;
}

View Programme::tricks(quint32 seed,double seconds) const
{
    // A racing pilot has the hill alone for a moment: down the inrun, a roll over the landing hill, a climb
    // and a turn over the stadium, and back up to the table.
    struct Place {double time;V at;float roll,look;}; // look: 0 where it flies, 1 at the table
    const float length=float(m_hill.xU()),end=float(m_hill.xEnd()),out=end-length,top=float(m_hill.start().x()),side=seed&1?1.f:-1.f;
    const auto over=[&](float x,float height,float z){return V(x,(x<0?float(m_hill.inrun(m_hill.inrunLeftAt(std::max(x,top))).y()):float(m_hill.landingY(std::min(x,end))))+height,z);};
    const Place way[]{{-1.2,over(top-16,34,side*10),0,0},{0,over(top-6,22,side*5),side*18,0},{1.3,over(top*.72f,5,0),0,0},{2.4,over(top*.22f,3.2f,0),0,0},{3.1,over(6,4.5f,0),0,0},
        {3.9,over(length*.36f,9,side*-3),side*180,0},{4.7,over(length*.70f,7.5f,side*-3),side*360,0},{5.6,over(length+out*.15f,4,side*2),side*375,0},{6.6,over(length+out*.62f,12,side*8),side*395,.1f},
        {7.6,over(length+out*.80f,31,0),side*400,.6f},{8.6,over(length+out*.50f,36,side*-13),side*360,1},{10,over(length*.72f,17,side*-7),side*350,1},{11.6,over(length*.36f,10,side*2),side*360,1},{13.4,over(length*.20f,10,side*4),side*360,1},{16,over(length*.17f,10,side*4.5f),side*360,1}};
    constexpr int last=int(sizeof(way)/sizeof(way[0]))-1;const double t=std::clamp(seconds/std::clamp(length/125.,1.,1.9),0.,way[last-1].time-.001); // a flying hill takes longer
    const auto at=[&](double s,float &roll,float &look) {
        int i=1;while(i<last-1 && way[i+1].time<=s)++i;const double span=way[i+1].time-way[i].time,u=std::clamp((s-way[i].time)/span,0.,1.);
        // Hermite curve with the speeds of the neighbours.
        const auto curve=[&](double a,double b,double c,double d){const double m=(c-a)/(way[i+1].time-way[i-1].time)*span,n=(d-b)/(way[i+2].time-way[i].time)*span,u2=u*u,u3=u2*u;return (2*u3-3*u2+1)*b+(u3-2*u2+u)*m+(-2*u3+3*u2)*c+(u3-u2)*n;};
        V p;for(int k=0;k<3;++k)p[k]=float(curve(way[i-1].at[k],way[i].at[k],way[i+1].at[k],way[i+2].at[k]));
        roll=float(curve(way[i-1].roll,way[i].roll,way[i+1].roll,way[i+2].roll));look=float(std::clamp(curve(way[i-1].look,way[i].look,way[i+1].look,way[i+2].look),0.,1.));return p;
    };
    View view;float roll=0,look=0,other=0;view.eye=at(t,roll,look);const V ahead=(at(t+.12,other,other)-view.eye).normalized(),table=(V(0,float(m_hill.landingY(0))+2,0)-view.eye).normalized();
    V direction=(ahead*(1-look)+table*look).normalized();direction.setY(std::clamp(direction.y(),-.92f,.92f));direction.normalize();view.target=view.eye+direction*20;
    view.up=QQuaternion::fromAxisAndAngle(direction,roll).rotatedVector(V(0,1,0));view.fieldOfView=mix(74,54,look);
    view.eye.setY(std::max(view.eye.y(),ground(view.eye.x(),view.eye.z())+2.2f));return view;
}

ProgrammeShot Programme::forCard(const QString &card,const QVector<ProgrammeShot> &used,quint32 seed,bool people,bool dark)
{
    using S=ProgrammeShot;QVector<S> fitting;
    if(card=="title" || card=="next")fitting={S::Approach,S::Panorama};
    else if(card=="hill")fitting={S::Table,S::Inrun,S::Down};
    else if(card=="weather")fitting={S::Up,S::Panorama,S::Table};
    else if(card=="calendar")fitting={S::Panorama,S::Approach,S::Stands};
    else if(card=="person" || card=="fact" || card=="settled")fitting={S::Fans,S::Down,S::Stands,S::Table,S::Up};
    else if(card=="starters" || card=="teams" || card=="pairs")fitting={S::Inrun,S::Down,S::Up,S::Stands,S::Panorama};
    else fitting={S::Down,S::Up,S::Stands,S::Panorama,S::Approach,S::Fans,S::Inrun,S::Table};
    if(!people)fitting.removeAll(S::Fans);
    if(!people || dark)fitting.removeAll(S::Stands); // the far stands have no light of their own
    // The one that was not seen for the longest time; among equal ones by chance.
    S best=fitting.first();int score=-1000;
    for(int i=0;i<fitting.size();++i) {
        const int last=used.lastIndexOf(fitting[i]),age=last<0?20:std::min<int>(12,int(used.size())-last);const int own=age*10+int((seed>>(i*3))%9)-i;
        if(own>score){score=own;best=fitting[i];}
    }
    return best;
}

}
