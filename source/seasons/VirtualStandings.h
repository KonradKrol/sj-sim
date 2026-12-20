#pragma once
#include "Classification.h"
#include "../competitions/AbstractCompetitionManager.h"
#include "../competitions/CompetitionManagers/TeamCompetitionManager.h"
#include <QHash>
#include <QSet>
#include <algorithm>

// The standings of a season as they would be if the competition ended badly for everyone who can still be
// overtaken: points for places count for the worst place an athlete can still get in this round, points from
// jumps count as they are. Nothing is stored; the real standings change only after the competition.
namespace VirtualStandings {
struct Row {
    const Jumper *jumper=nullptr;QString country;
    double points=0,gained=0;
    int place=0,before=0; // before: without this competition, 0 for somebody who was not in the standings
    bool waiting=false;   // still to jump in this round
};

// Who has not jumped yet in this round, also in the later groups of a team event.
struct Waiting {
    QSet<const Jumper *> jumpers; // of the whole round
    QSet<const Jumper *> jumped;  // of the whole round
    QSet<const Team *> teams;     // of this part of the round
    int places=0;                 // how many may still move past the others now
};
inline Waiting waiting(AbstractCompetitionManager &manager)
{
    Waiting result;auto *teams=dynamic_cast<TeamCompetitionManager *>(&manager);const auto &statuses=manager.getStartListStatusesReference();
    if(!teams) {
        for(const auto &status:statuses)if(auto *jumper=status.getJumper())(status.getJumpStatus()==StartListCompetitorStatus::Unfinished?result.jumpers:result.jumped).insert(jumper);
        result.places=result.jumpers.size();return result;
    }
    const int round=std::max(1,manager.getActualRound()),size=std::max(1,int(manager.getCompetitionRules()->getJumpersInTeamCount()));
    const auto rounds=teams->getRoundsTeamsReference();if(round>rounds.size())return result;
    for(auto *team:rounds[round-1]) {
        if(!team)continue;
        auto *own=manager.getResults()?manager.getResults()->getResultOfTeam(team):nullptr;
        if(own && own->isTeamDisqualified())continue;
        QSet<const Jumper *> done;
        if(own){const auto &jumps=own->getJumpsReference();for(int i=(round-1)*size;i<jumps.size();++i)done.insert(jumps[i].getJumper());}
        for(auto *jumper:team->getJumpersReference())if(jumper)(done.contains(jumper)?result.jumped:result.jumpers).insert(jumper);
        for(const auto &status:statuses)if(status.getJumpStatus()==StartListCompetitorStatus::Unfinished && team->getJumpersReference().contains(status.getJumper())){result.teams.insert(team);break;}
    }
    result.places=result.teams.size();
    return result;
}

inline bool isWaiting(const Waiting &list,const CompetitionSingleResult &result)
{
    return result.getTeam()?list.teams.contains(result.getTeam()):list.jumpers.contains(result.getJumper());
}

// The worst place that every result can still get: all who have not jumped and are not ahead may move past it.
inline QHash<const CompetitionSingleResult *,int> worstPlaces(AbstractCompetitionManager &manager,const Waiting &list)
{
    QHash<const CompetitionSingleResult *,int> places;auto *results=manager.getResults();if(!results)return places;
    const auto &all=results->getResultsReference();
    for(const auto &result:all) {
        if(result.getPosition()<1)continue;
        int ahead=0;for(const auto &other:all)if(&other!=&result && isWaiting(list,other) && other.getPosition()>0 && other.getPosition()<result.getPosition())++ahead;
        places.insert(&result,result.getPosition()+list.places-ahead-(isWaiting(list,result)?1:0));
    }
    return places;
}

inline QVector<Row> rows(const Classification &classification,AbstractCompetitionManager &manager)
{
    auto *event=manager.getCompetitionInfo();if(!event || !manager.getResults())return {};
    const bool teams=classification.getClassificationType()==Classification::Team;
    QVector<Row> rows;QHash<const Jumper *,int> byJumper;QHash<QString,int> byCountry;
    const auto find=[&](const Jumper *jumper,const QString &country)->Row & {
        int &at=teams?byCountry[country]:byJumper[jumper]; // one more than the index
        if(!at){Row row;row.jumper=teams?nullptr:jumper;row.country=country;rows.append(row);at=rows.size();}
        return rows[at-1];
    };
    const auto own=classification.contributions(event);
    for(auto *result:classification.getRankedResults()) {
        auto &row=find(result->getJumper(),teams?result->getTeamCode():result->getJumper()?result->getJumper()->getCountryCode():QString());
        row.points=result->getPointsSum();
        // A competition that is already in the standings must not count twice.
        if(result->getCompetitionsResults().contains(&event->getResultsReference()))
            for(const auto &c:own)if(teams?c.country==row.country:c.jumper==row.jumper)row.points-=c.points;
    }
    const auto rank=[&](int Row::*place,double least) {
        QVector<int> order;for(int i=0;i<rows.size();++i)if(rows[i].points>least)order.append(i);
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){return rows[a].points>rows[b].points;});
        for(int i=0;i<order.size();++i)rows[order[i]].*place=i && qFuzzyCompare(1+rows[order[i]].points,1+rows[order[i-1]].points)?rows[order[i-1]].*place:i+1;
    };
    rank(&Row::before,0);
    const auto list=waiting(manager);
    for(const auto &c:classification.contributions(event,worstPlaces(manager,list))) {
        auto &row=find(c.jumper,c.country);row.points+=c.points;row.gained+=c.points;
    }
    rank(&Row::place,-1e9);
    QSet<QString> still,started;
    if(teams) {
        for(const auto *jumper:list.jumpers)still.insert(jumper->getCountryCode());
        for(const auto *jumper:list.jumped)started.insert(jumper->getCountryCode());
    }
    for(auto &row:rows)row.waiting=teams?still.contains(row.country) && !started.contains(row.country):list.jumpers.contains(row.jumper);
    std::stable_sort(rows.begin(),rows.end(),[](const Row &a,const Row &b){return a.place<b.place;});
    return rows;
}
}
