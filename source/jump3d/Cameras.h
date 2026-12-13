#pragma once
#include "HillGeometry.h"
#include "JumpAnimation.h"
#include "Renderer.h"

namespace Jump3D {

// Broadcast: the main camera of a television transmission. Closeups: shots from nearby.
// Free: travels beside the jumper, the viewer turns it around.
enum class CameraKind {Broadcast,Closeups,Chase,FirstPerson,Free};

// What the viewer changed in one camera.
struct CameraControl {
    double zoom=1;          // 1: usual distance, 2: twice as far
    bool mirrored=false;    // from the judges' side of the hill
    double azimuth=24;      // free camera: degrees from the view straight from the side towards the front
    double elevation=9;     // free camera: degrees above the horizontal
};

// Turns the moving jumper into a view. Smoothed like an operator's hand, so it keeps state.
class CameraDirector {
public:
    void setScene(const HillScene *scene,const HillGeometry &hill);
    void restart() {m_started=false;}
    View overview(double seconds,double zoom=1) const;
    View update(CameraKind kind,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds,const CameraControl &control=CameraControl());
private:
    struct Shot {int position=0;QVector3D eye,target;float size=3;}; // size: height of the picture at the jumper, metres
    Shot broadcast(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot closeups(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    View operate(const Shot &shot,const Frame &frame,double seconds);
    View chase(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View firstPerson(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View free(const Frame &frame,const SkierTransforms &skier,double seconds);
    float clearance(const QVector3D &at) const; // height of the snow or the inrun under a camera
    float side() const {return m_control.mirrored?-1.f:1.f;}
    float further() const; // how much more than the original framing the picture shows
    QVector3D tower(const HillGeometry &hill,float side) const;
    const HillScene *m_scene=nullptr;
    HillGeometry m_hill;
    CameraKind m_kind=CameraKind::Broadcast;
    bool m_started=false;
    int m_position=-1;
    double m_time=0;
    QVector3D m_eye,m_target,m_up{0,1,0},m_tower,m_mirroredTower,m_offset;
    float m_fieldOfView=30,m_lift=0,m_further=1;
    CameraControl m_control;
};

}
