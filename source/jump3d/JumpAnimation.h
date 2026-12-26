#pragma once
#include <QVariantMap>
#include "HillGeometry.h"
#include "SkierPose.h"
#include "Struggle.h"
#include "Tumble.h"
#include <QVector>
#include <array>
#include <QVector3D>
#include <functional>

namespace Jump3D {

struct WindSample {double head=0,cross=0;}; // m/s; head>0 blows against the jumper, cross>0 comes from the left
using WindFunction=std::function<WindSample(double distance,double seconds)>;

// Flight character of an athlete. Neutral positions correspond to slider level zero.
struct FlightStyle {
    double skiSpread=47./72.; // binding spacing from narrow (0) to wide (1)
    double parallelSkis=.50;// negative: overlapping tails in a deep V, 0: V, 1: H
    double wobble=.5;       // unsteadiness in the air
    double forwardLean=.62;  // 0 upright, 1 flat
    double asymmetry=0;     // -1 .. 1: pushes off and drifts to the left .. to the right
    // The position on the inrun; it changes the look only. Classic: straight arms along the trunk.
    // Compact: hands on the back. HandsHigh: arms raised behind. WideArms: elbows away from the body.
    // Deep: low over the skis with one arm further out.
    enum Inrun {Classic,Compact,HandsHigh,WideArms,Deep,InrunCount};
    int inrun=Classic;
    bool rightFootFirst=false; // the foot in front in a telemark
    double flightHeight=.5; // 0: as low as the snow allows, 1: high start that sinks with distance
    // Centimetres. The skis grow with the athlete: the rules tie their length to the body height.
    double bodyHeight=usualHeight;
    static constexpr double usualHeight=177;
    double entrySpeed=0, skiAsymmetry=0, armHeight=0;
    // A lower trajectory already tilts the skis down. Limit the extra pitch from the pose.
    static constexpr double poseLoft(double loft) { return loft<0 ? .4*loft : loft; }
    double entryTime(double secondsAfterTakeoff) const;
    float armMotion(double seconds,double phase,double wind) const;
    void openSkis(Pose &pose,float strength) const;
};

Pose flightPose(const FlightStyle &style);
void bendFlightPose(Pose &pose,float asymmetry);

enum class Landing {Telemark,TwoFeet,Support,Fall};

// Everything the presentation needs to know about a jump that is already decided.
struct JumpScript {
    double distance=0;   // official distance; the animation lands exactly here
    double k=120,hs=134;
    // Points lost for style: the marks compared with a faultless jump of the same length and
    // the same kind of landing. Short jumps get low marks without being unsteady.
    double deduction=.3;
    Landing landing=Landing::Telemark;
    bool practice=false; // a training or a trial round: nobody needs the marks and the landing costs no effort
    bool resigned=false; // the jump failed and the jumper does not fight for the landing any more
    int gate=1;
    WindFunction wind;   // continuous field of the simulation engine
    double startSeconds=0,secondsPerK=4;
    quint64 seed=1;
    FlightStyle style;
    QVariantMap outfit;
    int jumpsSinceGrooming=0;
    quint64 athleteSeed=0; // stable across attempts, for visual motion only
};

enum class Phase {Waiting,Inrun,Flight,Landed,Finished};

struct Frame {
    double time=0;
    Phase phase=Phase::Waiting;
    QVector3D position;     // middle between the bindings
    float pathAngle=0;      // direction of travel below the horizontal, radians
    float groundAngle=0;
    double speed=0,height=0,distance=0; // m/s, metres above the snow, competition metres
    WindSample wind;        // felt by the jumper at this moment
    double turbulence=0;    // 0..1, quick changes of wind
    Pose pose;
    float spray=0;          // snow thrown up by the skis
    float scrape=0;         // 0..1, the body presses against the snow (falls)
    float bendLeft=0,bendRight=0; // how far the tips of the skis are bent up, metres
    float tailLeft=0,tailRight=0; // the same for the tails
    float chatter=0;        // quick shaking of the skis on hard snow, metres
    float slap=0;           // the loose suit swings after the impact: metres, down is positive
    struct Hand {float weight=0,ahead=0,side=0;}; // rests on the snow: 0..1, and where, metres from the feet along the skis and to the right
    std::array<Hand,2> hand; // left, right
    float helmet=0;          // both hands on the helmet, 0..1
    float load=1;           // what the legs carry compared with standing still: more in the transitions, nothing in the air
};

class JumpAnimation {
public:
    JumpAnimation()=default;
    JumpAnimation(const JumpScript &script,const HillGeometry &hill);
    Frame at(double time) const;
    // Ground position without reconstructing the athlete's full pose.
    QVector3D groundPosition(double time) const;
    // The athlete sits on the beam as long as needed: breathes, looks around and slides the skis.
    Frame waiting(double seconds) const;
    SkierTransforms skier(const Frame &frame) const; // the whole body at the moment of the frame
    float size() const {return m_size;} // of the athlete, 1 is an average one
    const Tumble &tumble() const {return m_tumble;} // empty unless the jumper falls
    // Wind over the whole hill at an animation time, from the same field the engine used.
    WindSample windAt(double distance,double time) const;
    double fieldSeconds(double time) const;

    double departure() const {return m_departure;} // leaves the beam
    double takeoff() const {return m_takeoff;}
    double landing() const {return m_landing;}
    double standstill() const {return m_stop;}
    double duration() const {return m_stop+(m_tumble.isEmpty()?3:4.8);} // after a fall the athlete sits up
    double bodyDown() const {return m_tumble.isEmpty()?-1:m_landing+m_tumble.bodyContact();} // when a falling body reaches the snow, negative without a fall
    double ease() const {return m_ease;} // 0..1: how carelessly the jumper lands
    double impact() const {return m_impact;} // speed against the snow at the landing, m/s
    // When this ski has fallen flat on the snow.
    double touchdown(bool right) const {return m_landing+(m_script.landing==Landing::Fall?0:(right!=m_touch.rightFirst?m_touch.late:0)+.7*(right?m_touch.slapRight:m_touch.slapLeft));}
    double takeoffSpeed() const {return m_takeoffSpeed;}
    // How the jumper is supported by the hands after a bad landing and how a good jump is celebrated.
    // How both feet come to the snow. Nobody is judged by it, so everybody does it in an own way.
    enum Manner {Crouch,WideLegs,Upright,HalfStep,Seated,Forward,MannerCount};
    Manner manner() const {return m_touch.manner;}
    // How somebody lands who does not care. The first four stand up early and are done at once, the
    // others stretch the flight until they are low over the snow and take their time after it.
    // Sprawled and Crumpled are the ugly ones.
    enum Casual {NoCasual=-1,Upstanding,SkiingHome,Stroll,Sprawled,Stretched,Sinking,Drooping,Crumpled,CasualCount};
    Casual casual() const {return m_touch.casual;}
    enum Support {NoSupport=-1,HandBehind,BothBehind,HandBeside,HandInFront,BothInFront,TwoTouches,SeatAndHand,SupportCount};
    enum Cheer {NoCheer=-1,FistPump,BothArmsUp,FistsInFront,OneArmUp,HandsOnHelmet,Salute,Wings,PointAtFans,Clap,Roar,CheerCount};
    // After a jump that went wrong: quiet signs of anger, never a celebration.
    enum Anger {Wave,ShakeHead,SlapThigh,HandsOnHips,LookBack,ArmsDrop,AngerCount};
    Support support() const {return m_support.kind;}
    Cheer cheer() const {return m_cheer.kind;}
    bool resigned() const {return m_script.resigned && m_ease>0;} // lands as if it did not matter any more
    int gaveUpWith() const {return m_letGo.from<0?0:m_letGo.kind==Wave?1:2;} // nothing, a wave of the hand, another sign of anger
    int anger() const {return m_letGo.from<0?-1:m_letGo.kind;}
    double cheerFrom() const {return m_cheer.from;}
    const QVector<Struggle::Stamp> &stamps() const {return m_struggle.stamps();} // skis put down again, seconds after the landing
    struct Touched {double from,to;bool right;};
    QVector<Touched> touches() const; // of the hands on the snow, animation time
    double maximumHeight() const {return m_maximumHeight;}
    double middleHeight() const {return m_middleHeight;} // average of the middle part of the flight
    // How far the physics missed the target before the final correction, metres.
    double residual() const {return m_residual;}
    const JumpScript &script() const {return m_script;}
private:
    struct Sample {
        float x=0,y=0,z=0,angle=0,slope=0,speed=0,height=0,distance=0,head=0,cross=0,turbulence=0;
        // Reactions of the body, radians: results of damped springs driven by wind and imperfections.
        float pitch=0,roll=0,yaw=0,skiLeft=0,skiRight=0,twistLeft=0,twistRight=0,armLeft=0,armRight=0,spread=0,squat=0;
        float openLeft=0,openRight=0,bendLeft=0,bendRight=0,raiseLeft=0,raiseRight=0; // every ski turned outwards; its tip bent up, metres
        float tailLeft=0,tailRight=0,nod=0,wristLeft=0,wristRight=0; // the tail bent up, metres; head and hands, radians
        // Every leg works on its own: the foot nearer to the body or further from it, ahead or behind, metres.
        float legLeft=0,legRight=0,aheadLeft=0,aheadRight=0;
        // Corrections made by the jumper, degrees; knee as a part of the length of the legs.
        float swing=0,split=0,elbowLeft=0,elbowRight=0,twist=0,look=0,hip=0,knee=0;
    };
    // How far every part of the body has come from the push (0) to the flight (1), a little past
    // it when it swings over, and what the inertia of the others does to it, degrees.
    struct Entry {float lean=0,reach=0,trunk=0,arms=0,heel=0,left=0,right=0,skis=0,raiseLeft=0,raiseRight=0,unfold=0,trail=0;};
    // What goes wrong on the snow, 0..1 each. Low marks always have a visible reason.
    // drop: comes down from high above the snow without control, already visible in the air.
    struct Flaws {double sway=0,squat=0,backwards=0,late=0,apart=0,side=1,drop=0;};
    // Nobody lands twice in the same way. Seconds, degrees and metres of this landing.
    struct Touch {
        double ready=.62,deep=.30,hold=1.45,gather=2.15; // when the jumper begins to stand up; after the touchdown: lowest point, calm telemark, feet together
        float split=.36f,early=.7f,back=34;  // distance of the feet, the part of it already in the air, heel of the rear foot
        float depth=0,trunk=0,rise=0,rebound=.06f,head=-3; // knees bent more, trunk more upright, attitude before the touchdown, how far the knees straighten again, eyes
        float armsOut=0,armsSwing=0,elbow=0,side=0,split2=0; // where the arms are and how much the left one differs
        float tiltLeft=3,tiltRight=3;        // the tails touch the snow before the tips
        double slapLeft=.06,slapRight=.06,late=.03;bool rightFirst=false; // how fast the skis fall flat, how much later the other foot comes
        Casual casual=NoCasual;Manner manner=Crouch;float turn=0,dip=0,wave=0,hand=0; // of both feet together: shoulders and hips to a side, a second dip of the knees, the weight goes from foot to foot, one arm does more than the other
        int arms=0;                          // 0: straight out to the sides, 1: forwards and then apart, 2: kept low until the snow
    };
    void chooseLanding();
    void timeLanding();
    void buildInrunMoves();
    void buildBalance();
    void buildInrun(const HillGeometry &hill);
    void buildFlight(const HillGeometry &hill);
    void buildReactions();
    void buildEntry();
    Entry entry(double time) const;
    void buildOutrun(const HillGeometry &hill);
    void buildFall(const HillGeometry &hill);
    void chooseSupport();
    void placeHands();
    void chooseCheer();
    void celebrate(Pose &pose,double time) const;
    void letGo(Pose &pose,double time) const;
    Sample sample(double time) const;
    double load(double time) const;
    // Where the jumper wants to be, and the body on the way there: every joint is driven by a
    // muscle that works like a damped spring, the heavier the part the slower.
    Pose aim(double time,const Sample &sample) const;
    void buildMotion(double from,double to);
    Pose poseAt(double time,const Sample &sample) const;
    JumpScript m_script;
    HillCertificate m_certificate;
    QVector<Sample> m_samples;
    QVector<Entry> m_entry; // from entryBefore seconds before the take-off
    static constexpr int motionCount=16;
    QVector<std::array<float,motionCount>> m_motion; // the joints moved by muscles, from the start on
    double m_impact=0; // speed against the snow at the landing, m/s
    double m_departure=0,m_takeoff=0,m_landing=0,m_stop=0,m_takeoffSpeed=0,m_maximumHeight=0,m_residual=0;
    double m_quality=.7,m_loft=0,m_middleHeight=0,m_tableWind=0,m_disorder=0,m_tablePitch=0,m_life=1; float m_size=1; // life: how much skis and body move in this flight, 1 usually // loft -1..1: pressed low flight .. high floating one
    double m_ease=0; // of a landing in a training: 1 for a short jump, little near the hill size; of one that was given up
    struct LetGo {double from=-1,length=0;int kind=Wave;bool right=true;}; // what a jumper does who has given up or is angry about the jump
    LetGo m_letGo;
    double m_airLoss=0,m_snowLoss=0; // 0..1.1: how much of the lost style is seen in the air and at the landing
    Flaws m_flaws;
    Touch m_touch;
    Struggle m_struggle;
    // Hands on the snow. The lowest position is kept from the first touch to the push-off.
    struct Rest {Support kind=NoSupport;bool right=true;double until=0;float lower=0;struct {double from=0,to=0;bool right=true;float ahead=0,side=0;} touch[3];int count=0;};
    Rest m_support;
    struct {Cheer kind=NoCheer;double from=0,to=0;bool right=true;} m_cheer;
    QVector<QVector3D> m_balance; // the feet swing below a body that flies smoothly, from the take-off on, balanceStep apart
    static constexpr double balanceStep=1/60.;
    Tumble m_tumble;
};

}
