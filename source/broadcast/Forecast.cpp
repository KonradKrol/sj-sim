#include "Chronicle.h"
#include <QLocale>
#include <algorithm>
#include <cmath>
#include <random>

namespace Broadcast {

static double reference(const QVector<Score> &scores,int round)
{
    QVector<double> points;for(const auto &s:scores)if(s.leaps.size()>round && s.leaps[round].valid)points.append(s.leaps[round].points);
    if(points.isEmpty())return 0;
    std::sort(points.begin(),points.end(),std::greater<double>());
    const int n=std::clamp(int(points.size())/2,1,10);double sum=0;for(int i=0;i<n;++i)sum+=points[i];return sum/n;
}

double strength(const Event &event,const Score &score)
{
    const auto &field=event.team && !event.members.isEmpty()?event.members:event.scores;
    double sum=0;int n=0;
    for(int r=0;r<score.leaps.size();++r){if(!score.leaps[r].valid)continue;sum+=std::clamp(score.leaps[r].points-reference(field,r),-45.,25.);++n;}
    return n?sum/n:-30;
}

Forecast::Forecast(const Day &day)
{
    struct Sum {double weight=0,value=0,local=0,localValue=0;QVector<double> seen;};QHash<QString,Sum> sums;
    // Which athletes matter: the starters, for a team event their members.
    QSet<QString> wanted;for(const auto &s:day.starters){wanted.insert(s.id);for(const auto &m:s.squad)wanted.insert(m.id);}
    int contests=0;
    for(int i=day.past.size()-1;i>=0 && contests<18;--i) {
        const auto &e=day.past[i];
        // A weekend with several training sessions must not outweigh weeks of competition.
        const bool sameHill=e.sameHill(day.today);
        const bool local=e.season==day.today.season && ((!e.group.isEmpty() && e.group==day.today.group)
            || (sameHill && e.date.isValid() && day.today.date.isValid() && e.date.daysTo(day.today.date)>=0 && e.date.daysTo(day.today.date)<=3));
        const double kind=e.kind==Event::Contest?1:e.kind==Event::Qualification?.55:e.kind==Event::Trial?.18:.12;
        const double hill=sameHill?1.25:e.size()==day.today.size()?1.:e.flying()!=day.today.flying()?.56:.8;
        const double weight=kind*std::pow(.85,contests)*hill*(e.season==day.today.season?1:.45);
        const auto &field=e.team?e.members:e.scores;QVector<double> references;
        for(int r=0;r<std::max(1,e.rounds);++r)references.append(reference(field,r));
        for(const auto &s:field) {
            if(!wanted.contains(s.id) || s.leaps.isEmpty())continue;
            double sum=0;int n=0;for(int r=0;r<s.leaps.size() && r<references.size();++r)if(s.leaps[r].valid){sum+=std::clamp(s.leaps[r].points-references[r],-45.,25.);++n;}
            if(!n)continue;
            auto &own=sums[s.id];
            if(local){own.local+=weight;own.localValue+=weight*sum/n;}
            else {own.weight+=weight;own.value+=weight*sum/n;}
            if(own.seen.size()<10)own.seen.append(sum/n);
        }
        if(e.kind==Event::Contest)++contests;
    }
    // Rounded bands instead of the exact simulation inputs. Never consult day form or the jump seed.
    const auto band=[](double value){return 5.*std::round(value/5.);};
    double best=0;
    for(const auto &s:day.starters) {
        if(s.squad.isEmpty())best=std::max(best,band(s.overall));
        for(const auto &m:s.squad)best=std::max(best,band(m.overall));
    }
    const auto rate=[&](const Starter &s) {
        Runner r;r.id=s.id;r.name=s.name;r.country=s.country;const auto own=sums.value(s.id);r.samples=own.seen.size();
        constexpr double unknown=-20,trust=.25;
        const double history=(own.value+unknown*trust)/(own.weight+trust);
        const double weekend=(own.localValue+unknown*trust)/(own.local+trust);
        const double share=own.weight>0?std::min(.28,own.local/(own.local+own.weight)):own.local>0?1.:0.;
        const double results=history+share*(weekend-history);
        const double rating=std::clamp((band(s.overall)-best)*.85,-36.,0.);
        const double shape=std::clamp((band(s.form)-50)*.3,-12.,12.);
        r.rating=(1-overallShare)*results+overallShare*rating+formShare*shape;
        double mean=0,square=0;for(double v:own.seen)mean+=v/std::max(1,int(own.seen.size()));for(double v:own.seen)square+=(v-mean)*(v-mean);
        r.spread=std::clamp(std::sqrt((square+20*17.)/(own.seen.size()+20.)),3.5,13.);
        return r;
    };
    for(const auto &s:day.starters) {
        if(s.squad.isEmpty()){m_runners.append(rate(s));continue;}
        Runner team;team.id=s.id;team.name=s.name;team.country=s.country;double square=0;
        for(const auto &m:s.squad){const auto r=rate(m);team.rating+=r.rating;square+=r.spread*r.spread;team.samples+=r.samples;}
        team.spread=std::sqrt(square);m_runners.append(team);
    }
    const int n=m_runners.size();if(n<2)return;
    const int rounds=std::clamp(day.today.rounds,1,4);
    std::mt19937 dice(day.seed*2654435761u+17);m_orders.resize(plays);m_points.resize(plays);QVector<int> wins(n),podiums(n);
    const auto uniform=[&dice]{return (dice()+.5)/4294967296.;}; // the same numbers on every system
    for(int play=0;play<plays;++play) {
        auto &points=m_points[play];auto &order=m_orders[play];points.resize(n);order.resize(n);
        for(int i=0;i<n;++i) {
            const double normal=std::sqrt(-2*std::log(uniform()))*std::cos(6.28318530718*uniform());
            // The day itself moves everybody a little, then every jump.
            points[i]=float(rounds*m_runners[i].rating+normal*m_runners[i].spread*std::sqrt(rounds+.7*rounds*rounds));order[i]=i;
        }
        std::sort(order.begin(),order.end(),[&](int a,int b){return points[a]>points[b];});
        ++wins[order[0]];for(int i=0;i<std::min(3,n);++i)++podiums[order[i]];
    }
    // From the best chance on; everything else is numbered again.
    QVector<int> rank(n),place(n);for(int i=0;i<n;++i)rank[i]=i;
    std::stable_sort(rank.begin(),rank.end(),[&](int a,int b){return wins[a]!=wins[b]?wins[a]>wins[b]:podiums[a]!=podiums[b]?podiums[a]>podiums[b]:m_runners[a].rating>m_runners[b].rating;});
    QVector<Runner> sorted;for(int i=0;i<n;++i){place[rank[i]]=i;sorted.append(m_runners[rank[i]]);m_win.append(double(wins[rank[i]])/plays);m_podium.append(double(podiums[rank[i]])/plays);}
    m_runners=sorted;
    for(int play=0;play<plays;++play) {
        for(int &i:m_orders[play])i=place[i];
        QVector<float> points(n);for(int i=0;i<n;++i)points[place[i]]=m_points[play][i];
        m_points[play]=points;
    }
}

double Forecast::chance(const Claim &claim) const
{
    if(m_orders.isEmpty() || !claim)return 0;
    int hits=0;for(int i=0;i<m_orders.size();++i)hits+=claim(m_orders[i],m_points[i])?1:0;
    return double(hits)/m_orders.size();
}

int Forecast::find(const QString &id) const {for(int i=0;i<m_runners.size();++i)if(m_runners[i].id==id)return i;return -1;}

double Forecast::odds(double chance)
{
    const double fair=1/std::max(.0012,chance*1.07); // seven percent stay with the bookmaker
    if(fair<10)return std::max(1.02,std::round(fair*100)/100);
    if(fair<30)return std::round(fair*2)/2;
    return std::min(501.,fair<100?std::round(fair):std::round(fair/10)*10+1);
}

QString Forecast::written(double odds) {return QLocale().toString(odds,'f',odds<10?2:odds<30?1:0);}

}
