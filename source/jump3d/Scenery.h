#pragma once
#include <QString>
#include <QVector3D>
#include <QVector>

namespace Jump3D {

// Time of day: everything about light that is not attached to the hill.
struct Scenery {
    QString id;
    QVector3D sunDirection{0,1,0},sunColour;
    bool sunShadows=false;
    float floodlights=1,stars=0,clouds=.4f,gradient=.42f,hillGlow=1,haze=1,exposure=1;
    QVector3D zenith,horizon,glow,ambientAbove,ambientBelow;
    static const QVector<Scenery> &all();
    static const Scenery &byId(const QString &id); // the first one when unknown
};

}
