#pragma once
#include "../../broadcast/Studio.h"

class CompetitionManagerWindow;
class CompetitionInfo;
class SeasonCalendar;
class Jumper;

// Reads from the season what the broadcast of a competition may tell. Nothing is changed here.
namespace QuickBroadcast {
QHash<const Jumper *,QString> startBibs(const CompetitionManagerWindow &window);
QString leaderBib(const SeasonCalendar &calendar,CompetitionInfo *event,const Jumper *athlete);
QString leaderBib(const CompetitionManagerWindow &window,const Jumper *athlete);
Broadcast::Event event(const CompetitionInfo &info,int season,bool results=true);
Broadcast::Day day(const CompetitionManagerWindow &window);              // as it was before the first jump
Broadcast::Event now(const CompetitionManagerWindow &window);            // with the results so far
QVector<Broadcast::Moved> moved(const CompetitionManagerWindow &window); // the standings with today's points
QString flag(const QString &country);
QVariantList cards(const CompetitionManagerWindow &window,const QString &part,const Broadcast::Plan &plan); // "before", "between" or "ending"
QVariantList sample(const QString &part,const Broadcast::Plan &plan); // the same cards of a made-up season, for the settings
}
