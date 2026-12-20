#pragma once
#include "HillGeometry.h"
#include "SkierPose.h"
#include <QVector>
#include <array>

namespace Jump3D {

// A fall after the landing. The body is a set of joints with mass: they hit the snow, rub
// against it and pull each other, while weak muscles brace and protect the athlete. The skis
// can come off and slide on their own. The same seed always gives the same fall.
class Tumble {
public:
    // Two moments of the flight give the positions and the movement of the joints at the touchdown, `flying` the speed of the whole.
    void build(const HillGeometry &hill,const SkierTransforms &before,const SkierTransforms &touch,double interval,const QVector3D &flying,double groundAngle,quint64 seed);
    bool isEmpty() const {return m_frames.isEmpty();}
    double rest() const {return m_rest;}         // the body stops, seconds after the touchdown
    double bodyContact() const {return m_contact;} // hips, trunk or head reach the snow
    double length() const {return m_frames.size()/rate;}
    struct Motion {QVector3D position;double speed=0,contact=0;}; // point of the snow below the hips; contact 0..1
    Motion motion(double seconds) const;
    SkierTransforms at(double seconds) const;
    static constexpr double rate=120; // stored frames per second
private:
    struct Stored {BodyPoints points;QVector3D position;float speed=0,contact=0;};
    QVector<Stored> m_frames;
    std::array<QVector3D,BodyPoints::count> m_offset{}; // from the simple joints to the pose of the flight
    double m_rest=0,m_contact=0;
};

}
