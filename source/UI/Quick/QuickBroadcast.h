#pragma once
#include "../../broadcast/Studio.h"

class CompetitionManagerWindow;
class CompetitionInfo;

// Reads from the season what the broadcast of a competition may tell. Nothing is changed here.
namespace QuickBroadcast {
Broadcast::Event event(const CompetitionInfo &info,int season,bool results=true);
Broadcast::Day day(const CompetitionManagerWindow &window);              // as it was before the first jump
Broadcast::Event now(const CompetitionManagerWindow &window);            // with the results so far
QVector<Broadcast::Moved> moved(const CompetitionManagerWindow &window); // the standings with today's points
QString flag(const QString &country);
QVariantList cards(const CompetitionManagerWindow &window,const QString &part,int mode); // "before", "between" or "ending"
}
