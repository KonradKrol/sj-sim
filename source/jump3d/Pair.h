#pragma once
#include "JumpAnimation.h"
#include <memory>

namespace Jump3D {

// Two athletes of a knockout pair meet at the bottom of the outrun: the one who jumped first waits
// there and watches the other one, glides over once they come to a stop, and both greet each other.
class PairMeeting {
public:
    enum Greeting {HighFive,LowFive,FistBump,Handshake,Nod,GreetingCount};
    PairMeeting(std::shared_ptr<const JumpAnimation> first,const JumpAnimation &second,const HillGeometry &hill,int greeting=-1);
    bool canGreet() const {return m_canGreet;}
    static constexpr double greetingLength=1.65;
    int greeting() const {return m_greeting;}
    const QVariantMap &firstOutfit() const {return m_first->script().outfit;}
    double setsOff() const {return m_go;}
    double arrives() const {return m_arrive;}
    double greets() const {return m_greet;}
    double done() const {return m_greet+greetingLength;}
    // The second athlete: their own frame until the first one comes close, then turned towards them.
    Frame second(const Frame &own) const;
    // The athlete who waits, at a second of the second jump.
    SkierTransforms first(double time,const QVector3D &secondHead) const;
    // Hands meet where the greeting puts them.
    void touch(SkierTransforms &first,SkierTransforms &second,double time) const;
    QVector3D firstFeet(double time) const;
private:
    float heading(double time) const; // of the first athlete
    std::shared_ptr<const JumpAnimation> m_first;
    HillGeometry m_hill;
    Frame m_firstRest,m_secondRest; // both standing still, as their own jumps left them
    QVector3D m_wait,m_meet,m_secondFeet;
    float m_waitHeading=180,m_meetHeading=0,m_secondHeading=0,m_inner=1; // inner: +1 the first stands on the right of the second
    double m_go=0,m_arrive=0,m_greet=0;
    int m_greeting=HighFive;
    float m_seed=0;
    bool m_canGreet=true;
};

}
