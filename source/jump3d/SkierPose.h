#pragma once
#include <QMatrix4x4>
#include <QVector3D>
#include <array>

namespace Jump3D {

// Angles in degrees, lengths in metres. Body angles are measured in the side
// plane from the forward direction of the skis: 0 lies along the skis, 90 is upright.
struct Pose {
    float skiPitch=0;    // above the horizontal
    float heading=0;     // turn of the whole skier, positive to the right
    float bodyPitch=0,bodyRoll=0; // reactions added to the whole body
    float vHalf=0;       // half of the V opening
    float skiEdge=0;     // both skis rolled outwards
    float spacing=.16f;  // half distance between the bindings
    float stagger=0;     // left ski ahead (+)
    float heel=0,heelBack=0; // boot lifted from the ski; extra for the rear foot
    float lean=90,extension=.95f; // ankle-hip direction and leg extension 0..1
    float torso=90,curve=0,head=0;
    float armSwing=0,armOut=10,elbow=5; // swing 0: along the torso towards the hips, 90: forward, 180: overhead
    float lift=0;        // feet raised from the snow (falls)
    // Asymmetries.
    float skiLeft=0,skiRight=0,twistLeft=0,twistRight=0,armLeft=0,armRight=0,armSplit=0;
    float openLeft=0,openRight=0; // one ski turned outwards more than the other
    float raiseLeft=0,raiseRight=0; // one foot lifted from the snow with its ski, metres
    float elbowTurn=0; // where the forearms bend to: 0 to the front of the body, 90 to its middle, 180 behind the back
    float elbowLeft=0,elbowRight=0; // one arm bent more than the other
    float twist=0,look=0; // shoulders turned against the hips, head turned against the shoulders; positive to the right
    float wristLeft=0,wristRight=0; // hands turned against the air, positive towards the front of the body
    float bend=0;        // the trunk bent sideways over the hips, degrees, positive to the right
    float shift=0;       // the hips beside the middle of the feet, metres, positive to the right
    float hanging=0;     // in the air the feet hang from the hips: both legs share what the skis and the body do, 0..1

    static constexpr int count=40;
};
static_assert(sizeof(Pose)==Pose::count*sizeof(float),"Pose must stay a plain list of floats");
Pose mix(const Pose &a,const Pose &b,float f);

namespace Bone {
enum {Pelvis,Lumbar,Chest,Head,ArmL,ForearmL,HandL,ArmR,ForearmR,HandR,ThighL,ShinL,BootL,ThighR,ShinR,BootR,SkiL,SkiR,
    // Half-way rotations that keep the volume of strongly bent joints.
    HipL,KneeL,ElbowL,HipR,KneeR,ElbowR,Count};
}

// Standing rest position of the model: facing +x, y up, z to the skier's right.
struct Skeleton {
    static constexpr float thigh=.445f,shin=.43f,ankle=.12f,hipWidth=.095f;
    static constexpr float upperArm=.29f,forearm=.265f,shoulderWidth=.185f;
    static QVector3D joint(int bone);
    static QVector3D armDirection(int side); // rest direction of an arm, side -1 left, +1 right
    static constexpr float skiLength=2.42f,skiTip=1.37f; // the binding sits a little behind the middle
};

struct SkierTransforms {
    std::array<QMatrix4x4,Bone::Count> bones; // rest position -> world
    QVector3D head,gaze,up,chest,pelvis;
};
SkierTransforms solvePose(const Pose &pose,const QVector3D &feet,float stature=1.f);
// Puts a hand (side 0 left, 1 right) on a point of the snow, as far as the arm allows. weight 0: as it was.
void lean(SkierTransforms &skier,int side,const QVector3D &snow,const QVector3D &above,float weight);
QVector3D shoulderOf(const SkierTransforms &skier,int side);
// The same body taller or shorter, growing from a fixed point.
void resize(SkierTransforms &skier,const QVector3D &from,float size);

// The body as bare joint positions, index 0 left and 1 right. Used when physics moves the body.
struct BodyPoints {
    QVector3D waist,neck,head;
    QVector3D hip[2],shoulder[2],elbow[2],wrist[2],knee[2],ankle[2],toe[2];
    QVector3D skiTip[2],skiTail[2],skiTop[2]; // ends of the running surface and the ankle above the binding
    static constexpr int count=23;
};
static_assert(sizeof(BodyPoints)==BodyPoints::count*sizeof(QVector3D),"BodyPoints must stay a plain list of points");
BodyPoints pointsOf(const SkierTransforms &skier);
SkierTransforms assemble(const BodyPoints &points);

}
