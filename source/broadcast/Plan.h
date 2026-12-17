#pragma once
#include <QSet>
#include <QString>
#include <QStringList>

namespace Broadcast {

// What the viewer wants to see. The style gives the usual set of cards and how much they say; every
// card can be added to it or taken away.
struct Plan {
    enum Style {Television,Numbers,Short};
    enum Amount {Few,Usual,Many};
    int style=Television;
    int curious=Usual;           // how many curiosities
    double tempo=1;              // the time of every card is multiplied by it
    bool prices=true;            // odds beside the favourite and the one worth watching
    QSet<QString> cards;         // that are shown
    QSet<int> silent;            // kinds of events without any cards, see Event::Kind

    Plan(int chosen=Television):style(qBound(0,chosen,2)),cards(usual(style)) {}
    bool shows(const char *card) const {return cards.contains(QLatin1String(card));}
    // Cards before the event, between the rounds and after the end; the names are kept in the settings.
    static const QStringList &before() {static const QStringList list{"hill","weather","calendar","last","table","battles","qualification","favourite","watch","facts","power","odds","starters"};return list;}
    static const QStringList &between() {static const QStringList list{"break.results","break.rise","break.facts"};return list;}
    static const QStringList &ending() {static const QStringList list{"end.results","end.rise","end.facts","end.tables","end.odds","end.next"};return list;}
    static QSet<QString> usual(int style)
    {
        const auto all=before()+between()+ending();QSet<QString> set(all.cbegin(),all.cend());
        if(style!=Numbers)set.remove("power");
        if(style==Short)for(const char *key:{"hill","calendar","last","qualification","watch","facts","odds","break.rise","end.odds","end.next"})set.remove(key);
        return set;
    }
    int some(int usual) const {return curious==Few?(usual+1)/2:curious==Many?usual*2:usual;}
};

}
