#pragma once
#include "HillGeometry.h"
#include "JumpAnimation.h"
#include "Renderer.h"

namespace Jump3D {

// Broadcast: the main camera of a television transmission. Closeups: shots from nearby.
enum class CameraKind {Broadcast,Closeups,Chase,FirstPerson};

// Turns the moving jumper into a view. Smoothed like an operator's hand, so it keeps state.
class CameraDirector {
public:
    void setScene(const HillScene *scene,const HillGeometry &hill);
    void restart() {m_started=false;}
    View overview(double seconds) const;
    View update(CameraKind kind,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds);
private:
    struct Shot {int position=0;QVector3D eye,target;float size=3;}; // size: height of the picture at the jumper, metres
    Shot broadcast(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot closeups(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    View operate(const Shot &shot,const Frame &frame,double seconds);
    View chase(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View firstPerson(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    float clearance(const QVector3D &at) const; // height of the snow or the inrun under a camera
    const HillScene *m_scene=nullptr;
    HillGeometry m_hill;
    CameraKind m_kind=CameraKind::Broadcast;
    bool m_started=false;
    int m_position=-1;
    double m_time=0;
    QVector3D m_eye,m_target,m_up{0,1,0},m_tower;
    float m_fieldOfView=30;
};

}
