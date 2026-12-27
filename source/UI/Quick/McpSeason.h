#pragma once
#include "../Seasons/SimulationSaveManagerWindow.h"
#include "../../seasons/SimulationSave.h"
#include "../../seasons/ClassificationSingleResult.h"
#include "../../simulator/Jumper.h"
#include "../../simulator/Hill.h"
#include <QJsonArray>
#include <QJsonObject>
#include <cmath>

namespace McpSeason {
using Object=QJsonObject;
using Array=QJsonArray;
using Plan=decltype(AutoForm::Session::plans);
inline QStringList actions(){
    return {"rise","fall","crisis","peak","exact","surge","slump"};
}
inline QString describe(AutoForm::Session::Change change){
    static const QStringList labels{QObject::tr("Stopniowy wzrost"),QObject::tr("Stopniowy spadek"),
        QObject::tr("Głęboki kryzys"),QObject::tr("Szczyt formy"),QObject::tr("Forma %1"),
        QObject::tr("Gwałtowny wzrost"),QObject::tr("Gwałtowny spadek")};
    return change.action==4?labels.at(4).arg(change.value):labels.value(change.action);
}
inline Object read(SimulationSave &save){
    Array athletes,planned,calendars;
    const auto &engine=save.formEngine();
    const auto *next=save.getNextCompetition();
    for(auto *j:save.getJumpersReference())if(j && j->getSimulationProfile()){
        const auto id=j->getIDStr();
        Object athlete{{"id",id},{"name",j->getNameAndSurname()},{"country",j->getCountryCode()}};
        if(!engine.enabled || save.getShowForm())athlete["form"]=j->getSimulationProfile()->form;
        athletes.append(athlete);
        const auto days=engine.plans.value(id);
        for(auto it=days.cbegin();it!=days.cend();++it)
            planned.append(Object{{"id",id},{"date",it.key().toString(Qt::ISODate)},{"action",actions().at(it->action)},{"value",it->value}});
    }
    for(auto *cal:save.getActualSeason()->getCalendarsReference())if(cal)calendars.append(cal->getName());
    return {{"athletes",athletes},{"plans",planned},{"automatic",engine.enabled},{"dates",save.getActualSeason()->getDatesEnabled()},
            {"calendars",calendars},{"season",save.getActualSeason()->getSeasonNumber()},
            {"nextDate",next?next->getScheduledDate().toString(Qt::ISODate):QString()}};
}

inline QString plan(const Object &data,const Array &requests,Plan &plans,QVariantList &preview){
    const auto base=QDate::fromString(data["nextDate"].toString(),Qt::ISODate);
    QHash<QString,QString> names;
    for(const auto &item:data["athletes"].toArray()){
        const auto a=item.toObject();names[a["id"].toString()]=a["name"].toString();
    }
    QSet<QString> seen;
    for(const auto &item:requests){
        const auto request=item.toObject();
        const auto id=request["id"].toString(),action=request["action"].toString();
        const int offset=request["days"].toInt(-1);
        if(request.contains("days")==request.contains("date"))return "Podaj datę lub liczbę dni.";
        const auto date=request.contains("days") && offset>=0 ? base.addDays(offset):QDate::fromString(request["date"].toString(),Qt::ISODate);
        const auto iso=date.toString(Qt::ISODate);
        if(!names.contains(id) || !date.isValid() || iso.isEmpty() || seen.contains(id+"/"+iso))return "Sprawdź zawodnika i datę. Jedna zmiana na dzień.";
        seen.insert(id+"/"+iso);
        const auto before=plans.value(id);
        QString after;
        if(action=="remove"){
            if(!before.contains(date))return "Nie ma takiej zaplanowanej zmiany.";
            plans[id].remove(date);
            if(plans[id].isEmpty())plans.remove(id);
            after=QObject::tr("Usuń z planu");
        }else{
            if(!base.isValid() || !data["dates"].toBool() || !data["automatic"].toBool())return "Włącz daty i automatyczną formę. Potrzebne jest następne wydarzenie z datą.";
            if(date<base)return "Data poprzedza najbliższe wydarzenie.";
            const int index=actions().indexOf(action),value=request["value"].toInt();
            if(index<0 || (index==4 && (value<1 || value>100)))return "Nieprawidłowa zmiana formy.";
            plans[id][date]={index,index==4?value:0};
            after=describe(plans[id][date]);
        }
        const auto old=before.contains(date)?describe(before[date]):QStringLiteral("—");
        if(old!=after)preview<<QVariantMap{{"label",names[id]+" · "+iso},{"before",old},{"after",after}};
    }
    return {};
}

// Individual results only. Keep the team's ranking out of an athlete's statistics.
inline Object compare(SimulationSave &save,const Object &args){
    const auto ids=args["ids"].toArray();
    const auto kind=args["type"].toString("competition");
    const double low=args["minK"].toDouble(0),high=args["maxK"].toDouble(500);
    if(ids.isEmpty() || ids.size()>20 || low>high)return {{"error","Wybierz 1–20 zawodników i prawidłowy zakres K."}};
    QSet<QString> requested;
    for(const auto &id:ids)requested.insert(id.toString());
    struct Stats{
        int starts=0,wins=0,podiums=0,top10=0,jumps=0,dsq=0,dns=0,ranked=0;
        double places=0,points=0,meters=0,longest=0,wind=0,judges=0;
        Array results;
    };
    QHash<QString,Stats> stats;
    auto *season=save.getActualSeason();
    if(args.contains("season")){
        season=nullptr;
        for(auto &s:save.getSeasonsReference())if(s.getSeasonNumber()==args["season"].toInt(-1))season=&s;
    }
    if(!season)return {{"error","Nieznany sezon."}};
    const QStringList types{"competition","qualification","training","trial","all"};
    if(!types.contains(kind))return {{"error","Nieznany rodzaj zawodów."}};
    for(auto *cal:season->getCalendarsReference()){
        if(!cal || (args.contains("calendar") && cal->getName()!=args["calendar"].toString()))continue;
        for(auto *e:cal->getCompetitionsReference()){
            if(!e || !e->getPlayed() || e->getCancelled() || !e->getHill() || e->getRules().getCompetitionType()==CompetitionRules::Team)continue;
            const auto type=e->getSerieType()==CompetitionInfo::Qualifications?"qualification":e->getSerieType()==CompetitionInfo::Training?"training":e->getSerieType()==CompetitionInfo::TrialRound?"trial":"competition";
            const double k=e->getHill()->getKPoint();
            if(k<low || k>high || (kind!="all" && kind!=type))continue;
            for(auto &r:e->getResultsReference().getResultsReference()){
                if(!r.getJumper() || !requested.contains(r.getJumper()->getIDStr()))continue;
                auto &s=stats[r.getJumper()->getIDStr()];
                ++s.starts;
                const auto before=s.jumps;
                for(auto &jump:r.getJumpsReference()){
                    if(jump.getDNS()){++s.dns;continue;}
                    if(jump.getDSQ()){++s.dsq;continue;}
                    ++s.jumps;s.meters+=jump.getDistance();s.longest=qMax(s.longest,jump.getDistance());
                    s.wind+=jump.getAveragedWind();s.judges+=jump.getJudgesPoints();
                }
                if(before==s.jumps || r.getPosition()<=0)continue;
                ++s.ranked;s.places+=r.getPosition();s.points+=r.getPointsSum();
                s.wins+=r.getPosition()==1;s.podiums+=r.getPosition()<=3;s.top10+=r.getPosition()<=10;
                if(args["details"].toBool())s.results.append(Object{{"hill",e->getHill()->getName()},{"k",k},{"type",type},
                    {"date",e->getScheduledDate().toString(Qt::ISODate)},{"rank",r.getPosition()},{"points",r.getPointsSum()}});
            }
        }
    }
    Array out;
    for(auto *j:save.getJumpersReference())if(j && requested.remove(j->getIDStr())){
        const auto s=stats.value(j->getIDStr());
        Object v{{"id",j->getIDStr()},{"name",j->getNameAndSurname()},{"starts",s.starts},{"ranked",s.ranked},
                 {"wins",s.wins},{"podiums",s.podiums},{"top10",s.top10},{"validJumps",s.jumps},{"dns",s.dns},{"dsq",s.dsq}};
        if(s.ranked){v["meanRank"]=s.places/s.ranked;v["meanContestPoints"]=s.points/s.ranked;}
        if(s.jumps){v["meanDistance"]=s.meters/s.jumps;v["longest"]=s.longest;v["meanWind"]=s.wind/s.jumps;v["meanStylePoints"]=s.judges/s.jumps;}
        if(!s.results.isEmpty())v["results"]=s.results;
        out.append(v);
    }
    if(!requested.isEmpty())return {{"error","Nieznany zawodnik."}};
    return {{"season",season->getSeasonNumber()},{"individual",out}};
}
}
