#pragma once
#include "HillGeometry.h"
#include "JumpAnimation.h"
#include "JumperSound.h"
#include "Renderer.h"
#include <QVector2D>

namespace Jump3D {

// What shows the flight and everything after it.
// Tower: next to the judges. Slope: from the side, low beside the landing area. Front: from the outrun, facing the jumper.
// Closeups: shots from nearby. Free: travels beside the jumper. Stand: stays in one place and turns.
// Half: goes half of the way with the jumper and turns for the rest.
// Drone: flies one of ten plans around the jumper, a different one from jump to jump.
enum class CameraKind {Tower,Slope,Front,Closeups,Chase,FirstPerson,Free,Stand,Half,Drone};
// What shows the inrun, until a moment after the take-off. Gate: from the gate, then beside the
// edge of the table. Table: from below the table. Rail: rides beside the jumper. Same: the flight camera.
// Below: the whole hill from the outrun, as a spectator sees it before the jump.
enum class InrunCamera {Gate,Table,Rail,Free,Stand,Same,Half,Below};

// What the viewer changed in one camera.
struct CameraControl {
    double zoom=1;          // 1: usual distance, 2: twice as far
    bool mirrored=false;    // from the other side of the hill
    // Travelling free camera.
    double azimuth=24;      // degrees from the view straight from the side towards the front
    double elevation=9;     // degrees above the horizontal
    double right=0,up=0;    // metres by which the camera is shifted, seen in its picture
    // Standing free camera.
    double along=.62;       // 0: table, 1: K point, -1: top of the inrun
    double rise=3.5;        // metres above the snow or the track
    double aside=6;         // metres beside the edge of the hill, negative: above it
    double turn=0,tilt=0;   // looks past the jumper to the right and up, in halves of the picture's height
    // Every camera with a place of its own: degrees around the jumper, to the right and up. The eyes
    // of the jumper turn on the spot.
    double around=0,over=0;
};

struct CameraChoice {
    CameraKind flight=CameraKind::Tower;
    InrunCamera inrun=InrunCamera::Gate;
    CameraControl flightControl,inrunControl;
    bool steady=false;      // without the movements of an operator, for people who prefer less motion
    static constexpr double handover=.7; // seconds after the take-off
    // Whether the inrun camera is on the air at this moment of a jump.
    bool showsInrun(const JumpAnimation &animation,double time) const {return inrun!=InrunCamera::Same && time<animation.takeoff()+handover;}
};

// Turns the moving jumper into a view. Smoothed like an operator's hand, so it keeps state.
class CameraDirector {
public:
    void setScene(const HillScene *scene,const HillGeometry &hill);
    void restart() {m_started=false;m_fresh=true;m_earDistance=-1;}
    static constexpr int droneRoutes=10;
    static int droneRoute(quint64 seed); // which plan the drone flies for this jump
    View overview(double seconds,const CameraControl &control={}) const;
    // The athlete on the beam before the jump. Cameras that stand far away hand over to a closer one.
    View portrait(const CameraChoice &choice,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds,double waited);
    // What the microphone of the camera hears of the jumper. Called once for every picture.
    Ear ear(const View &view,const SkierTransforms &skier,double seconds);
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
    View drone(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View firstPerson(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View free(const Frame &frame,const SkierTransforms &skier,double seconds,bool half=false);
    View stand(const Frame &frame,const SkierTransforms &skier,double seconds);
    View below(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    void prepare(const JumpAnimation &animation);
    // The person behind the camera: reacts late, corrects the framing, breathes, feels the landing nearby.
    // carried: 0 on a tripod, 1 on the shoulder. grip: how much of it can be seen.
    void human(View &view,const JumpAnimation &animation,const Frame &frame,float carried,float grip,bool still,double seconds);
    // What the camera shows, seen from another side: the viewer turns it around the jumper.
    // Eyes and a view of the whole hill turn on the spot.
    void orbit(View &view,const QVector3D &body,bool onSpot,double seconds);
    float orbited(View &view,const QVector3D &body,bool onSpot,float around,float over) const; // returns how much higher it has to stand
    void zoom(float wanted,float quickness,double seconds);
    QVector3D beside(float x,float across) const; // place beside the landing hill, across: -1 judges, +1 the other side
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
    QVector3D m_tower[2],m_slope[2],m_front[2]; // places of the fixed cameras, [1]: mirrored
    QVector3D m_eye,m_target,m_up{0,1,0},m_offset,m_shift;
    float m_fieldOfView=30,m_lift=0,m_further=1;
    CameraControl m_control;
    bool m_steady=false,m_fresh=true;float m_zoomSpeed=0,m_nature=0;double m_clock=0;QVector3D m_sight;QVector2D m_pace,m_slip,m_slipSpeed; // of the operator, in heights of the picture
    double m_stroll=0; // seconds of the view from below
    float m_around=0,m_over=0,m_orbitLift=0; // of a camera turned by the viewer
    float m_earDistance=-1;
    QVector3D m_orbit,m_orbitSpeed,m_back;float m_bank=0; // of the drone: angle from behind, distance, height; the way back along the jumper's path; how much it leans
};

}
