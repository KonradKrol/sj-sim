#pragma once
#include "HillGeometry.h"
#include "JumpAnimation.h"
#include "JumperSound.h"
#include "Renderer.h"
#include <QVector2D>

namespace Jump3D {

// What shows the flight and everything after it.
// Tower: next to the judges. Slope: from the side, low beside the landing area. Front: from the outrun, facing the jumper.
// SideCable: a tracking shot along the landing slope. Free: travels beside the jumper. Stand: stays in one place and turns.
// Half: goes half of the way with the jumper and turns for the rest.
// Drone: flies one of the active stabilised paths behind the jumper, a different one from jump to jump.
enum class CameraKind {Tower,Slope,Front,SideCable,Chase,FirstPerson,Free,Stand,Half,Drone,Lillehammer,FromTable};
// What shows the inrun, until a moment after the take-off. Gate: from the gate, then beside the
// edge of the table. Table: from below the table. Rail: rides beside the jumper. Same: the flight camera.
enum class InrunCamera {Gate,Table,Rail,Free,Stand,Same,Half};
// One camera from the beam to the stop, in place of both others until it is switched off.
// Below: the whole hill from the outrun. Judge: through the window of the middle judges' booth.
// Stands: among the people in the stands on the left of the outrun, behind its end and on its right,
// left and right as seen from the outrun looking up the hill. Coach: from the coaches' platform beside the table. Cable: rides on a rope over
// the landing hill ahead of the jumper. Ski: on the tip of a ski, looking back at the jumper.
// Face: on a boom in front of the helmet. Next: the next jumper beside the track at the top of the
// inrun. Snow: buried in the snow beside the K point.
enum class WholeCamera {None,Below,Judge,StandsLeft,StandsMiddle,StandsRight,Coach,Cable,Ski,Face,Next,Snow};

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

enum class FlightZoom { Native, Even, Broadcast, Tight, Wide, Late, PullBack };
struct CameraChoice {
    CameraKind flight=CameraKind::Tower;
    InrunCamera inrun=InrunCamera::Gate;
    WholeCamera whole=WholeCamera::None;
    CameraControl flightControl,inrunControl,wholeControl;
    int booth=0;            // of the judge: -2 nearest the table, 2 the lowest one
    bool judging=false;     // the viewer gives the marks: leans out further, past the roofs of the other booths
    bool steady=false;      // without the movements of an operator, for people who prefer less motion
    FlightZoom zoomStyle=FlightZoom::Native;
    static constexpr double handover=.7; // seconds after the take-off
    // Optional inserts. Times follow each actual jump, regardless of gate or length.
    int takeoffShot=-1,landingShot=-1;
    double beforeTakeoff=1.2,afterTakeoff=handover,beforeLanding=.65;
    CameraControl takeoffControl,landingControl;
    enum Segment {Run,Edge,Flight,Touchdown,Entire};
    double flightCut(const JumpAnimation &a) const {
        return a.takeoff()+std::min(afterTakeoff,.65*(a.landing()-a.takeoff()));
    }
    double edgeCut(const JumpAnimation &a) const {
        return std::max(a.departure(),a.takeoff()-beforeTakeoff);
    }
    double landingCut(const JumpAnimation &a) const {
        return std::max(flightCut(a)+.1,a.landing()-beforeLanding);
    }
    Segment segment(const JumpAnimation &a,double time) const {
        if(whole!=WholeCamera::None)return Entire;
        if(landingShot>=0 && time>=landingCut(a))return Touchdown;
        if(time>=flightCut(a))return Flight;
        if(takeoffShot>=0 && time>=edgeCut(a))return Edge;
        return inrun==InrunCamera::Same?Flight:Run;
    }
    bool showsInrun(const JumpAnimation &animation,double time) const {return segment(animation,time)==Run;}
    // Cameras of the whole jump that stand in one place and turn there, like the eyes of a person.
    static bool turnsOnSpot(WholeCamera camera) {return camera!=WholeCamera::Cable && camera!=WholeCamera::Ski && camera!=WholeCamera::Face;}
    // A place that exists only on one side of the hill.
    static bool oneSided(WholeCamera camera) {return camera==WholeCamera::Judge || camera==WholeCamera::Coach || amid(camera);}
    // Among the people in the stands: they are heard much louder and closer.
    static bool amid(WholeCamera camera) {return camera==WholeCamera::StandsLeft || camera==WholeCamera::StandsMiddle || camera==WholeCamera::StandsRight;}
};
// Television replays: the jump cut into shots, slowed down around the take-off and the landing.
// Classic: the push from the beam, the take-off from the side, the flight and the landing in one shot.
// Details: very slow close-ups of the take-off and of the landing, the flight from behind.
// OneTake: one long lens from far beside the hill follows the whole jump and slows down twice.
enum class ReplayStyle {Classic,Details,OneTake};
// Places that only replays use. Usual: a camera of the live picture, given by the choice.
enum class ReplayCamera {Usual,TableSide,TableLow,LandingSide,FlightSide};
struct ReplayShot {double from=0,to=0;float rateFrom=1,rateTo=1;ReplayCamera camera=ReplayCamera::Usual;CameraChoice choice;bool cut=true;};
class ReplayPlan {
public:
    ReplayPlan(ReplayStyle style,const JumpAnimation &animation);
    double second(double wall) const; // second of the jump shown at this second of the replay
    float rate(double wall) const;    // how fast the jump runs there; 1: as fast as it happened
    int shotAt(double wall) const;
    const ReplayShot &shot(int index) const {return m_shots[index];}
    int shots() const {return int(m_shots.size());}
    double length() const {return m_length;} // seconds of the replay
private:
    void add(double from,double to,float rateFrom,float rateTo,ReplayCamera camera,const CameraChoice &choice={},bool cut=true);
    QVector<ReplayShot> m_shots;QVector<double> m_starts,m_walls;double m_length=0;
};

// Turns the moving jumper into a view. Smoothed like an operator's hand, so it keeps state.
class CameraDirector {
public:
    void setScene(const HillScene *scene,const HillGeometry &hill);
    void restart() {m_started=false;m_fresh=true;m_earDistance=-1;}
    static constexpr int droneRoutes=3; // Enable the first N shots; 4–6 are temporarily disabled.
    static int droneRoute(quint64 seed); // which plan the drone flies for this jump
    View overview(double seconds,const CameraControl &control={}) const;
    // The athlete on the beam before the jump. Cameras that stand far away hand over to a closer one.
    View portrait(const CameraChoice &choice,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds,double waited);
    // What the microphone of the camera hears of the jumper. Called once for every picture.
    Ear ear(const View &view,const SkierTransforms &skier,double seconds);
    View update(const CameraChoice &choice,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds);
    // One shot of a replay; cut: it begins now. seconds: of the jump, so slow motion slows the operator too.
    View replay(const ReplayShot &shot,bool cut,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double aspect,double seconds,bool steady);
private:
    // size: height of the picture at the jumper in metres; rates: how quickly the operator follows.
    struct Shot {int position=0;QVector3D eye,target;float size=3,eyeRate=7,targetRate=16;bool keepsAway=true;float widest=72;};
    Shot gate(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,int fixedPart) const;
    Shot table(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot rail(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot broadcast(CameraKind kind,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    Shot replayShot(ReplayCamera camera,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier) const;
    View operate(const Shot &shot,const Frame &frame,double seconds);
    View chase(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View drone(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View firstPerson(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View free(const Frame &frame,const SkierTransforms &skier,double seconds,bool half=false);
    View stand(const Frame &frame,const SkierTransforms &skier,double seconds);
    View below(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View wholeJump(WholeCamera camera,const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    // A person who looks at the jumper from one place: turns the head a moment later. lens: vertical degrees,
    // the widest. focus: metres around a distant jumper that stay in view, as the eyes fix on them; 0: never.
    View eyes(const QVector3D &eye,const Frame &frame,const SkierTransforms &skier,float lens,float rate,double seconds,float focus=0);
    View cable(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View onSki(const Frame &frame,const SkierTransforms &skier,double seconds);
    View inSnow(const JumpAnimation &animation,const Frame &frame,const SkierTransforms &skier,double seconds);
    View atFace(const Frame &frame,const SkierTransforms &skier,double seconds);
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
    bool hidden(const QVector3D &eye,const QVector3D &target) const; // the snow or a near spruce is in the way
    QVector3D besideTable(const JumpAnimation &animation) const; // a clear place beside the edge for the long lens of a replay
    float side() const {return m_control.mirrored?-1.f:1.f;}
    float further() const; // how much more than the original framing the picture shows
    const HillScene *m_scene=nullptr;
    HillGeometry m_hill;
    int m_kind=-1;
    bool m_started=false,m_prepared=false;
    int m_position=-1;
    double m_time=0;
    QVector3D m_tower[2],m_lillehammer[2],m_slope[2],m_front[2]; // places of the fixed cameras, [1]: mirrored
    int m_booth=0;bool m_judging=false;
    QVector3D m_stands[3]; // eyes among the people: left of the outrun, behind its end, right
    QVector<float> m_rope; // height of the snow under the cable camera, smoothed, every metre from m_ropeFrom
    float m_ropeFrom=0,m_lead=0,m_carriage=0; // where the carriage of the cable camera is
    QVector3D m_eye,m_target,m_up{0,1,0},m_offset,m_shift;
    float m_fieldOfView=30,m_lift=0,m_further=1;
    CameraControl m_control;
    bool m_steady=false,m_fresh=true;float m_zoomSpeed=0,m_nature=0;double m_clock=0;QVector3D m_sight;QVector2D m_pace,m_slip,m_slipSpeed; // of the operator, in heights of the picture
    double m_stroll=0; // seconds of the view from below
    float m_around=0,m_over=0,m_orbitLift=0; // of a camera turned by the viewer
    float m_earDistance=-1;
    QVector3D m_back; // Smoothed backward direction along the flight path.
    QVector3D m_replayEye; // of the long lens of a replay
    QVector3D m_mount,m_mountUp; // of a camera on the jumper: where it looks and its top, both smoothed in the body
};

}
