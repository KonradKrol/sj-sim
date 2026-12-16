#include "Pair.h"
#include <cmath>

namespace Jump3D {

namespace {
constexpr float radian=3.14159265f/180;
float ease(double a,double b,double x) {x=std::clamp((x-a)/(b-a),0.,1.);return float(x*x*(3-2*x));}
// Rises between a and b, holds and falls between c and d.
float held(double u,double a,double b,double c,double d) {return ease(a,b,u)*(1-ease(c,d,u));}
float turned(float from,float to,float f) {return from+std::remainder(to-from,360.f)*f;}
QVector3D flat(QVector3D v) {v.setY(0);return v.lengthSquared()>1e-8f?v.normalized():QVector3D(1,0,0);}
QVector3D front(const SkierTransforms &body) {return flat(body.bones[Bone::Chest].mapVector(QVector3D(1,0,0)));}
}

bool PairMeeting::possible(const JumpAnimation &first,const JumpAnimation &second)
{
    return first.script().landing!=Landing::Fall && second.script().landing!=Landing::Fall;
}

PairMeeting::PairMeeting(std::shared_ptr<const JumpAnimation> first,const JumpAnimation &second,const HillGeometry &hill,int greeting)
    : m_first(std::move(first)),m_hill(hill)
{
    const quint64 seed=second.script().seed*2654435761u+m_first->script().seed;m_seed=float(seed%9973);
    m_greeting=greeting>=0 && greeting<GreetingCount?greeting:int((seed>>7)%GreetingCount);
    const double stop=second.standstill();
    m_firstRest=m_first->at(m_first->duration());m_secondRest=second.at(stop+.05);
    m_secondFeet=m_secondRest.position;m_secondHeading=m_secondRest.pose.heading;
    // The first athlete comes from the side with more room, towards the middle of the outrun. Near the middle both
    // sides have room: then from the side where the snow is level with the second athlete, not up the counter slope.
    const float h=m_secondHeading*radian;const QVector3D right(-std::sin(h),0,std::cos(h));const float beside=together()?.72f:.74f;
    const auto rise=[&](float side){const QVector3D at=m_secondFeet+right*(side*beside);return std::abs(hill.landingY(at.x())-hill.landingY(m_secondFeet.x()));};
    m_inner=std::abs(m_secondFeet.z())>1?(m_secondFeet.z()>0?-1.f:1.f):rise(1)<=rise(-1)+.02?1.f:-1.f;
    m_meet=m_secondFeet+right*(m_inner*beside);m_meet.setY(float(hill.landingY(m_meet.x())));
    m_meetHeading=together()?m_secondHeading:m_secondHeading+180;
    // Further down the outrun beside the track, looking up at the hill.
    const double end=hill.xEnd();double x=std::min(double(m_secondFeet.x())+5,end-3);if(x<m_secondFeet.x()+2)x=m_secondFeet.x()-5;
    m_wait=QVector3D(float(x),float(hill.landingY(x)),m_secondFeet.z()+m_inner*2.6f);
    const float apart=(m_meet-m_wait).length();
    m_go=stop-1.2;m_arrive=m_go+std::clamp(apart/2.6,1.5,2.8);m_greet=m_arrive+.2;
}

QVector3D PairMeeting::firstFeet(double time) const
{
    QVector3D at=m_wait;
    if(time>=m_arrive)at=m_meet;else if(time>m_go){const float s=ease(m_go,m_arrive,time);at=m_wait+(m_meet-m_wait)*s;}
    at.setY(float(m_hill.landingY(at.x())));return at;
}

float PairMeeting::heading(double time) const
{
    if(time<=m_go)return m_waitHeading;
    if(time>=m_arrive)return m_meetHeading;
    const QVector3D way=m_meet-m_wait;const float path=std::atan2(way.z(),way.x())/radian;const double u=(time-m_go)/(m_arrive-m_go);
    return turned(turned(m_waitHeading,path,ease(0,.3,u)),m_meetHeading,ease(.6,1,u));
}

namespace {
// Arms hang relaxed, the trunk is upright: the base of every greeting.
void relax(Pose &p,float f)
{
    const auto to=[f](float &v,float wanted){v+=(wanted-v)*f;};
    to(p.armSwing,8);to(p.armOut,14);to(p.elbow,18);to(p.armSplit,0);to(p.armLeft,0);to(p.armRight,0);to(p.elbowLeft,0);to(p.elbowRight,0);
    to(p.elbowTurn,0);to(p.twist,0);to(p.look,0);to(p.bend,0);to(p.bodyRoll,0);to(p.bodyPitch,0);to(p.wristLeft,0);to(p.wristRight,0);
}
}

SkierTransforms PairMeeting::first(double time,const QVector3D &secondHead) const
{
    Frame f=m_firstRest;f.time=m_first->duration();f.hand={};f.helmet=0;Pose &p=f.pose;
    relax(p,1);p.raiseLeft=p.raiseRight=0;p.stagger=0;p.vHalf=0;p.openLeft=p.openRight=0;
    p.heading=heading(time);
    const QVector3D feet=firstFeet(time);const float slope=float(m_hill.landingAngle(feet.x()));
    p.skiPitch=std::atan(-std::tan(slope)*std::cos(p.heading*radian))/radian;
    // Skating strides over to the other athlete.
    if(time>m_go && time<m_arrive) {
        const double u=(time-m_go)/(m_arrive-m_go);const float stride=float(std::sin(2*3.14159265*1.4*(time-m_go))),much=ease(0,.18,u)*(1-ease(.72,1,u));
        p.stagger=.28f*stride*much;p.raiseLeft=std::max(0.f,.07f*stride)*much;p.raiseRight=std::max(0.f,-.07f*stride)*much;
        p.armSplit=22*stride*much;p.armSwing+=14*much;p.torso-=8*much;p.vHalf=7*much;
    }
    // Until they meet the eyes follow the other athlete, from the beam to the stop.
    const float watching=1-ease(m_arrive-.4,m_greet,time);
    if(watching>0) {
        const QVector3D eye=feet+QVector3D(0,1.6f,0),to=secondHead-eye;const float flatLength=std::hypot(to.x(),to.z());
        const float yaw=std::remainder(std::atan2(to.z(),to.x())/radian-p.heading,360.f),pitch=std::atan2(to.y(),std::max(.1f,flatLength))/radian;
        const float limited=std::clamp(yaw,-110.f,110.f);
        p.twist+=watching*std::clamp(limited*.35f,-35.f,35.f);p.look+=watching*std::clamp(limited*.65f,-65.f,65.f);p.head+=watching*std::clamp(pitch,-40.f,55.f);
    }
    // Greetings move the hands with touch(); the body follows here.
    const double u=(time-m_greet)/greetingLength;const int hand=together()?(m_inner>0?0:1):(m_inner>0?1:0);const float side=hand?1.f:-1.f;
    if(u>-.2 && u<1.2) {
        const float facing=held(u,-.15,.12,.85,1.1);p.twist+=side*14*facing;p.look+=side*34*facing;
        switch(m_greeting) {
        case ShoulderBump:{const float bump=held(u,.45,.58,.7,.85);p.shift+=side*.07f*bump;p.bend+=side*7*bump;break;}
        case HelmetTap:p.head-=18*held(u,.55,.62,.78,.86);break;
        case Applause:p.torso-=4*held(u,.1,.25,.75,.9);break;
        case ArmsAround:case HandsUp:case PointAtPeople: {
            // The free arm greets the people at the bottom.
            const float up=held(u,.12,.3,.82,.97);const float free=hand?-1.f:1.f;
            p.armSwing+=(m_greeting==PointAtPeople?55.f:78)*up;p.armSplit+=free*(m_greeting==PointAtPeople?55.f:78)*up;p.look-=side*30*facing*(m_greeting==PointAtPeople?1.f:0);
            if(m_greeting==ArmsAround)(hand?p.armLeft:p.armRight)+=14*up*float(std::sin(2*3.14159265*1.7*(time-m_greet)));
            if(m_greeting==PointAtPeople){p.elbow-=12*up;p.torso+=2.5f*up*float(std::sin(2*3.14159265*3*(time-m_greet)));}
            break;
        }
        default:break;
        }
    }
    f.position=feet;
    return m_first->skier(f);
}

Frame PairMeeting::second(const Frame &own) const
{
    if(own.time<m_arrive-.8)return own;
    Frame f=own;const float w=ease(m_arrive-.8,m_greet,own.time);Pose &p=f.pose;
    relax(p,w);f.helmet*=1-w;for(auto &h:f.hand)h.weight*=1-w;
    const double u=(own.time-m_greet)/greetingLength;const int hand=m_inner>0?1:0;const float side=hand?1.f:-1.f;
    // Turns the head to the other athlete as they come.
    p.twist+=side*14*w*(1-ease(1,1.25,u));p.look+=side*34*w*(1-ease(1,1.25,u));
    switch(m_greeting) {
    case ShoulderBump:{const float bump=held(u,.45,.58,.7,.85);p.shift+=side*.07f*bump;p.bend+=side*7*bump;break;}
    case HelmetTap:p.head-=20*held(u,.15,.25,.48,.58);break;
    case Applause:{const float bow=held(u,.32,.45,.68,.84);p.torso-=24*bow;p.head-=12*bow;break;}
    case ArmsAround:case HandsUp:case PointAtPeople: {
        const float up=held(u,.12,.3,.82,.97),free=hand?-1.f:1.f;
        p.armSwing+=(m_greeting==PointAtPeople?55.f:78)*up;p.armSplit+=free*(m_greeting==PointAtPeople?55.f:78)*up;
        if(m_greeting==PointAtPeople){p.look-=side*34*held(u,-.15,.12,.85,1.1);p.elbow-=12*up;p.torso+=2.5f*up*float(std::sin(2*3.14159265*3*(own.time-m_greet)+1));}
        if(m_greeting==ArmsAround)(hand?p.armLeft:p.armRight)+=14*up*float(std::sin(2*3.14159265*1.7*(own.time-m_greet)+1.3));
        break;
    }
    default:break;
    }
    return f;
}

void PairMeeting::touch(SkierTransforms &a,SkierTransforms &b,double time) const
{
    const double u=(time-m_greet)/greetingLength;if(u<=0 || u>=1)return;
    const int ia=together()?(m_inner>0?0:1):(m_inner>0?1:0),ib=m_inner>0?1:0;
    const QVector3D sa=shoulderOf(a,ia),sb=shoulderOf(b,ib),mid=(sa+sb)*.5f,up(0,1,0);
    const QVector3D toA=flat(sa-mid),toB=flat(sb-mid);
    const auto both=[&](const QVector3D &at,float weight){lean(a,ia,at,toA,weight);lean(b,ib,at,toB,weight);};
    const float beat=float(time-m_greet);
    switch(m_greeting) {
    case HighFive:both(mid+up*.55f,held(u,.1,.38,.48,.78));break;
    case LowFive:both(mid-up*.6f,held(u,.12,.38,.46,.74));break;
    case FistBump:both(mid-up*.15f,held(u,.12,.4,.5,.76));break;
    case Handshake:case ShoulderBump: {
        const float hold=held(u,.08,.3,m_greeting==Handshake?.78:.86,m_greeting==Handshake?.95:.98);
        both(mid-up*(.42f-.045f*std::sin(2*3.14159265f*2.6f*beat)*ease(.3,.4,u)*(1-ease(.6,.7,u))),hold);break;
    }
    case HelmetTap: {
        // First on the helmet of the second athlete, then the other way round.
        const auto tap=[&](SkierTransforms &hand,int i,const SkierTransforms &head,float weight) {
            const QVector3D towards=flat(shoulderOf(hand,i)-head.head),top=head.head+head.up*.14f+towards*.04f;
            lean(hand,i,top,(head.up*.6f+towards*.4f).normalized(),weight*(.86f+.14f*std::cos(2*3.14159265f*4.5f*beat)));
        };
        tap(a,ia,b,held(u,.1,.25,.45,.58));tap(b,ib,a,held(u,.52,.64,.8,.92));break;
    }
    case Applause: {
        const QVector3D chest=a.chest,ahead=front(a),across=QVector3D::crossProduct(ahead,up).normalized();
        const float gap=.03f+.09f*(.5f+.5f*std::cos(2*3.14159265f*2.6f*beat)),clap=held(u,.08,.22,.72,.88);
        const QVector3D centre=chest+ahead*.36f+up*.05f;
        lean(a,0,centre-across*gap,-across,clap);lean(a,1,centre+across*gap,across,clap);
        lean(b,ib,b.chest+front(b)*.15f+up*.06f,front(b),held(u,.3,.45,.7,.86));
        break;
    }
    case ArmsAround: {
        // Each inner arm round the shoulders of the other athlete.
        const auto round=[&](SkierTransforms &arm,int i,const SkierTransforms &other,int across) {
            const QVector3D neck=other.bones[Bone::Chest].map(Skeleton::joint(Bone::Head)),shoulder=shoulderOf(other,across);
            lean(arm,i,neck+(shoulder-neck)*.55f+up*.07f,up,held(u,.06,.26,.86,.98));
        };
        round(a,ia,b,1-ib);round(b,ib,a,1-ia);break;
    }
    case HandsUp:both(mid+up*.6f,held(u,.1,.3,.84,.97));break;
    default:break; // pointing at the people uses the arms of the pose
    }
}

}
