#include "Scenery.h"
#include <algorithm>

namespace Jump3D {

const QVector<Scenery> &Scenery::all()
{
    static const QVector<Scenery> list=[] {
        QVector<Scenery> result;
        Scenery night;night.id="night";night.haze=.55f;night.sunDirection=QVector3D(.92f,.05f,.38f).normalized();
        night.floodlights=1;night.stars=1;night.clouds=.55f;night.zenith={.0045f,.0095f,.027f};night.horizon={.040f,.064f,.125f};night.glow={.080f,.048f,.060f};
        night.ambientAbove={.034f,.056f,.105f};night.ambientBelow={.016f,.024f,.042f};night.exposure=1;
        result.append(night);
        Scenery dusk=night;dusk.id="dusk";dusk.stars=.25f;dusk.clouds=.70f;dusk.gradient=.36f;dusk.floodlights=.80f;dusk.hillGlow=.8f;dusk.haze=.5f;
        dusk.zenith={.030f,.068f,.190f};dusk.horizon={.20f,.25f,.44f};dusk.glow={.95f,.36f,.20f};
        dusk.ambientAbove={.105f,.155f,.290f};dusk.ambientBelow={.090f,.110f,.180f};dusk.exposure=.96f;
        result.append(dusk);
        Scenery gold;gold.id="golden";gold.sunDirection=QVector3D(.80f,.245f,.50f).normalized();gold.sunColour={1.75f,1.06f,.56f};gold.sunShadows=true;
        gold.floodlights=.03f;gold.clouds=.62f;gold.gradient=.40f;gold.hillGlow=.02f;gold.haze=.05f;
        gold.zenith={.085f,.175f,.400f};gold.horizon={.52f,.47f,.49f};gold.glow={.95f,.50f,.18f};
        gold.ambientAbove={.200f,.285f,.470f};gold.ambientBelow={.250f,.235f,.270f};gold.exposure=.84f;
        result.append(gold);
        Scenery day;day.id="day";day.sunDirection=QVector3D(.34f,.70f,.58f).normalized();day.sunColour={1.62f,1.50f,1.30f};day.sunShadows=true;
        day.floodlights=0;day.clouds=.75f;day.gradient=.46f;day.hillGlow=0;day.haze=0;
        day.zenith={.070f,.195f,.520f};day.horizon={.50f,.66f,.90f};day.glow={.10f,.08f,.04f};
        day.ambientAbove={.230f,.330f,.520f};day.ambientBelow={.330f,.350f,.400f};day.exposure=.74f;
        result.append(day);
        return result;
    }();
    return list;
}

Environment Environment::at(int month,int day)
{
    Environment e;const int date=month*100+day;
    // Snow on the hill from November to the beginning of April, plastic for the rest of the year.
    e.plastic=date>=411 && date<1101;
    e.season=date>=1115 || date<321?Winter:date<601?Spring:date<915?Summer:Autumn;
    e.snow=e.plastic?0.f:date<1115 && date>=1101?.25f:date<1201 && date>=1115?.60f:date<401 && date>=301?.75f:date<411 && date>=401?.45f:1.f;
    e.weather=e.plastic?Dry:LightSnow;
    return e;
}

Scenery Scenery::in(const Environment &e) const
{
    Scenery s=*this;const auto mix=[](const QVector3D &a,const QVector3D &b,float f){return a+(b-a)*f;};
    // Grass and dark mats throw back much less light than snow.
    const float ground=e.plastic?.82f*e.snow:.55f+.45f*e.snow,bright=.26f+.74f*ground;
    s.ambientBelow=mix(QVector3D(s.ambientBelow.x()*.9f,s.ambientBelow.y()*1.04f,s.ambientBelow.z()*.62f),s.ambientBelow,ground)*bright;
    s.hillGlow*=e.plastic?.34f:1;s.exposure*=1+(s.floodlights<.5f?.34f:.22f)*(1-bright);
    // Clouds take the sun and the colours away and spread the light evenly.
    constexpr float veils[]{0,0,.86f,.80f,.90f},mists[]{0,0,.0036f,.0015f,.0080f};
    const int weather=std::clamp(e.weather,0,4);const float veil=veils[weather];s.mist=mists[weather];
    const float light=.2126f*s.horizon.x()+.7152f*s.horizon.y()+.0722f*s.horizon.z()+.10f*(s.sunColour.x()+s.sunColour.y())*.5f;const bool dark=s.floodlights>.5f;const QVector3D grey(light*(dark?.70f:.95f),light*(dark?.88f:1.f),light*(dark?1.32f:1.07f)); // clouds at night stay blue
    s.zenith=mix(s.zenith,grey*.78f,veil);s.horizon=mix(s.horizon,grey,veil*.9f);s.glow*=1-.92f*veil;s.stars*=std::max(0.f,1-1.3f*veil);s.gradient=s.gradient+(.75f-s.gradient)*veil;
    const float above=s.ambientAbove.y();s.ambientAbove=mix(s.ambientAbove,QVector3D(above*.88f,above,above*1.16f)*(1+.75f*std::min(1.f,s.sunColour.y())),veil);
    s.ambientBelow*=1+.35f*veil*std::min(1.f,s.sunColour.y());s.sunColour*=1-.93f*veil;s.clouds*=1-veil;s.haze*=1+1.4f*veil;
    return s;
}

const Scenery &Scenery::byId(const QString &id)
{
    for(const auto &scenery:all())if(scenery.id==id)return scenery;
    return all().first();
}

}
