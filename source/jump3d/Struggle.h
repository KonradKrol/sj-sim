#pragma once
#include "SkierPose.h"
#include <QVector>
#include <array>

namespace Jump3D {

// The fight for the balance after the touchdown. A standing body is a pendulum that falls over by
// itself: it goes faster and faster to one side until the jumper notices, answers too late, too much
// or too little, and keeps that answer until the next one. The snow adds blows of its own. Nothing
// here swings to and fro by a rule; what a landing looks like follows from its seed.
class Struggle {
public:
    struct Cause {
        double amount=0;             // 0..1: how badly the jumper is out of balance
        double sideways=0,backwards=0; // which way, 0..1 each
        double side=1;               // the side of the first fall, +1 is the right one
        double impact=3;             // m/s against the snow
    };
    void build(const Cause &cause,quint64 seed);
    void apply(Pose &pose,double seconds) const; // seconds after the touchdown
    double length() const {return m_states.size()*step;}
    struct Stamp {double time;bool right;float strength;}; // a ski that comes back to the snow
    const QVector<Stamp> &stamps() const {return m_stamps;}
private:
    enum Part {Roll,Pitch,Bend,Shift,Sink,Twist,Look,Nod,OutL,OutR,SwingL,SwingR,ElbowL,ElbowR,RaiseL,RaiseR,TiltL,TiltR,OpenL,OpenR,Wide,Ahead,Count};
    static constexpr double step=1/240.;
    QVector<std::array<float,Count>> m_states;
    QVector<Stamp> m_stamps;
};

}
