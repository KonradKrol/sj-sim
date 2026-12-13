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
    // Slow crane over the valley before anyone jumps.
    View view;const double turn=seconds*.045;const float x=float(m_hill.xU());
    view.eye=V(x+float(34+8*std::cos(turn)),float(m_hill.yU())+11+float(3*std::sin(turn*1.3)),float(13*std::cos(turn*.8+.5)));
    view.eye.setY(std::max(view.eye.y(),clearance(view.eye)+3));
    view.target=V(x*.40f,float(m_hill.landingY(x*.40f))+6,0);view.fieldOfView=wider(50,float(zoom),95);return view;
}

void CameraDirector::setScene(const HillScene *scene,const HillGeometry &hill)
{
    m_scene=scene;m_hill=hill;m_started=false;m_tower=tower(hill,1);m_mirroredTower=tower(hill,-1);
}

float CameraDirector::further() const {return m_further*1.3f;}

V CameraDirector::tower(const HillGeometry &hill,float side) const
{
    // The main camera of the transmission stands on a tower beside the landing area, usually opposite
    // the judges, and closer to the hill than the masts. It is as high as it takes to see the whole
    // flight, from the table over the knoll to the landing, on any shape of a hill.
    const float x=float(hill.xAt(hill.certificate().k))*.68f;V place(x,0,side*(m_scene->halfWidth(x)+9));
    const float base=clearance(place)+5,last=float(hill.xAt(hill.certificate().hs));
    const auto seesAll=[&] {
        for(float at=-3;at<last;at+=4) {
            const V aim(at,float(at<0?hill.inrun(hill.inrunLeftAt(at)).y():hill.landingY(at))+1.5f,0);const float far=(place-aim).length();
            for(float part=3;part<far-1;part+=2.5f){const V p=aim+(place-aim)*(part/far);if(p.y()-clearance(p)<.35f)return false;}
        }
        return true;
    };
    float height=0;while(height<.4f*float(hill.certificate().k) && (place.setY(base+height),!seesAll()))height+=1;
    return place;
}

float CameraDirector::clearance(const V &at) const
{
    const float x=at.x();float ground=m_scene?m_scene->height(x,at.z()):-1000;
    if(x>=0 && x<m_hill.xEnd())ground=std::max(ground,float(m_hill.landingY(x)));
    if(x<0 && std::abs(at.z())<3 && x>m_hill.start().x()-4)ground=std::max(ground,float(m_hill.inrun(m_hill.inrunLeftAt(x)).y()));
    return ground;
}

View CameraDirector::update(CameraKind kind,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds,const CameraControl &control)
{
    const bool jumpInTime=frame.time<m_time-1e-6 || frame.time>m_time+.5;
    const bool cut=!m_started || kind!=m_kind || jumpInTime || control.mirrored!=m_control.mirrored;
    if(cut){m_started=false;m_position=-1;}
    m_kind=kind;m_control=control;m_further=cut?float(control.zoom):follow(m_further,float(control.zoom),9,seconds);
    View view=kind==CameraKind::Broadcast?operate(broadcast(animation,frame,skier),frame,seconds):kind==CameraKind::Closeups?operate(closeups(animation,frame,skier),frame,seconds):kind==CameraKind::Chase?chase(animation,frame,skier,seconds):kind==CameraKind::Free?free(frame,skier,seconds):firstPerson(animation,frame,skier,seconds);
    view.cut=view.cut || cut;
    if(aspect<1.6)view.fieldOfView=float(2*std::atan(std::tan(view.fieldOfView*.00872665)*std::min(1.35,1.6/std::max(.6,aspect)))/.0174533);
    m_started=true;m_time=frame.time;
    return view;
}

CameraDirector::Shot CameraDirector::broadcast(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const
{
    // Three positions like in a real transmission: the inrun, one long shot from a tower beside
    // the landing area with the whole flight, and the outrun.
    const V body=skier.pelvis*.7f+skier.head*.3f;const double land=animation.landing(),takeoff=animation.takeoff(),stop=animation.standstill();
    const float flight=ease(takeoff,land,frame.time);Shot shot;
    shot.position=frame.time<takeoff-.13?0:frame.time<std::min(land+2.4,stop-1.5)?1:2;
    switch(shot.position) {
    case 0: {
        const float x=float(std::min(15.,.12*m_hill.certificate().k));shot.eye=V(x,0,side()*(m_scene->halfWidth(x)+2.f));shot.eye.setY(std::max(clearance(shot.eye)+3.f,4.5f));
        shot.target=body;shot.size=7.5f;break;
    }
    case 1:
        shot.eye=m_control.mirrored?m_mirroredTower:m_tower;shot.target=body+V(0,-1.6f*(1-flight)-.4f,0);
        shot.size=12.5f-2.5f*flight+4.5f*ease(land+.3,land+2.4,frame.time);break;
    default: {
        const V rest=animation.at(stop).position;
        shot.eye=V(std::min(rest.x()+14.f,float(m_hill.xEnd()-1.5)),0,rest.z()+side()*3.6f);shot.eye.setY(clearance(shot.eye)+1.7f);
        shot.size=10.f-4.8f*ease(land+2.4,stop+.6,frame.time);shot.target=body+V(0,.35f,0);
    }}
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
    return {position,eye,target,size};
}

View CameraDirector::operate(const Shot &shot,const Frame &frame,double seconds)
{
    View view;V eye=shot.eye;const V &target=shot.target;const int position=shot.position;const float size=shot.size*further();
    // A camera standing close steps back instead of becoming a wide-angle lens.
    if(const float away=(eye-target).length(),needed=std::min(14.f,size*1.1f);away<needed)eye=target+(eye-target)*(needed/std::max(.1f,away));
    const bool cut=position!=m_position;m_position=position;
    const bool smooth=!cut && m_started;
    m_eye=smooth?follow(m_eye,eye,position==0?3.:7.,seconds):eye;
    m_target=smooth?follow(m_target,target,16,seconds)+(frame.phase==Phase::Waiting?V():V(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0)*float(frame.speed*.045*(1-std::exp(-16*seconds)))):target;
    m_eye.setY(std::max(m_eye.y(),clearance(m_eye)+.7f));
    // A hand on the camera: barely visible, slow.
    const double t=frame.time;const float far=(m_target-m_eye).length();
    const V shake(0,float(.0011*std::sin(t*2.7)+.0007*std::sin(t*6.1+1)),float(.0011*std::sin(t*2.1+2)));
    const float wanted=float(2*std::atan(size*.5/std::max(1.f,far))/.0174533);
    m_fieldOfView=smooth?follow(m_fieldOfView,wanted,5,seconds):wanted;
    view.eye=m_eye;view.target=m_target+shake*far;view.fieldOfView=std::clamp(m_fieldOfView,1.6f,72.f);view.cut=cut;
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

View CameraDirector::free(const Frame &frame,const SkierTransforms &skier,double seconds)
{
    // Travels with the jumper. Only the direction and the distance belong to the viewer.
    View view;const bool smooth=m_started;
    const V body=skier.pelvis*.75f+skier.head*.25f,along(std::cos(frame.pathAngle),-std::sin(frame.pathAngle),0);
    m_target=smooth?follow(m_target,body,16,seconds)+(frame.phase==Phase::Waiting?V():along*float(frame.speed*(1-std::exp(-16*seconds))/16)):body;
    const float azimuth=float(m_control.azimuth*.0174533),elevation=float(std::clamp(m_control.elevation,-25.,86.)*.0174533);
    const V direction(std::sin(azimuth)*std::cos(elevation),std::sin(elevation),side()*std::cos(azimuth)*std::cos(elevation));
    m_offset=smooth?follow(m_offset,direction,14,seconds).normalized():direction;
    // Between the masts and the hill; beyond that the lens shows more instead of going into the trees.
    const float wanted=10.5f*further(),x=m_target.x()+m_offset.x()*wanted,free=x<-6?7.2f:std::max(7.2f,m_scene->halfWidth(std::max(0.f,x))+10.f);
    float distance=wanted;
    if(const float out=m_target.z()+m_offset.z()*distance;std::abs(out)>free)distance=std::max(4.f,(free-std::abs(m_target.z()))/std::max(.05f,std::abs(m_offset.z())));
    distance=std::min(distance,wanted);
    // Above the snow, with a free line of sight to the jumper.
    const V eye=m_target+m_offset*distance;float lift=0;
    for(int i=1;i<=8;++i){const float part=i/8.f;const V at=m_target+(eye-m_target)*part;lift=std::max(lift,(clearance(at)+.25f+.65f*part-at.y())/part);}
    m_lift=smooth?follow(m_lift,lift,lift>m_lift?14:3,seconds):lift;
    m_eye=eye+V(0,std::max(0.f,m_lift),0);m_eye.setY(std::max(m_eye.y(),clearance(m_eye)+.6f));
    view.eye=m_eye;view.target=m_target;
    view.fieldOfView=wider(36,wanted/std::max(1.f,distance),85);
    return view;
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
