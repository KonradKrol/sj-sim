#include "FormSession.h"
#include "../simulator/Jumper.h"
#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QObject>
#include <QSet>
#include <QLocale>
#include <cmath>
#include <algorithm>
#include <QStringList>
#include <QSettings>
#include <QJsonArray>

namespace AutoForm {
Session::Session():seed(QRandomGenerator::system()->generate64()),config(defaultConfig().withVariability(QSettings().value("simulation/simple/seasonFormVariability",2).toInt())){}
QJsonObject Session::toJson() const {
    QJsonObject stored;for(auto it=states.cbegin();it!=states.cend();++it)stored[it.key()]=it.value().toJson();
    QJsonArray scheduled;
    for(auto it=plans.cbegin();it!=plans.cend();++it)
        for(auto day=it->cbegin();day!=it->cend();++day)
            scheduled.append(QJsonObject{{"id",it.key()},{"date",day.key().toString(Qt::ISODate)},{"action",day->action},{"value",day->value}});
    return {{"plans",scheduled},{"version",version},{"enabled",enabled},{"anchorPending",anchorPending},{"seed",QString::number(seed)},{"config",config.toJson()},{"states",stored}};
}
bool Session::fromJson(const QJsonObject &json,Session &out,QString &error){
    if(json["version"].toDouble()!=version || !json["enabled"].isBool() || !json["anchorPending"].isBool() || !json["states"].isObject()){error=QObject::tr("Nieprawidłowe dane automatycznej formy.");return false;}
    Session candidate;bool seedOk=false;candidate.seed=json["seed"].toString().toULongLong(&seedOk);
    if(!seedOk || !Config::fromJson(json["config"].toObject(),candidate.config,error))return false;
    candidate.enabled=json["enabled"].toBool();candidate.anchorPending=json["anchorPending"].toBool();
    const auto states=json["states"].toObject();if(states.size()>10000){error=QObject::tr("Zbyt wiele stanów automatycznej formy.");return false;}
    for(auto it=states.begin();it!=states.end();++it){State state;if(it.key().isEmpty() || !it.value().isObject() || !State::fromJson(it.value().toObject(),state,error))return false;candidate.states.insert(it.key(),state);}
    if(json.contains("plans") && !json["plans"].isArray())return false;
    for(const auto &item:json["plans"].toArray()){
        const auto row=item.toObject();
        const auto id=row["id"].toString();
        const auto date=QDate::fromString(row["date"].toString(),Qt::ISODate);
        const int action=row["action"].toInt(-1),value=row["value"].toInt();
        if(id.isEmpty() || !date.isValid() || action<0 || action>6 || (action==4 && (value<1 || value>100)) ||
           candidate.plans.value(id).contains(date)){error=QObject::tr("Nieprawidłowy plan formy.");return false;}
        candidate.plans[id].insert(date,{action,value});
    }
    out=candidate;error.clear();return true;
}
bool Session::setEnabled(bool value,bool dates,QString &error){
    if(value && !dates){error=QObject::tr("Automatyczna forma wymaga dat wydarzeń.");return false;}
    if(value!=enabled){enabled=value;anchorPending=true;}
    error.clear();return true;
}
State Session::initialState(const QString &id,const AthleteProfile &profile,QDate date) const {
    const auto bytes=QCryptographicHash::hash(id.toUtf8(),QCryptographicHash::Sha256);
    quint64 stream=0;
    for(int i=0;i<8;++i)stream=(stream<<8)|quint8(bytes[i]);
    return initialize(profile.form,date,SimulationV2::deriveSeed(seed,stream),config,profile.perks[3]);
}
static void applyChange(State &next,int action,int value,int perk,const Config &config){
    if((action==0 && next.regime==regimeCount-1) || (action==1 && next.regime==0))return;
    if(action==4){
        next.form=value;
        int nearest=0;for(int r=1;r<regimeCount;++r)if(std::abs(value-config.centers[r])<std::abs(value-config.centers[nearest]))nearest=r;
        if(nearest!=next.regime){
            next.regime+=nearest>next.regime?1:-1;
            next.base=config.entryInertia*next.base+(1-config.entryInertia)*config.centers[next.regime];
            next.remainingDays=std::max(1.,meanRegimeDays(next.regime,perk,config));
        }
    }else{
        if(action==0 || action==1){
            next.regime+=action==0?1:-1;
            next.base=config.entryInertia*next.base+(1-config.entryInertia)*config.centers[next.regime];
        }else if(action==2 || action==3){
            next.regime=action==2?0:regimeCount-1;
            next.form=action==2?12:98;
            next.base=config.centers[next.regime];
        }else{
            SimulationV2::SeededRandom rng(next.randomState);
            // 60% one level, 30% two and 10% three.
            const double draw=rng.unit();const int steps=draw<.6?1:draw<.9?2:3;
            const int direction=action==5?1:-1;
            const int target=std::clamp(next.regime+direction*steps,0,regimeCount-1);
            const int neighbour=std::clamp(next.regime+direction,0,regimeCount-1);
            const double gap=neighbour!=next.regime?std::abs(config.centers[neighbour]-config.centers[next.regime])
                :std::abs(config.centers[next.regime]-config.centers[std::clamp(next.regime-direction,0,regimeCount-1)]);
            const double strength=direction>0 && steps==1 ? rng.uniform(1.30,1.55) : rng.uniform(.85,1.15);
            const double effect=direction*steps*gap*strength;
            next.form=std::clamp(next.form+(direction>0 ? effect*.63 : effect),1.,100.);
            next.regime=target;next.randomState=rng.snapshot();
            // Keep μ: an immediate surge can settle back towards the existing base.
        }
        next.remainingDays=std::max(1.,meanRegimeDays(next.regime,perk,config));
    }
    next.visited|=1<<next.regime;
}
bool Session::update(QDate date,const QVector<Jumper *> &athletes,bool dates,QString &error){
    if(!enabled || !dates){if(!dates)anchorPending=true;return true;}
    if(!date.isValid()){error=QObject::tr("Ustaw datę wydarzenia przed przeliczeniem formy.");return false;}
    auto remaining=plans;
    auto candidate=states;QVector<QPair<Jumper *,int>> updates;QSet<QString> active;
    try{
        for(auto *athlete:athletes){
            if(!athlete || !athlete->getSimulationProfile()){error=QObject::tr("Automatyczna forma wymaga nowych profili zawodników.");return false;}
            const auto profile=athlete->getSimulationProfile();const auto key=athlete->getIDStr();active.insert(key);
            const auto planned=plans.value(key);
            const auto anchor=planned.isEmpty()?date:qMin(planned.firstKey(),date);
            if(!candidate.contains(key))candidate.insert(key,initialState(key,*profile,anchor));
            auto &state=candidate[key];
            if(anchorPending){state.date=anchor;if(state.displayed()!=profile->form)state.form=profile->form;}
            for(auto day=planned.cbegin();day!=planned.cend() && day.key()<=date;++day){
                if(day.key()>state.date)advance(state,day.key(),profile->perks[3],config);
                if(day.key()==state.date)applyChange(state,day->action,day->value,profile->perks[3],config);
                remaining[key].remove(day.key());
                if(remaining[key].isEmpty())remaining.remove(key);
            }
            // Switching calendars never rewinds an already processed form timeline.
            if(date>state.date)advance(state,date,profile->perks.size()>3?profile->perks[3]:0,config);
            updates.append(qMakePair(athlete,state.displayed()));
        }
    }catch(const std::exception &exception){error=QString::fromUtf8(exception.what());return false;}
    for(auto it=candidate.begin();it!=candidate.end();)if(!active.contains(it.key()))it=candidate.erase(it);else ++it;
    for(const auto &update:updates){auto profile=*update.first->getSimulationProfile();profile.form=update.second;if(!update.first->setSimulationProfile(profile,error))return false;}
    plans=std::move(remaining);states=std::move(candidate);anchorPending=false;error.clear();return true;
}
bool Session::steer(Jumper &athlete,int action,int value,QString &error,QDate upcomingDate){
    error.clear();
    if(!athlete.getSimulationProfile()){error=QObject::tr("Szybka zmiana formy wymaga nowego profilu zawodnika.");return false;}
    if(action<0 || action>6){error=QObject::tr("Nieznana zmiana formy.");return false;}
    if(action==4 && (value<1 || value>100)){error=QObject::tr("Podaj formę od 1 do 100.");return false;}
    auto profile=*athlete.getSimulationProfile();
    const int perk=std::clamp(profile.perks[3],-4,4);
    const auto key=athlete.getIDStr();
    const auto it=states.constFind(key);
    const bool active=enabled && (it!=states.cend() || action!=4);
    if(action!=4 && !enabled){error=QObject::tr("Włącz automatyczną formę, aby użyć tej akcji.");return false;}
    State next;
    if(active){
        if(it!=states.cend())next=it.value();
        else {
            QDate date;
            for(const auto &state:qAsConst(states))date=qMax(date,state.date);
            if(!date.isValid())date=upcomingDate.isValid()?upcomingDate:QDate::currentDate();
            next=initialState(key,profile,date);
        }
        if(anchorPending && next.displayed()!=profile.form)next.form=profile.form;
    }
    if((action==0 && next.regime==regimeCount-1) || (action==1 && next.regime==0)){error=QObject::tr("Ta zmiana nie jest teraz dostępna.");return false;}
    if(active)applyChange(next,action,value,perk,config);
    profile.form=action==4?value:next.displayed();
    if(!athlete.setSimulationProfile(profile,error))return false;
    if(active){
        if(states.isEmpty())anchorPending=true;
        states.insert(key,next);
    }
    return true;
}
QVariantMap Session::diagnostic(const Jumper &athlete) const {
    const auto it=states.constFind(athlete.getIDStr());
    const auto profile=athlete.getSimulationProfile();const int perk=profile?std::clamp(profile->perks[3],-4,4):0,p=perk+4;
    QVariantList rows;
    const auto number=[](double value,int precision=2){return QLocale().toString(value,'f',precision);};
    const auto add=[&](const QString &group,const QString &label,const QString &value,const QString &help=QString()){rows.append(QVariantMap{{"group",group},{"label",label},{"value",value},{"help",help}});};
    const auto model=QObject::tr("Dynamika"),status=QObject::tr("Stan"),random=QObject::tr("Losowanie");
    add(status,QObject::tr("F w profilu"),profile?QString::number(profile->form):QStringLiteral("—"));
    add(model,QObject::tr("Perk formy"),perk==0?QObject::tr("Brak"):(perk<0?QObject::tr("Równa forma %1"):QObject::tr("Chwiejna forma %1")).arg(QStringList{"I","II","III","IV"}[std::abs(perk)-1]));
    add(model,QObject::tr("Połowiczny powrót F"),number(config.formHalfLife)+QObject::tr(" dni"),QObject::tr("Po tym czasie pozostaje połowa różnicy między F a stałą bazą, bez losowości."));
    add(model,QObject::tr("Połowiczny powrót μ"),number(config.baseHalfLife)+QObject::tr(" dni"),QObject::tr("Tempo powrotu bazy do centrum aktualnego okresu."));
    add(model,QObject::tr("Skala odchylenia F"),number(config.formDeviation*config.noise[p]),QObject::tr("Robocze odchylenie przy stałej bazie, przed ograniczeniem do 1–100."));
    const double a=std::exp2(-1/config.formHalfLife),baseA=std::exp2(-1/config.baseHalfLife);
    add(model,QObject::tr("Losowość F / dzień"),number(config.formDeviation*config.noise[p]*std::sqrt(1-a*a)),QObject::tr("Odchylenie losowego składnika zmiany formy w jednym dniu, przed ograniczeniem zakresu."));
    add(model,QObject::tr("Losowość μ / dzień"),number(config.baseDeviation*std::sqrt(1-baseA*baseA)));
    add(model,QObject::tr("Mnożnik wahań"),number(config.noise[p])+"×");
    add(model,QObject::tr("Przesunięcie ku skrajnościom"),number(config.concentration[p]),QObject::tr("Wartość ujemna skupia czas w środku, dodatnia zwiększa udział skrajności."));
    add(model,QObject::tr("Długość okresów"),number(config.duration[p])+"×",QObject::tr("Mnożnik średniego czasu między zmianami okresu."));
    add(model,QObject::tr("Zachowanie starej bazy"),number(config.entryInertia*100,1)+" %");
    add(random,QObject::tr("Seed rozgrywki"),QString::number(seed));
    if(it==states.cend())return {{"automatic",enabled},{"pending",true},{"rows",rows}};
    const auto &state=it.value();
    add(status,QObject::tr("Dokładne F procesu"),number(state.form),QObject::tr("Ostatni przeliczony stan. Po ręcznej zmianie przy wyłączonej autoformie może różnić się od profilu."));
    add(status,QObject::tr("Baza μ"),number(state.base));
    add(status,QObject::tr("F − μ"),number(state.form-state.base));
    add(status,QObject::tr("Okres dyspozycji"),regimeName(state.regime));
    add(status,QObject::tr("Centrum okresu"),number(config.centers[state.regime]));
    add(status,QObject::tr("Ostatnie przeliczenie"),state.date.toString("dd.MM.yyyy"));
    add(status,QObject::tr("Do zmiany okresu"),number(state.remainingDays)+QObject::tr(" dni"),QObject::tr("Pozostały wylosowany czas do następnej zmiany okresu. Sama forma nie przeskakuje wtedy do jego centrum."));
    add(status,QObject::tr("Średni czas okresu"),number(meanRegimeDays(state.regime,perk,config))+QObject::tr(" dni"));
    add(status,QObject::tr("Zmiany okresu"),QString::number(state.transitions));
    QStringList visited;for(int r=0;r<regimeCount;++r)if(state.visited&(1<<r))visited.append(regimeName(r));
    add(status,QObject::tr("Odwiedzone okresy"),QString::number(visited.size()),visited.join(", "));
    add(model,QObject::tr("Powrót F / dzień"),number((state.base-state.form)*(1-a)),QObject::tr("Przewidywany składnik powrotu do bazy w jednym dniu, przy niezmienionej bazie i bez losowości."));
    add(model,QObject::tr("Powrót μ / dzień"),number((config.centers[state.regime]-state.base)*(1-baseA)));
    add(model,QObject::tr("Rozrzut nowej bazy"),number(config.entryDeviation[state.regime]));
    const auto probabilities=transitionProbabilities(state.regime,perk,config);
    for(int r=0;r<regimeCount;++r)if(r!=state.regime)add(QObject::tr("Następna zmiana okresu"),regimeName(r),number(probabilities[r]*100,2)+" %",QObject::tr("Szansa przy najbliższej zmianie okresu, nie w każdym dniu."));
    add(random,QObject::tr("Stan RNG"),QString::number(state.randomState));
    return {{"automatic",enabled},{"pending",false},{"regimeIndex",state.regime},{"form",state.form},{"base",state.base},{"regime",regimeName(state.regime)},{"date",state.date.toString("dd.MM.yyyy")},{"transitions",state.transitions},{"rows",rows}};
}
Checkpoint::Checkpoint(Session &session,const QVector<Jumper *> &entries):live(session),before(session),athletes(entries){for(auto *athlete:athletes)if(athlete && athlete->getSimulationProfile())forms.insert(athlete->getIDStr(),athlete->getSimulationProfile()->form);}
Checkpoint::~Checkpoint(){restore();}
void Checkpoint::restore(){
    if(finished)return;finished=true;live=before;
    for(auto *athlete:athletes)if(athlete && athlete->getSimulationProfile() && forms.contains(athlete->getIDStr())){
        auto profile=*athlete->getSimulationProfile();profile.form=forms.value(athlete->getIDStr());QString error;athlete->setSimulationProfile(profile,error);
    }
}
}
