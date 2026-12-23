#pragma once
#include "../../competitions/AbstractCompetitionManager.h"
#include "../../competitions/CompetitionManagers/IndividualCompetitionManager.h"
#include "../../competitions/CompetitionManagers/KORoundManager.h"
#include "../../competitions/CompetitionManagers/TeamCompetitionManager.h"
#include "../../competitions/StartListCompetitorStatus.h"
#include <QVariantMap>
#include <algorithm>
#include <functional>

// The current ranking in the short form that is shown over the 3D picture.
namespace QuickRaceStandings {
using Flag=std::function<QString(const QString &country)>;

inline double lastDistance(const CompetitionSingleResult &result)
{
    const auto jumps=result.getJumps();
    if(jumps.isEmpty() || jumps.last().getDNS() || jumps.last().getDSQ())return -1.;
    return jumps.last().getDistance();
}

inline QVariantMap row(const CompetitionSingleResult &result,const Flag &flag,const Jumper *latest,const Team *latestTeam,int jumpsNow)
{
    const auto *team=result.getTeam();const auto *jumper=result.getJumper();const bool teams=result.getType()==CompetitionSingleResult::TeamResult;
    const QString code=teams?team?team->getCountryCode():QString():jumper?jumper->getCountryCode():QString();
    return {{"place",result.getPosition()},{"name",teams?code:jumper?jumper->getNameAndSurname():QString()},{"flag",flag(code)},
            {"distance",lastDistance(result)},{"points",qRound64(result.getPointsSum()*10)/10.},{"out",result.isTeamDisqualified()},{"done",result.getJumps().size()>=jumpsNow},
            {"latest",teams?team && team==latestTeam:jumper && jumper==latest}};
}

// Everybody with a jump, from the best one.
inline QVector<const CompetitionSingleResult *> ranking(AbstractCompetitionManager &manager)
{
    QVector<const CompetitionSingleResult *> order;auto *results=manager.getResults();if(!results)return order;
    for(const auto &result:results->getResultsReference())if(!result.getJumps().isEmpty())order.append(&result);
    std::stable_sort(order.begin(),order.end(),[](auto *a,auto *b){
        if(a->isTeamDisqualified()!=b->isTeamDisqualified())return b->isTeamDisqualified();
        if(a->getPosition()!=b->getPosition() && a->getPosition()>0 && b->getPosition()>0)return a->getPosition()<b->getPosition();
        return a->getPointsSum()>b->getPointsSum();});
    return order;
}

// The first places and the result of the last jump, also from further down the table.
// cut: how many go on from this round, with the points that give the last of these places today.
inline QVariantMap current(AbstractCompetitionManager &manager,const Jumper *latest,const Team *latestTeam,int limit,const Flag &flag)
{
    auto *results=manager.getResults();if(!results)return {};
    const auto order=ranking(manager);
    // Jumps that belong to a finished part of this round: in a team event one for every group.
    const int round=std::max(1,manager.getActualRound());int jumpsNow=round;
    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(&manager))jumpsNow=(round-1)*std::max(1,int(manager.getCompetitionRules()->getJumpersInTeamCount()))+std::max(1,teams->getActualGroup());
    QVariantList rows;QVariantMap own;
    for(int i=0;i<order.size();++i) {
        auto entry=row(*order[i],flag,latest,latestTeam,jumpsNow);if(entry["place"].toInt()<1 && !entry["out"].toBool())entry["place"]=i+1;
        if(i<limit)rows.append(entry);
        if(entry["latest"].toBool())own=entry;
    }
    QVariantMap standings{{"rows",rows},{"count",order.size()}};if(!own.isEmpty())standings["latest"]=own;
    if(const int cut=manager.advancementLimit();cut>0)standings["cut"]=cut;
    // The duel of the moment: the athletes of one group, the ones without a jump at the end.
    if(auto *individual=dynamic_cast<IndividualCompetitionManager *>(&manager);individual && individual->getKOManager()) {
        standings.remove("cut"); // places in the table do not decide here
        if(auto *group=individual->getKOManager()->getActualGroup();group && group->getJumpers().size()<=6) {
            QVariantList duel;
            for(auto *jumper:group->getJumpers())if(jumper) {
                const auto *result=results->getResultOfIndividualJumper(jumper);const bool jumped=result && result->getJumps().size()>=manager.getActualRound();
                duel.append(QVariantMap{{"name",jumper->getNameAndSurname()},{"flag",flag(jumper->getCountryCode())},{"jumped",jumped},{"distance",jumped?lastDistance(*result):-1.},{"latest",jumper==latest},{"points",jumped?qRound64(result->getPointsSum()*10)/10.:0.}});
            }
            std::stable_sort(duel.begin(),duel.end(),[](const QVariant &a,const QVariant &b){const auto x=a.toMap(),y=b.toMap();
                if(x["jumped"]!=y["jumped"])return x["jumped"].toBool();return x["points"].toDouble()>y["points"].toDouble();});
            standings["duel"]=duel;standings["duelNumber"]=group->getNumber();
        }
    }
    return standings;
}
}
