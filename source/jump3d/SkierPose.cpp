#include "SkierPose.h"
#include <QQuaternion>
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
constexpr float degree=3.14159265f/180;
QMatrix4x4 basis(const QVector3D &front,const QVector3D &up,const QVector3D &side,const QVector3D &origin)
{
    return QMatrix4x4(front.x(),up.x(),side.x(),origin.x(),front.y(),up.y(),side.y(),origin.y(),front.z(),up.z(),side.z(),origin.z(),0,0,0,1);
}
// Places a bone so that its rest frame (front, up) at restJoint lands on the given world frame.
QMatrix4x4 place(const QVector3D &joint,const QVector3D &up,const QVector3D &frontHint,const QVector3D &restJoint,const QVector3D &restUp=QVector3D(0,1,0),const QVector3D &restFront=QVector3D(1,0,0),float length=1.f,float width=1.f)
{
    const auto frame=[](const QVector3D &up,const QVector3D &hint,const QVector3D &origin) {
        const QVector3D u=up.normalized();
        QVector3D f=hint-u*QVector3D::dotProduct(hint,u);
        if(f.lengthSquared()<1e-8f)f=QVector3D(u.y(),-u.x(),0);
        f.normalize();
        return basis(f,u,QVector3D::crossProduct(f,u),origin);
    };
    auto world=frame(up,frontHint,joint);
    if(length!=1.f || width!=1.f)world.scale(width,length,width);
    return world*frame(restUp,restFront,restJoint).inverted();
}
QVector3D rotated(const QVector3D &v,const QVector3D &axis,float angle)
{
    const float c=std::cos(angle),s=std::sin(angle);
    return v*c+QVector3D::crossProduct(axis,v)*s+axis*(QVector3D::dotProduct(axis,v)*(1-c));
}

// Half-way rotations keep the volume of strongly bent joints.
void bendJoints(SkierTransforms &out,float stature=1.f)
{
    const auto halfway=[&](int bone,int a,int b) {
        const auto &first=out.bones[std::size_t(a)],&second=out.bones[std::size_t(b)];
        const auto rotation=[stature](const QMatrix4x4 &matrix,int bone) {
            if(stature==1.f)return QQuaternion::fromRotationMatrix(matrix.toGenericMatrix<3,3>());
            QVector3D up(0,1,0);
            if(bone==Bone::ArmL || bone==Bone::ForearmL)up=-Skeleton::armDirection(-1);
            if(bone==Bone::ArmR || bone==Bone::ForearmR)up=-Skeleton::armDirection(1);
            const QVector3D front(1,0,0),side=QVector3D::crossProduct(front,up);
            const auto world=basis(matrix.mapVector(front).normalized(),matrix.mapVector(up).normalized(),matrix.mapVector(side).normalized(),{});
            const auto rest=basis(front,up,side,{});
            return QQuaternion::fromRotationMatrix((world*rest.transposed()).toGenericMatrix<3,3>());
        };
        const QQuaternion turn=QQuaternion::slerp(rotation(first,a),rotation(second,b),.5f);
        const QVector3D rest=Skeleton::joint(bone);
        QMatrix4x4 m;m.translate(second.map(rest));m.rotate(turn);if(stature!=1.f)m.scale(stature);m.translate(-rest);
        out.bones[std::size_t(bone)]=m;
    };
    halfway(Bone::HipL,Bone::Pelvis,Bone::ThighL);halfway(Bone::KneeL,Bone::ThighL,Bone::ShinL);halfway(Bone::ElbowL,Bone::ArmL,Bone::ForearmL);
    halfway(Bone::HipR,Bone::Pelvis,Bone::ThighR);halfway(Bone::KneeR,Bone::ThighR,Bone::ShinR);halfway(Bone::ElbowR,Bone::ArmR,Bone::ForearmR);
}
}

Pose mix(const Pose &a,const Pose &b,float f)
{
    Pose result;
    const auto *pa=reinterpret_cast<const float *>(&a),*pb=reinterpret_cast<const float *>(&b);
    auto *pr=reinterpret_cast<float *>(&result);
    for(int i=0;i<Pose::count;++i)pr[i]=pa[i]+(pb[i]-pa[i])*f;
    return result;
}

QVector3D Skeleton::armDirection(int side) {return QVector3D(0,-.766f,.643f*side);}

QVector3D Skeleton::joint(int bone)
{
    const float hip=ankle+shin+thigh;
    const auto shoulder=[](int side){return QVector3D(0,1.435f,shoulderWidth*side);};
    switch(bone) {
    case Bone::Pelvis:return {0,hip,0};
    case Bone::Lumbar:return {0,hip+.105f,0};
    case Bone::Chest:return {0,hip+.25f,0};
    case Bone::Head:return {.005f,hip+.515f,0};
    case Bone::ArmL:return shoulder(-1);
    case Bone::ForearmL:return shoulder(-1)+armDirection(-1)*upperArm;
    case Bone::HandL:return shoulder(-1)+armDirection(-1)*(upperArm+forearm);
    case Bone::ArmR:return shoulder(1);
    case Bone::ForearmR:return shoulder(1)+armDirection(1)*upperArm;
    case Bone::HandR:return shoulder(1)+armDirection(1)*(upperArm+forearm);
    case Bone::ThighL:return {0,hip,-hipWidth};
    case Bone::ShinL:return {0,ankle+shin,-hipWidth};
    case Bone::BootL:return {0,ankle,-hipWidth};
    case Bone::ThighR:return {0,hip,hipWidth};
    case Bone::ShinR:return {0,ankle+shin,hipWidth};
    case Bone::BootR:return {0,ankle,hipWidth};
    case Bone::HipL:return joint(Bone::ThighL);
    case Bone::KneeL:return joint(Bone::ShinL);
    case Bone::ElbowL:return joint(Bone::ForearmL);
    case Bone::HipR:return joint(Bone::ThighR);
    case Bone::KneeR:return joint(Bone::ShinR);
    case Bone::ElbowR:return joint(Bone::ForearmR);
    default:return {0,0,0}; // skis are modelled around their binding
    }
}

SkierTransforms solvePose(const Pose &p,const QVector3D &feet,float stature)
{
    SkierTransforms out;
    const float pitch=p.skiPitch*degree,turn=p.heading*degree;
    const QVector3D forward(std::cos(pitch)*std::cos(turn),std::sin(pitch),std::cos(pitch)*std::sin(turn));
    const QVector3D right(-std::sin(turn),0,std::cos(turn));
    const QVector3D up=QVector3D::crossProduct(right,forward);
    const QVector3D origin=feet+QVector3D(0,p.lift,0);

    QVector3D ankles[2],bootForward[2],bootUp[2];
    for(int i=0;i<2;++i) {
        const float side=i?1.f:-1.f;
        const float yaw=side*(p.vHalf+(i?p.openRight:p.openLeft))*degree,tilt=(i?p.skiRight:p.skiLeft)*degree,edge=(side*p.skiEdge+(i?p.twistRight:p.twistLeft))*degree;
        QVector3D f=rotated(forward,up,-yaw);
        QVector3D r=QVector3D::crossProduct(f,up);
        f=rotated(f,r,tilt);
        r=rotated(r,f,edge);
        const QVector3D u=QVector3D::crossProduct(r,f);
        // Match the ski length and stance of the competition rig without widening the skis.
        const QVector3D toe=origin+right*(side*p.spacing*stature)-forward*(side*p.stagger*.5f)+up*(i?p.raiseRight:p.raiseLeft);
        out.bones[std::size_t(i?Bone::SkiR:Bone::SkiL)]=basis(f*stature,u,r,toe);
        const bool rear=side*p.stagger>0;
        const float heel=(p.heel+(rear?p.heelBack:0))*degree;
        bootForward[i]=f*std::cos(heel)-u*std::sin(heel);
        bootUp[i]=u*std::cos(heel)+f*std::sin(heel);
        // The sole starts 35 mm above the bottom of the ski, on the binding plate.
        ankles[i]=toe+u*.035f+bootUp[i]*Skeleton::ankle-bootForward[i]*.17f;
    }

    // The suit follows stature in width and depth as well. Keep head and boots at their usual size.
    const float legScale=1.f+1.18f*(stature-1.f);
    const float trunkScale=1.f+.90f*(stature-1.f);
    const float armScale=1.f+.83f*(stature-1.f);
    const auto bodyBone=[stature](const QVector3D &joint,const QVector3D &up,const QVector3D &front,int bone,float length,const QVector3D &restUp=QVector3D(0,1,0)){
        return place(joint,up,front,Skeleton::joint(bone),restUp,QVector3D(1,0,0),length,stature);
    };
    const float roll=p.bodyRoll*degree;
    const QVector3D bodyRight=rotated(right,forward,roll),bodyUp=rotated(up,forward,roll);
    const auto along=[&](float angle){const float a=(angle+p.bodyPitch)*degree;return forward*std::cos(a)+bodyUp*std::sin(a);};
    const auto facing=[&](float angle){const float a=(angle+p.bodyPitch)*degree;return forward*std::sin(a)-bodyUp*std::cos(a);};
    const float thighLength=Skeleton::thigh*legScale,shinLength=Skeleton::shin*legScale,leg=thighLength+shinLength;
    // The hips stay where the standing leg carries them when the other foot leaves the snow.
    const QVector3D hip=(ankles[0]+ankles[1]-up*(p.raiseLeft+p.raiseRight))*.5f+along(p.lean)*(p.extension*leg)+bodyRight*p.shift;

    // The trunk twists from the hips to the shoulders, the head turns on top of it.
    const auto bent=[&](float angle,float share){return rotated(along(angle),facing(angle),p.bend*share*degree);};
    const auto turned=[&](float angle,float by,float share){return rotated(facing(angle),bent(angle,share),-by*degree);};
    const auto spine=[&](int bone,float angle,const QVector3D &joint){const float share=bone==Bone::Chest?1.f:bone==Bone::Lumbar?.5f:-.15f;out.bones[std::size_t(bone)]=bodyBone(joint,bent(angle,share),turned(angle,p.twist*(bone==Bone::Pelvis?0.f:bone==Bone::Lumbar?.45f:1.f),share),bone,trunkScale);};
    spine(Bone::Pelvis,p.torso+p.curve,hip);
    const QVector3D lumbar=out.bones[Bone::Pelvis].map(Skeleton::joint(Bone::Lumbar));
    spine(Bone::Lumbar,p.torso,lumbar);
    const QVector3D chest=out.bones[Bone::Lumbar].map(Skeleton::joint(Bone::Chest));
    const float chestAngle=p.torso-p.curve;
    spine(Bone::Chest,chestAngle,chest);
    const QVector3D neck=out.bones[Bone::Chest].map(Skeleton::joint(Bone::Head));
    // The neck bends about fifty degrees forward and sixty back from the line of the chest.
    const float headAngle=std::clamp(p.head,chestAngle-90-50,chestAngle-90+60);
    out.up=-facing(headAngle);out.gaze=rotated(along(headAngle),out.up,-(p.twist+p.look)*degree);
    out.up=rotated(out.up,out.gaze,(.35f*p.bend-.55f*p.bodyRoll)*degree); // the eyes stay level as long as the neck allows
    out.bones[Bone::Head]=place(neck,out.up,out.gaze,Skeleton::joint(Bone::Head));
    out.head=neck+out.up*.115f+out.gaze*.07f;out.chest=chest;out.pelvis=hip;
    if(p.hanging>0) {
        // Nothing presses the feet against the snow in the air: a ski that turns, a body that rolls or a foot
        // that is pulled up moves the feet, and the knees stay bent alike instead of one leg folding.
        QVector3D tops[2];float lengths[2];
        for(int i=0;i<2;++i){tops[i]=out.bones[Bone::Pelvis].map(Skeleton::joint(i?Bone::ThighR:Bone::ThighL));lengths[i]=(ankles[i]-tops[i]).length();}
        const float shared=.5f*(lengths[0]+lengths[1]),share=std::clamp(p.hanging,0.f,1.f)*.85f;
        for(int i=0;i<2;++i) {
            const QVector3D moved=(ankles[i]-tops[i]).normalized()*((shared-lengths[i])*share);
            ankles[i]+=moved;QMatrix4x4 by;by.translate(moved);auto &ski=out.bones[std::size_t(i?Bone::SkiR:Bone::SkiL)];ski=by*ski;
        }
    }

    const QVector3D chestUp=bent(chestAngle,1),chestFront=turned(chestAngle,p.twist,1),across=rotated(rotated(bodyRight,facing(chestAngle),p.bend*degree),chestUp,-p.twist*degree);
    for(int i=0;i<2;++i) {
        const int side=i?1:-1;
        const int arm=i?Bone::ArmR:Bone::ArmL,fore=i?Bone::ForearmR:Bone::ForearmL,hand=i?Bone::HandR:Bone::HandL;
        const QVector3D shoulder=out.bones[Bone::Chest].map(Skeleton::joint(arm));
        const float swing=(p.armSwing+side*p.armSplit)*degree,open=(p.armOut+(i?p.armRight:p.armLeft))*degree,bend=std::max(0.f,p.elbow+(i?p.elbowRight:p.elbowLeft))*degree;
        QVector3D upper=chestUp*-std::cos(swing)+chestFront*std::sin(swing);
        upper=upper*std::cos(open)+across*(side*std::sin(open));
        QVector3D towards=chestFront-upper*QVector3D::dotProduct(chestFront,upper);
        if(towards.lengthSquared()<1e-4f)towards=chestUp-upper*QVector3D::dotProduct(chestUp,upper);
        towards=rotated(towards.normalized(),upper,-side*p.elbowTurn*degree);
        const QVector3D lower=upper*std::cos(bend)+towards*std::sin(bend),lowerFront=towards*std::cos(bend)-upper*std::sin(bend);
        const QVector3D rest=Skeleton::armDirection(side);
        const QVector3D elbow=shoulder+upper*(Skeleton::upperArm*armScale),wrist=elbow+lower*(Skeleton::forearm*armScale);
        out.bones[std::size_t(arm)]=bodyBone(shoulder,-upper,towards,arm,armScale,-rest);
        out.bones[std::size_t(fore)]=bodyBone(elbow,-lower,lowerFront,fore,armScale,-rest);
        const float flap=(i?p.wristRight:p.wristLeft)*degree;
        out.bones[std::size_t(hand)]=place(wrist,-(lower*std::cos(flap)+lowerFront*std::sin(flap)),lowerFront*std::cos(flap)-lower*std::sin(flap),Skeleton::joint(hand),-rest);

        const int thigh=i?Bone::ThighR:Bone::ThighL,shin=i?Bone::ShinR:Bone::ShinL,boot=i?Bone::BootR:Bone::BootL;
        const QVector3D top=out.bones[Bone::Pelvis].map(Skeleton::joint(thigh)),ankle=ankles[i];
        const QVector3D line=ankle-top;
        const float length=std::clamp(line.length(),.12f,leg-.0005f);
        const QVector3D down=line.normalized();
        QVector3D pole=bootForward[i]+facing(p.torso)*.35f;
        if(const float behind=QVector3D::dotProduct(down,forward)-.55f;behind>0)pole+=up*(4.5f*behind); // sitting far behind the feet the knees point up
        pole-=down*QVector3D::dotProduct(pole,down);
        if(pole.lengthSquared()<1e-6f)pole=forward;
        pole.normalize();
        const float cosine=std::clamp((length*length+thighLength*thighLength-shinLength*shinLength)/(2*length*thighLength),-1.f,1.f);
        const QVector3D knee=top+down*(thighLength*cosine)+pole*(thighLength*std::sqrt(1-cosine*cosine));
        out.bones[std::size_t(thigh)]=bodyBone(top,top-knee,pole+down*.001f,thigh,legScale);
        out.bones[std::size_t(shin)]=bodyBone(knee,knee-ankle,pole,shin,legScale);
        out.bones[std::size_t(boot)]=place(ankle,bootUp[i],bootForward[i],Skeleton::joint(boot));
    }
    bendJoints(out,stature);
    return out;
}

QVector3D shoulderOf(const SkierTransforms &skier,int side) {return skier.bones[Bone::Chest].map(Skeleton::joint(side?Bone::ArmR:Bone::ArmL));}

void lean(SkierTransforms &skier,int i,const QVector3D &snow,const QVector3D &above,float weight)
{
    if(weight<.001f)return;
    const int side=i?1:-1,arm=i?Bone::ArmR:Bone::ArmL,fore=i?Bone::ForearmR:Bone::ForearmL,hand=i?Bone::HandR:Bone::HandL;
    const auto &chest=skier.bones[Bone::Chest];
    const QVector3D shoulder=shoulderOf(skier,i),elbowBefore=skier.bones[std::size_t(arm)].map(Skeleton::joint(fore)),wristBefore=skier.bones[std::size_t(fore)].map(Skeleton::joint(hand));
    const QVector3D rest=Skeleton::armDirection(side),handBefore=-skier.bones[std::size_t(hand)].mapVector(-rest).normalized();
    const QVector3D front=chest.mapVector(QVector3D(1,0,0)).normalized(),across=chest.mapVector(QVector3D(0,0,1)).normalized();
    constexpr float upper=Skeleton::upperArm,lower=Skeleton::forearm;
    // The hand swings round the shoulder to the snow and the arm reaches out on the way: the elbow
    // opens steadily instead of folding up first and snapping straight at the end.
    QVector3D from=wristBefore-shoulder,to=snow+above*.075f-shoulder;const float near=from.length(),far=to.length();from/=std::max(1e-4f,near);to/=std::max(1e-4f,far);
    const float apart=std::acos(std::clamp(QVector3D::dotProduct(from,to),-1.f,1.f));
    const QVector3D way=apart<1e-3f?to:(from*std::sin((1-weight)*apart)+to*std::sin(weight*apart))/std::sin(apart);
    QVector3D wrist=shoulder+way.normalized()*(near+(far-near)*weight),line=wrist-shoulder;
    // Near the end of its reach the arm straightens more and more slowly, as the shoulder takes over.
    constexpr float reach=(upper+lower)*.992f,soft=reach*.86f;const float wanted=line.length();
    const float hard=std::clamp(wanted,.16f,reach),eased=std::max(.16f,wanted<soft?wanted:soft+(reach-soft)*std::tanh((wanted-soft)/(reach-soft)));
    const float length=hard+(eased-hard)*std::min(1.f,weight*4),beyond=std::clamp((wanted-length)/.09f,0.f,1.f);line.normalize();wrist=shoulder+line*length;
    // The elbow points outwards and back, from where it was before.
    // Both directions count as whole ones, so the elbow never swings round through the middle.
    QVector3D was=elbowBefore-(shoulder+wristBefore)*.5f;was-=line*QVector3D::dotProduct(was,line);
    QVector3D outward=across*(.55f*side)-front*.65f+above*.25f;outward-=line*QVector3D::dotProduct(outward,line);
    if(was.lengthSquared()>1e-8f)was.normalize();if(outward.lengthSquared()>1e-8f)outward.normalize();
    const float towardsWanted=std::clamp(.15f+weight*1.1f,0.f,1.f);
    QVector3D pole=was*(1-towardsWanted)+outward*towardsWanted;
    if(pole.lengthSquared()<.04f)pole=outward+was*.2f+across*(.3f*side); // opposite: go round on the outside
    pole-=line*QVector3D::dotProduct(pole,line);if(pole.lengthSquared()<1e-6f)pole=across*float(side);pole.normalize();
    const float cosine=std::clamp((length*length+upper*upper-lower*lower)/(2*length*upper),-1.f,1.f);
    const QVector3D elbow=shoulder+line*(upper*cosine)+pole*(upper*std::sqrt(1-cosine*cosine));
    const QVector3D u=(elbow-shoulder).normalized(),l=(wrist-elbow).normalized();
    const auto towards=[&](const QVector3D &along){QVector3D t=l*3+front*.4f;t-=along*QVector3D::dotProduct(t,along);return (t-pole*(.5f*QVector3D::dotProduct(t,pole))).normalized();};
    skier.bones[std::size_t(arm)]=place(shoulder,-u,towards(u),Skeleton::joint(arm),-rest);
    skier.bones[std::size_t(fore)]=place(elbow,-l,towards(l)-pole*.6f,Skeleton::joint(fore),-rest);
    // The palm lies on the snow, the fingers point away from the body.
    QVector3D flat=snow-shoulder;flat-=above*QVector3D::dotProduct(flat,above);flat=(flat.lengthSquared()>1e-6f?flat.normalized():across*float(side))-above*.12f;
    // Out of reach of the palm only the fingers touch it.
    const QVector3D down=(snow-wrist).normalized()*.8f+l*.2f,fingers=(handBefore*(1-weight)+(flat*(1-beyond)+down*beyond)*weight+l*.15f).normalized();
    skier.bones[std::size_t(hand)]=place(wrist,-fingers,above*weight+towards(l)*(1-weight)+front*.01f,Skeleton::joint(hand),-rest);
    bendJoints(skier);
}

void resize(SkierTransforms &skier,const QVector3D &from,float size)
{
    if(std::abs(size-1)<1e-4f)return;
    QMatrix4x4 grow;grow.translate(from);grow.scale(size);grow.translate(-from);
    for(auto &bone:skier.bones)bone=grow*bone;
    for(QVector3D *point:{&skier.head,&skier.chest,&skier.pelvis})*point=from+(*point-from)*size;
}

BodyPoints pointsOf(const SkierTransforms &skier)
{
    BodyPoints p;const auto at=[&](int bone){return skier.bones[std::size_t(bone)].map(Skeleton::joint(bone));};
    p.waist=at(Bone::Lumbar);p.neck=at(Bone::Head);p.head=skier.bones[Bone::Head].map(Skeleton::joint(Bone::Head)+QVector3D(0,.13f,0));
    for(int i=0;i<2;++i) {
        p.hip[i]=at(i?Bone::ThighR:Bone::ThighL);p.shoulder[i]=at(i?Bone::ArmR:Bone::ArmL);p.elbow[i]=at(i?Bone::ForearmR:Bone::ForearmL);p.wrist[i]=at(i?Bone::HandR:Bone::HandL);
        p.knee[i]=at(i?Bone::ShinR:Bone::ShinL);p.ankle[i]=at(i?Bone::BootR:Bone::BootL);
        const int boot=i?Bone::BootR:Bone::BootL;p.toe[i]=skier.bones[std::size_t(boot)].map(Skeleton::joint(boot)+QVector3D(.17f,-Skeleton::ankle,0));
        const auto &ski=skier.bones[std::size_t(i?Bone::SkiR:Bone::SkiL)];
        p.skiTip[i]=ski.map(QVector3D(Skeleton::skiTip,0,0));p.skiTail[i]=ski.map(QVector3D(Skeleton::skiTip-Skeleton::skiLength,0,0));p.skiTop[i]=ski.map(QVector3D(-.17f,.035f+Skeleton::ankle,0));
    }
    return p;
}

SkierTransforms assemble(const BodyPoints &p)
{
    SkierTransforms out;const auto unit=[](const QVector3D &v,const QVector3D &otherwise){return v.lengthSquared()>1e-10f?v.normalized():otherwise;};
    const QVector3D hip=(p.hip[0]+p.hip[1])*.5f;
    const QVector3D pelvisUp=unit(p.waist-hip,{0,1,0}),pelvisFront=unit(QVector3D::crossProduct(pelvisUp,p.hip[1]-p.hip[0]),{1,0,0});
    const QVector3D trunk=unit(p.neck-p.waist,pelvisUp),across=unit(p.shoulder[1]-p.shoulder[0],p.hip[1]-p.hip[0]),trunkFront=unit(QVector3D::crossProduct(trunk,across),pelvisFront);
    const auto set=[&](int bone,const QMatrix4x4 &m){out.bones[std::size_t(bone)]=m;};
    set(Bone::Pelvis,place(hip,pelvisUp,pelvisFront,Skeleton::joint(Bone::Pelvis)));
    const QVector3D lumbarUp=unit(pelvisUp+trunk,trunk);
    set(Bone::Lumbar,place(p.waist,lumbarUp,unit(pelvisFront+trunkFront,trunkFront),Skeleton::joint(Bone::Lumbar)));
    const QVector3D chest=out.bones[Bone::Lumbar].map(Skeleton::joint(Bone::Chest)),chestUp=unit(p.neck-chest,trunk);
    set(Bone::Chest,place(chest,chestUp,trunkFront,Skeleton::joint(Bone::Chest)));
    const QVector3D headUp=unit(p.head-p.neck,chestUp);
    set(Bone::Head,place(p.neck,headUp,trunkFront,Skeleton::joint(Bone::Head)));
    out.up=headUp;out.gaze=unit(trunkFront-headUp*QVector3D::dotProduct(trunkFront,headUp),trunkFront);
    out.head=p.neck+out.up*.115f+out.gaze*.07f;out.chest=chest;out.pelvis=hip;
    for(int i=0;i<2;++i) {
        const int side=i?1:-1,arm=i?Bone::ArmR:Bone::ArmL,fore=i?Bone::ForearmR:Bone::ForearmL,hand=i?Bone::HandR:Bone::HandL;
        const QVector3D rest=Skeleton::armDirection(side),shoulder=out.bones[Bone::Chest].map(Skeleton::joint(arm));
        const QVector3D upper=unit(p.elbow[i]-shoulder,-chestUp),lower=unit(p.wrist[i]-p.elbow[i],upper);
        // The bend of the elbow gives the twist of the arm, a straight arm follows the chest.
        const QVector3D towards=unit((lower-upper*QVector3D::dotProduct(lower,upper))*6+(trunkFront-upper*QVector3D::dotProduct(trunkFront,upper))*.5f,trunkFront);
        const QVector3D lowerFront=unit(towards-lower*QVector3D::dotProduct(towards,lower),trunkFront),elbow=shoulder+upper*Skeleton::upperArm,wrist=elbow+lower*Skeleton::forearm;
        set(arm,place(shoulder,-upper,towards,Skeleton::joint(arm),-rest));
        set(fore,place(elbow,-lower,lowerFront,Skeleton::joint(fore),-rest));
        set(hand,place(wrist,-lower,lowerFront,Skeleton::joint(hand),-rest));
        const int thigh=i?Bone::ThighR:Bone::ThighL,shin=i?Bone::ShinR:Bone::ShinL,boot=i?Bone::BootR:Bone::BootL;
        const QVector3D top=out.bones[Bone::Pelvis].map(Skeleton::joint(thigh)),line=unit(p.ankle[i]-top,-pelvisUp);
        const QVector3D bend=p.knee[i]-top-line*QVector3D::dotProduct(p.knee[i]-top,line),pole=unit(bend*8+(pelvisFront-line*QVector3D::dotProduct(pelvisFront,line))*.3f,pelvisFront);
        set(thigh,place(top,top-p.knee[i],pole,Skeleton::joint(thigh)));
        const QVector3D shinUp=unit(p.knee[i]-p.ankle[i],pelvisUp);
        set(shin,place(p.knee[i],shinUp,pole,Skeleton::joint(shin)));
        const QVector3D sole=unit(p.toe[i]-p.ankle[i],pole),r=unit(QVector3D::crossProduct(sole,shinUp),across),front=rotated(sole,r,std::atan2(Skeleton::ankle,.17f));
        set(boot,place(p.ankle[i],QVector3D::crossProduct(r,front),front,Skeleton::joint(boot)));
        const QVector3D f=unit(p.skiTip[i]-p.skiTail[i],pelvisFront),binding=p.skiTail[i]+f*(Skeleton::skiLength-Skeleton::skiTip),above=p.skiTop[i]-binding;
        const QVector3D u=unit(above-f*QVector3D::dotProduct(above,f),{0,1,0});
        set(i?Bone::SkiR:Bone::SkiL,basis(f,u,QVector3D::crossProduct(f,u),binding));
    }
    bendJoints(out);
    return out;
}

}
