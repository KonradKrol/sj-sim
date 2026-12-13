#pragma once
#include "HillGeometry.h"
#include "JumpAnimation.h"
#include "Renderer.h"

namespace Jump3D {

// What shows the flight and everything after it.
// Tower: next to the judges. Slope: lower and from the side. Front: from the outrun, facing the jumper.
// Closeups: shots from nearby. Free: travels beside the jumper. Stand: stays in one place and turns.
enum class CameraKind {Tower,Slope,Front,Closeups,Chase,FirstPerson,Free,Stand};
// What shows the inrun, until a moment after the take-off. Gate: from the gate, then beside the
// edge of the table. Table: from below the table. Rail: rides beside the jumper. Same: the flight camera.
enum class InrunCamera {Gate,Table,Rail,Free,Stand,Same};

// What the viewer changed in one camera.
struct CameraControl {
    double zoom=1;          // 1: usual distance, 2: twice as far
    bool mirrored=false;    // from the other side of the hill
    // Travelling free camera.
    double azimuth=24;      // degrees from the view straight from the side towards the front
    double elevation=9;     // degrees above the horizontal
    // Standing free camera.
    double along=.62;       // 0: table, 1: K point, -1: top of the inrun
    double rise=3.5;        // metres above the snow or the track
    double aside=6;         // metres beside the edge of the hill
};

struct CameraChoice {
    CameraKind flight=CameraKind::Tower;
    InrunCamera inrun=InrunCamera::Gate;
    CameraControl flightControl,inrunControl;
    static constexpr double handover=.7; // seconds after the take-off
    // Whether the inrun camera is on the air at this moment of a jump.
    bool showsInrun(const JumpAnimation &animation,double time) const {return inrun!=InrunCamera::Same && time<animation.takeoff()+handover;}
};

// Turns the moving jumper into a view. Smoothed like an operator's hand, so it keeps state.
class CameraDirector {
public:
    void setScene(const HillScene *scene,const HillGeometry &hill);
    void restart() {m_started=false;}
    View overview(double seconds,double zoom=1) const;
    View update(const CameraChoice &choice,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds);
private:
    // size: height of the picture at the jumper in metres; rates: how quickly the operator follows.
    struct Shot {int position=0;QVector3D eye,target;float size=3,eyeRate=7,targetRate=16;bool keepsAway=true;float widest=72;};
    Shot gate(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot table(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot rail(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot broadcast(CameraKind kind,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot closeups(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    View operate(const Shot &shot,const Frame &frame,double seconds);
    View chase(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View firstPerson(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View free(const Frame &frame,const SkierTransforms &skier,double seconds);
    View stand(const Frame &frame,const SkierTransforms &skier,double seconds);
    void prepare(const JumpAnimation &animation);
    QVector3D beside(float x) const;            // low place beside the landing hill
    float clearance(const QVector3D &at) const; // height of the snow or the inrun under a camera
    // Lowest place above the ground from which the flight can be seen from the given distance on.
    QVector3D lookout(const JumpAnimation &animation,QVector3D place,float lowest,float highest,float from) const;
    float side() const {return m_control.mirrored?-1.f:1.f;}
    float further() const; // how much more than the original framing the picture shows
    const HillScene *m_scene=nullptr;
    HillGeometry m_hill;
    int m_kind=-1;
    bool m_started=false,m_prepared=false;
    int m_position=-1;
    double m_time=0;
    QVector3D m_tower[2],m_front[2]; // places of the fixed cameras, [1]: mirrored
    QVector3D m_eye,m_target,m_up{0,1,0},m_offset;
    float m_fieldOfView=30,m_lift=0,m_further=1;
    CameraControl m_control;
};

}
