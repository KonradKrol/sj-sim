#include "Scenery.h"
#include "HillCertificate.h"
#include <QTimeZone>
#include <QDateTime>
#include <QHash>
#include <algorithm>
#include <array>
#include <cmath>

namespace Jump3D {

const QVector<Scenery> &Scenery::all()
{
    static const QVector<Scenery> list=[] {
        QVector<Scenery> result;
        Scenery night;night.id="night";night.haze=.55f;night.sunDirection=QVector3D(.92f,.05f,.38f).normalized();
        night.floodlights=1;night.stars=1;night.clouds=.55f;night.zenith={.0050f,.0082f,.0165f};night.horizon={.044f,.056f,.084f};night.glow={.085f,.058f,.046f};
        night.ambientAbove={.041f,.054f,.078f};night.ambientBelow={.018f,.0235f,.033f};night.exposure=1.18f;night.usual=.20f;
        result.append(night);
        Scenery dusk=night;dusk.id="dusk";dusk.stars=.25f;dusk.clouds=.70f;dusk.gradient=.36f;dusk.floodlights=.80f;dusk.hillGlow=.8f;dusk.haze=.5f;
        dusk.zenith={.036f,.066f,.145f};dusk.horizon={.22f,.25f,.36f};dusk.glow={.72f,.34f,.21f};
        dusk.ambientAbove={.118f,.152f,.236f};dusk.ambientBelow={.092f,.108f,.150f};dusk.exposure=.96f;dusk.usual=.25f;
        result.append(dusk);
        Scenery gold;gold.id="golden";gold.sunDirection=QVector3D(.80f,.245f,.50f).normalized();gold.sunColour={1.62f,1.14f,.78f};gold.sunShadows=true;
        gold.floodlights=.03f;gold.clouds=.62f;gold.gradient=.40f;gold.hillGlow=.02f;gold.haze=.05f;
        gold.zenith={.100f,.175f,.330f};gold.horizon={.50f,.48f,.49f};gold.glow={.74f,.44f,.20f};
        gold.ambientAbove={.205f,.272f,.385f};gold.ambientBelow={.232f,.225f,.250f};gold.exposure=.84f;gold.usual=.36f;
        result.append(gold);
        Scenery day;day.id="day";day.sunDirection=QVector3D(.34f,.70f,.58f).normalized();day.sunColour={1.72f,1.60f,1.43f};day.sunShadows=true;
        day.floodlights=0;day.clouds=.75f;day.gradient=.46f;day.hillGlow=0;day.haze=0;
        day.zenith={.105f,.205f,.420f};day.horizon={.54f,.65f,.80f};day.glow={.10f,.08f,.04f};
        day.ambientAbove={.215f,.278f,.385f};day.ambientBelow={.262f,.276f,.302f};day.exposure=.70f;day.usual=.53f;
        result.append(day);
        // Dawn: the sun just above the hills on the other side, cold light and morning mist, the floodlights still on a little.
        Scenery dawn;dawn.id="dawn";dawn.sunDirection=QVector3D(-.72f,.10f,.68f).normalized();dawn.sunColour={1.25f,.86f,.70f};dawn.sunShadows=true;
        dawn.floodlights=.18f;dawn.clouds=.58f;dawn.gradient=.42f;dawn.hillGlow=.10f;dawn.haze=.32f;
        dawn.zenith={.070f,.115f,.245f};dawn.horizon={.46f,.40f,.46f};dawn.glow={.78f,.46f,.40f};
        dawn.ambientAbove={.150f,.185f,.270f};dawn.ambientBelow={.165f,.170f,.205f};dawn.exposure=.98f;dawn.usual=.30f;
        result.append(dawn);
        // Noon: the highest sun of the day, the shortest shadows and the hardest light.
        Scenery noon=day;noon.id="noon";noon.sunColour={1.80f,1.72f,1.58f};noon.clouds=.70f;noon.zenith={.090f,.195f,.430f};noon.horizon={.56f,.68f,.84f};
        noon.ambientAbove={.225f,.290f,.400f};noon.exposure=.66f;noon.usual=.56f;
        result.append(noon);
        // Late afternoon: between the day and the golden hour, a lower and slightly warm sun.
        Scenery late=day;late.id="afternoon";late.sunDirection=QVector3D(.84f,.30f,.46f).normalized();late.sunColour={1.70f,1.42f,1.10f};
        late.clouds=.70f;late.gradient=.44f;late.zenith={.100f,.190f,.385f};late.horizon={.55f,.58f,.66f};late.glow={.40f,.26f,.12f};
        late.ambientAbove={.210f,.272f,.380f};late.ambientBelow={.250f,.252f,.278f};late.exposure=.76f;late.usual=.46f;
        result.append(late);
        // Morning: the sun already over the ridges, still low and clear, a little mist left in the valley, long shadows.
        Scenery morning=day;morning.id="morning";morning.sunDirection=QVector3D(-.62f,.34f,.71f).normalized();morning.sunColour={1.66f,1.43f,1.20f};
        morning.clouds=.66f;morning.gradient=.44f;morning.haze=.10f;morning.zenith={.092f,.182f,.385f};morning.horizon={.53f,.59f,.70f};morning.glow={.34f,.25f,.16f};
        morning.ambientAbove={.200f,.262f,.375f};morning.ambientBelow={.240f,.250f,.282f};morning.exposure=.78f;morning.usual=.46f;
        result.append(morning);
        // Early afternoon, about two o'clock: the light of noon, softer and from the side.
        Scenery early=day;early.id="early";early.sunDirection=QVector3D(.66f,.52f,.54f).normalized();early.sunColour={1.76f,1.58f,1.34f};
        early.clouds=.72f;early.gradient=.45f;early.zenith={.096f,.196f,.412f};early.horizon={.55f,.64f,.77f};early.glow={.20f,.14f,.07f};
        early.ambientAbove={.216f,.280f,.388f};early.ambientBelow={.258f,.268f,.294f};early.exposure=.71f;early.usual=.51f;
        result.append(early);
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
    // The usual weather of the day, the same for the same date: mostly sun or sun and clouds, sometimes grey
    // or snowing in winter, rarely a grey day in summer.
    const unsigned roll=((unsigned(date)*2654435761u)>>16)%100;
    e.weather=e.plastic?(roll<62?Dry:roll<88?Clouds:Overcast):(roll<38?Dry:roll<62?Clouds:roll<84?LightSnow:Overcast);
    return e;
}

// IANA zones for the venues in the hill pack. Multi-zone countries use the
// regions of their jumping hills. Elsewhere estimate the time zone by longitude.
static QByteArray venueZone(const QString &country,double lon)
{
    static const QHash<QString,QByteArray> zones{
        {"AUT","Europe/Vienna"},{"CHN","Asia/Shanghai"},{"CZE","Europe/Prague"},
        {"EST","Europe/Tallinn"},{"FIN","Europe/Helsinki"},{"FRA","Europe/Paris"},
        {"DEU","Europe/Berlin"},{"CHE","Europe/Zurich"},{"GER","Europe/Berlin"},{"ISL","Atlantic/Reykjavik"},{"ITA","Europe/Rome"},
        {"JPN","Asia/Tokyo"},{"KAZ","Asia/Almaty"},{"KOR","Asia/Seoul"},
        {"NOR","Europe/Oslo"},{"POL","Europe/Warsaw"},{"ROU","Europe/Bucharest"},
        {"SLO","Europe/Ljubljana"},{"SUI","Europe/Zurich"},{"SVK","Europe/Bratislava"},
        {"SWE","Europe/Stockholm"},{"TUR","Europe/Istanbul"}
    };
    if(country=="USA")return lon < -115?"America/Los_Angeles":lon < -102?"America/Denver":lon < -85?"America/Chicago":"America/New_York";
    if(country=="CAN")return lon < -117?"America/Vancouver":lon < -105?"America/Edmonton":"America/Toronto";
    if(country=="RUS")return lon<50?"Europe/Moscow":"Asia/Yekaterinburg";
    return zones.value(country);
}

int Environment::localToSolar(int minute,const HillCertificate &site) const
{
    if(minute<0 || !date.isValid())return -1;
    const auto id=venueZone(site.country,site.longitude.value_or(0));
    const QTimeZone zone=id.isEmpty()?QTimeZone():QTimeZone(id);
    const int offset=zone.isValid()?QDateTime(date,QTime(minute/60,minute%60),zone).offsetFromUtc()/60:
        qRound(site.longitude.value_or(0)/15.)*60;
    const double g=6.283185307*(date.dayOfYear()-1+(minute-720)/1440.)/date.daysInYear();
    const double equation=229.18*(.000075+.001868*std::cos(g)-.032077*std::sin(g)
        -.014615*std::cos(2*g)-.040849*std::sin(2*g));
    const int correction=site.longitude?qRound(4*site.longitude.value())-offset:0;
    return (minute+correction+qRound(equation)+2880)%1440;
}

Environment Environment::at(const QDate &date,const HillCertificate *site)
{
    if(!date.isValid())return {};
    const auto local=site && site->latitude && *site->latitude<0?date.addMonths(6):date;
    Environment e=at(local.month(),local.day());
    e.date=date;
    if(!site || !site->latitude)return e;

    // Synthetic regional weather, independent of the RNG used for the competition.
    // Nearby venues see the same broad fronts. Elevation changes the rain/snow boundary.
    const double lat=*site->latitude,lon=site->longitude.value_or(0),height=site->altitude.value_or(0);
    const double t=date.toJulianDay()-2451545.;
    const double winter=std::cos(6.283185307*(local.dayOfYear()-20)/local.daysInYear());
    const double mean=29.-.40*std::abs(lat)-.006*height-(.23*std::abs(lat))*winter;
    const double air=mean+3.8*std::sin(.63*t-.14*lon+.19*lat)+2.3*std::cos(.83*t+.31*lat+.10*lon);
    const double front=.52*std::sin(.91*t-.24*lon-.13*lat)+.31*std::cos(1.57*t+.38*lat)+.17*std::sin(2.42*t+.43*lon);
    // Keep the calendar surface for the competition. Surrounding slopes can be bare.
    e.snow=e.plastic?0.f:float(std::clamp((6.-.75*mean-.25*air)/9.,0.,1.));
    if(front>.35)e.weather=!e.plastic && air<1.5?(front>.77?HeavySnow:LightSnow):Rain;
    else if(front>.09)e.weather=Overcast;
    else if(front>-.27)e.weather=Clouds;
    else e.weather=Dry;
    return e;
}

const Environment::Air &Environment::air(int weather)
{
    static const std::array<Air,WeatherCount> all=[] {
        std::array<Air,WeatherCount> a;const auto set=[&](int kind,float veil,float gloom,float mist,float valley,float fall,float size){a[std::size_t(kind)]={veil,gloom,mist,valley,fall,size};return &a[std::size_t(kind)];};
        set(Dry,0,0,0,.0016f,0,1)->clear=1;set(LightSnow,0,0,0,.0022f,1,1);set(HeavySnow,.86f,0,.0036f,.0036f,2.5f,1.9f);
        set(Rain,.80f,0,.0015f,.0034f,1.5f,1)->wet=true;set(Fog,.90f,0,.0080f,.0022f,.25f,1);
        Air *x=set(Clouds,0,0,0,.0012f,0,1);x->blow=3;x->broken=1;x->clear=.7f;
        x=set(Overcast,.92f,.46f,.0002f,.0014f,0,1);x->blow=2;
        x=set(Thunder,.95f,.74f,.0011f,.0026f,2.2f,1.1f);x->wet=true;x->blow=7;x->pour=.40f;x->thunder=1;
        x=set(Drifting,0,0,.0014f,.0018f,.8f,.85f);x->blow=10;x->drift=1;x->broken=.45f;x->clear=.5f;
        x=set(Frost,0,0,.0003f,.0030f,1.5f,.42f);x->frost=1;x->clear=.3f;
        x=set(SeaOfFog,0,0,0,0,0,1);x->sea=1;x->clear=1;
        x=set(Blizzard,.97f,.06f,.0125f,.0040f,6,2.3f);x->blow=14;x->drift=1;x->pour=.12f;
        x=set(Downpour,.96f,.52f,.0050f,.0050f,4.8f,1.35f);x->wet=true;x->blow=5;x->pour=1;
        x=set(Heat,0,0,.0007f,.0004f,.045f,.6f);x->heat=1;x->clear=.8f;
        return a;
    }();
    return all[std::size_t(std::clamp(weather,0,WeatherCount-1))];
}

Environment::Air Environment::felt() const
{
    // A gale bends the trees and, where there is snow, carries it over the ground; fog thickens the air
    // and fills the valley.
    Air a=air(weather);
    if(gale>0){a.blow+=18*gale;if(snow>.5f && !plastic)a.drift=std::max(a.drift,std::clamp((gale-.25f)/.6f,0.f,1.f));}
    if(fog>0){a.mist+=.0110f*fog*fog;a.valley+=.0030f*fog;}
    return a;
}

Environment Environment::suited() const
{
    Environment e=*this;
    if(weather==Heat && season!=Summer)e=at(7,20);
    else if((weather==Drifting || weather==Frost || weather==Blizzard) && season!=Winter && (plastic || snow<.5f))e=at(1,15);
    e.date=date;e.weather=weather;e.gale=gale;e.fog=fog;return e;
}

Lightning Lightning::last(double second)
{
    constexpr double every=6.5;Lightning l;
    const auto any=[](qint64 cell,int k){quint64 x=(quint64(cell)*8+quint64(k)+3)*0x9E3779B97F4A7C15ull;x^=x>>30;x*=0xBF58476D1CE4E5B9ull;x^=x>>27;x*=0x94D049BB133111EBull;x^=x>>31;return double(x>>11)/double(1ull<<53);};
    for(qint64 cell=qint64(second/every),stop=std::max<qint64>(-1,cell-40);cell>stop;--cell) {
        const double time=(double(cell)+.1+.8*any(cell,1))*every;if(time>second || any(cell,0)>.82)continue;
        l.number=cell+1;l.since=second-time;l.close=float(any(cell,2));l.bearing=float((any(cell,3)<.5?0:3.14159)+(any(cell,3+4)-.5)*2.2);break;
    }
    return l;
}

float Lightning::glare(bool gentle) const
{
    if(number==0 || since>2.5)return 0;
    const float strong=.45f+.55f*close,t=float(since);
    if(gentle)return .16f*strong*std::min(1.f,t/.35f)*std::exp(-std::max(0.f,t-.35f)/.55f);
    // The main stroke and at most two more through the same channel: never more than three in a second.
    const auto stroke=[&](float at,float size,float fades){return t<at?0.f:size*std::min(1.f,(t-at)/.012f)*std::exp(-(t-at)/fades);};
    const float second=.36f+.05f*float(number%4),third=second+.38f;
    return strong*std::min(1.f,stroke(0,1,.085f)+stroke(second,number%3?.65f:0.f,.07f)+stroke(third,number%5>2?.45f:0.f,.16f));
}

Scenery Scenery::in(const Environment &e) const
{
    Scenery s=*this;const auto mix=[](const QVector3D &a,const QVector3D &b,float f){return a+(b-a)*f;};
    // Grass and dark mats throw back much less light than snow.
    const float ground=e.plastic?.82f*e.snow:.55f+.45f*e.snow,bright=.26f+.74f*ground;
    s.ambientBelow=mix(QVector3D(s.ambientBelow.x()*.9f,s.ambientBelow.y()*1.04f,s.ambientBelow.z()*.62f),s.ambientBelow,ground)*bright;
    s.hillGlow*=e.plastic?.34f:1;s.exposure*=1+(s.floodlights<.5f?.34f:.22f)*(1-bright);
    // At noon the winter sun stands low above the mountains and the trees throw long shadows; in summer it is high.
    if(s.id=="day" || s.id=="noon") {
        const bool noon=s.id=="noon";
        const float high=e.season==Environment::Winter?(noon?31.f:25.f):e.season==Environment::Summer?(noon?62.f:45.f):(noon?44.f:34.f),rise=high*.0174533f;
        s.sunDirection=noon?QVector3D(.45f*std::cos(rise),std::sin(rise),.89f*std::cos(rise)):QVector3D(.80f*std::cos(rise),std::sin(rise),.60f*std::cos(rise));
        if(e.season==Environment::Winter){s.sunColour=noon?QVector3D(1.86f,1.70f,1.46f):QVector3D(1.80f,1.60f,1.34f);s.exposure*=1.06f;}
    }
    // Clouds take the sun and the colours away and spread the light evenly.
    s.air=e.felt();const auto &air=s.air;const float veil=air.veil;s.mist=air.mist;s.veil=veil;s.usual*=(.45f+.55f*bright)*(1-.40f*veil*(s.sunShadows?1.f:.3f));s.valley=air.valley*(e.season==Environment::Summer && veil<.01f?.35f:1.f);
    const float light=.2126f*s.horizon.x()+.7152f*s.horizon.y()+.0722f*s.horizon.z()+.10f*(s.sunColour.x()+s.sunColour.y())*.5f;const bool dark=s.floodlights>.5f;const QVector3D grey(light*(dark?.70f:.95f),light*(dark?.88f:1.f),light*(dark?1.32f:1.07f)); // clouds at night stay blue
    s.zenith=mix(s.zenith,grey*.78f,veil);s.horizon=mix(s.horizon,grey,veil*.9f);s.glow*=1-.92f*veil;s.stars*=std::max(0.f,1-1.3f*veil);s.gradient=s.gradient+(.75f-s.gradient)*veil;
    const float above=s.ambientAbove.y();s.ambientAbove=mix(s.ambientAbove,QVector3D(above*.88f,above,above*1.16f)*(1+.75f*std::min(1.f,s.sunColour.y())),veil);
    s.ambientBelow*=1+.35f*veil*std::min(1.f,s.sunColour.y());s.sunColour*=1-.93f*veil;s.clouds*=1-veil;s.haze*=1+1.4f*veil;
    if(s.sunShadows && veil>.5f)s.exposure*=1+.46f*veil*bright; // snow stays white under the clouds too: the operator opens the lens
    if(air.gloom>0) { // heavy clouds let little light through, at night it hardly matters
        const float g=air.gloom*(dark?.35f:1.f);const QVector3D lead(.955f,.99f,1.03f);
        s.zenith*=lead*(1-.72f*g);s.horizon*=lead*(1-.58f*g);s.ambientAbove*=lead*(1-.55f*g);s.ambientBelow*=1-.52f*g;s.usual*=1-.34f*g;
    }
    if(air.broken>0)s.clouds+=(1-s.clouds)*(dark?.65f:1.f)*air.broken;
    if(s.sunShadows && veil<.5f) {
        // A fair day: a deep blue sky, a strong sun and clear shade. Without the bright snow the eye opens wider.
        const float fair=1-2*veil;const auto tint=[&](QVector3D &c,const QVector3D &by){c*=mix(QVector3D(1,1,1),by,fair);};
        tint(s.zenith,{.60f,.88f,1.28f});tint(s.horizon,{.80f,.94f,1.10f});tint(s.ambientAbove,{1.05f,1.f,.96f}); // the shade also gets the light of all the sunlit snow around, it is not as blue as the sky
        s.sunColour*=1+(.16f+.20f*(1-ground))*fair;s.ambientAbove*=1-.20f*(1-ground)*fair;s.exposure*=1+.42f*(1-ground)*fair;s.usual*=1+.45f*(1-ground)*fair;
    }
    if(e.weather==Environment::Dry)s.clouds*=.06f; // a clear sky: now and then a thin wisp, nothing more
    if(air.frost>0) { // clean and cold
        s.zenith*=QVector3D(.80f,.93f,1.12f);s.horizon*=QVector3D(.96f,1.f,1.05f);s.ambientAbove*=QVector3D(.90f,1.f,1.13f);s.ambientBelow*=QVector3D(.93f,1.f,1.10f);s.clouds*=.35f;s.haze*=1.5f;
    }
    if(air.heat>0 && !dark) { // a bleached sky over a dry meadow
        s.sunColour*=QVector3D(1.16f,1.06f,.92f);s.zenith=mix(s.zenith,QVector3D(.34f,.43f,.55f)*light,.42f);s.horizon=mix(s.horizon,QVector3D(1.02f,.93f,.78f)*light,.50f);
        s.ambientAbove*=QVector3D(1.08f,1.02f,.92f);s.clouds*=.30f;s.exposure*=1.07f;
    }
    if(air.sea>0){s.clouds*=.45f;s.haze*=.6f;}
    if(e.fog>0){const float f=e.fog*e.fog;s.haze*=1+1.2f*f;s.stars*=1-f;s.clouds*=1-.7f*f;s.glow*=1-.6f*f;} // the sky goes in the fog too
    return s;
}

QStringList Scenery::ofTheDay()
{
    QStringList ids;for(const char *id:{"dawn","morning","day","noon","early","afternoon","golden","dusk","night"})if(byId(id).id==id)ids.append(id);
    for(const auto &s:all())if(!ids.contains(s.id))ids.append(s.id);
    return ids;
}
const Scenery &Scenery::byId(const QString &id)
{
    for(const auto &scenery:all())if(scenery.id==id)return scenery;
    return all().first();
}

}
