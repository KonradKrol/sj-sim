#pragma once
#include "Chronicle.h"
#include <QCoreApplication>

namespace Broadcast {

// A made-up middle of a season for looking at the cards without a competition: the same every time.
struct Sample {
    Day day;
    Event half,whole;            // today's contest after the first round and after the end
    QVector<Moved> tables;       // the standings with today's points
};

class SampleSeason {
    Q_DECLARE_TR_FUNCTIONS(Broadcast::SampleSeason)
public:
    // At least twelve athletes and a few hills (name, country, K and HS); too few are filled with invented ones.
    static Sample make(QVector<Starter> athletes,QVector<Event> hills);
};

}
