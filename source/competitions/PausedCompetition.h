#pragma once
#include "AbstractCompetitionManager.h"
#include <QJsonObject>
#include <memory>

// A competition put aside after one of its rounds and finished later.
// Until then the event itself stays as it was before the start.
namespace PausedCompetition {
// The competition with its results and the place where the manager stands.
QJsonObject capture(AbstractCompetitionManager &manager);
// Rounds already jumped; 0: nothing was saved.
int rounds(const QJsonObject &saved);
// The rules or the hill of the event are different now.
bool changedSince(const QJsonObject &saved,CompetitionInfo &competition);
// Fills the event with the saved rounds. Null with a reason when something they need is gone;
// the event may be changed then.
std::unique_ptr<AbstractCompetitionManager> restore(const QJsonObject &saved,CompetitionInfo &competition,IdentifiableObjectsStorage &storage,QString &error);
}
