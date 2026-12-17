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
struct Seat {float x=0,y=0,z=0,turn=0,wish=0;}; // wish: how late somebody takes this place, the best ones go first
// How big the stands are and which share of their places is taken. The level is the one that
// the user chooses: 0 nobody, 60 the usual stands full, 100 as many people as the hill can hold.
struct Turnout {int stands=0;double full=1;};
Turnout turnout(int level);
// The usual level for a hill of this country (three letters, ISO) and size, 0..100.
int usualTurnout(const QString &country,double hs,bool summer);
// A spectator as the graphics card sees them.
struct Spectator {float x=0,y=0,z=0,size=1,turn=0,seed=0,team=-1,carries=0;};

// Friends stand together, so one flag fills a block and not every tenth seat.
// The same order as the seats.
QVector<Spectator> seatAudience(const QVector<Seat> &seats,const Audience *audience);
// Two colours of a flag for hats and scarves.
std::pair<QVector3D,QVector3D> mainColours(const QImage &flag);
Mesh buildNeighbour(int detail); // the same person close to the camera, 0: very close, 2: across a stand, see Fan.cpp: further parts of uv.x are scarf 9, eye 10, lashes 11, lips 12, mouth 14, a scarf held up 15, pompom 16, short hair 17, boots 18, frame of the glasses 19, long hair 20, collar 21, peak of a cap 22, hood 23, lenses 24, phone 25
Mesh buildSpectator(int detail); // 0: from near, 2: a few triangles for the great mass; uv.x: jacket 0, trousers 1, head 2, hat 3, left arm 4, right arm 5, hands 6 and 7, pole 8

// How loud it is on the stands at this moment, 0..1. It never tells more than the picture does.
double excitement(const JumpAnimation *animation,const Frame &frame,double toBeat);
// Nobody claps before the jump or during it: applause starts on the landing, after a fall when the athlete gets up.
bool applauds(const JumpAnimation *animation,const Frame &frame);

}
