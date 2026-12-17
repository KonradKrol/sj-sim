#pragma once
#include "Analyst.h"
#include "Plan.h"
#include <QVariantList>
#include <functional>

namespace Broadcast {

// Puts the cards of a broadcast in order: before the event, between the rounds and after the end.
// A card is a map that the interface draws; long lists are cut into pages there.
class Studio {
    Q_DECLARE_TR_FUNCTIONS(Broadcast::Studio)
public:
    static constexpr int Television=Plan::Television,Numbers=Plan::Numbers,Short=Plan::Short;
    using Flag=std::function<QString(const QString &country)>;
    Studio(const Day &day,Flag flag,const Plan &plan,const QStringList &told={});
    QVariantList before();
    static int screens(const QVariantList &cards); // a long list takes several
    QVariantList between(const Event &now);             // after a round that is not the last one
    QVariantList ending(const Event &now,const QVector<Moved> &tables);
    const Analyst &analyst() const {return m_analyst;}
    QStringList told() const {return m_told;}           // what was said in this broadcast, for the next ones
    static constexpr int page=10;
private:
    using Card=QVariantMap;
    Card card(const QString &kind,const QString &title,double seconds) const;
    Card title() const;
    Card hill() const;
    Card weather() const;
    Card calendar() const;
    Card field() const;                                 // of a qualification: how many go on
    Card table(const Table &table,int rows) const;
    Card scores(const Event &event,const QString &title,int rows) const;
    QVariantList told(const QVector<Analyst::Stat> &stats) const;
    QVariantList form(const QVector<Analyst::Start> &starts,int recent) const;
    bool priced() const;
    Card favourite() const;
    Card watch() const;
    Card odds();
    Card power() const;
    Card battle(const Battle &battle) const;
    Card fact(const Fact &fact) const;
    Card starters() const;
    Card results(const Event &now,bool final) const;
    Card moved(const Moved &table,int rows) const;
    Card rise(const Event &now) const;
    Card settled(const Event &now) const;
    QVariantMap row(const QString &id,const QString &name,const QString &country) const;
    QString eventName() const;
    static QString when(const Event &event);
    void tell(QVariantList &cards,const QVector<Fact> &facts,const char *slot);
    QVariantList timed(QVariantList cards) const;
    void shorten(QVariantList &cards);       // in the tempo of the viewer
    Day m_day;Analyst m_analyst;Flag m_flag;Plan m_plan;int m_mode;QStringList m_told,m_before;
    QSet<QString> m_shown;                              // people with a card of their own
    bool full() const {return m_day.today.kind==Event::Contest;}
    bool practice() const {return m_day.today.kind==Event::Training || m_day.today.kind==Event::Trial;}
};

}
