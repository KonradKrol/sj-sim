#pragma once
#include "HillGeometry.h"
#include "Renderer.h"
#include <QStringList>
#include <QVector>
#include <memory>

namespace Jump3D {

class JumpAnimation;

// The pictures of a television programme around a competition: a calm drone over the hill, the stands,
// the inrun from the top. Only now and then something wilder, or a forerunner seen from far away.
enum class ProgrammeShot {Approach,Down,Up,Table,Inrun,Panorama,Stands,Fans,Tricks,Forerunner,ForerunnerEyes,Count};

class Programme {
public:
    static constexpr double usual=11; // seconds that a calm shot is planned for; it never quite stops afterwards
    static constexpr double wild=12.5; // and the one with the tricks
    void setScene(const HillScene *scene,const HillGeometry &hill);
    // seconds: since the shot began. skier: of a forerunner, null when nobody jumps. calm: without any movement.
    View view(ProgrammeShot shot,quint32 seed,double seconds,const QVector3D *skier,bool calm) const;
    // Which shot goes with a card; the ones used last are avoided.
    static ProgrammeShot forCard(const QString &card,const QVector<ProgrammeShot> &used,quint32 seed,bool people,bool dark=false);
    bool crowded() const {return !m_front.isEmpty();}
private:
    float ground(float x,float z) const;
    View calmShot(ProgrammeShot shot,quint32 seed,float side,double p,const QVector3D *skier) const;
    float clearSide(ProgrammeShot shot,quint32 seed) const; // the side of the hill from which no mast stands in the picture
    View tricks(quint32 seed,double seconds) const;
    const HillScene *m_scene=nullptr;
    HillGeometry m_hill;
    struct Group {QVector3D front,middle,toward,along,before;float wide=0;}; // of people: where a camera can stand before them
    QVector<Group> m_front;
};

}
