#pragma once
#include "JumpAnimation.h"
#include "Mesh.h"
#include <QImage>
#include <QVector>
#include <QVector4D>

namespace Jump3D {

// Who came to watch: flags of the countries on the start list and how many people carry each.
// The first one is the country of the hill.
struct Audience {
    static constexpr int most=12;
    QVector<QImage> flags;
    QVector<float> shares;
};
// One place on the stands, turned towards the hill.
struct Seat {float x=0,y=0,z=0,turn=0;};
// A spectator as the graphics card sees them.
struct Spectator {float x=0,y=0,z=0,size=1,turn=0,seed=0,team=-1,carries=0;};

// Friends stand together, so one flag fills a block and not every tenth seat.
QVector<Spectator> seatAudience(const QVector<Seat> &seats,const Audience *audience);
// Two colours of a flag for hats and scarves.
std::pair<QVector3D,QVector3D> mainColours(const QImage &flag);
Mesh buildSpectator(bool detailed); // uv.x: jacket 0, trousers 1, head 2, hat 3, left arm 4, right arm 5, hands 6 and 7, pole 8

// How loud it is on the stands at this moment, 0..1. It never tells more than the picture does.
double excitement(const JumpAnimation *animation,const Frame &frame,double toBeat);

}
