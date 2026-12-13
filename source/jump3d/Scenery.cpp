#include "Scenery.h"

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

const Scenery &Scenery::byId(const QString &id)
{
    for(const auto &scenery:all())if(scenery.id==id)return scenery;
    return all().first();
}

}
