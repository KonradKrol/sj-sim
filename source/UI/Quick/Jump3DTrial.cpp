#include "Jump3DTrial.h"
#include "Jump3DScript.h"
#include "../../global/CountryFlagsManager.h"
#include "../../global/GlobalDatabase.h"
#include "../../playground/PlaygroundModel.h"
#include "../../simulation-v2/FieldWindMeasurement.h"
#include "../../simulator/JumpSimulator.h"
#include <QPointer>
#include <QRandomGenerator>
#include <QSettings>
#include <QTimer>

QString quickPicture(const QPixmap &pixmap);

namespace {
struct Limit {const char *key;double low,high,normal;};
constexpr Limit limits[]{{"overall",1,100,80},{"form",1,100,80},{"landing",0,4,3},{"contest",0,1,0},{"gate",1,60,12},{"toBeat",10,340,130},{"toAdvance",10,340,115}};
constexpr const char *settingsKey="quickUi/jump3d/trial";
}

Jump3DTrial::Jump3DTrial(QObject *parent):QObject(parent)
{
    const auto saved=QSettings().value(settingsKey).toMap();
    // The hill is remembered by its name, because the list grows.
    const auto &all=Jump3DView::certificates().all();const auto index=[&all](const QString &id){for(int i=0;i<all.size();++i)if(all[i].id==id)return i;return -1;};
    const int chosen=qMax(0,index(saved.value("hillId").toString())>=0?index(saved.value("hillId").toString()):index("zakopane-hs140"));
    m_values["hill"]=chosen;reset();
    for(auto it=saved.cbegin();it!=saved.cend();++it)if(m_values.contains(it.key()))m_values[it.key()]=it.value();
    for(int i=0;i<Jump3D::Outfit::keys().size();++i){auto &colour=m_values["outfit."+Jump3D::Outfit::keys()[i]];colour=Jump3D::Outfit::checked(colour.toString());if(colour.toString().isEmpty())colour=Jump3D::Outfit::usual()[i];}
    for(const QString key:{QStringLiteral("outfit.legs"),QStringLiteral("outfit.sleeves")})
        if(!saved.contains(key+"Back"))m_values[key+"Back"]=m_values.value(key);
    m_values["outfit.gloves"]="#171a20";
    m_values["outfit.straps"]="#292f3a";
    if(!saved.contains("appearance") && saved.contains("parallelSkis")){
        AthleteAppearance migrated;
        const auto level=[&](const char *key,double midpoint,double scale){
            return qBound(-6,qRound((saved.value(key,midpoint).toDouble()-midpoint)*scale),6);
        };
        migrated.skis=level("parallelSkis",65,.12);
        migrated.spread=level("skiSpread",50,.12);
        migrated.lean=level("forwardLean",50,.12);
        migrated.flightHeight=level("flightHeight",50,.12);
        migrated.stability=-level("wobble",50,.12);
        migrated.asymmetry=level("asymmetry",0,.06);
        migrated.rightFoot=saved.value("leadFoot").toInt()==1;
        migrated.height=qBound(AthleteAppearance::minimumHeight,saved.value("height",177).toInt(),AthleteAppearance::maximumHeight);
        m_values["appearance"]=migrated.toJson().toVariantMap();
    }
    AthleteAppearance appearance;
    AthleteAppearance::fromJson(QJsonObject::fromVariantMap(m_values["appearance"].toMap()),appearance);
    m_values["appearance"]=appearance.toJson().toVariantMap();
    m_values["hill"]=chosen;if(const auto *c=hill()){m_values["gates"]=c->gates;m_values["longest"]=qRound(c->hs*1.1);m_values["gate"]=qBound(1,m_values["gate"].toInt(),c->gates);}
    m_values["athlete"]=qBound(0,m_values["athlete"].toInt(),qMax(0,int(athletes().size())-1));
    changeHill();restoreWeather(saved.value("wind").toMap());
    m_gateTimer.setSingleShot(true);m_gateTimer.setInterval(40);connect(&m_gateTimer,&QTimer::timeout,this,&Jump3DTrial::matchGate);
    connect(&m_weather,&SimulationWeatherSetup::changed,this,[this]{store();m_gateTimer.start();});
    m_gateTimer.start();
}

Hill Jump3DTrial::venueHill(const Jump3D::HillCertificate &certificate) const
{
    // The hill from the database when it exists there, otherwise one with standard points.
    for(const auto &candidate:GlobalDatabase::get()->getGlobalHills())
        if(candidate.getSimulationProfile() && Jump3DView::certificates().find(candidate.getName(),candidate.getKPoint(),candidate.getHSPoint())==&certificate)return candidate;
    Hill venue;QString error;auto values=HillProfile::create();
    values.name=certificate.place;values.country=certificate.country;values.k=certificate.k;values.hs=certificate.hs;values.pointsAtK=HillProfile::automaticPointsAtK(values.k);values.pointsPerMetre=HillProfile::automaticPointsPerMetre(values.k);
    venue.setSimulationProfile(values,error);return venue;
}

void Jump3DTrial::changeHill() {if(const auto *c=hill())if(const auto profile=venueHill(*c).getSimulationProfile())m_weather.setHill(*profile);}

void Jump3DTrial::store()
{
    auto saved=m_values;const auto w=m_weather.values();QVariantMap wind;
    for(const auto *key:{"preset","modified","strength","direction","variability","differences"})wind[key]=w[key];
    saved["wind"]=wind;if(const auto *c=hill())saved["hillId"]=c->id;
    QSettings().setValue(settingsKey,saved);
}

void Jump3DTrial::restoreWeather(const QVariantMap &saved)
{
    if(saved.isEmpty() || m_values["randomWind"].toBool())return;
    if(saved["preset"].toInt()>=0)m_weather.applyPreset(saved["preset"].toInt());
    if(saved["modified"].toBool())for(const auto *key:{"direction","strength","differences","variability"})m_weather.setValue(key,saved[key].toDouble());
}

QStringList Jump3DTrial::hills() const
{
    QStringList names;for(const auto &c:Jump3DView::certificates().all())names.append(c.place+QString(" HS%1").arg(qRound(c.hs)));return names;
}
QStringList Jump3DTrial::athletes() const
{
    QStringList names{tr("Własny skoczek")};
    for(const auto &jumper:GlobalDatabase::get()->getGlobalJumpers())names.append(jumper.getNameAndSurname());
    return names;
}
QStringList Jump3DTrial::sceneries() const
{
    // In the order of the day.
    QStringList ids;for(const char *id:{"dawn","morning","day","noon","early","afternoon","golden","dusk","night"})if(Jump3D::Scenery::byId(id).id==id)ids.append(id);
    for(const auto &s:Jump3D::Scenery::all())if(!ids.contains(s.id))ids.append(s.id);
    return ids;
}

const Jump3D::HillCertificate *Jump3DTrial::hill() const
{
    const auto &all=Jump3DView::certificates().all();const int index=m_values.value("hill").toInt();
    return index>=0 && index<all.size()?&all[index]:nullptr;
}

QVariantMap Jump3DTrial::outfit() const
{
    QVariantMap colours;for(const auto &key:Jump3D::Outfit::keys())colours[key]=m_values.value("outfit."+key);
    return colours;
}

void Jump3DTrial::resetOutfit()
{
    for(int i=0;i<Jump3D::Outfit::keys().size();++i)m_values["outfit."+Jump3D::Outfit::keys()[i]]=Jump3DScript::outfit({}).value(Jump3D::Outfit::keys()[i],Jump3D::Outfit::usual()[i]);
    store();emit valuesChanged();
}

void Jump3DTrial::reset()
{
    QVariantMap worn;for(int i=0;i<Jump3D::Outfit::keys().size();++i){const QString key="outfit."+Jump3D::Outfit::keys()[i];worn[key]=m_values.value(key,Jump3DScript::outfit({}).value(Jump3D::Outfit::keys()[i],Jump3D::Outfit::usual()[i]));}
    const int chosen=m_values.value("hill").toInt();m_values.clear();m_values["hill"]=chosen;m_values["athlete"]=0;
    for(auto it=worn.cbegin();it!=worn.cend();++it)m_values[it.key()]=it.value();
    for(const auto &limit:limits)m_values[limit.key]=limit.normal;
    m_values["appearance"]=AthleteAppearance{}.toJson().toVariantMap();
    if(const auto *c=hill()){m_values["toBeat"]=qRound((c->k+(c->hs-c->k)*.5)*2)/2.;m_values["toAdvance"]=qRound(c->k*.94*2)/2.;m_values["gate"]=qMax(1,c->gates/2-3);m_values["gates"]=c->gates;m_values["longest"]=qRound(c->hs*1.1);}
    m_values["randomWind"]=true;m_values["autoGate"]=true;m_values["beatShown"]=true;m_values["advanceShown"]=true;
    m_gateTimer.start();emit valuesChanged();
}

void Jump3DTrial::chooseAthlete(int index)
{
    const auto jumpers=GlobalDatabase::get()->getGlobalJumpers();
    if(index<1 || index>jumpers.size()){
        m_values["appearance"]=AthleteAppearance{}.toJson().toVariantMap();
        return;
    }
    if(const auto profile=jumpers[index-1].getSimulationProfile()) {m_values["overall"]=profile->overall;m_values["form"]=profile->form;m_values["landing"]=profile->landing;
        m_values["appearance"]=profile->appearance.toJson().toVariantMap();
        const auto colours=Jump3DScript::outfit(profile->appearance);
        for(auto it=colours.cbegin();it!=colours.cend();++it)m_values["outfit."+it.key()]=it.value();
    }
}

void Jump3DTrial::setAppearance(const QString &key,const QVariant &value)
{
    auto values=m_values["appearance"].toMap();
    if(values.value(key)==value)return;
    values[key]=value;
    AthleteAppearance checked;
    if(!AthleteAppearance::fromJson(QJsonObject::fromVariantMap(values),checked))return;
    m_values["appearance"]=checked.toJson().toVariantMap();
    store();emit valuesChanged();
}

void Jump3DTrial::set(const QString &key,const QVariant &value)
{
    if(!m_values.contains(key) || m_values[key]==value)return;
    if(key.startsWith("outfit.")) { // only colours, written as #rrggbb
        const QString colour=Jump3D::Outfit::checked(value.toString());if(colour.isEmpty() || m_values[key]==colour)return;
        m_values[key]=colour;store();emit valuesChanged();return;
    }
    m_values[key]=value;
    for(const auto &limit:limits)if(key==limit.key)m_values[key]=qBound(limit.low,value.toDouble(),limit.high);
    if(key=="gate")m_values[key]=qBound(1,value.toInt(),m_values["gates"].toInt());
    if(key=="athlete")chooseAthlete(value.toInt());
    if(key=="hill"){const auto old=m_values;reset();for(const auto &limit:limits)if(QString(limit.key)!="gate" && !QString(limit.key).startsWith("to"))m_values[limit.key]=old[limit.key];for(const auto *kept:{"athlete","randomWind","autoGate","appearance"})m_values[kept]=old[kept];changeHill();}
    if(key=="randomWind" && value.toBool())m_weather.suggest();
    store();m_gateTimer.start();emit valuesChanged();
}

void Jump3DTrial::showHill(Jump3DView *view) {if(view && hill()){audience(view);view->showHill(*hill());}}

// A trial jump has no start list: the usual guests of ski jumping come to the stands.
void Jump3DTrial::audience(Jump3DView *view) const
{
    QStringList guests;
    for(const auto &group:{qMakePair(QString("POL"),6),qMakePair(QString("DEU"),5),qMakePair(QString("AUT"),5),qMakePair(QString("NOR"),4),qMakePair(QString("SVN"),4),qMakePair(QString("JPN"),3),qMakePair(QString("CHE"),2),qMakePair(QString("FIN"),2)})
        for(int i=0;i<group.second;++i)guests.append(group.first);
    const auto jumpers=GlobalDatabase::get()->getGlobalJumpers();const int index=m_values["athlete"].toInt();
    guests.append(index>=1 && index<=jumpers.size()?jumpers[index-1].getCountryCode():QString("POL"));
    view->setAudience(guests,hill()->country);
}

void Jump3DTrial::clear() {++m_run;m_stage=0;m_summary.clear();emit summaryChanged();}

bool Jump3DTrial::prepare(Venue &venue) const
{
    const auto *certificate=hill();if(!certificate)return false;
    const auto jumpers=GlobalDatabase::get()->getGlobalJumpers();const int index=m_values["athlete"].toInt();
    venue.athlete=Jumper(tr("Własny"),tr("skoczek"),"POL");
    AthleteProfile profile=AthleteProfile::create();profile.name=tr("Własny");profile.surname=tr("skoczek");
    if(index>=1 && index<=jumpers.size()){venue.athlete=jumpers[index-1];if(const auto own=venue.athlete.getSimulationProfile())profile=*own;}
    profile.overall=qRound(m_values["overall"].toDouble());profile.form=qRound(m_values["form"].toDouble());profile.landing=qRound(m_values["landing"].toDouble());
    QString error;if(!venue.athlete.setSimulationProfile(profile,error))return false;
    venue.hill=venueHill(*certificate);if(!venue.hill.getSimulationProfile())return false;
    venue.rules=CompetitionRules(tr("Skok próbny"));venue.rules.setHasJudgesPoints(true);venue.rules.setHasWindCompensations(true);venue.rules.setHasGateCompensations(true);
    return true;
}

void Jump3DTrial::matchGate()
{
    // The same rule as before a competition: the highest gate that keeps this athlete
    // just below the hill size in the chosen wind.
    Venue venue;const auto *certificate=hill();
    if(!m_values["autoGate"].toBool() || !certificate || !prepare(venue))return;
    JumpSimulator simulator(&venue.athlete,{},&venue.hill);simulator.setCompetitionRules(&venue.rules);simulator.setManipulator(&venue.manipulation);
    simulator.setSimulationWeather(m_weather.field(),std::make_shared<SimulationV2::FieldWindMeasurement>(certificate->k,venue.rules));
    int low=1,high=certificate->gates;
    while(low<high) {
        const int middle=(low+high+1)/2;simulator.setGate(middle);simulator.setCompetitionStartGate(middle);
        const double distance=simulator.previewDistance();if(!std::isfinite(distance))return;
        if(distance<=venue.hill.getRealHS()*.97)low=middle;else high=middle-1;
    }
    if(m_values["gate"].toInt()!=low){m_values["gate"]=low;emit valuesChanged();}
}

bool Jump3DTrial::jump(Jump3DView *view)
{
    const auto *certificate=hill();Venue venue;if(!view || !certificate || !prepare(venue))return false;
    if(m_values["randomWind"].toBool())m_weather.suggest();
    matchGate();
    auto &athlete=venue.athlete;JumpSimulator simulator(&athlete,{},&venue.hill);
    const auto balance=simulator.simulationBalanceProfile();
    SimulationV2::SeededRandom random(QRandomGenerator::global()->generate64());
    const auto field=m_weather.field();
    const double start=60+random.unit()*1800;const int gate=qBound(1,m_values["gate"].toInt(),certificate->gates);
    simulator.setCompetitionRules(&venue.rules);simulator.setManipulator(&venue.manipulation);simulator.setGate(gate);simulator.setCompetitionStartGate(gate);simulator.setDSQBaseProbability(0);simulator.setJumpsImportance(5);
    const bool practice=m_values["contest"].toInt()==0;simulator.setSimulationEvent(practice?SimulationV2::EventKind::Training:SimulationV2::EventKind::Competition);
    simulator.setSimulationWeather(field,std::make_shared<SimulationV2::FieldWindMeasurement>(certificate->k,venue.rules,Playground::measurementParameters(balance)));
    simulator.setSimulationSeed(random.next());simulator.setSimulationTime(start);simulator.setWinds(SimulationV2::fieldWindSnapshot(*field,certificate->k,start));
    simulator.simulateJump();
    m_jump=simulator.getJumpData();m_jump.setJumper(nullptr);m_jump.setHill(nullptr);m_jump.setSimulator(nullptr);
    m_name=athlete.getNameAndSurname();
    auto *country=GlobalDatabase::get()->getCountryByAlpha3(athlete.getCountryCode());Q_UNUSED(country)
    m_flag=quickPicture(CountryFlagsManager::getFlagPixmap(athlete.getCountryCode().toLower()));

    auto script=Jump3DScript::from(m_jump,certificate->k,certificate->hs,field,Playground::engineParameters(balance));
    script.practice=practice;
    AthleteAppearance appearance;
    AthleteAppearance::fromJson(QJsonObject::fromVariantMap(m_values["appearance"].toMap()),appearance);
    script.style=Jump3DScript::flightStyle(appearance);
    // The trial has its own live palette, including edits during replays.
    script.outfit.clear();
    // The forecast shown before the jump, computed as in the competition screen.
    QVariantList sections;constexpr int parts=6;const double width=certificate->k*1.2/parts;
    for(int i=0;i<parts;++i) {
        const double distance=(i+.5)*width;const auto wind=field->wind(distance,start);const double strength=wind.strength();
        double direction=strength>1e-9?std::atan2(wind.cross,wind.head)*180/3.14159265358979323846:0;if(direction<0)direction+=360;
        sections.append(QVariantMap{{"distance",distance},{"begin",i*width},{"end",(i+1)*width},{"head",wind.head},{"cross",wind.cross},{"strength",strength},{"direction",direction},{"available",true}});
    }
    SimulationV2::FlightResult snapshot;snapshot.distance=certificate->k;
    for(int i=0;i<24;++i)snapshot.experiencedWind.head+=field->wind((i+.5)*certificate->k/24,start).head/24;
    const double forecast=SimulationV2::FieldWindMeasurement(certificate->k,venue.rules).measure(*field,snapshot,start);
    ++m_run;m_mask=0;m_stage=1;
    if(m_view)disconnect(m_view,nullptr,this,nullptr);
    m_view=view;
    connect(view,&Jump3DView::cueReached,this,[this](int cue,bool replay){if(!replay && m_stage>0 && cue<Jump3DView::Stopped)advance(cue+1);});
    audience(view);view->setFavourite(athlete.getCountryCode());
    view->play(script,*certificate,"1",m_values["beatShown"].toBool()?m_values["toBeat"].toDouble():-1,m_values["advanceShown"].toBool()?m_values["toAdvance"].toDouble():-1,sections,forecast);
    reveal();
    return true;
}

void Jump3DTrial::advance(int stage)
{
    if(stage<=m_stage)return;
    m_stage=stage;reveal();
    if(stage!=3)return;
    // Judges' marks arrive one by one, in a different order each time.
    const int run=m_run,count=qMin(5,int(m_jump.getJudges().size()));
    QVector<int> order;for(int i=0;i<count;++i)order.append(i);
    std::shuffle(order.begin(),order.end(),*QRandomGenerator::global());
    int delay=900;
    for(int i=0;i<count;++i) {
        delay+=QRandomGenerator::global()->bounded(260,760);
        QTimer::singleShot(delay,this,[this,run,mark=order[i]]{if(run==m_run){m_stage=4;m_mask|=1<<mark;reveal();}});
    }
    QTimer::singleShot(delay+900,this,[this,run]{if(run==m_run){m_stage=5;reveal();}});
}

void Jump3DTrial::reveal()
{
    const auto number=[](double value,int decimals){return QLocale().toString(value,'f',decimals);};
    QVariantMap s{{"trial",true},{"name",m_name},{"flag",m_flag},{"gate",QString::number(m_jump.getGate())},{"jumpKey",QString::number(m_run)},
        {"visibility",QVariantMap{{"position",false},{"leaderGap",false},{"roundPosition",false},{"competitionPosition",false},{"totalPoints",false}}}};
    if(m_stage>=2){s["wind"]=number(m_jump.getAveragedWind(),2)+" m/s";s["windValue"]=qRound64(m_jump.getAveragedWind()*100)/100.;}
    if(m_stage>=3){s["distance"]=number(m_jump.getDistance(),1)+" m";s["landing"]=m_jump.getLanding().getTextLandingType();s["landingType"]=m_jump.getLanding().getType();}
    const auto values=m_jump.getJudges().mid(0,5);const bool final=m_stage>=5;
    int lowest=-1,highest=-1;
    for(int i=0;i<values.size();++i)if(lowest<0 || values[i]<values[lowest])lowest=i;
    for(int i=0;i<values.size();++i)if(i!=lowest && (highest<0 || values[i]>values[highest]))highest=i;
    QVariantList marks;
    for(int i=0;i<values.size();++i){const bool shown=final || (m_mask & (1<<i));marks.append(QVariantMap{{"text",shown?number(values[i],1):QString::fromUtf8("—")},{"revealed",shown},{"discarded",final && (i==lowest || i==highest)}});}
    s["judges"]=marks;
    if(final) {
        s["points"]=number(m_jump.getPoints(),1)+tr(" pkt");s["judgesPoints"]=number(m_jump.getJudgesPoints(),1)+tr(" pkt");
        s["windPoints"]=number(m_jump.getWindCompensation(),1)+tr(" pkt");s["gatePoints"]=number(m_jump.getGateCompensation(),1)+tr(" pkt");
        s["compensation"]=number(m_jump.getTotalCompensation(),1)+tr(" pkt");s["compensationValue"]=qRound64(m_jump.getTotalCompensation()*10)/10.;
    }
    m_summary=s;emit summaryChanged();
}
