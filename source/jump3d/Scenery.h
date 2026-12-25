#pragma once
#include <QString>
#include <QDate>
#include <QStringList>
#include <QVector3D>
#include <QVector>

namespace Jump3D {
struct HillCertificate;

// What surrounds the hill. It can change at any moment, also during a competition.
struct Environment {
    enum Season {Winter,Spring,Summer,Autumn};
    enum Weather {Dry,LightSnow,HeavySnow,Rain,Fog,Clouds,Overcast,Thunder,Drifting,Frost,SeaOfFog,Blizzard,Downpour,Heat,WeatherCount};
    // Everything that belongs to one kind of weather, in the picture and in the sound only.
    struct Air {
        float veil=0,gloom=0;         // how much of the sky is one layer of clouds and how dark it is
        float mist=0,valley=0;        // density of the air, of the mist that lies on the outrun
        float fall=0,size=1;          // flakes or drops: how many and how big
        bool wet=false;
        float blow=0;                 // m/s of wind added to the one of the competition, along its direction
        float drift=0,broken=0;       // snow that runs over the ground; single clouds whose shadows cross the hill
        float frost=0,heat=0,pour=0,thunder=0,sea=0; // crystals in the air, trembling air, rain on the lens, lightning, fog below the table
        float clear=0;                // how clear the air far away is: the mountains around stand out on a fine day
    };
    static const Air &air(int weather);
    Air felt() const; // the air of the weather with the wind and the fog of the viewer over it
    Environment suited() const; // a heat wave is shown in summer, a snowstorm in winter
    static bool needsSnow(int weather) {return weather==LightSnow || weather==HeavySnow || weather==Drifting || weather==Frost || weather==Blizzard;}
    int season=Winter,weather=LightSnow;
    float snow=1;       // share of the surroundings covered with snow; a hill in snow is always white
    bool plastic=false; // the jumpers land on wet summer mats
    // Chosen by the viewer over every weather, 0..1: wind in the surroundings and thicker air.
    // Only the picture and the sound; the wind of the competition stays as it is.
    float gale=0,fog=0;
    int solarMinute=-1; // apparent solar time, -1 selects a preset
    int localToSolar(int minute,const HillCertificate &site) const;
    QDate date; // valid for a dated event, empty for hand-picked seasons
    static Environment at(const QDate &date,const HillCertificate *site);
    static Environment at(int month,int day); // what a hill usually looks like on this day
    bool operator==(const Environment &o) const {return solarMinute==o.solarMinute && date==o.date && season==o.season && weather==o.weather && snow==o.snow && plastic==o.plastic && gale==o.gale && fog==o.fog;}
    bool operator!=(const Environment &o) const {return !(*this==o);}
};

// Lightning of a thunderstorm. Everybody who asks for the same second gets the same one.
struct Lightning {
    qint64 number=0;                  // 0: none yet
    double since=0;                   // seconds after it
    float close=0,bearing=0;          // 0..1; radians
    static Lightning last(double second);
    float glare(bool gentle) const;   // 0..1 at this moment; gentle: a slow glow instead of flashes
    double delay() const {return .5+4.2*(1-close);} // until the thunder is heard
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
    Environment::Air air;
    Scenery in(const Environment &environment) const; // the same hour under these clouds and above this ground
    static const QVector<Scenery> &all();
    static QStringList ofTheDay(); // names of all of them, from dawn to night
    static const Scenery &byId(const QString &id); // the first one when unknown
};

}
