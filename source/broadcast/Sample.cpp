#include "Sample.h"
#include "Lands.h"
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>

namespace Broadcast {

Sample SampleSeason::make(QVector<Starter> athletes,QVector<Event> hills)
{
    constexpr int Played=12,Contests=28,Rising=8;
    static const QVector<int> scale{100,80,60,50,45,40,36,32,29,26,24,22,20,18,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2,1};
    const QStringList names{"Adam Nowak","Johann Huber","Halvor Berg","Timi Novak","Ryo Sato","Karl Weber","Piotr Zima","Stefan Gruber","Nils Dahl","Peter Hribar","Andreas Schmidt","Jan Kowalski","Ole Moen","Max Lang","Simon Egger"};
    const QStringList lands{"POL","AUT","NOR","SLO","JPN","GER","POL","AUT","NOR","SLO","GER","POL","NOR","GER","SUI"};
    for(int i=0;athletes.size()<12 && i<names.size();++i){Starter s;s.id="sample-"+QString::number(i);s.name=names[i];s.country=lands[i];s.birthYear=1990+i;athletes.append(s);}
    if(athletes.size()>50)athletes.resize(50);
    if(hills.isEmpty()){const QVector<QPair<QString,QString>> some{{"Bergstad","NOR"},{"Sonnberg","AUT"},{"Dolina","POL"},{"Waldau","GER"}};for(const auto &h:some){Event e;e.hill=h.first;e.country=h.second;e.k=125;e.hs=140;hills.append(e);}}
    QRandomGenerator dice(2026);const auto wobble=[&dice]{return (dice.generateDouble()+dice.generateDouble()+dice.generateDouble()-1.5)*2;};
    const int field=athletes.size();
    const auto strong=[field](int who,int when){return 132-34.*who/std::max(30,field)-(who<4?0:2)+(who==Rising?-9+1.35*when:0);};
    // An event with everybody on the start, the second round with the best thirty.
    const auto play=[&](int when,int kind,const Event &where,int rounds) {
        Event e;e.id=QString("%1-%2").arg(kind).arg(when);e.group=QString::number(when);e.kind=kind;e.played=true;e.season=2;e.rounds=rounds;e.hill=where.hill;e.country=where.country;e.k=where.k;e.hs=where.hs;
        e.date=QDate(2026,11,21).addDays(when*5-(kind==Event::Contest?0:1));
        for(int i=0;i<field;++i){Score s;s.id=athletes[i].id;s.name=athletes[i].name;s.country=athletes[i].country;e.scores.append(s);}
        for(int round=0;round<rounds;++round) {
            const int jumping=round?std::min(30,int(e.scores.size())):int(e.scores.size());QVector<QPair<double,int>> order;
            for(int i=0;i<jumping;++i) {
                auto &s=e.scores[i];int who=0;while(athletes[who].id!=s.id)++who;
                const double points=strong(who,when)+wobble()*8;Leap l;l.points=std::round(points*10)/10;l.distance=std::round((e.k+(points-118)*.42*e.k/125)*2)/2;l.wind=-.3+wobble()*.5;l.gate=14;
                s.leaps.append(l);s.points+=l.points;order.append({-l.points,i});
            }
            std::sort(order.begin(),order.end());for(int i=0;i<order.size();++i)e.scores[order[i].second].leaps.last().place=i+1;
            std::stable_sort(e.scores.begin(),e.scores.begin()+jumping,[](const Score &a,const Score &b){return a.points>b.points;});
            for(int i=0;i<e.scores.size();++i){e.scores[i].place=i+1;if(i<jumping)e.scores[i].after.append(i+1);}
        }
        return e;
    };
    Sample out;auto &day=out.day;day.season=true;day.number=Played+1;day.contests=Contests;day.seed=7;
    Table cup,nations;cup.id="cup";cup.name=tr("Puchar Świata");cup.most=100;cup.second=80;nations.id="nations";nations.name=tr("Puchar Narodów");nations.teams=true;nations.most=300;nations.second=240;cup.left=nations.left=Contests-Played;
    QHash<QString,double> sums;
    const auto ranked=[&](bool teams,const QHash<QString,double> &from) {
        QVector<Table::Row> rows;QHash<QString,double> all;
        if(teams)for(const auto &a:athletes)all[a.country]+=from.value(a.id);
        if(teams)for(auto it=all.cbegin();it!=all.cend();++it){if(it.value()>0)rows.append({it.key(),Lands::name(it.key(),it.key()),it.key(),it.value(),0});}
        else for(const auto &a:athletes)if(from.value(a.id)>0)rows.append({a.id,a.name,a.country,from.value(a.id),0});
        std::sort(rows.begin(),rows.end(),[](const Table::Row &a,const Table::Row &b){return a.points!=b.points?a.points>b.points:a.id<b.id;});
        for(int i=0;i<rows.size();++i)rows[i].place=i && rows[i].points==rows[i-1].points?rows[i-1].place:i+1;
        return rows;
    };
    for(int n=0;n<Played;++n) {
        const auto &where=hills[n%hills.size()];
        day.past.append(play(n,Event::Training,where,1));day.past.append(play(n,Event::Qualification,where,1));
        const auto contest=play(n,Event::Contest,where,2);day.past.append(contest);
        for(int i=0;i<std::min(30,int(contest.scores.size()));++i)sums[contest.scores[i].id]+=scale[i];
        cup.steps.append({contest.id,ranked(false,sums).mid(0,15)});nations.steps.append({contest.id,ranked(true,sums).mid(0,15)});
    }
    cup.rows=ranked(false,sums);nations.rows=ranked(true,sums);
    const auto &today=hills[Played%hills.size()];
    day.past.append(play(Played,Event::Training,today,1));day.past.append(play(Played,Event::Qualification,today,1));
    out.whole=play(Played,Event::Contest,today,2);out.whole.tables={"cup","nations"};
    // The first round alone, as it was before the second one.
    out.half=out.whole;out.half.advance=std::min(30,field);
    for(auto &s:out.half.scores){s.leaps.resize(std::min(1,int(s.leaps.size())));s.after.resize(std::min(1,int(s.after.size())));s.points=s.leaps.isEmpty()?0:s.leaps.first().points;s.place=s.after.value(0);}
    std::stable_sort(out.half.scores.begin(),out.half.scores.end(),[](const Score &a,const Score &b){return a.place<b.place;});
    day.today=out.whole;day.today.scores.clear();day.today.played=false;day.today.advance=std::min(30,field);
    for(int n=Played+1;n<Played+5;++n){Event e=hills[n%hills.size()];e.kind=Event::Contest;e.season=2;e.date=QDate(2026,11,21).addDays(n*5);day.ahead.append(e);}
    day.tables={cup,nations};
    // The leader of the standings jumps last.
    QVector<Starter> row;for(const auto &a:athletes)if(sums.value(a.id)<=0)row.append(a);
    for(int i=cup.rows.size()-1;i>=0;--i)for(const auto &a:athletes)if(a.id==cup.rows[i].id)row.append(a);
    for(int i=0;i<row.size();++i)row[i].number=i+1;
    day.starters=row;
    day.record=std::round(today.hs*1.04*2)/2;day.gate=14;day.metrePoints=1.8;day.windPoints=10.8;day.tailPoints=16.2;day.gatePoints=7.2;
    day.shape.inrun=94.5;day.shape.longest=109;day.shape.drop=std::round(today.hs*.96);day.shape.table=3.1;day.shape.inrunAngle=35;day.shape.landingAngle=34.5;day.shape.speed=93.2;day.shape.gates=27;
    for(int i=0;i<=12;++i){const double t=1-i/12.;day.shape.run.append({-81*t,3.1+49*t*(.35+.65*t)});} // only an example of the line of a hill
    for(int i=0;i<=36;++i){const double t=i/36.;day.shape.hill.append({195*t,-82*(t<.75?t/.75*t/.75*(3-2*t/.75):1)});}
    day.air={true,-.6,.2,.8,.5,-.2,-.9};
    // And the standings with today's points.
    auto after=sums;QHash<QString,double> gained;for(int i=0;i<std::min(30,int(out.whole.scores.size()));++i){after[out.whole.scores[i].id]+=scale[i];gained[out.whole.scores[i].id]=scale[i];}
    for(const auto *table:{&cup,&nations}) {
        Moved m;m.name=table->name;m.teams=table->teams;
        for(const auto &r:ranked(table->teams,after)) {
            const auto *old=table->of(r.id);double today=0;if(table->teams){for(const auto &a:athletes)if(a.country==r.id)today+=gained.value(a.id);}else today=gained.value(r.id);
            m.rows.append({r.id,r.name,r.country,r.points,today,r.place,old?old->place:0});
        }
        out.tables.append(m);
    }
    return out;
}

}
