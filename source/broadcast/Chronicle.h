#pragma once
#include <QPointF>
#include <QDate>
#include <QHash>
#include <QSet>
#include <QString>
#include <QVector>
#include <functional>

// What an analyst of a broadcast may know: results, start lists, the calendar and the standings.
// Plain values, copied out of the season before a competition, so nothing here can change a result.
namespace Broadcast {

struct Leap {double distance=0,points=0,wind=0,windPoints=0,gatePoints=0,style=0;int gate=0,place=0;bool valid=true,fell=false;}; // place: in its round

struct Score {
    QString id,name,country;     // of an athlete, or the code of a country for a team
    int place=0;double points=0;bool out=false;
    QVector<Leap> leaps;         // one for every round, in a team event one for every member and round
    QVector<int> after;          // place after every round
    int gained() const {return after.size()>1 && place>0?after[after.size()-2]-place:0;} // in the last round
};

struct Event {
    enum Kind {Contest,Qualification,Trial,Training};
    QString id,group;            // group: the contest that a training, a trial round or a qualification belongs to
    int kind=Contest;bool team=false,played=false,knockout=false;
    QDate date;int season=1,rounds=2,advance=0; // advance: how many go on from a qualification
    QString hill,country;double k=0,hs=0;
    QVector<Score> scores;       // from the best one
    QVector<Score> members;      // of a team event: the athletes by themselves
    QSet<QString> tables;        // standings that it counts for
    bool flying() const {return hs>=185;}
    int size() const {return hs>=185?3:hs>=110?2:hs>=85?1:0;}
    bool sameHill(const Event &o) const {return hill==o.hill && qRound(hs)==qRound(o.hs);}
    const Score *of(const QString &id) const {for(const auto &s:scores)if(s.id==id)return &s;return nullptr;}
    const Score *member(const QString &id) const {for(const auto &s:team?members:scores)if(s.id==id)return &s;return nullptr;}
};

struct Starter {
    QString id,name,country,photo;int number=0,birthYear=0;QDate birthDate;
    double personalBest=0,form=0;
    QVector<Starter> squad;      // of a team
    QString leaderBib;
    int overall=70;
};

struct Table {
    QString id,name;bool teams=false;
    struct Row {QString id,name,country;double points=0;int place=0;};
    QVector<Row> rows;           // now, from the best one
    struct Step {QString event;QVector<Row> top;}; // the first fifteen after a contest
    QVector<Step> steps;         // after every contest so far, from the first one
    int left=0;                  // contests still to come, today's one included
    double most=0,second=0;      // points for the first and the second place
    int paid=30;                 // how many places bring points
    bool scored=false;           // the notes of the jumps are added up, like at the Four Hills
    double swing() const {return scored?most*.12:most;} // what one contest can change between two of the best
    const Row *of(const QString &id) const {for(const auto &r:rows)if(r.id==id)return &r;return nullptr;}
};

// The wind before the start, measured along the hill for a few minutes.
struct Air {bool known=false;double head=0,cross=0,strength=0,swing=0,table=0,landing=0;};

struct Day {
    Event today;                 // its results only after the round or the whole event
    QVector<Starter> starters;
    QVector<Event> past;         // everything played before, the oldest first
    QVector<Event> ahead;        // the next contests
    QVector<Table> tables;       // that count today, the main one first
    int number=0,contests=0;     // which contest of the season it is
    bool season=false;           // belongs to a season
    Air air;
    double record=0;             // of the hill
    double windPoints=0,tailPoints=0,gatePoints=0,metrePoints=0; // for one metre per second under the skis and in the back, one gate, one metre
    int gate=0;
    // From the certificate of the hill, zero when unknown. Metres, degrees and kilometres per hour.
    struct Shape {double inrun=0,longest=0,drop=0,table=0,inrunAngle=0,landingAngle=0,speed=0;int gates=0;QVector<QPointF> run,hill;} shape; // inrun: from today's gate; run and hill: the line of the inrun and of the landing hill
    QVector<QPair<QString,QString>> pairs; // of a knockout round, athletes by their id
    QString stage;               // the number of a training, when there are more of them
    quint32 seed=1;              // the same for the same event
    QHash<QString,QString> countries; // names by the code
    QString country(const QString &code) const {return countries.value(code,code);}
    const Starter *starter(const QString &id) const {for(const auto &s:starters)if(s.id==id)return &s;return nullptr;}
};

// The standings with the points of today's contest in them.
struct Moved {
    QString name;bool teams=false;
    struct Row {QString id,name,country;double points=0,gained=0;int place=0,before=0;}; // before: 0 for somebody new
    QVector<Row> rows;
};

// Chances by a few thousand played contests. The strength of everybody comes from the points of the
// latest jumps: contests count most, then qualifications, trial rounds and trainings. Coarse athlete ratings have only a small say.
class Forecast {
public:
    static constexpr double formShare=.04,overallShare=.11;
    static constexpr int plays=4000;
    struct Runner {QString id,name,country;double rating=0,spread=7;int samples=0;};
    using Claim=std::function<bool(const QVector<int> &order,const QVector<float> &points)>; // order: runners from the first place
    Forecast()=default;
    explicit Forecast(const Day &day);
    const QVector<Runner> &runners() const {return m_runners;} // from the best chance to win
    double win(int runner) const {return m_win.value(runner);}
    double podium(int runner) const {return m_podium.value(runner);}
    double chance(const Claim &claim) const;
    int find(const QString &id) const;
    static double odds(double chance);       // decimal, with the usual margin of a bookmaker
    static QString written(double odds);
    bool isEmpty() const {return m_runners.size()<2;}
private:
    QVector<Runner> m_runners;QVector<double> m_win,m_podium;
    QVector<QVector<int>> m_orders;QVector<QVector<float>> m_points;
};

// A bet that is only shown. After the contest it is known whether it came true.
struct Bet {QString text,key;double odds=0;Forecast::Claim claim;};

// How somebody jumps compared with the ten best of the same round, points for a jump; for trends.
double strength(const Event &event,const Score &score);

}
