#include "Cameras.h"
#include <array>
#include <QQuaternion>
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
using V=QVector3D;
float ease(double a,double b,double x) {x=std::clamp((x-a)/(b-a),0.,1.);return float(x*x*(3-2*x));}
// The same picture showing more of the surroundings.
float wider(float degrees,float times,float most) {return std::min(most,float(2*std::atan(std::tan(degrees*.00872665)*times)/.0174533));}
// Wanders smoothly between -1 and 1, the same way for the same number.
float wander(quint64 seed,int stream,double t)
{
    const auto at=[&](qint64 i){quint64 x=seed*0x9E3779B97F4A7C15ull+quint64(i)*0xBF58476D1CE4E5B9ull+quint64(stream)*0x94D049BB133111EBull;x^=x>>30;x*=0xBF58476D1CE4E5B9ull;x^=x>>27;x*=0x94D049BB133111EBull;x^=x>>31;return double(x>>12)/double(1ull<<51)-1;};
    const double whole=std::floor(t),f=t-whole;const qint64 i=qint64(whole);return float(at(i)+(at(i+1)-at(i))*f*f*f*(f*(f*6-15)+10));
}
template<class T> T follow(const T &from,const T &to,double rate,double seconds) {return from+(to-from)*float(1-std::exp(-rate*seconds));}
}

View CameraDirector::overview(double seconds,const CameraControl &control) const
{
    // Slow crane over the outrun before anyone jumps: the full stands below, the whole hill behind.
    View view;const double turn=seconds*.045;const float x=float(m_hill.xU()),outrun=float(m_hill.xEnd())-x;
    view.eye=V(x+outrun*.80f+float(5*std::cos(turn)),float(m_hill.yU())+6.5f+float(2*std::sin(turn*1.3)),float(std::min(9.f,m_scene->halfWidth(x)*.7f)*std::cos(turn*.8+.5)));
    view.eye.setY(std::max(view.eye.y(),clearance(view.eye)+3));
    view.target=V(x*.40f,float(m_hill.landingY(x*.40f))+6,0);view.fieldOfView=wider(50,float(control.zoom),95);
    if(control.around!=0 || control.over!=0)orbited(view,view.target,true,float(control.around),float(control.over));
    return view;
}

void CameraDirector::orbit(View &view,const V &body,bool onSpot,double seconds)
{
    const bool cut=view.cut;    const float around=float(m_control.around),over=float(m_control.over);
    // The short way round, also across the half turn.
    if(cut){m_around=around;m_over=over;}else {m_around=std::remainder(follow(m_around,m_around+std::remainder(around-m_around,360.f),14,seconds),360.f);m_over=follow(m_over,over,14,seconds);}
    if(std::abs(m_around)<.02f && std::abs(m_over)<.02f){m_orbitLift=0;return;}
    const float lift=orbited(view,body,onSpot,m_around,m_over);m_orbitLift=cut?lift:follow(m_orbitLift,lift,lift>m_orbitLift?9:3,seconds);
    if(!onSpot){view.eye.setY(view.eye.y()+m_orbitLift);view.eye.setY(std::max(view.eye.y(),clearance(view.eye)+.5f));}
}

float CameraDirector::orbited(View &view,const V &body,bool onSpot,float around,float over) const
{
    // The whole camera turns around one point, so the jumper keeps the place in the picture. Eyes
    // stay where they are and look the other way round: the picture always follows the hand.
    const V pivot=onSpot?view.eye:body,sight=(view.target-view.eye).normalized();const float way=onSpot?-1:1;
    const V from=onSpot?-sight:(view.eye-pivot).normalized();const float high=float(std::asin(std::clamp(from.y(),-1.f,1.f))/.0174533);
    const float most=onSpot?70.f:84.f,least=onSpot?-70.f:-14.f,raised=std::clamp(high+way*over,std::min(high,least),std::max(high,most))-high;
    const QQuaternion turn=QQuaternion::fromAxisAndAngle(0,1,0,way*around);
    const QQuaternion whole=QQuaternion::fromAxisAndAngle(V::crossProduct(-turn.rotatedVector(from),V(0,1,0)).normalized(),-raised)*turn;
    const float beside=std::abs(view.eye.z());
    view.up=whole.rotatedVector(view.up);view.target=pivot+whole.rotatedVector(view.target-pivot);view.eye=pivot+whole.rotatedVector(view.eye-pivot);
    if(onSpot)return 0;
    // A distant camera comes closer little by little, so that its circle stays between the forests on
    // both sides of the hill. The lens shows as much as before.
    const auto closer=[&](float part){view.eye=pivot+(view.eye-pivot)*part;view.target=pivot+(view.target-pivot)*part;view.fieldOfView=wider(view.fieldOfView,1/part,std::max(view.fieldOfView,85.f));};
    const float much=ease(0,14,std::abs(around)+std::abs(over)),aside=ease(2,42,std::abs(around)),away=(view.eye-pivot).length();
    const auto soft=[](float value,float most){return 1/std::pow(1+std::pow(value/most,6.f),1/6.f);}; // share that stays, without a sudden end at the limit
    if(aside>0)closer(1+(soft(away,16)-1)*aside);
    const float free=7.2f+std::max(0.f,m_scene->halfWidth(std::max(0.f,view.eye.x()))+2.8f)*ease(-26,4,view.eye.x()),allowed=free+std::max(0.f,beside-free)*(1-aside);
    if(const float out=std::abs(view.eye.z()-pivot.z()),room=allowed-std::abs(pivot.z());out>.1f && room>0 && aside>0)closer(std::max(1+(soft(out,room)-1)*aside,std::min(1.f,3.f/(view.eye-pivot).length())));
    // Above the snow, with a free line of sight to the jumper.
    const auto under=[&](const V &at) { // the inrun falls away to both sides here, so nothing jumps when its edge is passed
        const float x=at.x();if(x>=0 || x<m_hill.start().x()-8)return clearance(at);
        return std::max(m_scene->height(x,at.z()),float(m_hill.inrun(m_hill.inrunLeftAt(x)).y())-2.2f*std::max(0.f,std::abs(at.z())-2.6f));
    };
    float lift=0;for(int i=1;i<=12;++i){const float part=i/12.f;const V at=pivot+(view.eye-pivot)*part;lift=std::max(lift,(under(at)+.25f+.45f*part-at.y())/part);}
    return lift*much;
}

void CameraDirector::setScene(const HillScene *scene,const HillGeometry &hill) {m_scene=scene;m_hill=hill;m_started=m_prepared=false;}

float CameraDirector::further() const {return m_further*1.3f;}

V CameraDirector::lookout(const JumpAnimation &animation,V place,float lowest,float highest,float from) const
{
    // The line of sight has to clear the knoll, the boards and the snow banks for the whole flight.
    QVector<V> seen;const double first=animation.takeoff(),last=animation.landing()+1.2;
    for(double t=first;t<last;t+=.12)if(const V at=animation.at(t).position;at.x()>=from)seen.append(at+V(0,.5f,0));
    const auto sees=[&] {
        for(const V &aim:seen) {
            const float farOff=(place-aim).length();
            for(float part=2.5f;part<farOff-1.5f;part+=2.5f){const V p=aim+(place-aim)*(part/farOff);if(p.y()-clearance(p)<(std::abs(p.z())>m_scene->halfWidth(std::max(0.f,p.x()))+.5f && part<farOff-6?1.25f:.2f))return false;}
        }
        return true;
    };
    const float base=clearance(place);float height=lowest;
    while(place.setY(base+height),height<highest && !sees())height+=.75f;
    return place;
}

bool CameraDirector::hidden(const V &eye,const V &target) const
{
    const V d=target-eye;const float length=d.length();if(length<1)return false;
    const float half=float(m_hill.certificate().b1)*.5f+.6f,top=float(m_hill.start().x());
    for(float part=1.5f;part<length-2;part+=1.5f) {
        const V p=eye+d*(part/length);if(p.y()<clearance(p)+.3f)return true;
        // The boards along the inrun stand about a metre above its snow.
        if(p.x()<.3f && p.x()>top && std::abs(p.z())<half && p.y()<float(m_hill.inrun(m_hill.inrunLeftAt(std::min(p.x(),0.f))).y())+1.f)return true;
    }
    if(!m_scene)return false;
    const float across=d.x()*d.x()+d.z()*d.z();
    for(const auto &tree:m_scene->nearTrees) {
        // The crown as a cone over the foot of the trunk: wide below, nothing above the top.
        const float u=across>1e-4f?std::clamp(((tree.x-eye.x())*d.x()+(tree.z-eye.z())*d.z())/across,0.f,1.f):0;
        const V p=eye+d*u;const float up=p.y()-tree.y;
        if(up<0 || up>tree.scale || u*length>length-1.5f)continue;
        if(std::hypot(p.x()-tree.x,p.z()-tree.z)<.26f*tree.scale*(1-up/tree.scale)+.5f)return true;
    }
    return false;
}

V CameraDirector::besideTable(const JumpAnimation &animation) const
{
    // The jumper is followed from the last metres of the inrun to the first ones in the air.
    QVector<V> seen;for(double t=animation.takeoff()-.8;t<animation.takeoff()+.45;t+=.2)seen.append(animation.at(t).position+V(0,.8f,0));
    const float half=float(m_hill.certificate().b1)*.5f;
    // The walkway with its stairs and railing runs along the left side of the inrun: the right one is free.
    for(const float hand:{1.f,-1.f})for(const float aside:{16.f,12.f,21.f,9.f,27.f})for(const float up:{.75f,2.5f,4.5f,7.f}) {
        V eye(-1.f,0,hand*(half+aside));eye.setY(std::max(up,clearance(eye)+1.6f+up-.75f));
        bool clear=true;for(const V &at:seen)if(hidden(eye,at)){clear=false;break;}
        if(clear)return eye;
    }
    V eye(-1.f,0,half+16.f);eye.setY(std::max(.75f,clearance(eye)+1.6f));return eye;
}

void CameraDirector::prepare(const JumpAnimation &animation)
{
    const auto &c=m_hill.certificate();const float k=float(m_hill.xAt(c.k));
    for(int i=0;i<2;++i) {
        // TV 1: the platform beside the judges' tower, at the height of their windows or lower.
        const float judges=i?1.f:-1.f,at=std::clamp(float(c.d),.46f*k,.74f*k);
        const float aside=std::min(std::max(float(c.q)-2,m_scene->halfWidth(at)+4),m_scene->halfWidth(at)+14);
        // Long lens on the lower platform. Keep a clear sightline across the full hill.
        const float reach=std::max(aside,float(c.q)-2);
        m_lillehammer[i]=lookout(animation,V(at,0,judges*reach),3.5f,std::max(12.f,.18f*k),8);
        m_tower[i]=lookout(animation,V(at,0,judges*aside),5.f,std::max(9.f,.12f*k),8);
        // TV 3: at the end of the outrun, with a long lens straight into the face of the jumper.
        const V rest=animation.at(animation.standstill()).position;const float end=std::min(rest.x()+11.f,float(m_hill.xEnd()-1.5));
        m_front[i]=lookout(animation,V(end,0,-judges*3.4f),1.9f,7.f,.12f*k);
        // TV 2: beside the lower part of the landing hill. The jumper flies towards it and lands
        // right in front of it, so the angle goes from the front quarter to the pure side.
        // It stands well below, so a long lens pulls the steep hill up behind the jumper.
        m_slope[i]=lookout(animation,beside(1.10f*k,-judges),5.5f,std::max(9.5f,.12f*k),.05f*k);
    }
    // Among the people: in the third row of the stands, in the gap between two of them and a little
    // taller, so that the heads around come into the picture only when the camera looks down.
    // Left is +z: on the left of somebody who looks up the hill from the outrun.
    const float flat=float(m_hill.xU()),end=float(m_hill.xEnd()),wanted=flat+float(c.a)*.30f;constexpr float row=.92f;
    for(int i=0;i<3;++i) {
        const bool behind=i==1;const float side=i==0?1.f:-1.f;float best=1e9f;const Seat *chosen=nullptr;
        for(const Seat &seat:m_scene->seats) {
            float score;
            if(behind){if(seat.x<end+3 || std::abs(seat.z)>8)continue;const float rows=(seat.x-end-4.5f)/row;if(rows<.5f)continue;score=std::abs(seat.z)*.3f+std::abs(rows-2)*2+seat.wish*1.5f;}
            else {if(seat.z*side<=0 || seat.x<flat || seat.x>end-6)continue;const float rows=(std::abs(seat.z)-m_scene->halfWidth(seat.x)-3.5f)/row;if(rows<.5f)continue;score=std::abs(seat.x-wanted)*.25f+std::abs(rows-2)*2+seat.wish*1.5f;}
            if(score<best){best=score;chosen=&seat;}
        }
        if(!chosen) { // no stands: on the snow beside the outrun or behind its end
            V place=behind?V(end+7,0,0):V(wanted,0,side*(m_scene->halfWidth(wanted)+5.5f));place.setY(clearance(place)+.5f);m_stands[i]=place+V(0,1.75f,0);continue;
        }
        // The neighbour in the same row: the camera stands between both.
        const Seat *next=nullptr;float nearest=1.2f;
        for(const Seat &seat:m_scene->seats) {
            if(&seat==chosen || std::abs(seat.y-chosen->y)>.15f)continue;
            const float along=behind?std::abs(seat.z-chosen->z):std::abs(seat.x-chosen->x),across=behind?std::abs(seat.x-chosen->x):std::abs(seat.z-chosen->z);
            if(across<.25f && along<nearest){nearest=along;next=&seat;}
        }
        const V at(chosen->x,chosen->y,chosen->z),beside=next?V(next->x,next->y,next->z):at+(behind?V(0,0,.27f):V(.27f,0,0));
        m_stands[i]=(at+beside)*.5f+V(0,1.92f,0);
    }
    // The rope of the cable camera hangs in a smooth line: the snow under it averaged over about 20 m,
    // so that the camera does not rise and drop with every bend of the knoll.
    {
        const float from=-10,to=float(m_hill.xEnd())+10;const int n=int(to-from)+1;QVector<float> raw(n);
        for(int i=0;i<n;++i){const float x=from+float(i);raw[i]=std::max(clearance(V(x,0,3.5f)),clearance(V(x,0,-3.5f)));}
        m_rope.resize(n);m_ropeFrom=from;
        for(int i=0;i<n;++i){float sum=0,weights=0;for(int j=-24;j<=24;++j){const float w=std::exp(-float(j*j)/128.f);sum+=raw[std::clamp(i+j,0,n-1)]*w;weights+=w;}m_rope[i]=sum/weights;}
    }
    m_prepared=true;
}

float CameraDirector::clearance(const V &at) const
{
    const float x=at.x();float ground=m_scene?m_scene->height(x,at.z()):-1000;
    if(x>=0 && x<m_hill.xEnd())ground=std::max(ground,float(m_hill.landingY(x)));
    if(x<0 && std::abs(at.z())<3 && x>m_hill.start().x()-4)ground=std::max(ground,float(m_hill.inrun(m_hill.inrunLeftAt(x)).y()));
    return ground;
}

View CameraDirector::update(const CameraChoice &choice,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds)
{
    const bool entire=choice.whole!=WholeCamera::None,inrun=choice.showsInrun(animation,frame.time);
    const auto &control=entire?choice.wholeControl:inrun?choice.inrunControl:choice.flightControl;
    const int kind=entire?200+int(choice.whole):inrun?100+int(choice.inrun):int(choice.flight);
    const bool jumpInTime=frame.time<m_time-1e-6 || frame.time>m_time+.5;
    if(!m_prepared || (!m_started && m_position<0))prepare(animation);
    if(choice.booth!=m_booth || choice.judging!=m_judging){m_booth=choice.booth;m_judging=choice.judging;m_started=false;}
    const bool cut=!m_started || kind!=m_kind || jumpInTime || control.mirrored!=m_control.mirrored;
    if(cut){m_started=false;m_position=-1;}
    const auto lens=entire || inrun || choice.flight==CameraKind::FirstPerson?FlightZoom::Native:choice.zoomStyle;
    const bool still=frame.time==m_time && m_started;m_steady=choice.steady || lens==FlightZoom::Even;m_nature=float(animation.script().seed%9973);
    m_kind=kind;m_control=control;m_further=cut?float(control.zoom):follow(m_further,float(control.zoom),9,seconds);
    View view;
    if(entire)view=wholeJump(choice.whole,animation,frame,skier,seconds);
    else if(inrun)switch(choice.inrun) {
        case InrunCamera::Gate:view=operate(gate(animation,frame,skier),frame,seconds);break;
        case InrunCamera::Table:view=operate(table(animation,frame,skier),frame,seconds);break;
        case InrunCamera::Rail:view=operate(rail(animation,frame,skier),frame,seconds);break;
        case InrunCamera::Free:view=free(frame,skier,seconds);break;
        case InrunCamera::Half:view=free(frame,skier,seconds,true);break;
        default:view=stand(frame,skier,seconds);break;
    } else switch(choice.flight) {
        case CameraKind::Closeups:view=operate(closeups(animation,frame,skier),frame,seconds);break;
        case CameraKind::Chase:view=chase(animation,frame,skier,seconds);break;
        case CameraKind::Drone:view=drone(animation,frame,skier,seconds);break;
        case CameraKind::FirstPerson:view=firstPerson(animation,frame,skier,seconds);break;
        case CameraKind::Free:view=free(frame,skier,seconds);break;
        case CameraKind::Half:view=free(frame,skier,seconds,true);break;
        case CameraKind::Stand:view=stand(frame,skier,seconds);break;
        default:view=operate(broadcast(choice.flight,animation,frame,skier),frame,seconds);break;
    }
    view.cut=view.cut || cut;
    if(lens!=FlightZoom::Native) {
        // Specify visible metres at the athlete, independent of the camera path.
        // Operator timing follows the jump clock, including slow motion and pauses.
        const double t=frame.time-animation.takeoff(),duration=std::max(.1,animation.landing()-animation.takeoff());
        const auto seed=animation.script().seed;
        const double timing=m_steady?0.:.13*wander(seed,151,.5)+.055*wander(seed,152,t*.89);
        const double phase=(t+timing)/duration,land=t+timing-duration;
        const float tighten=ease(.08,.54,phase),open=ease(-std::min(1.7,.42*duration),.25,land),out=ease(-.2,1.22,land);
        float span=6;
        switch(lens) {
        case FlightZoom::Even: break;
        case FlightZoom::Broadcast: span=6.4f-.8f*tighten+4.4f*open+8.f*out;break;
        case FlightZoom::Tight: span=5.1f-1.3f*tighten+1.9f*open+2.6f*out;break;
        case FlightZoom::Wide: span=12.f-3.f*tighten+7.f*open+8.f*out;break;
        case FlightZoom::Late: span=7.f-2.1f*tighten+9.f*ease(-.53,.85,land);break;
        case FlightZoom::PullBack: span=4.5f+11.f*ease(.24,1.05,phase)+6.f*out;break;
        default: break;
        }
        if(!m_steady)span*=1+.04f*wander(seed,153,t*.78)+.018f*wander(seed,154,t*1.6);
        const auto body=skier.pelvis*.7f+skier.head*.3f;
        const float depth=std::max(.5f,V::dotProduct(body-view.eye,(view.target-view.eye).normalized()));
        const float angle=std::clamp(float(2*std::atan(span*m_further*.5/depth)/.0174533),.55f,95.f);
        // Keep the original inrun and the close-up on the outrun.
        const float weight=ease(0,CameraChoice::handover,t)*(1-ease(.75,1.35,t-duration));
        view.fieldOfView+=(angle-view.fieldOfView)*weight;
    }
    if(aspect<1.6)view.fieldOfView=float(2*std::atan(std::tan(view.fieldOfView*.00872665)*std::min(1.35,1.6/std::max(.6,aspect)))/.0174533);
    // Who holds the camera: somebody on a platform, somebody with the camera on the shoulder, a drone or the viewer.
    if(entire) {
        // People look with their own eyes, a rope and a robotic head are moved from afar; a camera on
        // the jumper shakes with the jumper alone.
        const WholeCamera c=choice.whole;
        if(c==WholeCamera::Judge)human(view,animation,frame,.15f,.45f,still,seconds);
        else if(CameraChoice::amid(c) || c==WholeCamera::Coach || c==WholeCamera::Next)human(view,animation,frame,.55f,.55f,still,seconds);
        else if(c==WholeCamera::Cable || c==WholeCamera::Snow)human(view,animation,frame,0,.35f,still,seconds);
    }
    else if(!inrun && choice.flight==CameraKind::Lillehammer)human(view,animation,frame,0,.8f,still,seconds);
    else if(!inrun && choice.flight==CameraKind::Closeups)human(view,animation,frame,m_position==0 || m_position==4?1.f:0.f,1,still,seconds);
    else if(inrun?choice.inrun<=InrunCamera::Rail:choice.flight<=CameraKind::Front)human(view,animation,frame,!inrun && m_position==1?.8f:0.f,inrun && choice.inrun==InrunCamera::Rail?.6f:1.f,still,seconds);
    else if(!inrun && choice.flight==CameraKind::Chase)human(view,animation,frame,.35f,.45f,still,seconds);
    else if(inrun?choice.inrun==InrunCamera::Stand:choice.flight==CameraKind::Stand)human(view,animation,frame,0,.55f,still,seconds);
    orbit(view,skier.pelvis*.7f+skier.head*.3f,view.firstPerson || (entire && CameraChoice::turnsOnSpot(choice.whole)),seconds);
    m_started=true;m_time=frame.time;
    return view;
}

View CameraDirector::portrait(const CameraChoice &choice,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds,double waited)
{
    const bool farOff=choice.inrun==InrunCamera::Table || (choice.inrun==InrunCamera::Same && choice.flight!=CameraKind::Free && choice.flight!=CameraKind::Half && choice.flight!=CameraKind::FirstPerson);
    if(!farOff || choice.whole!=WholeCamera::None)return update(choice,animation,frame,skier,aspect,seconds);
    const auto &control=choice.inrun==InrunCamera::Same?choice.flightControl:choice.inrunControl;constexpr int kind=199;
    const bool cut=!m_started || m_kind!=kind || control.mirrored!=m_control.mirrored;if(cut){m_started=false;m_position=-1;}
    m_kind=kind;m_control=control;m_further=cut?float(control.zoom):follow(m_further,float(control.zoom),9,seconds);
    // In front of the beam, beside the track; comes a little closer and drifts around the athlete.
    const float closeness=float(1-std::exp(-waited/7)),turn=float(.10*std::sin(waited*.16));
    const double start=m_hill.gateLeft(animation.script().gate),at=start-(4.9-1.0*closeness);const auto p=m_hill.inrun(at);const float a=float(m_hill.inrunAngle(at));
    Shot shot;shot.keepsAway=false;shot.target=skier.pelvis*.45f+skier.head*.55f;shot.size=2.15f-.35f*closeness;shot.targetRate=6;shot.widest=60;
    shot.eye=V(float(p.x())+std::sin(a)*1.45f,float(p.y())+std::cos(a)*1.45f,side()*(float(m_hill.certificate().b1)*.5f+1.05f+4.f*turn));
    m_steady=choice.steady;m_nature=float(animation.script().seed%9973);
    View view=operate(shot,frame,seconds);view.cut=view.cut || cut;m_started=true;m_time=frame.time;
    if(aspect<1.6)view.fieldOfView=float(2*std::atan(std::tan(view.fieldOfView*.00872665)*std::min(1.35,1.6/std::max(.6,aspect)))/.0174533);
    human(view,animation,frame,1,1,false,seconds);orbit(view,skier.pelvis*.7f+skier.head*.3f,false,seconds);
    return view;
}

CameraDirector::Shot CameraDirector::gate(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const
{
    // Two places on the inrun. The first one stands below the gate and only turns: the jumper pushes
    // off towards it, passes and races away. Half-way down the second one takes over: two metres
    // from the edge of the table at the height of the jumper, who shoots past it.
    const V body=skier.pelvis*.6f+skier.head*.4f;Shot shot;shot.target=body;shot.keepsAway=false;
    const double start=m_hill.gateLeft(animation.script().gate),left=frame.time<animation.takeoff()?m_hill.inrunLeftAt(std::min(0.f,frame.position.x())):0;
    const float half=float(m_hill.certificate().b1)*.5f;
    if(left>start*.5) {
        const double at=start-std::min(6.,start*.12);const auto p=m_hill.inrun(at);const float a=float(m_hill.inrunAngle(at));
        shot.eye=V(float(p.x())+std::sin(a)*1.35f,float(p.y())+std::cos(a)*1.35f,side()*(half+.62f));
        shot.size=2.5f+2.6f*ease(start-8,start*.5,left);shot.targetRate=20;shot.widest=64;
    } else {
        shot.position=1;shot.eye=V(.5f,1.35f,side()*2.05f);
        const float gone=std::max(0.f,frame.position.x());
        shot.size=2.9f+1.1f*std::min(1.f,gone/18);shot.targetRate=34;shot.widest=70;
    }
    return shot;
}

CameraDirector::Shot CameraDirector::table(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const
{
    // One camera beyond the edge, beside the knoll and a little below the table: from the far figure
    // on the beam to the push seen almost from the side. It stands well away with a long lens, like
    // on television, so the hill behind the jumper comes closer and turns into a blur.
    const V body=skier.pelvis*.65f+skier.head*.35f;Shot shot;shot.target=body;shot.keepsAway=false;
    const float x=7.5f;shot.eye=V(x,0,side()*std::max(11.f,m_scene->halfWidth(x)+7.5f));
    shot.eye.setY(std::max(clearance(shot.eye)+3.1f,-1.f));
    const double start=m_hill.gateLeft(animation.script().gate),left=frame.time<animation.takeoff()?m_hill.inrunLeftAt(std::min(0.f,frame.position.x())):0;
    shot.size=6.2f-2.7f*ease(start,0,left)+1.4f*ease(animation.takeoff()+.1,animation.takeoff()+CameraChoice::handover,frame.time);
    shot.targetRate=26;shot.widest=60;return shot;
}

CameraDirector::Shot CameraDirector::rail(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const
{
    // A camera on a rail along the track. It starts in front of the jumper, lets them catch up and
    // brakes at the end of the rail, from where it watches them leave the table.
    const V body=skier.pelvis*.6f+skier.head*.4f;Shot shot;shot.target=body;shot.keepsAway=false;
    const double start=m_hill.gateLeft(animation.script().gate),left=frame.time<animation.takeoff()?m_hill.inrunLeftAt(std::min(0.f,frame.position.x())):-frame.position.x();
    const double lead=3.6-4.4*ease(start*.85,start*.12,left),wanted=left-lead-3.5; // metres before the end of the rail
    const double at=3.5+(wanted>40?wanted:2.4*std::log1p(std::exp(wanted/2.4)));
    const auto p=m_hill.inrun(at);const float a=float(m_hill.inrunAngle(at)),up=.95f;
    shot.eye=V(float(p.x())+std::sin(a)*up,float(p.y())+std::cos(a)*up,side()*(float(m_hill.certificate().b1)*.5f+.72f));
    shot.size=2.35f+1.3f*ease(animation.takeoff(),animation.takeoff()+CameraChoice::handover,frame.time);
    shot.eyeRate=60;shot.targetRate=30;shot.widest=66;return shot;
}

QVector3D CameraDirector::beside(float x,float across) const
{
    // Just in front of the masts, which then never cross the picture; on the judges' side in front of their tower.
    const auto &c=m_hill.certificate();const float half=m_scene->halfWidth(std::max(0.f,x));float aside=half+10.5f;
    if(across<0 && std::abs(x-float(c.d))<14)aside=std::min(aside,std::max(half+2.f,float(c.q)-2.2f));
    return V(x,0,across*aside);
}

CameraDirector::Shot CameraDirector::broadcast(CameraKind kind,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const
{
    // A fixed place for the whole flight; only the last one films the outrun as well.
    const V body=skier.pelvis*.7f+skier.head*.3f;const double land=animation.landing(),takeoff=animation.takeoff(),stop=animation.standstill();
    const float flight=ease(takeoff,land,frame.time),slid=ease(land+.2,land+2.3,frame.time);const int other=m_control.mirrored?1:0;Shot shot;shot.target=body;
    if(kind==CameraKind::Lillehammer) {
        // A single pan from the judging tower. Only cut to the frontal camera on the outrun.
        const double since=frame.time-land;
        if(since>=1.35) {
            shot.position=1;shot.eye=m_front[other];shot.target=body+V(0,.12f,0);
            shot.size=2.15f+1.3f*ease(land+1.35,stop,frame.time);
            return shot;
        }
        shot.eye=m_lillehammer[other];
        // Follow the athlete more tightly while passing the tower, then open up to
        // show the landing lines. The operator anticipates touchdown a little differently each time.
        const double duration=std::max(.1,land-takeoff);
        const double phase=(frame.time-takeoff)/duration;
        const double timing=m_steady?0.:.12*wander(animation.script().seed,73,.5);
        const float tighten=ease(.10,.51,phase);
        const float open=ease(-std::min(1.7,.42*duration),.23,since+timing);
        const float runout=ease(-.22,1.1,since+timing);
        shot.size=4.95f-.60f*tighten+3.45f*open+6.6f*runout;
        shot.target=body+V(.34f*open,-1.10f*(1-tighten)-.14f-.22f*open,0)*std::min(1.f,m_further);
        shot.targetRate=22;
        shot.keepsAway=false;
        return shot;
    }
    if(kind==CameraKind::Front) {
        shot.eye=m_front[other];shot.size=7.2f-1.8f*flight-1.9f*ease(land+.6,stop,frame.time);shot.target=body+V(0,-.5f*(1-flight)+.25f*ease(land,stop,frame.time),0);
        shot.targetRate=18;return shot;
    }
    if(frame.time>=std::min(land+2.4,stop-1.5)) {
        const V rest=animation.at(stop).position;const float beside=kind==CameraKind::Tower?-side():side();
        // From the edge of the outrun, so that the jumper stops in front of the stand on the other side.
        const float aside=std::min(8.5f,m_scene->halfWidth(rest.x())-1.5f);
        shot.position=1;shot.eye=V(std::min(rest.x()+6.5f,float(m_hill.xEnd()-1.5)),0,rest.z()+beside*aside);shot.eye.setY(clearance(shot.eye)+1.45f);
        shot.size=8.f-3.5f*ease(land+2.4,stop+.6,frame.time);shot.target=body+V(0,.45f,0);return shot;
    }
    if(kind==CameraKind::Tower) {
        shot.eye=m_tower[other];shot.target=body+V(0,-.9f*(1-flight)-.2f,0);shot.size=6.7f-1.8f*flight+2.8f*slid;
    } else {
        shot.eye=m_slope[other];shot.targetRate=20;
        shot.target=body+V(0,-.30f,0);shot.size=5.9f-1.2f*flight+2.2f*slid;
    }
    return shot;
}

ReplayPlan::ReplayPlan(ReplayStyle style,const JumpAnimation &animation)
{
    const double start=animation.departure(),off=animation.takeoff(),land=animation.landing(),flight=land-off;
    const auto choice=[](InrunCamera inrun,CameraKind flight=CameraKind::Tower,WholeCamera whole=WholeCamera::None){CameraChoice c;c.inrun=inrun;c.flight=flight;c.whole=whole;return c;};
    const float flying=float(std::clamp(flight/5.5,.5,1.)); // a long flight runs a little faster, so that the replay does not drag
    switch(style) {
    case ReplayStyle::Classic:
        add(start-.35,start+1.5,1,1,ReplayCamera::Usual,choice(InrunCamera::Gate));
        // The inrun at full speed from behind the table, slowing down into the take-off.
        add(std::max(start+1.5,off-3.4),off-.95,1,.55f,ReplayCamera::Usual,choice(InrunCamera::Table));
        add(off-.95,off+.45,.4f,.32f,ReplayCamera::TableSide);
        add(off+.45,land+.70,flying,flying,ReplayCamera::Usual,choice(InrunCamera::Same,CameraKind::Slope));
        add(land+.70,land+2.6,.75f,1,ReplayCamera::Usual,choice(InrunCamera::Same,CameraKind::Front));
        break;
    case ReplayStyle::Details:
        add(start-.50,start+1.1,1,1,ReplayCamera::Usual,choice(InrunCamera::Gate,CameraKind::Tower,WholeCamera::Face));
        add(std::max(start+1.1,off-2.4),off-.32,1,1,ReplayCamera::Usual,choice(InrunCamera::Rail));
        add(off-.32,off+.32,.17f,.17f,ReplayCamera::TableLow);
        add(off+.32,std::max(off+.9,land-.75),flying*.9f,flying*.9f,ReplayCamera::Usual,choice(InrunCamera::Same,CameraKind::Chase));
        add(std::max(off+.9,land-.75),land+.55,.26f,.26f,ReplayCamera::LandingSide);
        add(land+.55,land+2.4,1,1,ReplayCamera::Usual,choice(InrunCamera::Same,CameraKind::Front));
        break;
    case ReplayStyle::OneTake: {
        add(start-.30,start+1.2,1,1,ReplayCamera::Usual,choice(InrunCamera::Gate));
        const double middle=std::max(off+.6,(off+land)*.5),late=std::max(middle+.2,land-.45);
        add(off-.75,off-.30,1,.32f,ReplayCamera::FlightSide);
        add(off-.30,off+.35,.32f,.32f,ReplayCamera::FlightSide,{},false);
        add(off+.35,middle,.32f,.8f*flying+.2f,ReplayCamera::FlightSide,{},false);
        add(middle,late,.8f*flying+.2f,.32f,ReplayCamera::FlightSide,{},false);
        add(late,land+.5,.32f,.32f,ReplayCamera::FlightSide,{},false);
        add(land+.5,land+1.9,.32f,1,ReplayCamera::FlightSide,{},false);
        break;
    }
    }
}

void ReplayPlan::add(double from,double to,float rateFrom,float rateTo,ReplayCamera camera,const CameraChoice &choice,bool cut)
{
    if(to<=from+.05)return;
    ReplayShot shot;shot.from=from;shot.to=to;shot.rateFrom=rateFrom;shot.rateTo=rateTo;shot.camera=camera;shot.choice=choice;shot.cut=cut;
    // The rate changes evenly within a shot, so its length on the screen follows from the mean rate.
    const double wall=2*(to-from)/double(rateFrom+rateTo);
    m_shots.append(shot);m_starts.append(m_length);m_walls.append(wall);m_length+=wall;
}

int ReplayPlan::shotAt(double wall) const
{
    int i=0;while(i+1<m_shots.size() && wall>=m_starts[i+1])++i;
    return i;
}

double ReplayPlan::second(double wall) const
{
    if(m_shots.isEmpty())return wall;
    const int i=shotAt(wall);const auto &s=m_shots[i];const double w=std::max(0.,wall-m_starts[i]),length=m_walls[i];
    if(w>=length)return s.to+(w-length)*s.rateTo;
    return s.from+s.rateFrom*w+double(s.rateTo-s.rateFrom)*w*w/(2*length);
}

float ReplayPlan::rate(double wall) const
{
    if(m_shots.isEmpty())return 1;
    const int i=shotAt(wall);const auto &s=m_shots[i];const double w=std::clamp((wall-m_starts[i])/m_walls[i],0.,1.);
    return float(s.rateFrom+(s.rateTo-s.rateFrom)*w);
}

View CameraDirector::replay(const ReplayShot &shot,bool cut,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds,bool steady)
{
    if(cut)restart();
    if(shot.camera==ReplayCamera::Usual){auto choice=shot.choice;choice.steady=steady;View view=update(choice,animation,frame,skier,aspect,seconds);view.cut=view.cut || cut;return view;}
    const int kind=300+int(shot.camera);
    if(!m_prepared || (!m_started && m_position<0))prepare(animation);
    const bool fresh=!m_started || kind!=m_kind;if(fresh){m_started=false;m_position=-1;}
    if(fresh && shot.camera==ReplayCamera::FlightSide) {
        // Far beside the middle of the hill, high enough to see the whole flight over the knoll and the boards.
        // The place of the tower camera sees the whole flight past the trees; a little higher, for a long lens.
        m_replayEye=m_tower[0]+V(0,3.f,0);
    }
    m_steady=steady;m_nature=float(animation.script().seed%9973);m_kind=kind;m_control=CameraControl();m_further=1;
    if(fresh && shot.camera==ReplayCamera::TableSide)m_replayEye=besideTable(animation);
    View view=operate(replayShot(shot.camera,animation,frame,skier),frame,seconds);view.cut=view.cut || fresh || cut;
    if(aspect<1.6)view.fieldOfView=float(2*std::atan(std::tan(view.fieldOfView*.00872665)*std::min(1.35,1.6/std::max(.6,aspect)))/.0174533);
    human(view,animation,frame,0,.6f,false,seconds);
    m_started=true;m_time=frame.time;
    return view;
}

CameraDirector::Shot CameraDirector::replayShot(ReplayCamera camera,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const
{
    const V body=skier.pelvis*.6f+skier.head*.4f;Shot shot;shot.target=body;shot.keepsAway=false;
    const float landingX=float(m_hill.xAt(animation.script().distance));
    switch(camera) {
    case ReplayCamera::TableSide: // far beside the edge, at the height of the table: the push seen from the side through a long lens
        shot.eye=m_replayEye;shot.size=2.7f;shot.targetRate=30;shot.widest=30;break;
    case ReplayCamera::TableLow: // on a boom just past the edge, a little below it: the jumper leaps up past the lens
        shot.eye=V(3.2f,-.35f,side()*(float(m_hill.certificate().b1)*.5f+2.4f));shot.size=3.f;shot.targetRate=28;shot.widest=56;break;
    case ReplayCamera::LandingSide: { // low inside the boards beside the landing point, the skis meet the snow in front of the lens
        const float x=std::min(landingX+2.5f,float(m_hill.xEnd()-6));shot.eye=V(x,0,side()*std::max(4.f,m_scene->halfWidth(x)-1.6f));shot.eye.setY(clearance(shot.eye)+.8f);
        shot.size=3.3f+1.2f*ease(animation.landing()+.3,animation.landing()+1.2,frame.time);shot.targetRate=22;shot.widest=40;break;
    }
    default: // far beside the middle of the hill, high, one long lens for the whole jump
        shot.eye=m_replayEye;
        shot.size=4.6f+1.6f*ease(animation.landing()+.2,animation.landing()+1.8,frame.time);shot.targetRate=16;shot.widest=40;break;
    }
    return shot;
}

CameraDirector::Shot CameraDirector::closeups(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const
{
    const V body=skier.pelvis*.7f+skier.head*.3f;const float x=frame.position.x();
    const double land=animation.landing(),takeoff=animation.takeoff();
    // Positions of a real broadcast: start, inrun, the crane beside the table, the landing, the outrun.
    const double handover=std::max(takeoff+1.0,land-2.1);
    const int position=frame.time<animation.departure()+.9?0:frame.time<takeoff-1.15?1:frame.time<handover?2:frame.time<land+2.2?3:4;
    V eye,target=body;float size=3.4f; // height of the picture at the jumper, metres
    switch(position) {
    case 0: {
        const float push=float(std::min(1.,frame.time/3.2));
        eye=frame.position+V(4.6f-.9f*push,1.15f,side()*(3.0f-.5f*push));target=skier.pelvis*.5f+skier.head*.5f;size=2.15f-.35f*push;break;
    }
    case 1: { // low beside the track, the jumper rushes past
        const float at=float(m_hill.inrunLeftAt(m_hill.start().x()*.36)),a=float(m_hill.inrunAngle(at));const auto p=m_hill.inrun(at);
        eye=V(float(p.x())+std::sin(a)*1.9f,float(p.y())+std::cos(a)*1.9f,side()*3.4f);size=4.1f;break;
    }
    case 2: {
        // A long crane on the right side; travels with the flight and lets the jumper come closer.
        const float flight=float(std::clamp((x+12)/(m_hill.xAt(animation.script().distance)+12),0.,1.15));
        const float along=std::max(-9.f,-7.f+(x+7)*.76f),half=m_scene->halfWidth(std::max(0.f,along));
        eye=V(along+9.f*flight,0,side()*(half+15.f-.8f*flight));
        eye.setY(std::max(clearance(eye)+3.4f+1.4f*std::sin(flight*3.1416f)-1.2f*flight,3.2f-7.f*flight)); // never below the edge of the table
        target=body+V(1.1f*(1-flight),.1f,0);size=5.4f-1.0f*std::sin(std::min(1.f,flight)*3.1416f);break;
    }
    case 3: {
        // Well below the landing point, beside the hill, with a long lens: the jumper comes down
        // towards the camera and the hill behind is pressed together.
        const float at=std::min(float(m_hill.xAt(animation.script().distance))+24.f,float(m_hill.xEnd()-8));
        eye=V(at,0,side()*(m_scene->halfWidth(at)+1.6f));eye.setY(clearance(eye)+3.2f);
        target=body+V(0,-.25f,0);size=5.6f-1.1f*ease(land-1.3,land-.1,frame.time)+2.6f*ease(land+.5,land+2.2,frame.time);break;
    }
    default: {
        // In front of the place where the jumper stops: the lit hill rises behind.
        const V stop=animation.at(animation.standstill()).position;const float close=ease(animation.standstill()-2.2,animation.standstill()+1.0,frame.time);
        const float end=std::min(stop.x()+5.4f,float(m_hill.xEnd()-2.5));eye=V(end,0,stop.z()+side()*1.7f);eye.setY(clearance(eye)+1.15f);
        size=9.5f-5.3f*ease(land+2.2,animation.standstill()-2.2,frame.time)-.7f*close;target=skier.pelvis*.6f+skier.head*.4f+V(0,.42f*close,0);
    }}
    Shot shot;shot.position=position;shot.eye=eye;shot.target=target;shot.size=size;return shot;
}

View CameraDirector::operate(const Shot &shot,const Frame &frame,double seconds)
{
    View view;V eye=shot.eye;const V &target=shot.target;const int position=shot.position;const float size=shot.size*further();
    // A camera standing close steps back instead of becoming a wide-angle lens.
    if(const float away=(eye-target).length(),needed=std::min(14.f,size*1.1f);shot.keepsAway && away<needed)eye=target+(eye-target)*(needed/std::max(.1f,away));
    const bool cut=position!=m_position;m_position=position;
    const bool smooth=!cut && m_started;
    m_eye=smooth?follow(m_eye,eye,shot.eyeRate,seconds):eye;
    // The hand runs a little ahead of the movement, otherwise a fast jumper would leave the middle.
    const float rate=shot.targetRate;
    m_target=smooth?follow(m_target,target,rate,seconds)+(frame.phase==Phase::Waiting?V():V(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0)*float(frame.speed*.75/rate*(1-std::exp(-rate*seconds)))):target;
    m_eye.setY(std::max(m_eye.y(),clearance(m_eye)+.7f));
    // Nobody frames two jumps alike; the lens is turned by hand: late, quickly, gently at the end.
    const float own=m_steady?1.f:1+.07f*wander(quint64(m_nature),40+m_kind*8+position,.5)+.025f*wander(quint64(m_nature),41,m_clock*.45);
    const float wanted=std::min(shot.widest,float(2*std::atan(size*own*.5/std::max(1.f,(m_target-m_eye).length()))/.0174533));
    if(!smooth){m_fieldOfView=wanted;m_zoomSpeed=0;}
    else if(m_steady)m_fieldOfView=follow(m_fieldOfView,wanted,shot.keepsAway?5:9,seconds);
    else zoom(wanted,shot.keepsAway?5.2f:12.f,seconds);
    view.eye=m_eye;view.target=m_target;view.fieldOfView=std::clamp(m_fieldOfView,1.6f,shot.widest);view.cut=cut;
    return view;
}

void CameraDirector::zoom(float wanted,float quickness,double seconds)
{
    // A spring in the logarithm: twice as close takes as long everywhere.
    float at=std::log(std::max(.5f,m_fieldOfView));const float to=std::log(std::max(.5f,wanted));
    for(double left=std::min(seconds,.25);left>1e-6;left-=1/120.){const float h=float(std::min(left,1/120.));m_zoomSpeed+=(quickness*quickness*(to-at)-1.5f*quickness*m_zoomSpeed)*h;at+=m_zoomSpeed*h;}
    m_fieldOfView=std::exp(at);
}

void CameraDirector::human(View &view,const JumpAnimation &animation,const Frame &frame,float carried,float grip,bool still,double seconds)
{
    if(m_steady)return;
    const quint64 seed=quint64(m_nature)+quint64(m_kind)*977+quint64(std::max(0,m_position))*131;
    const V line=view.target-view.eye;const float farOff=std::max(.3f,line.length());const V sight=line/farOff;
    const V across=V::crossProduct(sight,V(0,1,0)).normalized(),raised=V::crossProduct(across,sight);
    const float lens=2*std::tan(view.fieldOfView*.00872665f),height=lens*farOff; // of the picture: as an angle and in metres at the jumper
    const V to=frame.position+V(0,.8f,0)-view.eye;const float away=std::max(.5f,to.length());const V aim=to/away;
    const double since=frame.time-animation.landing();
    if(view.cut || m_fresh) {
        // The operator has followed the jumper before the picture goes on the air, though never perfectly.
        m_fresh=false;m_sight=aim;m_pace=QVector2D();m_slipSpeed=QVector2D();m_slip=QVector2D(.05f*wander(seed,1,m_clock+.5),.04f*wander(seed,2,m_clock+.5));m_clock+=seconds;
        if(frame.phase!=Phase::Waiting){const V v(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);const V turn=v*float(frame.speed)/away/lens;m_pace={V::dotProduct(turn,across),V::dotProduct(turn,raised)};}
    } else if(!still && seconds>1e-5) {
        m_clock+=seconds;
        // Eyes and hands need a moment: whatever the jumper does unexpectedly, the camera does later,
        // a little too far, and comes back. A steady movement is followed without a mistake.
        const V turned=(aim-m_sight)/float(seconds)/lens;m_sight=aim;
        QVector2D pace(V::dotProduct(turned,across),V::dotProduct(turned,raised));if(pace.length()>9)pace*=9/pace.length();
        const QVector2D change=(pace-m_pace)*float(1-std::exp(-seconds/.075));m_pace+=change;m_slipSpeed-=change*1.15f;
        if(m_time<animation.landing() && since>=0)m_slipSpeed+=QVector2D(.10f*wander(seed,3,.5),animation.script().landing==Landing::Fall?.34f:.07f); // nobody expects a fall
        if(m_slipSpeed.length()>1.1f)m_slipSpeed*=1.1f/m_slipSpeed.length();
        for(double left=std::min(seconds,.25);left>1e-6;left-=1/120.){const float h=float(std::min(left,1/120.));constexpr float hand=6.2f;m_slipSpeed-=(m_slip*hand*hand+m_slipSpeed*(2*.56f*hand))*h;m_slip+=m_slipSpeed*h;}
    }
    const double t=m_clock;const auto noise=[&](int stream,double frequency){return wander(seed,stream,t*frequency);};
    const auto bounded=[](QVector2D v,float most){const float size=v.length();return size>1e-5f?v*(most*std::tanh(size/most)/size):v;};
    QVector2D shift=bounded(m_slip,.11f)+bounded(m_pace*.020f,.045f);                 // the mistake, and more room ahead of the jumper
    shift+=QVector2D(.024f*noise(5,.37)+.009f*noise(6,1.1),.018f*noise(7,.41)+.007f*noise(8,1.3)); // the framing is never finished
    // Small tremors of the hands: the longer the lens, the more of them.
    const float tremor=(.00013f+.0024f*carried)/lens;
    shift+=QVector2D(noise(10,carried>.5f?1.9:4.3)+.5f*noise(11,carried>.5f?4.1:7.9),noise(12,carried>.5f?2.2:4.9)+.5f*noise(13,carried>.5f?4.7:8.7))*tremor;
    // The landing shakes the ground and the platform; a jumper rushing past brings the air with them.
    const float hard=float(std::clamp(animation.impact()/3.4,.5,1.5));
    if(since>=0 && since<1.2) {
        const float felt=hard*(.0080f+.030f*std::min(1.f,11/away)*std::min(1.f,11/away))*float(std::exp(-since*7.5));
        shift+=QVector2D(.45f*float(std::sin(since*43+1)),-float(std::sin(since*55)))*felt;
    }
    const float rush=float(std::min(1.3,frame.speed/24))*std::exp(-away*away/16);
    if(rush>.01f)shift+=QVector2D(noise(14,11),noise(15,12.5))*(.016f*rush);
    // Whoever has the jumper near the edge of the picture already makes no further mistakes.
    const float ahead=std::max(.1f,V::dotProduct(aim,sight)),off=std::hypot(V::dotProduct(aim,across),V::dotProduct(aim,raised))/ahead/lens;
    shift*=grip*std::clamp((.40f-off)/.22f,0.f,1.f);
    if(off>.45f)view.fieldOfView=wider(view.fieldOfView,off/.45f,100); // and shows more in a hurry
    view.target+=(across*shift.x()+raised*shift.y())*height;
    if(carried>.01f) { // a camera on the shoulder moves with the breath and the steps
        const V step=across*(.030f*noise(20,.55)+.008f*noise(21,1.7))+V(0,.016f*noise(22,.62)+.006f*noise(23,1.9),0);
        view.eye+=step*carried*grip;view.target+=step*carried*grip*.75f;
        view.up=(view.up+across*(.010f*noise(24,.43)*carried*grip)).normalized();
    }
}

Ear CameraDirector::ear(const View &view,const SkierTransforms &skier,double seconds)
{
    const V to=skier.pelvis-view.eye;Ear ear;ear.distance=std::max(.3f,to.length());
    // The microphone does not turn with the lens: who races past goes from one side to the other.
    ear.pan=view.firstPerson?0.f:std::clamp(to.x()/ear.distance*std::clamp(view.eye.z()/2.5f,-1.f,1.f),-1.f,1.f);
    if(m_earDistance>=0 && !view.cut && seconds>1e-4)ear.approach=std::clamp((m_earDistance-ear.distance)/float(seconds),-32.f,32.f);
    m_earDistance=ear.distance;ear.onboard=view.firstPerson || m_kind==200+int(WholeCamera::Ski) || m_kind==200+int(WholeCamera::Face)?1.f:m_kind==int(CameraKind::Chase) || m_kind==int(CameraKind::Drone)?.45f:m_kind==200+int(WholeCamera::Cable)?.2f:0.f;return ear;
}

View CameraDirector::chase(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // A drone behind the jumper: the hill opens in front of both.
    View view;const bool smooth=m_started;
    const double air=ease(animation.takeoff()-.25,animation.takeoff()+1.1,frame.time)*(1-ease(animation.landing()-.2,animation.landing()+1.3,frame.time));
    const double stop=ease(animation.standstill()-2.2,animation.standstill()+1.6,frame.time);
    const V along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
    const V level=V(along.x(),along.y()*.55f,0).normalized();
    V eye=skier.pelvis-level*float(4.7+1.1*air)+V(0,float(1.75+.45*air),side()*float(.35+1.35*air));
    if(stop>0) { // comes round to the jumper's face after the stop
        const float turn=float(stop)*2.5f;eye=skier.pelvis+V(-std::cos(turn)*4.4f,1.3f-.5f*float(stop),side()*(std::sin(turn)*4.4f+.3f));
    }
    eye=skier.pelvis+(eye-skier.pelvis)*further();
    // Stays nearer to the axis of the hill than the jumper, which shows a drift to one side.
    const float aside=float(air)*skier.pelvis.z();eye.setZ(eye.z()-.55f*aside);
    const V target=skier.pelvis+along*float(3.4*(1-stop))+V(0,float(.25*(1-stop)+.25*stop),-.4f*aside);
    const V carried=smooth?m_eye+(frame.phase==Phase::Waiting?V():along*float(frame.speed*seconds)):eye;
    m_eye=smooth?follow(carried,eye,4.5,seconds):eye;
    m_target=smooth?follow(m_target+along*float(frame.speed*seconds),target,9,seconds):target;
    m_eye.setY(std::max(m_eye.y(),clearance(m_eye)+.8f));
    const V up=(V(0,1,0)+V(0,0,1)*float(frame.wind.cross*.006*air)).normalized();m_up=smooth?follow(m_up,up,2,seconds):up;
    view.eye=m_eye;view.target=m_target;view.up=m_up;view.fieldOfView=float(47+8*std::min(1.,frame.speed/27)-13*stop);
    return view;
}

int CameraDirector::droneRoute(quint64 seed)
{
    const quint64 mixed=(seed+0x9E3779B97F4A7C15ull)*0xBF58476D1CE4E5B9ull;
    return int((mixed>>29)%quint64(droneRoutes));
}

View CameraDirector::drone(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // Flown by a racing pilot: the plan says where to be, the machine gets there fast, overshoots a
    // little, leans hard into its turns and shakes in the air. Every jump gets one of ten plans, all
    // of them over the jumper: they dive, climb, weave and pass overhead, but never fly beside them.
    struct Place {double time;float around,distance,height;}; // degrees from behind towards the side, metres, degrees above the jumper's way
    const double off=animation.takeoff(),down=animation.landing(),stop=animation.standstill(),start=off+CameraChoice::handover,air=std::max(3.,down-start); // a short flight leaves the rest of the turns to the outrun
    const float own=m_steady?.45f:1+.16f*wander(quint64(m_nature),60,.5),late=m_steady?0.f:.07f*wander(quint64(m_nature),61,.5); // no two flights alike
    const auto flying=[&](double part){return start+air*(part+late);};
    const double landed=start+air; // the landing in the plan: a little later than the real one after a short flight
    const auto outrun=[&](double part,double least){return landed+std::max(least,(stop-landed)*part);};
    const double end=std::max(stop,landed+2)+1.4;
    std::array<Place,10> plan;int count=0;
    const auto add=[&](std::initializer_list<Place> places){for(const auto &p:places)plan[size_t(count++)]=p;};
    switch(droneRoute(animation.script().seed)) {
    case 0: // over the back: close behind and above, small quick swerves
        add({{off-2.5,0,5.f,30},{off-.2,0,4.6f,32},{start,-6,4.4f,38},{flying(.3),12,4.f,34},{flying(.6),-12,4.f,40},{flying(.95),8,4.4f,36},{landed+.5,0,5.f,40},{outrun(.5,2),12,5.5f,46},{end,24,6.f,56}});break;
    case 1: // the dive: high above at the take-off, drops onto the back of the jumper before the landing
        add({{off-2.5,4,8.f,52},{off-.2,4,8.5f,58},{start,2,9.f,66},{flying(.35),0,7.f,62},{flying(.7),-4,4.2f,28},{flying(.98),-6,4.f,24},{landed+.5,-8,4.6f,30},{outrun(.5,2),-10,6.5f,50},{end,-14,8.f,62}});break;
    case 2: // over the head: passes above the jumper and waits for the landing in front of them
        add({{off-2.5,6,6.f,30},{off-.2,6,5.6f,34},{start,4,5.6f,46},{flying(.35),8,5.4f,70},{flying(.55),70,5.6f,78},{flying(.8),160,5.8f,52},{flying(.98),170,6.f,40},{landed+.5,172,6.4f,36},{outrun(.6,2.4),176,6.6f,38},{end,178,6.f,40}});break;
    case 3: // the weave: from one shoulder to the other above the jumper
        add({{off-2.5,0,6.f,34},{off-.2,0,5.6f,36},{start,-22,5.2f,44},{flying(.25),26,5.f,50},{flying(.5),-26,5.f,48},{flying(.75),26,5.f,50},{flying(.98),-18,5.2f,44},{landed+.5,-24,5.6f,46},{outrun(.5,2),22,6.f,50},{end,-10,6.5f,56}});break;
    case 4: // straight down: looks onto the skis and the shadow on the snow
        add({{off-2.5,6,7.f,50},{off-.2,6,7.f,58},{start,4,7.5f,70},{flying(.4),2,7.2f,80},{flying(.95),4,7.f,78},{landed+.5,6,7.f,68},{outrun(.6,2.4),10,7.5f,76},{end,20,8.f,80}});break;
    case 5: // the climb: low behind at the take-off, rises fast to show the whole hill, comes down again on the outrun
        add({{off-2.5,4,4.4f,20},{off-.2,4,4.2f,22},{start,2,4.2f,26},{flying(.45),-4,9.f,48},{flying(.98),-8,12.5f,58},{landed+.5,-8,12.5f,56},{outrun(.4,1.8),0,8.f,46},{end,12,5.f,38}});break;
    case 6: // the corkscrew: circles high above the jumper the whole way down
        add({{off-2.5,8,6.f,30},{off-.2,8,5.8f,34},{start,10,6.f,46},{flying(.3),80,5.6f,58},{flying(.6),170,5.4f,62},{flying(.95),260,5.6f,52},{landed+.5,300,6.f,50},{outrun(.6,2.4),350,6.2f,50},{end,390,6.4f,48}});break;
    case 7: // the catch: starts far behind, races in and sits right above the jumper's back
        add({{off-2.5,0,12.f,40},{off-.2,0,12.5f,40},{start,0,12.f,42},{flying(.4),4,5.f,34},{flying(.6),6,3.8f,30},{flying(.98),2,4.2f,36},{landed+.5,0,4.6f,38},{outrun(.6,2.4),-8,5.2f,46},{end,-16,6.f,54}});break;
    case 8: // overtaking: rises over the jumper after the landing and turns round in front of them
        add({{off-2.5,-8,6.f,36},{off-.2,-8,5.8f,38},{start,-6,6.f,44},{flying(.5),-10,5.4f,52},{flying(.98),-4,5.2f,60},{landed+.5,0,5.4f,74},{outrun(.4,1.8),90,6.f,78},{outrun(.8,3),165,6.5f,50},{end,175,6.f,42}});break;
    default: // away and up: close above the back in the air, shoots up at the landing
        add({{off-2.5,-4,4.6f,30},{off-.2,-4,4.4f,32},{start,-2,4.4f,36},{flying(.6),-6,4.2f,34},{flying(.98),-8,4.4f,38},{landed+.5,-10,9.f,58},{outrun(.6,2.4),-14,12.5f,64},{end,-20,9.f,60}});break;
    }
    // A calmer flight for people who prefer less motion: the same plan with smaller turns.
    for(int i=1;i<count;++i) {
        plan[size_t(i)].around=plan[0].around+(plan[size_t(i)].around-plan[0].around)*own;
        plan[size_t(i)].time=std::max(plan[size_t(i)].time,plan[size_t(i-1)].time+.35); // in order also when the flight was short
    }
    const Place *first=plan.data(),*last=plan.data()+count,*next=first;while(next!=last && next->time<frame.time)++next;
    const auto at=[](const Place &p){return V(p.around,p.distance,p.height);};
    V wanted=next==first?at(*next):next==last?at(*(next-1)):at(*(next-1))+(at(*next)-at(*(next-1)))*float((frame.time-(next-1)->time)/(next->time-(next-1)->time));
    const bool smooth=m_started;
    if(!smooth){m_orbit=wanted;m_orbitSpeed=V();m_bank=0;}
    else for(double left=std::min(seconds,.25);left>1e-6;left-=1/120.) {
        const float h=float(std::min(left,1/120.));const float hand=m_steady?3.4f:5.2f,damping=m_steady?.80f:.66f;
        m_orbitSpeed+=((wanted-m_orbit)*(hand*hand)-m_orbitSpeed*(2*damping*hand))*h;m_orbit+=m_orbitSpeed*h;
    }
    const V body=skier.pelvis*.75f+skier.head*.25f,along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0),behind=-V(along.x(),along.y()*.62f,0).normalized();
    // The way of the jumper bends at the landing in a moment; the plan turns with it more slowly.
    m_back=smooth?follow(m_back,behind,3.5,seconds).normalized():behind;const V back=m_back;
    const float drift=m_steady?0.f:1.f,around=(m_orbit.x()+3.5f*drift*wander(quint64(m_nature),62,frame.time*1.1))*.0174533f,height=(m_orbit.z()+2.5f*drift*wander(quint64(m_nature),63,frame.time*1.2))*.0174533f,distance=m_orbit.y()*further()/1.3f;
    V eye=body+(back*std::cos(around)+V(0,0,side())*std::sin(around))*(std::cos(height)*distance)+V(0,std::sin(height)*distance,0);
    // Between the masts and the hill, beside the inrun above its railing.
    const float most=eye.x()<-6?7.2f:std::max(7.2f,m_scene->halfWidth(std::max(0.f,eye.x()))+9.f);eye.setZ(std::clamp(eye.z(),-most,most));
    const V step=frame.phase==Phase::Waiting?V():along*float(frame.speed*seconds);
    m_eye=smooth?follow(m_eye+step,eye,m_steady?7:11,seconds):eye;
    // Looks a little ahead of the jumper, who therefore never stands quite in the middle.
    const float ahead=1.5f*std::max(0.f,std::cos(around))*float(std::min(1.,frame.speed/12));
    m_target=smooth?follow(m_target+step,body+along*ahead,m_steady?10:14,seconds):body+along*ahead;
    // Above the snow, with a free line of sight to the jumper.
    float lift=0;for(int i=1;i<=8;++i){const float part=i/8.f;const V p=m_target+(m_eye-m_target)*part;lift=std::max(lift,(clearance(p)+.25f+.75f*part-p.y())/part);}
    m_lift=smooth?follow(m_lift,lift,lift>m_lift?14:3,seconds):lift;
    View view;view.eye=m_eye+V(0,std::max(0.f,m_lift),0);view.eye.setY(std::max(view.eye.y(),clearance(view.eye)+.9f));view.target=m_target;
    // The machine leans towards where it accelerates, and the horizon leans with it.
    const V sight=(view.target-view.eye).normalized(),across=V::crossProduct(sight,V(0,1,0)).normalized();
    if(smooth && seconds>1e-5 && !m_steady) {
        const V pull=((wanted-m_orbit)*(5.2f*5.2f)-m_orbitSpeed*(2*.66f*5.2f))*.0174533f; // of the angles
        const V push=(back*-std::sin(around)+V(0,0,side())*std::cos(around))*(pull.x()*distance);
        const float lean=std::atan(std::clamp(V::dotProduct(push,across),-16.f,16.f)/9.81f)*.70f;m_bank=follow(m_bank,std::clamp(lean,-.36f,.36f),5,seconds);
    } else if(m_steady)m_bank=0;
    // The air shakes a small machine: a quick tremble of the picture, stronger at speed.
    const float shake=m_steady?0.f:float(.4+.6*std::min(1.,frame.speed/25));const double t=frame.time;
    view.eye+=V(.045f*wander(quint64(m_nature),64,t*4.3),.035f*wander(quint64(m_nature),65,t*5.1),.045f*wander(quint64(m_nature),66,t*3.7))*shake;
    const float roll=m_bank+.010f*shake*wander(quint64(m_nature),67,t*6.3);
    view.up=(V(0,1,0)*std::cos(roll)+across*std::sin(roll)).normalized();
    view.fieldOfView=float(62+10*std::min(1.,frame.speed/27)-8*ease(stop-1.5,stop+1.5,frame.time));
    return view;
}

View CameraDirector::free(const Frame &frame,const SkierTransforms &skier,double seconds,bool half)
{
    // Travels with the jumper. Only the direction and the distance belong to the viewer.
    // Half: its place is half-way between the jumper and a fixed point of the hill, so it also turns.
    View view;const bool smooth=m_started;
    const V body=skier.pelvis*.75f+skier.head*.25f,along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
    m_target=smooth?follow(m_target,body,16,seconds)+(frame.phase==Phase::Waiting?V():along*float(frame.speed*(1-std::exp(-16*seconds))/16)):body;
    const float azimuth=float(m_control.azimuth*.0174533),elevation=float(std::clamp(m_control.elevation,-25.,86.)*.0174533);
    const V direction(std::sin(azimuth)*std::cos(elevation),std::sin(elevation),side()*std::cos(azimuth)*std::cos(elevation));
    m_offset=smooth?follow(m_offset,direction,14,seconds).normalized():direction;
    V pivot=m_target;
    if(half) {
        const float at=std::min(float(m_control.along>=0?m_control.along*m_hill.xAt(m_hill.certificate().k):-m_control.along*m_hill.start().x()),float(m_hill.xEnd()-1.5));
        const V fixed(at,at<0?float(m_hill.inrun(m_hill.inrunLeftAt(at)).y())+1.2f:float(m_hill.landingY(at))+2.5f,0);pivot=(m_target+fixed)*.5f;
    }
    // Between the masts and the hill; beyond that the lens shows more instead of going into the trees.
    const float wanted=(half?15.f:10.5f)*further(),x=pivot.x()+m_offset.x()*wanted,free=x<-6?7.2f:std::max(7.2f,m_scene->halfWidth(std::max(0.f,x))+10.f);
    float distance=wanted;
    if(const float out=pivot.z()+m_offset.z()*distance;std::abs(out)>free)distance=std::max(4.f,(free-std::abs(pivot.z()))/std::max(.05f,std::abs(m_offset.z())));
    distance=std::min(distance,wanted);
    // Moved by the viewer: the camera and the point it looks at shift together.
    const V across=V::crossProduct(-m_offset,V(0,1,0)).normalized(),raised=V::crossProduct(across,-m_offset);
    const V wantedShift=across*float(m_control.right)+raised*float(m_control.up);m_shift=smooth?follow(m_shift,wantedShift,14,seconds):wantedShift;
    // Above the snow, with a free line of sight to the jumper.
    const V eye=pivot+m_shift+m_offset*distance;float lift=0;
    for(int i=1;i<=8;++i){const float part=i/8.f;const V at=m_target+(eye-m_target)*part;lift=std::max(lift,(clearance(at)+.25f+.65f*part-at.y())/part);}
    m_lift=smooth?follow(m_lift,lift,lift>m_lift?14:3,seconds):lift;
    m_eye=eye+V(0,std::max(0.f,m_lift),0);m_eye.setY(std::max(m_eye.y(),clearance(m_eye)+.6f));
    if(half) { // always turned towards the jumper; the lens follows the distance only half of the way
        const float farOff=std::max(1.5f,(m_target-m_eye).length());view.eye=m_eye;view.target=m_target;
        view.fieldOfView=std::clamp(float(2*std::atan(3.1f*1.3f*std::sqrt(m_further*farOff/30)/farOff)/.0174533),1.6f,70.f);return view;
    }
    view.eye=m_eye;view.target=m_target+m_shift;
    view.fieldOfView=wider(36,wanted/std::max(1.f,distance),85);
    return view;
}

View CameraDirector::stand(const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // Stays where the viewer has put it and only turns towards the jumper.
    View view;const bool smooth=m_started;const auto &c=m_hill.certificate();
    const double along=std::clamp(m_control.along,-1.05,2.2);
    const float x=std::min(float(along>=0?along*m_hill.xAt(c.k):-along*m_hill.start().x()),float(m_hill.xEnd()-1.5));
    V eye(x,0,side()*((x<0?float(c.b1)*.5f:m_scene->halfWidth(x))+float(std::clamp(m_control.aside,-25.,40.))));
    float ground=clearance(eye);if(x<0)ground=std::max(ground,float(m_hill.inrun(m_hill.inrunLeftAt(x)).y()));
    eye.setY(ground+float(std::clamp(m_control.rise,.8,60.)));
    m_eye=smooth?follow(m_eye,eye,11,seconds):eye;
    const V body=skier.pelvis*.7f+skier.head*.3f,ahead(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
    m_target=smooth?follow(m_target,body,24,seconds)+(frame.phase==Phase::Waiting?V():ahead*float(frame.speed*.8/24*(1-std::exp(-24*seconds)))):body;
    // The lens follows the distance only half of the way: coming closer still means growing bigger.
    const float farOff=std::max(1.5f,(m_target-m_eye).length()),size=6.2f*further()*std::sqrt(farOff/30);
    const float wanted=std::clamp(float(2*std::atan(size*.5/farOff)/.0174533),1.6f,70.f);
    m_fieldOfView=smooth?follow(m_fieldOfView,wanted,8,seconds):wanted;
    // The viewer can also look a little past the jumper: they keep their place in the picture.
    const V sight=(m_target-m_eye)/farOff,across=V::crossProduct(sight,V(0,1,0)).normalized(),raised=V::crossProduct(across,sight),wantedShift(float(m_control.turn),float(m_control.tilt),0);
    m_shift=smooth?follow(m_shift,wantedShift,12,seconds):wantedShift;const float half=std::tan(m_fieldOfView*.00872665f);
    view.eye=m_eye;view.target=m_target+(across*m_shift.x()+raised*m_shift.y())*half*farOff;view.fieldOfView=m_fieldOfView;return view;
}

View CameraDirector::below(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // On the outrun at the height of the people there, a little beside the middle: the landing hill
    // rises in front, the table and the inrun above it. It strolls slowly, comes closer to the
    // jumper on the way down the inrun and follows them after the landing.
    if(!m_started)m_stroll=0;
    if(!m_steady)m_stroll+=seconds;
    const float flat=float(m_hill.xU()),end=float(m_hill.xEnd()),turn=float(m_stroll*.075),x=flat+(end-flat)*(.60f-.10f*(1-std::cos(turn)));
    const float wide=std::min(13.f,m_scene->halfWidth(x)*.62f);
    View view;view.eye=V(x,0,side()*wide*(.47f+.25f*std::cos(turn*.8f)));view.eye.setY(clearance(view.eye)+1.75f+.9f*(1-std::cos(turn*.6f)));
    // From the snow in front of the camera up to the start house.
    const V top=V(float(m_hill.start().x()),float(m_hill.start().y())+7,0),nearest(flat-6,float(m_hill.landingY(flat-6)),0);
    const V up=(top-view.eye).normalized(),down=(nearest-view.eye).normalized();
    const float whole=float(std::acos(std::clamp(V::dotProduct(up,down),-1.f,1.f))/.0174533);
    const V middle=view.eye+(up*.53f+down*.47f).normalized()*(top-view.eye).length();
    const float going=frame.phase==Phase::Waiting?0.f:ease(animation.departure(),animation.takeoff()+CameraChoice::handover,frame.time)*.55f+.45f*ease(animation.landing()-.4,animation.landing()+1.2,frame.time);
    // Whoever zooms in wants to see the jumper, not the middle of the hill.
    const float closer=std::clamp((1-further())/.45f,0.f,1.f);
    view.target=middle+(skier.pelvis-middle)*std::max(going,closer);view.fieldOfView=wider(std::clamp(whole*1.32f,26.f,64.f),further()/1.3f*(1-.42f*going),80);
    m_eye=view.eye;m_target=view.target;return view;
}

View CameraDirector::wholeJump(WholeCamera camera,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds)
{
    switch(camera) {
    case WholeCamera::Judge:
        // The middle judge leans out of the window: the roof and the frame of the booth stay at the edges of the picture.
        return eyes(m_scene->towerCentre+V(.1f+2.45f*float(m_booth),-.50f-.42f*float(m_booth),m_judging?4.1f:2.85f),frame,skier,50,4.5f,seconds,40);
    case WholeCamera::StandsLeft:return eyes(m_stands[0],frame,skier,54,5.5f,seconds,40);
    case WholeCamera::StandsMiddle:return eyes(m_stands[1],frame,skier,50,5,seconds,34); // far away: the eyes fix on the jumper
    case WholeCamera::StandsRight:return eyes(m_stands[2],frame,skier,54,5.5f,seconds,40);
    case WholeCamera::Coach:
        // In the front corner of the platform, at the rail nearest the track: the post of the corner stays
        // beside the way down the hill.
        return eyes(m_scene->coaches+V(2.9f,1.70f,1.75f),frame,skier,54,6.5f,seconds,26);
    case WholeCamera::Next: {
        // The next jumper stands beside the track a few metres above the gate and waits for the turn.
        const double top=m_hill.inrunLeftAt(m_hill.start().x()),left=std::min(m_hill.gateLeft(animation.script().gate)+2.6,top-.6);
        const auto p=m_hill.inrun(left);
        return eyes(V(float(p.x()),float(p.y())+1.62f,-side()*(float(m_hill.certificate().b1)*.5f+.55f)),frame,skier,56,6,seconds,30);
    }
    case WholeCamera::Cable:return cable(animation,frame,skier,seconds);
    case WholeCamera::Ski:return onSki(frame,skier,seconds);
    case WholeCamera::Snow:return inSnow(animation,frame,skier,seconds);
    case WholeCamera::Face:return atFace(frame,skier,seconds);
    default:return below(animation,frame,skier,seconds);
    }
}

View CameraDirector::eyes(const V &eye,const Frame &frame,const SkierTransforms &skier,float lens,float rate,double seconds,float focus)
{
    // The head turns after the jumper a moment later, but a steady movement is followed without a mistake.
    const V body=skier.pelvis*.6f+skier.head*.4f,ahead(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
    m_target=m_started?follow(m_target,body,rate,seconds)+(frame.phase==Phase::Waiting?V():ahead*float(frame.speed/rate*(1-std::exp(-rate*seconds)))):body;
    const float farOff=std::max(1.f,(m_target-eye).length()),wanted=focus>0?std::clamp(float(2*std::atan(focus*.5f/farOff)/.0174533),12.f,lens):lens;
    m_fieldOfView=m_started?follow(m_fieldOfView,wanted,2.5,seconds):wanted;
    m_eye=eye;View view;view.eye=eye;view.target=m_target;view.fieldOfView=wider(m_fieldOfView,m_further,100);view.nearPlane=.08f;
    return view;
}

View CameraDirector::cable(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // Hangs on a rope over the landing hill, a little beside its middle. It waits above the knoll, sets
    // off when the jumper comes close and rides ahead of them down to the outrun, where it slows down.
    Q_UNUSED(animation)
    const float first=6,last=float(m_hill.xEnd())-14,flat=float(m_hill.xU());
    const auto softMax=[](float a,float b,float k){return .5f*(a+b+std::sqrt((a-b)*(a-b)+k*k));};
    // How far ahead it rides changes slowly with the speed.
    const float lead=14+.42f*float(frame.speed);m_lead=m_started?follow(m_lead,lead,1.5,seconds):lead;
    // The carriage is heavy: it does not follow the sudden changes of speed at the take-off and the landing.
    const float wanted=-softMax(-softMax(first,frame.position.x()+m_lead,16),-last,10);m_carriage=m_started?follow(m_carriage,wanted,4,seconds):wanted;
    const float x=m_carriage;
    const float above=7.5f+4.5f*(1-ease(flat-30,flat+10,x));
    float snow=clearance(V(x,0,0));
    if(m_rope.size()>1){const float at=std::clamp(x-m_ropeFrom,0.f,float(m_rope.size()-1)-.001f);const int i=int(at);snow=m_rope[i]+(m_rope[i+1]-m_rope[i])*(at-float(i));}
    Shot shot;shot.eye=V(x,snow+above,side()*3.5f);shot.target=skier.pelvis*.6f+skier.head*.4f;
    shot.size=5.2f;shot.eyeRate=60;shot.targetRate=12;shot.keepsAway=false;shot.widest=66;
    return operate(shot,frame,seconds);
}

View CameraDirector::onSki(const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // A small camera fastened near the tip of a ski looks back along it: the ski comes into the picture
    // from below, the jumper is above it and the hill rushes away behind.
    const BodyPoints b=pointsOf(skier);const int i=m_control.mirrored?1:0;
    const V along=(b.skiTip[i]-b.skiTail[i]).normalized(),binding=b.skiTail[i]+along*(Skeleton::skiLength-Skeleton::skiTip);
    V up=b.skiTop[i]-binding;up-=along*V::dotProduct(up,along);up=up.lengthSquared()>1e-6f?up.normalized():V(0,1,0);
    const V across=V::crossProduct(along,up),eye=b.skiTip[i]-along*.32f+up*.08f;
    // Turned towards the body and held by the ski: it follows the body only as fast as the mount gives way.
    const V body=skier.chest*.5f+skier.head*.3f+skier.pelvis*.2f;
    const V sight=((-along*std::cos(.40f)+up*std::sin(.40f))*.4f+(body-eye).normalized()*.6f).normalized();
    const V local(V::dotProduct(sight,along),V::dotProduct(sight,up),V::dotProduct(sight,across));
    m_mount=m_started?follow(m_mount,local,9,seconds):local;
    const V aim=(along*m_mount.x()+up*m_mount.y()+across*m_mount.z()).normalized();
    // The ski chatters on the snow; in the air only the wind shakes it.
    const float chatter=m_steady?0.f:float(std::min(1.,frame.speed/25))*(frame.phase==Phase::Flight?.25f:1.f);
    const quint64 seed=quint64(m_nature)+71;
    View view;view.eye=eye;view.target=eye+aim*3+(up*wander(seed,1,frame.time*23)+across*wander(seed,2,frame.time*19))*(.022f*chatter);
    view.up=m_steady?V(0,1,0):(up*.8f+V(0,1,0)*.2f).normalized();view.fieldOfView=wider(66,m_further,100);view.nearPlane=.03f;
    m_eye=view.eye;m_target=view.target;return view;
}

View CameraDirector::inSnow(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // Buried beside the landing line at the K point, the lens a hand above the snow. The jumper comes
    // down out of the sky towards it, lands nearby and slides away. Its head turns only so fast, and
    // the lens shows a distant jumper bigger. The knoll hides the inrun, so before the take-off it
    // waits for the place in the sky where the jumper comes out over it.
    const float x=float(m_hill.xAt(m_hill.certificate().k));V eye(x,0,side()*3.4f);eye.setY(clearance(eye)+.14f);
    const double appear=animation.takeoff()+.9;const V out=animation.at(appear).position+V(0,.9f,0);
    const V body=out+(skier.pelvis*.6f+skier.head*.4f-out)*ease(animation.takeoff()+.3,appear,frame.time),want=(body-eye).normalized();
    const float farOff=(body-eye).length(),lens=std::clamp(float(2*std::atan(5/std::max(.1f,farOff))/.0174533),14.f,72.f);
    if(!m_started){m_mount=want;m_fieldOfView=lens;}
    else {
        if(const float apart=std::acos(std::clamp(V::dotProduct(m_mount,want),-1.f,1.f));apart>1e-4f && std::sin(apart)>1e-3f) {
            const float f=std::min(apart*float(1-std::exp(-7*seconds)),float(2.6*seconds))/apart;
            m_mount=((m_mount*std::sin((1-f)*apart)+want*std::sin(f*apart))/std::sin(apart)).normalized();
        }
        m_fieldOfView=follow(m_fieldOfView,lens,3,seconds);
    }
    View view;view.eye=eye;view.target=eye+m_mount*4;view.fieldOfView=wider(m_fieldOfView,m_further,100);view.nearPlane=.05f;
    m_eye=view.eye;m_target=view.target;return view;
}

View CameraDirector::atFace(const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // On a short boom in front of the helmet, looking back at the jumper: goggles, helmet and chest fill
    // the picture and the hill rushes away behind. The boom gives way a little, so quick turns of the
    // head reach the picture softened.
    const V front=skier.gaze.normalized();V up=skier.up-front*V::dotProduct(skier.up,front);up=up.lengthSquared()>1e-6f?up.normalized():V(0,1,0);
    if(!m_started){m_mount=front;m_mountUp=up;}else{m_mount=follow(m_mount,front,11,seconds).normalized();m_mountUp=follow(m_mountUp,up,11,seconds).normalized();}
    const V eye=skier.head+m_mount*.66f+m_mountUp*.10f,face=skier.head*.62f+skier.chest*.38f;
    const quint64 seed=quint64(m_nature)+73;const float shake=m_steady?0.f:float(std::min(1.,frame.speed/25))*(frame.phase==Phase::Flight?.6f:1.f);
    View view;view.eye=eye+(m_mountUp*wander(seed,1,frame.time*7)+V::crossProduct(m_mount,m_mountUp)*wander(seed,2,frame.time*6))*(.012f*shake);
    view.target=face;view.up=m_steady?V(0,1,0):(m_mountUp*.7f+V(0,1,0)*.3f).normalized();view.fieldOfView=wider(58,m_further,100);view.nearPlane=.04f;
    m_eye=view.eye;m_target=view.target;return view;
}

View CameraDirector::firstPerson(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds)
{
    View view;view.firstPerson=true;view.nearPlane=.055f;
    const V along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
    // The eyes look where the jumper is going, but the skis stay in the lower part of the picture.
    const bool air=frame.phase==Phase::Flight;
    V gaze=(skier.gaze.normalized()*.35f+along*.65f).normalized();
    const V right=V::crossProduct(gaze,V(0,1,0)).normalized();
    const float lying=float(ease(animation.takeoff()+.05,animation.takeoff()+.75,frame.time)*(1-ease(animation.landing()-.55,animation.landing()+.05,frame.time)));
    const float down=.16f+.17f*lying+.20f*float(ease(animation.landing(),animation.landing()+.5,frame.time));
    gaze=(gaze*std::cos(down)+V::crossProduct(right,gaze)*-std::sin(down)).normalized();
    const V up=(skier.up.normalized()*.45f+V(0,1,0)*.55f).normalized();
    // In the air the body lies over the skis and hides them, so the camera moves from the
    // goggles to the back of the helmet: the V of the skis stays in the picture.
    const V ahead=V(along.x(),0,along.z()).normalized();
    const V eye=skier.head+skier.gaze.normalized()*.06f*(1-lying)+skier.up.normalized()*.015f*(1-lying)-ahead*.40f*lying+V(0,.20f*lying,0);
    const bool smooth=m_started;
    m_target=smooth?follow(m_target,gaze,14,seconds):gaze;m_up=smooth?follow(m_up,up,12,seconds):up;
    const float rattle=float(std::min(1.,frame.speed/26)*(air?.35+.9*frame.turbulence:frame.phase==Phase::Inrun?.75:1.15));
    const double t=frame.time;
    view.eye=eye+V(0,.0035f*float(std::sin(t*61)+.6*std::sin(t*97+1)),.0025f*float(std::sin(t*53+2)))*rattle;
    view.target=view.eye+m_target+V(0,.0022f*float(std::sin(t*47)+.7*std::sin(t*83)),.0016f*float(std::sin(t*39+.6)))*rattle;
    view.skisOnly=lying>.01f;view.up=m_up;view.fieldOfView=wider(float(64+6*std::min(1.,frame.speed/27)+14*lying),further(),100);
    m_eye=view.eye;
    return view;
}

}
