#include "Cameras.h"
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
using V=QVector3D;
float ease(double a,double b,double x) {x=std::clamp((x-a)/(b-a),0.,1.);return float(x*x*(3-2*x));}
// The same picture showing more of the surroundings.
float wider(float degrees,float times,float most) {return std::min(most,float(2*std::atan(std::tan(degrees*.00872665)*times)/.0174533));}
template<class T> T follow(const T &from,const T &to,double rate,double seconds) {return from+(to-from)*float(1-std::exp(-rate*seconds));}
}

View CameraDirector::overview(double seconds,double zoom) const
{
    // Slow crane over the outrun before anyone jumps: the full stands below, the whole hill behind.
    View view;const double turn=seconds*.045;const float x=float(m_hill.xU()),outrun=float(m_hill.xEnd())-x;
    view.eye=V(x+outrun*.80f+float(5*std::cos(turn)),float(m_hill.yU())+6.5f+float(2*std::sin(turn*1.3)),float(std::min(9.f,m_scene->halfWidth(x)*.7f)*std::cos(turn*.8+.5)));
    view.eye.setY(std::max(view.eye.y(),clearance(view.eye)+3));
    view.target=V(x*.40f,float(m_hill.landingY(x*.40f))+6,0);view.fieldOfView=wider(50,float(zoom),95);return view;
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

void CameraDirector::prepare(const JumpAnimation &animation)
{
    const auto &c=m_hill.certificate();const float k=float(m_hill.xAt(c.k));
    for(int i=0;i<2;++i) {
        // TV 1: the platform beside the judges' tower, at the height of their windows or lower.
        const float judges=i?1.f:-1.f,at=std::clamp(float(c.d),.46f*k,.74f*k);
        const float aside=std::min(std::max(float(c.q)-2,m_scene->halfWidth(at)+4),m_scene->halfWidth(at)+14);
        m_tower[i]=lookout(animation,V(at,0,judges*aside),5.f,std::max(9.f,.12f*k),8);
        // TV 3: at the end of the outrun, with a long lens straight into the face of the jumper.
        const V rest=animation.at(animation.standstill()).position;const float end=std::min(rest.x()+11.f,float(m_hill.xEnd()-1.5));
        m_front[i]=lookout(animation,V(end,0,-judges*3.4f),1.9f,7.f,.12f*k);
        // TV 2: beside the lower part of the landing hill. The jumper flies towards it and lands
        // right in front of it, so the angle goes from the front quarter to the pure side.
        m_slope[i]=lookout(animation,beside(.86f*k,-judges),5.f,std::max(8.5f,.10f*k),.05f*k);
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
    const bool inrun=choice.showsInrun(animation,frame.time);const auto &control=inrun?choice.inrunControl:choice.flightControl;
    const int kind=inrun?100+int(choice.inrun):int(choice.flight);
    const bool jumpInTime=frame.time<m_time-1e-6 || frame.time>m_time+.5;
    if(!m_prepared || (!m_started && m_position<0))prepare(animation);
    const bool cut=!m_started || kind!=m_kind || jumpInTime || control.mirrored!=m_control.mirrored;
    if(cut){m_started=false;m_position=-1;}
    m_kind=kind;m_control=control;m_further=cut?float(control.zoom):follow(m_further,float(control.zoom),9,seconds);
    View view;
    if(inrun)switch(choice.inrun) {
        case InrunCamera::Gate:view=operate(gate(animation,frame,skier),frame,seconds);break;
        case InrunCamera::Table:view=operate(table(animation,frame,skier),frame,seconds);break;
        case InrunCamera::Rail:view=operate(rail(animation,frame,skier),frame,seconds);break;
        case InrunCamera::Free:view=free(frame,skier,seconds);break;
        case InrunCamera::Half:view=free(frame,skier,seconds,true);break;
        default:view=stand(frame,skier,seconds);break;
    } else switch(choice.flight) {
        case CameraKind::Closeups:view=operate(closeups(animation,frame,skier),frame,seconds);break;
        case CameraKind::Chase:view=chase(animation,frame,skier,seconds);break;
        case CameraKind::FirstPerson:view=firstPerson(animation,frame,skier,seconds);break;
        case CameraKind::Free:view=free(frame,skier,seconds);break;
        case CameraKind::Half:view=free(frame,skier,seconds,true);break;
        case CameraKind::Stand:view=stand(frame,skier,seconds);break;
        default:view=operate(broadcast(choice.flight,animation,frame,skier),frame,seconds);break;
    }
    view.cut=view.cut || cut;
    if(aspect<1.6)view.fieldOfView=float(2*std::atan(std::tan(view.fieldOfView*.00872665)*std::min(1.35,1.6/std::max(.6,aspect)))/.0174533);
    m_started=true;m_time=frame.time;
    return view;
}

View CameraDirector::portrait(const CameraChoice &choice,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds,double waited)
{
    const bool farOff=choice.inrun==InrunCamera::Table || (choice.inrun==InrunCamera::Same && choice.flight!=CameraKind::Free && choice.flight!=CameraKind::Half && choice.flight!=CameraKind::FirstPerson);
    if(!farOff)return update(choice,animation,frame,skier,aspect,seconds);
    const auto &control=choice.inrun==InrunCamera::Same?choice.flightControl:choice.inrunControl;constexpr int kind=199;
    const bool cut=!m_started || m_kind!=kind || control.mirrored!=m_control.mirrored;if(cut){m_started=false;m_position=-1;}
    m_kind=kind;m_control=control;m_further=cut?float(control.zoom):follow(m_further,float(control.zoom),9,seconds);
    // In front of the beam, beside the track; comes a little closer and drifts around the athlete.
    const float closeness=float(1-std::exp(-waited/7)),turn=float(.10*std::sin(waited*.16));
    const double start=m_hill.gateLeft(animation.script().gate),at=start-(4.9-1.0*closeness);const auto p=m_hill.inrun(at);const float a=float(m_hill.inrunAngle(at));
    Shot shot;shot.keepsAway=false;shot.target=skier.pelvis*.45f+skier.head*.55f;shot.size=2.15f-.35f*closeness;shot.targetRate=6;shot.widest=60;
    shot.eye=V(float(p.x())+std::sin(a)*1.45f,float(p.y())+std::cos(a)*1.45f,side()*(float(m_hill.certificate().b1)*.5f+1.05f+4.f*turn));
    View view=operate(shot,frame,seconds);view.cut=view.cut || cut;m_started=true;m_time=frame.time;
    if(aspect<1.6)view.fieldOfView=float(2*std::atan(std::tan(view.fieldOfView*.00872665)*std::min(1.35,1.6/std::max(.6,aspect)))/.0174533);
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
    // One camera a little beyond the edge, beside the knoll: from the far figure on the beam to
    // the push seen from nearby, almost from the side.
    const V body=skier.pelvis*.65f+skier.head*.35f;Shot shot;shot.target=body;shot.keepsAway=false;
    const float x=4.2f;shot.eye=V(x,0,side()*std::max(4.6f,m_scene->halfWidth(x)-.1f)); // inside the flags beside the table
    shot.eye.setY(std::max(clearance(shot.eye)+1.6f,.75f));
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
        shot.eye=m_tower[other];shot.target=body+V(0,-1.1f*(1-flight)-.2f,0);shot.size=8.f-2.2f*flight+2.8f*slid;
    } else {
        shot.eye=m_slope[other];shot.targetRate=20;
        shot.target=body+V(0,-.30f,0);shot.size=6.6f-1.5f*flight+2.2f*slid;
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
        eye=V(along+9.f*flight,0,side()*(half+10.5f-.8f*flight));
        eye.setY(std::max(clearance(eye)+3.4f+1.4f*std::sin(flight*3.1416f)-1.2f*flight,3.2f-7.f*flight)); // never below the edge of the table
        target=body+V(1.1f*(1-flight),.1f,0);size=5.4f-1.0f*std::sin(std::min(1.f,flight)*3.1416f);break;
    }
    case 3: {
        // Below the landing point, beside the hill: the jumper comes down towards the camera.
        const float at=std::min(float(m_hill.xAt(animation.script().distance))+12.5f,float(m_hill.xEnd()-8));
        eye=V(at,0,side()*(m_scene->halfWidth(at)+.9f));eye.setY(clearance(eye)+2.5f);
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
    // A hand on the camera: barely visible, slow.
    const double t=frame.time;const float farOff=(m_target-m_eye).length();
    const V shake(0,float(.0011*std::sin(t*2.7)+.0007*std::sin(t*6.1+1)),float(.0011*std::sin(t*2.1+2)));
    const float wanted=float(2*std::atan(size*.5/std::max(1.f,farOff))/.0174533);
    m_fieldOfView=smooth?follow(m_fieldOfView,std::min(wanted,shot.widest),shot.keepsAway?5:9,seconds):std::min(wanted,shot.widest);
    view.eye=m_eye;view.target=m_target+shake*farOff;view.fieldOfView=std::clamp(m_fieldOfView,1.6f,shot.widest);view.cut=cut;
    return view;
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
