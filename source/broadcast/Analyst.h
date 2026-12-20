#pragma once
#include "Chronicle.h"
#include <QCoreApplication>
#include <QStringList>

namespace Broadcast {

// One thing worth saying. Everything in it can be read from results, never from the hidden form.
struct Fact {
    QString key;                 // which pattern it is, for example "streak-points"
    QString family;              // a broadcast takes few of one family
    QString person;              // athlete or country it is about, may be empty
    double weight=5;             // how interesting, about 1..12
    int depth=0;                 // 0: for everybody, 1: for people who follow the sport, 2: for those who love numbers
    QString title,text;
    QString figure,unit;         // the number that is shown large
};
struct Battle {Fact fact;QVector<Table::Row> rows;QString table;};

class Analyst {
    Q_DECLARE_TR_FUNCTIONS(Broadcast::Analyst)
public:
    explicit Analyst(const Day &day);
    const Forecast &forecast() const {return m_forecast;}
    QVector<Fact> before() const;                       // everything that fits today, unsorted
    QVector<Fact> after(const Event &now,bool final) const; // after a round or the whole event
    QStringList contenders(const Table &table) const;   // who can really win the standings in the last contest, at most three
    QVector<Battle> battles() const;                    // who fights for what in the standings
    QVector<Bet> bets() const;                          // curious ones, beside who wins
    struct Stat {QString value,label;};
    QVector<Stat> stats(const QString &id,int most) const; // why somebody is the favourite
    struct Start {int event;const Score *score;};       // of an athlete in the contests of one person
    QVector<Start> lately(const QString &id,int most) const; // the latest contests, the oldest first
    struct Wave {QString id;QVector<Start> starts;int recent=0;double step=0,gain=0;}; // recent: so many of the last ones are better by step than those before
    Wave rising() const;                                // whose results get better and better
    // The most interesting ones for this broadcast: different families and people, not those told lately.
    QVector<Fact> choose(QVector<Fact> facts,int count,int depth,const QStringList &told,const QSet<QString> &spared={}) const;

    static QString air(const Air &air);                 // the wind in words
    static QString number(double value,int decimals=0);
    static QString contests(int n);
    static QString wins(int n);
    static QString podiums(int n);
    static QString times(int n);
    static QString places(int n);
    static QString athletes(int n);
    static QString persons(int n);
    static QString years(int n);
    static QString counted(int n,const QString &forms);  // picks from "one|a few|many"
    static QString points(double p) {return tr("%1 pkt").arg(number(p,std::abs(p-qRound(p))<.05?0:1));}
    static QString metres(double m) {return tr("%1 m").arg(number(m,std::abs(m-qRound(m))<.05?0:1));}
    static QString hill(const Event &e) {return e.hill+" HS"+QString::number(qRound(e.hs));}
private:
    struct Career {QVector<Start> all,season;int wins=0,podiums=0,tens=0,seasonWins=0,seasonPodiums=0,best=0;};
    static int form(int n);                             // 0: one, 1: a few, 2: many
    const Career &career(const QString &id) const;
    QString name(const QString &id) const;
    QString spoken(const QString &text) const;           // a country that does something is a team
    QVector<Fact> spoken(QVector<Fact> facts) const;
    QVector<Fact> seen(const Event &now,bool final) const;
    QVector<Fact> known() const;
    QString pick(const QStringList &variants,const QString &salt) const;
    bool paid(int place) const {return place>0 && place<=(m_day.tables.isEmpty()?30:m_day.tables.first().paid);}
    void people(QVector<Fact> &out) const;
    void hillAndSeason(QVector<Fact> &out) const;
    void nations(QVector<Fact> &out) const;
    void weekend(QVector<Fact> &out) const;
    void standings(QVector<Fact> &out) const;
    void teams(QVector<Fact> &out) const;
    // The second book, in Patterns.cpp.
    void careers(QVector<Fact> &out) const;
    void line(QVector<Fact> &out) const;
    void venue(QVector<Fact> &out) const;
    void seasonNumbers(QVector<Fact> &out) const;
    void lands(QVector<Fact> &out) const;
    void theseDays(QVector<Fact> &out) const;
    void tablesMore(QVector<Fact> &out) const;
    void teamsMore(QVector<Fact> &out) const;
    void finish(const Event &now,bool final,QVector<Fact> &out) const;
    Day m_day;Forecast m_forecast;
    QHash<QString,Career> m_careers;
    QVector<int> m_contests;                            // individual contests of this season, indexes in the past
    QVector<int> m_every;                               // and of every season
};

}
