#pragma once
#include <QString>
#include <QVector3D>
#include <QVector>

namespace Jump3D {

// What surrounds the hill. It can change at any moment, also during a competition.
struct Environment {
    enum Season {Winter,Spring,Summer,Autumn};
    enum Weather {Dry,LightSnow,HeavySnow,Rain,Fog};
    int season=Winter,weather=LightSnow;
    float snow=1;       // share of the surroundings covered with snow; a hill in snow is always white
    bool plastic=false; // the jumpers land on wet summer mats
    static Environment at(int month,int day); // what a hill usually looks like on this day
    bool operator==(const Environment &o) const {return season==o.season && weather==o.weather && snow==o.snow && plastic==o.plastic;}
    bool operator!=(const Environment &o) const {return !(*this==o);}
};

// Time of day: everything about light that is not attached to the hill.
struct Scenery {
    QString id;
    QVector3D sunDirection{0,1,0},sunColour;
    bool sunShadows=false;
    float floodlights=1,stars=0,clouds=.4f,gradient=.42f,hillGlow=1,haze=1,exposure=1;
    float mist=0,valley=0,veil=0; // additional density of the air, of the mist that lies on the outrun, how much of the sky is covered
    float usual=.3f; // how bright the pictures of this hour usually are, for the exposure
    QVector3D zenith,horizon,glow,ambientAbove,ambientBelow;
    Scenery in(const Environment &environment) const; // the same hour under these clouds and above this ground
    static const QVector<Scenery> &all();
    static const Scenery &byId(const QString &id); // the first one when unknown
};

}
