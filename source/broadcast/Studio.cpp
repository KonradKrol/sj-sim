#include "Studio.h"
#include "Lands.h"
#include <QLocale>
#include <algorithm>
#include <cmath>

namespace Broadcast {

// Who leads or wins, in a sentence.
static QString said(const QString &id,const QString &name,bool team) {return team?Lands::team(id,name):name;}

Studio::Studio(const Day &day,Flag flag,const Plan &plan,const QStringList &told):m_day(day),m_analyst(day),m_flag(std::move(flag)),m_plan(plan),m_mode(std::clamp(plan.style,0,2)),m_before(told) {}

Studio::Card Studio::card(const QString &kind,const QString &title,double seconds) const
{
    return {{"kind",kind},{"title",title},{"seconds",seconds*(m_mode==Numbers?1.2:m_mode==Short?.62:1.)}};
}

QVariantMap Studio::row(const QString &id,const QString &name,const QString &country) const
{
    QVariantMap r{{"name",name},{"country",country},{"flag",m_flag?m_flag(country):QString()}};
    if(id==country)r["whole"]=true; // a team: its name is not a first name and a surname
    if(const auto *s=m_day.starter(id);s && !s->photo.isEmpty())r["photo"]=s->photo;
    return r;
}

QString Studio::when(const Event &event) {return event.date.isValid()?QLocale().toString(event.date,"d MMMM"):QString();}

QString Studio::eventName() const
{
    switch(m_day.today.kind) {
    case Event::Training:return m_day.stage.isEmpty()?tr("Trening"):tr("Trening %1").arg(m_day.stage);
    case Event::Trial:return tr("Seria próbna");
    case Event::Qualification:return tr("Kwalifikacje");
    default:return m_day.today.team?tr("Konkurs drużynowy"):m_day.today.knockout?tr("Konkurs w parach"):tr("Konkurs indywidualny");
    }
}

Studio::Card Studio::title() const
{
    auto c=card("title",Analyst::hill(m_day.today),practice()?5:full()?7:6);
    c["flag"]=m_flag?m_flag(m_day.today.country):QString();c["event"]=eventName();
    QStringList notes;if(const auto date=when(m_day.today);!date.isEmpty())notes.append(date);
    if(full() && m_day.number>0 && m_day.contests>1)notes.append(tr("%1. konkurs sezonu z %2").arg(m_day.number).arg(m_day.contests));
    if(practice()){notes.append(tr("Belka %1").arg(m_day.gate));if(m_day.air.known)notes.append(Analyst::air(m_day.air));}
    c["note"]=notes.join(QString::fromUtf8("  ·  "));
    QStringList names;if(!practice())for(const auto &t:m_day.tables)names.append(t.name);
    c["tables"]=names.mid(0,3).join(QString::fromUtf8("  ·  "));
    return c;
}

Studio::Card Studio::hill() const
{
    const auto &s=m_day.shape;const auto &e=m_day.today;auto c=card("hill",tr("Skocznia"),9);QVariantList rows;
    const auto add=[&rows](const QString &name,const QString &value,bool strong=false){rows.append(QVariantMap{{"name",name},{"value",value},{"strong",strong}});};
    add(tr("Punkt K"),Analyst::metres(e.k),true);add(tr("Rozmiar skoczni"),Analyst::metres(e.hs),true);
    if(m_day.record>0)add(tr("Rekord"),Analyst::metres(m_day.record),true);
    add(tr("Dzisiejsza belka"),s.gates>0?tr("%1 z %2").arg(m_day.gate).arg(std::max(s.gates,m_day.gate)):QString::number(m_day.gate));
    if(s.inrun>0)add(tr("Długość rozbiegu z tej belki"),Analyst::metres(std::round(s.inrun*10)/10));
    if(s.drop>0)add(tr("Różnica wysokości, od belki do wybiegu"),Analyst::metres(std::round(s.drop)));
    if(s.speed>0 && m_mode==Numbers)add(tr("Prędkość na progu według projektu"),tr("%1 km/h").arg(Analyst::number(s.speed)));
    if(s.inrunAngle>0 && m_mode!=Short)add(tr("Nachylenie rozbiegu i zeskoku"),QString::fromUtf8("%1° / %2°").arg(Analyst::number(s.inrunAngle),Analyst::number(s.landingAngle)));
    if(s.table>0 && m_mode==Numbers)add(tr("Wysokość progu"),Analyst::metres(s.table));
    if(m_day.metrePoints>0 && m_mode==Numbers)add(tr("Metr skoku / metr na sekundę wiatru / stopień belki"),tr("%1 / %2 / %3 pkt").arg(Analyst::number(m_day.metrePoints,1),Analyst::number(m_day.windPoints,1),Analyst::number(m_day.gatePoints,1)));
    c["rows"]=rows;c["name"]=Analyst::hill(e);c["flag"]=m_flag?m_flag(e.country):QString();
    c["text"]=e.flying()?tr("To skocznia do lotów: skok trwa około ośmiu sekund, a wiatr ma tu więcej czasu, żeby namieszać."):e.size()==2?tr("Duża skocznia. Liczy się wybicie, ale najwięcej zyskuje się w drugiej połowie lotu."):tr("Na mniejszej skoczni lot jest krótki. Najwięcej zależy od wybicia, a różnice punktowe są małe.");
    return c;
}

Studio::Card Studio::weather() const
{
    const auto &a=m_day.air;auto c=card("weather",tr("Wiatr i belka"),8);
    c["known"]=a.known;c["words"]=Analyst::air(a);c["text"]=Analyst::airAdvice(a);c["head"]=a.head;c["cross"]=a.cross;c["swing"]=a.swing;
    c["value"]=tr("%1 m/s").arg(Analyst::number(std::abs(a.head),1));c["gate"]=m_day.gate;
    QVariantList rows;const auto add=[&rows](const QString &name,const QString &value){rows.append(QVariantMap{{"name",name},{"value",value}});};
    const auto way=[](double v){return std::abs(v)<.15?tr("spokojnie"):(v>0?tr("%1 m/s pod narty"):tr("%1 m/s w plecy")).arg(Analyst::number(std::abs(v),1));};
    if(a.known){add(tr("Przy progu"),way(a.table));add(tr("W strefie lądowania"),way(a.landing));if(std::abs(a.cross)>=.3)add(tr("Z boku"),tr("%1 m/s").arg(Analyst::number(std::abs(a.cross),1)));}
    add(tr("Belka startowa"),QString::number(m_day.gate));
    if(a.known && m_day.windPoints>0 && std::abs(a.head)>=.15 && m_mode!=Short)add(tr("Przelicznik przy takim wietrze"),(a.head>0?QString::fromUtf8("−"):QString("+"))+Analyst::points(std::abs(a.head)*m_day.windPoints));
    c["rows"]=rows;return c;
}

Studio::Card Studio::calendar() const
{
    QVariantList rows;QVector<const Event *> past;
    for(const auto &e:m_day.past)if(e.kind==Event::Contest && e.season==m_day.today.season)past.append(&e);
    for(int i=std::max(0,int(past.size())-3);i<past.size();++i) {
        const auto &e=*past[i];QVariantMap r{{"hill",Analyst::hill(e)},{"flag",m_flag?m_flag(e.country):QString()},{"date",when(e)},{"when","past"},{"team",e.team}};
        if(!e.scores.isEmpty()){r["winner"]=e.scores.first().name;r["winnerFlag"]=m_flag?m_flag(e.scores.first().country):QString();}
        rows.append(r);
    }
    const auto &t=m_day.today;rows.append(QVariantMap{{"hill",Analyst::hill(t)},{"flag",m_flag?m_flag(t.country):QString()},{"date",when(t)},{"when","now"},{"team",t.team}});
    int shown=0;for(const auto &e:m_day.ahead){if(shown++>=3)break;rows.append(QVariantMap{{"hill",Analyst::hill(e)},{"flag",m_flag?m_flag(e.country):QString()},{"date",when(e)},{"when","next"},{"team",e.team}});}
    auto c=card("calendar",tr("Skąd i dokąd"),8);c["rows"]=rows;
    if(m_day.number>0 && m_day.contests>0){c["progress"]=double(m_day.number-1)/m_day.contests;c["text"]=m_day.number==1?tr("Sezon dopiero się zaczyna. Do rozegrania: %1.").arg(Analyst::contests(m_day.contests)):tr("Za nami %1, przed nami jeszcze %2.").arg(Analyst::contests(m_day.number-1),Analyst::contests(m_day.contests-m_day.number+1));}
    return c;
}

Studio::Card Studio::field() const
{
    const int all=m_day.starters.size(),go=std::min(all,m_day.today.advance);auto c=card("field",tr("Kto przejdzie dalej"),7);
    c["starters"]=all;c["through"]=go;c["out"]=std::max(0,all-go);
    c["text"]=go>=all?tr("Na starcie jest %1, a miejsc w konkursie %2. Wchodzą wszyscy z ważnym skokiem, walka toczy się o dobry numer startowy.").arg(Analyst::athletes(all)).arg(m_day.today.advance)
        :tr("Do konkursu wchodzi %1 najlepszych. Bez awansu zostanie dziś: %2.").arg(go).arg(Analyst::persons(all-go));
    return c;
}

Studio::Card Studio::table(const Table &t,int most) const
{
    auto c=card("rows",t.name,9);QVariantList rows;
    const auto *last=t.steps.size()>1?&t.steps[t.steps.size()-2].top:nullptr; // before the latest contest
    for(const auto &r:t.rows) {
        if(rows.size()>=most || r.points<=0)break;
        auto x=row(r.id,r.name,r.country);x["lead"]=r.place;x["value"]=Analyst::number(r.points,std::abs(r.points-qRound(r.points))<.05?0:1);
        if(r.place>1 && !t.rows.isEmpty())x["note"]=QString::fromUtf8("−")+Analyst::number(t.rows.first().points-r.points);
        if(r.place==1)x["leader"]=true;
        if(last)for(const auto &o:*last)if(o.id==r.id)x["change"]=o.place-r.place;
        rows.append(x);
    }
    c["rows"]=rows;c["subtitle"]=tr("Klasyfikacja przed konkursem");c["valueName"]=tr("pkt");c["pageSeconds"]=9;
    if(t.left==1)c["text"]=tr("To ostatni konkurs tej klasyfikacji.");
    else if(t.rows.size()>1)c["text"]=tr("Prowadzi %1, przewaga: %2.").arg(said(t.rows[0].id,t.rows[0].name,t.teams),Analyst::points(t.rows[0].points-t.rows[1].points));
    return c;
}

Studio::Card Studio::scores(const Event &e,const QString &title,int most) const
{
    auto c=card("rows",title,7);QVariantList rows;
    for(const auto &s:e.scores) {
        if(rows.size()>=most || s.place<1)break;
        auto x=row(s.id,s.name,s.country);x["lead"]=s.place;x["value"]=Analyst::number(s.points,1);
        QStringList metres;if(!e.team)for(const auto &l:s.leaps)metres.append(l.valid?Analyst::number(l.distance,1)+" m":QString::fromUtf8("–")); // always with a decimal: the columns are equally wide
        x["note"]=metres.join(QString::fromUtf8("  "));if(s.place==1)x["leader"]=true;rows.append(x);
    }
    c["rows"]=rows;c["subtitle"]=Analyst::hill(e)+(when(e).isEmpty()?QString():QString::fromUtf8("  ·  ")+when(e));c["valueName"]=tr("pkt");
    return c;
}

// More than one figure: to win, for the podium and, when many start, for the first ten.
QVariantList Studio::prices(int runner,bool win) const
{
    const auto &f=m_analyst.forecast();QVariantList list;
    const auto add=[&](const QString &text,double chance){const double odds=Forecast::odds(chance);if(chance>0 && odds<200)list.append(QVariantMap{{"text",text},{"value",Forecast::written(odds)}});};
    if(win)add(tr("wygrana"),f.win(runner));else add(tr("podium"),f.podium(runner));
    if(win)add(tr("podium"),f.podium(runner));else add(tr("wygrana"),f.win(runner));
    if(f.runners().size()>=15)add(tr("pierwsza dziesiątka"),f.chance([runner](const QVector<int> &order,const QVector<float> &){return order.indexOf(runner)<10;}));
    return list;
}

Studio::Card Studio::favourite() const
{
    const auto &f=m_analyst.forecast();if(f.isEmpty() || !f.runners().first().samples)return {};
    const auto &r=f.runners().first();auto c=row(r.id,r.name,r.country);const auto base=card("person",tr("Faworyt"),9);for(auto it=base.cbegin();it!=base.cend();++it)c[it.key()]=it.value();
    if(m_plan.prices){c["figure"]=Forecast::written(Forecast::odds(f.win(0)));c["unit"]=tr("kurs na zwycięstwo");}
    c["rows"]=m_analyst.reasons(r.id,m_mode==Numbers?5:3);
    if(const auto *s=m_day.starter(r.id);s && s->number>0 && !m_day.today.team)c["number"]=s->number;
    if(!m_plan.prices){c["id"]=r.id;return c;}
    c["prices"]=prices(0,true).mid(1);
    QVariantList rivals;for(int i=1;i<std::min(4,int(f.runners().size()));++i){const auto &o=f.runners()[i];auto x=row(o.id,o.name,o.country);x["value"]=Forecast::written(Forecast::odds(f.win(i)));rivals.append(x);}
    c["rivals"]=rivals;
    c["id"]=r.id;return c;
}

Studio::Card Studio::watch() const
{
    const auto wave=m_analyst.rising();const auto *s=m_day.starter(wave.id);if(!s)return {};
    auto c=row(s->id,s->name,s->country);const auto base=card("person",tr("Kogo warto obserwować"),8);for(auto it=base.cbegin();it!=base.cend();++it)c[it.key()]=it.value();
    QVariantList places;for(int p:wave.places)places.append(p);c["places"]=places;c["rows"]=QStringList(m_analyst.reasons(s->id,2).mid(1));c["text"]=wave.text;c["id"]=s->id;if(s->number>0)c["number"]=s->number;
    if(const int i=m_analyst.forecast().find(s->id);m_plan.prices && i>=0 && Forecast::odds(m_analyst.forecast().podium(i))<60){c["figure"]=Forecast::written(Forecast::odds(m_analyst.forecast().podium(i)));c["unit"]=tr("kurs na podium");c["prices"]=prices(i,false).mid(1);}
    return c;
}

Studio::Card Studio::odds()
{
    const auto &f=m_analyst.forecast();if(f.isEmpty() || !f.runners().first().samples)return {};
    auto c=card("odds",tr("Kursy na dziś"),10);QVariantList rows;
    for(int i=0;i<std::min(m_mode==Numbers?8:6,int(f.runners().size()));++i) {
        const auto &r=f.runners()[i];auto x=row(r.id,r.name,r.country);x["lead"]=i+1;x["value"]=Forecast::written(Forecast::odds(f.win(i)));x["note"]=Forecast::written(Forecast::odds(f.podium(i)));if(!i)x["leader"]=true;rows.append(x);
    }
    QVariantList curious;const auto bets=m_analyst.bets();for(int i=0;i<std::min(2,int(bets.size()));++i)curious.append(QVariantMap{{"text",bets[i].text},{"value",Forecast::written(bets[i].odds)}});
    c["rows"]=rows;c["curious"]=curious;c["subtitle"]=tr("Z wyników ostatnich konkursów, kwalifikacji i treningów");c["valueName"]=tr("wygrana");c["noteName"]=tr("podium");
    return c;
}

Studio::Card Studio::power() const
{
    // The last five contests of everybody, in points for a jump behind the ten best.
    struct One {const Starter *s;double value;int n;};QVector<One> all;
    for(const auto &s:m_day.starters) {
        double sum=0;int n=0;for(int i=m_day.past.size()-1;i>=0 && n<5;--i)if(const auto &e=m_day.past[i];e.kind==Event::Contest && !e.team)if(const auto *x=e.of(s.id);x && !x->leaps.isEmpty()){sum+=strength(e,*x);++n;}
        if(n>=3)all.append({&s,sum/n,n});
    }
    if(all.size()<8)return {};
    std::stable_sort(all.begin(),all.end(),[](const One &a,const One &b){return a.value>b.value;});
    auto c=card("rows",tr("Siła w liczbach"),9);QVariantList rows;
    for(int i=0;i<std::min(10,int(all.size()));++i){auto x=row(all[i].s->id,all[i].s->name,all[i].s->country);x["lead"]=i+1;x["value"]=(all[i].value>=0?"+":QString::fromUtf8("−"))+Analyst::number(std::abs(all[i].value),1);x["note"]=Analyst::contests(all[i].n);rows.append(x);}
    c["rows"]=rows;c["subtitle"]=tr("Punkty na skok względem średniej dziesięciu najlepszych, ostatnie 5 konkursów");c["valueName"]=tr("pkt na skok");return c;
}

Studio::Card Studio::battle(const Battle &b) const
{
    auto c=fact(b.fact);c["kind"]="battle";c["seconds"]=card({},{},9)["seconds"];c["subtitle"]=b.table;QVariantList rows;
    for(const auto &r:b.rows){auto x=row(r.id,r.name,r.country);x["lead"]=r.place;x["value"]=Analyst::number(r.points,std::abs(r.points-qRound(r.points))<.05?0:1);if(r.place==1)x["leader"]=true;rows.append(x);}
    c["rows"]=rows;c["valueName"]=tr("pkt");return c;
}

Studio::Card Studio::fact(const Fact &f) const
{
    auto c=card("fact",f.title,8);c["text"]=f.text;c["figure"]=f.figure;c["unit"]=f.unit;c["key"]=f.key;
    if(const auto *s=m_day.starter(f.person);s && !f.person.isEmpty()){const auto r=row(s->id,s->name,s->country);for(auto it=r.cbegin();it!=r.cend();++it)c[it.key()]=it.value();}
    return c;
}

Studio::Card Studio::starters() const
{
    if(m_day.today.team) {
        auto c=card("teams",tr("Składy drużyn"),0);QVariantList rows;
        for(const auto &t:m_day.starters){auto x=row(t.id,t.name,t.country);QStringList names;for(const auto &m:t.squad)names.append(m.name);x["squad"]=names;x["lead"]=t.number;rows.append(x);}
        c["rows"]=rows;c["perPage"]=4;c["pageSeconds"]=m_mode==Short?3.2:m_mode==Numbers?6.:5.;return c;
    }
    if(!m_day.pairs.isEmpty()) {
        auto c=card("pairs",tr("Pary pierwszej serii"),0);QVariantList rows;const auto &f=m_analyst.forecast();
        for(const auto &p:m_day.pairs) {
            const auto *a=m_day.starter(p.first),*b=m_day.starter(p.second);if(!a || !b)continue;
            auto x=row(a->id,a->name,a->country);const auto y=row(b->id,b->name,b->country);x["number"]=a->number;x["otherName"]=y["name"];x["otherFlag"]=y["flag"];x["otherNumber"]=b->number;
            if(const int i=f.find(a->id),j=f.find(b->id);i>=0 && j>=0) {
                const double first=f.chance([=](const QVector<int> &order,const QVector<float> &){return order.indexOf(i)<order.indexOf(j);});
                x["value"]=qRound(first*100);
            }
            rows.append(x);
        }
        c["rows"]=rows;c["perPage"]=8;c["pageSeconds"]=m_mode==Short?3.:m_mode==Numbers?6.:5.;c["subtitle"]=tr("Szanse w parze według ostatnich wyników");return c;
    }
    auto c=card("starters",tr("Lista startowa"),0);QVariantList rows;const Table *main=nullptr;for(const auto &t:m_day.tables)if(!t.teams){main=&t;break;}
    for(const auto &s:m_day.starters) {
        auto x=row(s.id,s.name,s.country);x["lead"]=s.number;
        if(const auto *r=main?main->of(s.id):nullptr;r && r->place>0 && r->points>0){x["place"]=r->place;if(r->place==1)x["leader"]=true;}
        rows.append(x);
    }
    c["rows"]=rows;c["perPage"]=page;c["pageSeconds"]=m_mode==Short?2.2:m_mode==Numbers?4.6:full()?3.6:2.6;
    c["subtitle"]=main?tr("Miejsce obok nazwiska: %1").arg(main->name):QString();return c;
}

// Every card remembers the place in the plan that it comes from: the settings show it by that.
void Studio::tell(QVariantList &cards,const QVector<Fact> &facts,const char *slot)
{
    for(const auto &f:facts){auto c=fact(f);c["slot"]=slot;cards.append(c);m_told.append(f.key+":"+f.person);}
}

QVariantList Studio::timed(QVariantList cards) const
{
    if(std::abs(m_plan.tempo-1)>.01)for(auto &card:cards){auto c=card.toMap();for(const char *key:{"seconds","pageSeconds"})if(c.contains(key))c[key]=c[key].toDouble()*m_plan.tempo;card=c;}
    return cards;
}

QVariantList Studio::before()
{
    QVariantList cards;m_told.clear();m_shown.clear();cards.append(title());
    if(m_plan.silent.contains(m_day.today.kind))return {};
    const auto put=[&cards,this](const char *slot,const std::function<Card()> &make){if(!m_plan.shows(slot))return;auto c=make();if(c.isEmpty() || (c.contains("rows") && c["rows"].toList().isEmpty() && c["rows"].toStringList().isEmpty() && c["kind"]!="person"))return;c["slot"]=slot;cards.append(c);};
    const auto &today=m_day.today;const Event *latest=nullptr,*qualification=nullptr,*training=nullptr;
    for(const auto &e:m_day.past) {
        if(e.kind==Event::Contest && e.season==today.season && e.team==today.team)latest=&e;
        if(!today.group.isEmpty() && e.group==today.group && e.team==today.team){if(e.kind==Event::Qualification)qualification=&e;else if(e.kind!=Event::Contest)training=&e;}
    }
    const Table *main=nullptr;for(const auto &t:m_day.tables)if(t.teams==today.team){main=&t;break;}
    if(!main && !m_day.tables.isEmpty())main=&m_day.tables.first();
    if(practice()) { // quick and modest: the best of the jumps before, then the first athlete
        if(m_mode!=Short) {
            if(training)put("qualification",[&]{auto c=scores(*training,training->kind==Event::Trial?tr("Poprzednio w serii próbnej"):tr("Poprzedni trening"),5);c["seconds"]=5;return c;});
            else if(!m_day.starters.isEmpty())put("weather",[&]{auto c=weather();c["seconds"]=5;return c;});
        }
        return timed(cards);
    }
    const auto person=[&](const char *slot,const std::function<Card()> &make){put(slot,make);if(!cards.isEmpty())if(const auto c=cards.last().toMap();c["slot"]==slot)m_shown.insert(c["id"].toString());};
    const auto curious=[&](int usual,int depth,const QVector<Fact> &facts,const QStringList &told){if(m_plan.shows("facts"))tell(cards,m_analyst.choose(facts,m_plan.some(usual),depth,told,m_shown),"facts");};
    if(!full()) { // a qualification: the same foundations, without the side stories
        if(today.advance>0){auto c=field();c["slot"]="field";cards.append(c);}
        put("hill",[&]{return hill();});put("weather",[&]{return weather();});
        if(training)put("qualification",[&]{return scores(*training,training->kind==Event::Trial?tr("Najlepsi w serii próbnej"):tr("Najlepsi na treningu"),m_mode==Short?5:8);});
        person("favourite",[&]{return favourite();});person("watch",[&]{return watch();});
        curious(m_mode==Numbers?3:1,m_mode==Numbers?2:1,m_analyst.before(),m_before);
        put("starters",[&]{return starters();});return timed(cards);
    }
    put("hill",[&]{return hill();});put("weather",[&]{return weather();});
    if(m_day.season)put("calendar",[&]{return calendar();});
    if(latest)put("last",[&]{return scores(*latest,tr("Ostatni konkurs"),m_mode==Numbers?10:m_mode==Short?3:6);});
    if(main && !main->rows.isEmpty() && !main->steps.isEmpty()) {
        put("table",[&]{auto c=table(*main,m_mode==Short?5:m_mode==Numbers?20:10);if(m_mode==Short)c["pageSeconds"]=5;return c;});
        // The fights in the standings: always when this is the last chance, otherwise now and then.
        const auto fights=m_plan.shows("battles")?m_analyst.battles():QVector<Battle>();int shown=0;
        for(const auto &b:fights) {
            const bool now=b.fact.weight>=9 || (b.fact.weight>=7.5 && shown==0),sometimes=shown==0 && qHash(b.fact.key,m_day.seed)%100<(m_mode==Numbers?85u:40u);
            if(m_mode==Short && b.fact.weight<9)break;
            if(!(now || sometimes) || shown>=(m_mode==Short?1:m_mode==Numbers?3:2))continue;
            auto c=battle(b);c["slot"]="battles";cards.append(c);m_told.append(b.fact.key+":"+b.fact.person);m_shown.insert(b.fact.person);++shown;
        }
    }
    if(qualification)put("qualification",[&]{return scores(*qualification,tr("Kwalifikacje"),m_mode==Numbers?10:m_mode==Short?3:6);});
    person("favourite",[&]{return favourite();});person("watch",[&]{return watch();});
    const auto facts=m_analyst.before();
    if(m_mode==Numbers)curious(3,2,facts,m_before);else curious(m_mode==Short?1:2,1,facts,m_before);
    put("power",[&]{return power();});put("odds",[&]{return odds();});
    if(m_mode==Numbers)curious(2,2,facts,m_before+m_told);
    put("starters",[&]{return starters();});return timed(cards);
}

Studio::Card Studio::results(const Event &now,bool final) const
{
    auto c=card("rows",final?(full()?tr("Wyniki końcowe"):tr("Wyniki")):tr("Po %1. serii").arg(now.scores.isEmpty()?1:std::max(1,int(now.scores.first().after.size()))),0);
    QVariantList rows;int best=0;const bool moves=!now.scores.isEmpty() && now.scores.first().after.size()>1;
    if(moves)for(const auto &s:now.scores)if(!s.out && s.place>0)best=std::max(best,s.gained());
    const double top=now.scores.isEmpty()?0:now.scores.first().points;
    for(const auto &s:now.scores) {
        if(s.place<1 && !s.out)continue;
        auto x=row(s.id,s.name,s.country);x["lead"]=s.out?0:s.place;x["value"]=Analyst::number(s.points,1);
        if(s.place==1)x["leader"]=true;else if(!s.out && !final)x["note"]=QString::fromUtf8("−")+Analyst::number(top-s.points,1);
        if(!now.team && (final || s.place==1)){QStringList d;for(const auto &l:s.leaps)d.append(l.valid?Analyst::number(l.distance,1):QString::fromUtf8("–"));x["note"]=d.join(QString::fromUtf8("  "));}
        // Places against the round before; only for those who jumped in both.
        if(moves && !s.out && s.after.size()==now.scores.first().after.size()){x["change"]=s.gained();if(best>0 && s.gained()==best)x["best"]=true;}
        if(now.advance>0 && (!final || now.kind==Event::Qualification))x["dim"]=s.out || s.place>now.advance;
        rows.append(x);
    }
    c["rows"]=rows;c["perPage"]=page;c["pageSeconds"]=m_mode==Short?3.5:m_mode==Numbers?7.5:6.;c["valueName"]=tr("pkt");c["results"]=true;
    c["subtitle"]=Analyst::hill(now)+QString::fromUtf8("  ·  ")+eventName();
    if(moves && best>0)c["text"]=tr("Strzałki: zmiana miejsca od poprzedniej serii.");
    return c;
}

Studio::Card Studio::moved(const Moved &t,int most) const
{
    auto c=card("rows",t.name,0);QVariantList rows;int best=0;
    for(int i=0;i<t.rows.size() && i<most;++i)if(t.rows[i].before>0)best=std::max(best,t.rows[i].before-t.rows[i].place);
    for(const auto &r:t.rows) {
        if(rows.size()>=most || r.points<=0)break;
        auto x=row(r.id,r.name,r.country);x["lead"]=r.place;x["value"]=Analyst::number(r.points,std::abs(r.points-qRound(r.points))<.05?0:1);
        if(r.gained>0)x["note"]="+"+Analyst::number(r.gained,std::abs(r.gained-qRound(r.gained))<.05?0:1);
        if(r.place==1)x["leader"]=true;
        if(r.before>0){x["change"]=r.before-r.place;if(best>0 && r.before-r.place==best)x["best"]=true;}else x["fresh"]=true;
        rows.append(x);
    }
    c["rows"]=rows;c["perPage"]=page;c["pageSeconds"]=m_mode==Short?4.:m_mode==Numbers?8.:7.;c["valueName"]=tr("pkt");c["noteName"]=tr("dziś");
    c["subtitle"]=m_day.number==m_day.contests && m_day.contests>0?tr("Klasyfikacja końcowa"):tr("Klasyfikacja po konkursie");
    if(t.rows.size()>1) {
        const auto &a=t.rows[0],&b=t.rows[1];
        c["text"]=a.before>1?tr("Nowy lider: %1, przewaga %2.").arg(a.name,Analyst::points(a.points-b.points)):tr("Prowadzi %1, przewaga: %2.").arg(said(a.id,a.name,t.teams),Analyst::points(a.points-b.points));
    }
    return c;
}

Studio::Card Studio::rise(const Event &now) const
{
    const Score *best=nullptr;for(const auto &s:now.scores)if(!s.out && s.place>0 && s.gained()>=3 && (!best || s.gained()>best->gained()))best=&s;
    if(!best)return {};
    auto c=row(best->id,best->name,best->country);const auto base=card("person",tr("Największy awans"),7);for(auto it=base.cbegin();it!=base.cend();++it)c[it.key()]=it.value();
    const int from=best->after[best->after.size()-2];c["rise"]=true;
    c["figure"]=QString::fromUtf8("%1. → %2.").arg(from).arg(best->place);c["unit"]=tr("w ostatniej serii, w górę o %1").arg(Analyst::places(best->gained()));
    QStringList rows;if(!now.team && !best->leaps.isEmpty() && best->leaps.last().valid){const auto &l=best->leaps.last();rows.append(tr("Ostatni skok: %1, %2").arg(Analyst::metres(l.distance),Analyst::points(l.points)));if(l.place>0)rows.append(tr("%1. wynik serii").arg(l.place));}
    c["rows"]=rows;c["id"]=best->id;return c;
}

Studio::Card Studio::settled(const Event &now) const
{
    const auto &f=m_analyst.forecast();if(f.isEmpty() || !f.runners().first().samples || now.scores.size()<3)return {};
    // The real order in the language of the bets.
    QVector<int> order;QVector<float> points(f.runners().size(),0.f);
    for(const auto &s:now.scores)if(const int i=f.find(s.id);i>=0 && !order.contains(i)){order.append(i);points[i]=float(s.points);}
    for(int i=0;i<f.runners().size();++i)if(!order.contains(i))order.append(i);
    auto c=card("settled",tr("Co z kursami?"),8);QVariantList rows;
    const int winner=order.first();rows.append(QVariantMap{{"text",tr("Wygrywa %1").arg(said(now.scores.first().id,now.scores.first().name,now.team))},{"value",Forecast::written(Forecast::odds(f.win(winner)))},{"hit",true}});
    if(winner!=0)rows.append(QVariantMap{{"text",tr("Wygrywa %1").arg(said(f.runners().first().id,f.runners().first().name,now.team))},{"value",Forecast::written(Forecast::odds(f.win(0)))},{"hit",false}});
    const auto bets=m_analyst.bets();for(int i=0;i<std::min(2,int(bets.size()));++i)rows.append(QVariantMap{{"text",bets[i].text},{"value",Forecast::written(bets[i].odds)},{"hit",bets[i].claim(order,points)}});
    c["rows"]=rows;c["text"]=winner==0?tr("Faworyt nie zawodzi."):winner<=2?tr("Blisko przewidywań: wygrywa ktoś z pierwszej trójki kursów."):tr("Prognoza z wyników to jedno, skoki to drugie.");
    return c;
}

QVariantList Studio::between(const Event &now)
{
    QVariantList cards;m_told.clear();m_shown.clear();if(now.scores.isEmpty() || m_plan.silent.contains(m_day.today.kind))return cards;
    const auto put=[&](const char *slot,Card c){if(c.isEmpty())return;c["slot"]=slot;cards.append(c);if(c.contains("id"))m_shown.insert(c["id"].toString());};
    if(m_plan.shows("break.results"))put("break.results",results(now,false));
    if(practice())return timed(cards);
    if(m_plan.shows("break.rise"))put("break.rise",rise(now));
    if(m_plan.shows("break.facts"))tell(cards,m_analyst.choose(m_analyst.after(now,false),m_plan.some(m_mode==Short?1:m_mode==Numbers?4:2),m_mode==Numbers?2:1,m_before,m_shown),"break.facts");
    return timed(cards);
}

QVariantList Studio::ending(const Event &now,const QVector<Moved> &tables)
{
    QVariantList cards;m_told.clear();m_shown.clear();if(now.scores.isEmpty() || m_plan.silent.contains(m_day.today.kind))return cards;
    const auto put=[&](const char *slot,Card c){if(c.isEmpty())return;c["slot"]=slot;cards.append(c);if(c.contains("id"))m_shown.insert(c["id"].toString());};
    if(m_plan.shows("end.results"))put("end.results",results(now,true));
    if(practice())return timed(cards);
    if(full() && m_plan.shows("end.rise"))put("end.rise",rise(now));
    const auto facts=m_plan.shows("end.facts")?m_analyst.after(now,true):QVector<Fact>();
    const auto first=m_analyst.choose(facts,m_plan.some(m_mode==Short || !full()?1:2),1,m_before,m_shown);tell(cards,first,"end.facts");for(const auto &f:first)m_shown.insert(f.person);
    if(!full())return timed(cards);
    if(m_plan.shows("end.tables"))for(int i=0;i<tables.size();++i)if(!tables[i].rows.isEmpty())put("end.tables",moved(tables[i],i==0?(m_mode==Short?10:m_mode==Numbers?30:20):10));
    if(m_mode!=Short) { // something for those who love numbers
        QVector<Fact> deep;for(const auto &f:facts)if(f.depth==2 || (m_mode==Numbers && f.depth==1))deep.append(f);
        tell(cards,m_analyst.choose(deep,m_plan.some(m_mode==Numbers?3:1),2,m_before+m_told,m_shown),"end.facts");
    }
    if(m_plan.shows("end.odds"))put("end.odds",settled(now));
    if(m_plan.shows("end.next") && m_day.season && !m_day.ahead.isEmpty()) {
        const auto &e=m_day.ahead.first();auto c=card("next",tr("Następny przystanek"),6);c["name"]=Analyst::hill(e);c["flag"]=m_flag?m_flag(e.country):QString();c["note"]=when(e);c["event"]=e.team?tr("Konkurs drużynowy"):tr("Konkurs indywidualny");put("end.next",c);
    }
    return timed(cards);
}

}
