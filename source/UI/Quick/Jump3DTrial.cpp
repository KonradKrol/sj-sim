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
constexpr Limit limits[]{{"overall",1,100,80},{"form",1,100,80},{"landing",0,4,3},{"skiSpread",0,100,50},{"parallelSkis",0,100,65},{"asymmetry",-100,100,0},{"leadFoot",0,1,0},{"wobble",0,100,50},{"forwardLean",0,100,50},{"flightHeight",0,100,50},{"gate",1,60,12},{"windHead",-4,4,.5},{"windCross",-4,4,0},{"windGusts",0,100,30},{"toBeat",20,260,130},{"toAdvance",20,260,115}};
constexpr const char *settingsKey="quickUi/jump3d/trial";
}

Jump3DTrial::Jump3DTrial(QObject *parent):QObject(parent)
{
    reset();
    const auto saved=QSettings().value(settingsKey).toMap();
    for(auto it=saved.cbegin();it!=saved.cend();++it)if(m_values.contains(it.key()))m_values[it.key()]=it.value();
    m_values["hill"]=qBound(0,m_values["hill"].toInt(),qMax(0,int(Jump3DView::certificates().all().size())-1));
    m_values["athlete"]=qBound(0,m_values["athlete"].toInt(),qMax(0,int(athletes().size())-1));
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
QStringList Jump3DTrial::sceneries() const {QStringList ids;for(const auto &s:Jump3D::Scenery::all())ids.append(s.id);return ids;}

const Jump3D::HillCertificate *Jump3DTrial::hill() const
{
    const auto &all=Jump3DView::certificates().all();const int index=m_values.value("hill").toInt();
    return index>=0 && index<all.size()?&all[index]:nullptr;
}

void Jump3DTrial::reset()
{
    const int chosen=m_values.value("hill").toInt();m_values.clear();m_values["hill"]=chosen;m_values["athlete"]=0;
    for(const auto &limit:limits)m_values[limit.key]=limit.normal;
    if(const auto *c=hill()){m_values["toBeat"]=qRound((c->k+(c->hs-c->k)*.5)*2)/2.;m_values["toAdvance"]=qRound(c->k*.94*2)/2.;m_values["gate"]=qMax(1,c->gates/2-3);m_values["gates"]=c->gates;m_values["longest"]=qRound(c->hs*1.1);}
    m_values["randomWind"]=true;m_values["beatShown"]=true;m_values["advanceShown"]=true;
    emit valuesChanged();
}

void Jump3DTrial::chooseAthlete(int index)
{
    const auto jumpers=GlobalDatabase::get()->getGlobalJumpers();
    if(index<1 || index>jumpers.size())return;
    if(const auto profile=jumpers[index-1].getSimulationProfile()) {m_values["overall"]=profile->overall;m_values["form"]=profile->form;m_values["landing"]=profile->landing;}
}

void Jump3DTrial::set(const QString &key,const QVariant &value)
{
    if(!m_values.contains(key) || m_values[key]==value)return;
    m_values[key]=value;
    for(const auto &limit:limits)if(key==limit.key)m_values[key]=qBound(limit.low,value.toDouble(),limit.high);
    if(key=="gate")m_values[key]=qBound(1,value.toInt(),m_values["gates"].toInt());
    if(key=="athlete")chooseAthlete(value.toInt());
    if(key=="hill"){const auto old=m_values;reset();for(const auto &limit:limits)if(QString(limit.key)!="gate" && !QString(limit.key).startsWith("to"))m_values[limit.key]=old[limit.key];for(const auto *kept:{"athlete","randomWind"})m_values[kept]=old[kept];}
    QSettings().setValue(settingsKey,m_values);emit valuesChanged();
}

void Jump3DTrial::showHill(Jump3DView *view) {if(view && hill())view->showHill(*hill());}

void Jump3DTrial::clear() {++m_run;m_stage=0;m_summary.clear();emit summaryChanged();}

bool Jump3DTrial::jump(Jump3DView *view)
{
    const auto *certificate=hill();if(!view || !certificate)return false;
    const auto jumpers=GlobalDatabase::get()->getGlobalJumpers();const int index=m_values["athlete"].toInt();
    Jumper athlete(tr("Własny"),tr("skoczek"),"POL");
    AthleteProfile profile=AthleteProfile::create();profile.name=tr("Własny");profile.surname=tr("skoczek");
    if(index>=1 && index<=jumpers.size()){athlete=jumpers[index-1];if(const auto own=athlete.getSimulationProfile())profile=*own;}
    profile.overall=qRound(m_values["overall"].toDouble());profile.form=qRound(m_values["form"].toDouble());profile.landing=qRound(m_values["landing"].toDouble());
    QString error;if(!athlete.setSimulationProfile(profile,error))return false;

    // The hill from the database when it exists there, otherwise one with standard points.
    Hill venue;bool known=false;
    for(const auto &candidate:GlobalDatabase::get()->getGlobalHills())if(Jump3DView::certificates().find(candidate.getName(),candidate.getKPoint(),candidate.getHSPoint())==certificate){venue=candidate;known=bool(candidate.getSimulationProfile());break;}
    if(!known) {
        auto values=HillProfile::create();values.name=certificate->place;values.k=certificate->k;values.hs=certificate->hs;values.pointsAtK=HillProfile::automaticPointsAtK(values.k);values.pointsPerMetre=HillProfile::automaticPointsPerMetre(values.k);
        if(!venue.setSimulationProfile(values,error))return false;
    }
    CompetitionRules rules(tr("Skok próbny"));rules.setHasJudgesPoints(true);rules.setHasWindCompensations(true);rules.setHasGateCompensations(true);
    JumpManipulator manipulation;JumpSimulator simulator(&athlete,{},&venue);
    const auto balance=simulator.simulationBalanceProfile();
    SimulationV2::SeededRandom random(QRandomGenerator::global()->generate64());
    SimulationV2::WeatherProposalContext context;context.k=certificate->k;
    auto wind=SimulationV2::proposeWeather(context,random).wind;
    if(!m_values["randomWind"].toBool()) {
        // The chosen wind blows over the whole hill; gusts decide how much it changes on the way.
        const SimulationV2::Wind chosen{m_values["windHead"].toDouble(),-m_values["windCross"].toDouble()}; // the slider points to where the wind comes from
        const double gusts=m_values["windGusts"].toDouble()/100;
        wind={};wind.references={{0,chosen},{certificate->k*1.3,chosen}};
        wind.temporalAmplitude=.03+.40*gusts;wind.spatialAmplitude=.03+.60*gusts;wind.correlationSeconds=25;wind.correlationMetres=45;
        wind.gustAmplitude=2.4*gusts;wind.gustProbability=gusts<=0?0:.15+.55*gusts;wind.gustPeriodSeconds=5;
    }
    const auto field=std::make_shared<const SimulationV2::ContinuousWeather>(random.next(),wind);
    const double start=60+random.unit()*600;const int gate=qBound(1,m_values["gate"].toInt(),certificate->gates);
    simulator.setCompetitionRules(&rules);simulator.setManipulator(&manipulation);simulator.setGate(gate);simulator.setCompetitionStartGate(gate);simulator.setDSQBaseProbability(0);simulator.setJumpsImportance(5);
    simulator.setSimulationWeather(field,std::make_shared<SimulationV2::FieldWindMeasurement>(certificate->k,rules,Playground::measurementParameters(balance)));
    simulator.setSimulationSeed(random.next());simulator.setSimulationTime(start);simulator.setWinds(SimulationV2::fieldWindSnapshot(*field,certificate->k,start));
    simulator.simulateJump();
    m_jump=simulator.getJumpData();m_jump.setJumper(nullptr);m_jump.setHill(nullptr);m_jump.setSimulator(nullptr);
    m_name=athlete.getNameAndSurname();
    auto *country=GlobalDatabase::get()->getCountryByAlpha3(athlete.getCountryCode());Q_UNUSED(country)
    m_flag=quickPicture(CountryFlagsManager::getFlagPixmap(athlete.getCountryCode().toLower()));

    auto script=Jump3DScript::from(m_jump,certificate->k,certificate->hs,field,Playground::engineParameters(balance));
    script.style.asymmetry=m_values["asymmetry"].toDouble()/100;script.style.rightFootFirst=m_values["leadFoot"].toInt()==1;
    script.style.skiSpread=m_values["skiSpread"].toDouble()/100;script.style.parallelSkis=m_values["parallelSkis"].toDouble()/100;script.style.wobble=m_values["wobble"].toDouble()/100;
    script.style.forwardLean=m_values["forwardLean"].toDouble()/100;script.style.flightHeight=m_values["flightHeight"].toDouble()/100;
    ++m_run;m_mask=0;m_stage=1;
    if(m_view)disconnect(m_view,nullptr,this,nullptr);
    m_view=view;
    connect(view,&Jump3DView::cueReached,this,[this](int cue,bool replay){if(!replay && m_stage>0 && cue<Jump3DView::Stopped)advance(cue+1);});
    view->play(script,*certificate,"1",m_values["beatShown"].toBool()?m_values["toBeat"].toDouble():-1,m_values["advanceShown"].toBool()?m_values["toAdvance"].toDouble():-1);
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
