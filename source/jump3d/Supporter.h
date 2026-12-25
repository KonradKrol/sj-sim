#pragma once
#include "Cameras.h"
#include "Mesh.h"
#include "Crowd.h"
#include <QHash>

namespace Jump3D {

// What the viewer does as one of the fans, from the keys and the mouse.
struct SupporterWish {
    int stand=-1;                // which of Supporter::stands, -1: the one with the most people
    int arrivals=0;              // another number takes the viewer there, also to the stand where they began
    QPointF walk;                // right, ahead: -1..1 each
    bool hurry=false;
    double yaw=0,pitch=0;        // degrees turned with the mouse since the start
    double zoom=1;
    bool followJumper=true;
    bool seated=false;
    bool hop=false;              // the key is held: jumps as long as it is
    bool horn=false;             // blows as long as it is held
    int beats=0,shouts=0;        // how many times so far
};

// A fan on the stands seen with the fan's own eyes: walks between the places, looks after the jumper
// unless the viewer looks around, hops, and holds a trumpet or a drum while they are used.
class Supporter {
public:
    // A stand of the hill, named as it is seen from the outrun by somebody who looks up the hill.
    struct Stand {
        enum Side {Left,Middle,Right,SlopeLeft,SlopeRight};
        int side=Left,number=1,of=1; // the number of those on the same side, from the top of the hill or from the left
        int ground=0;                // stands with the same number are reached from each other on foot
        QVector<int> seats;
    };
    void setScene(const HillScene *scene,const HillGeometry &hill);
    static QVector<Stand> stands(const HillScene &scene,const HillGeometry &hill);
    int count() const {return int(m_stands.size());}
    const QVector<Stand> &all() const {return m_stands;}
    int stand() const {return m_here;} // where the fan is now, also after walking over from another one
    View update(const SupporterWish &wish,const QVector3D &jumper,bool jumping,double seconds,bool reduced);
    const Mesh &props() const {return m_props;} // what the fan holds, in the world
    QMatrix4x4 carried() const {return m_carried;} // takes a point that moves with the head to where it was one picture ago
    float spirit() const {return m_spirit;} // 0..1: how much the fan makes the neighbours join in
    QVector3D feet() const {return m_at;}
private:
    void enter(int stand);
    bool floor(float x,float z,float &y,int *seat=nullptr) const;
    void hold(const View &view,float clock,bool reduced);
    QVector<Seat> m_seats;QVector<Stand> m_stands;QVector<int> m_standOf;QHash<QPair<int,int>,QVector<int>> m_cells;
    int m_wanted=-1,m_arrivals=0,m_here=0;bool m_placed=false;QVector3D m_at,m_speed;float m_floor=0,m_seat=0,m_up=0,m_rise=0,m_stride=0,m_dip=0;
    double m_yaw=0,m_pitch=0,m_wishYaw=0,m_wishPitch=0,m_free=99;bool m_ready=false;
    int m_beats=0,m_shouts=0;float m_horn=0,m_drum=0,m_arms=0,m_hornFor=0,m_drumFor=0,m_armsFor=0,m_hit=9;int m_hand=0;float m_spirit=0,m_fist=0;
    double m_clock=0;QMatrix4x4 m_head,m_carried;Mesh m_props;
};

}
