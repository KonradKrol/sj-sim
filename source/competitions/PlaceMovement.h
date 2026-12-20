#pragma once
#include "CompetitionInfo.h"
#include "CompetitionResults.h"
#include "CompetitionRules.h"
#include <algorithm>

// How many places a competitor has gained (positive) or lost since the end of the previous round.
namespace PlaceMovement {
// Only those who have jumped as often as anybody are compared: before that, whoever jumps first would
// seem to overtake everyone who still waits.
inline int sincePreviousRound(const CompetitionResults &results,const CompetitionSingleResult &own)
{
    const auto all=results.getResults();int most=0;for(const auto &r:all)most=std::max(most,int(r.getJumps().size()));
    auto *competition=own.getCompetition();const auto *rules=competition?competition->getRulesPointer():nullptr;
    const int perRound=own.getType()==CompetitionSingleResult::TeamResult && rules?std::max(1,rules->getJumpersInTeamCount()):1;
    const int before=most>0?(most-1)/perRound*perRound:0;
    if(before<1 || own.getJumps().size()<most || own.isTeamDisqualified())return 0;
    const auto score=[](const CompetitionSingleResult &r,int jumps){return qRound64(r.pointsForJumps(jumps)*10);};
    const auto ownBefore=score(own,before),ownNow=score(own,most);int placeBefore=1,placeNow=1;
    for(const auto &r:all)if(r.getJumps().size()>=most && !r.isTeamDisqualified()){if(score(r,before)>ownBefore)++placeBefore;if(score(r,most)>ownNow)++placeNow;}
    // The place in the table counts everybody: without points for the last jump even those who did not go on are ahead.
    return placeBefore-(own.getPosition()>0?own.getPosition():placeNow);
}
}
