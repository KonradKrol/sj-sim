#include "QuickBroadcast.h"
#include "../../broadcast/Sample.h"
#include "../../broadcast/Lands.h"
#include "Jump3DView.h"
#include "../Competition/CompetitionManagerWindow.h"
#include "../Seasons/SimulationSaveManagerWindow.h"
#include "../../competitions/CompetitionManagers/IndividualCompetitionManager.h"
#include "../../competitions/CompetitionManagers/TeamCompetitionManager.h"
#include "../../global/AppPaths.h"
#include "../../global/CountryCodes.h"
#include "../../global/GlobalDatabase.h"
#include "../../jump3d/HillGeometry.h"
#include "../../seasons/SimulationSave.h"
#include "../../seasons/VirtualStandings.h"
#include <QFileInfo>
#include <QLocale>
#include <QRegularExpression>
#include <QSettings>
#include <QUrl>
#include <algorithm>
#include <cmath>

Q_DECLARE_METATYPE(Broadcast::Day)

namespace QuickBroadcast {
using namespace Broadcast;

static Leap leap(const JumpData &jump)
{
    Leap l;l.distance=jump.getDistance();l.points=jump.getPoints();l.wind=jump.getAveragedWind();l.windPoints=jump.getWindCompensation();l.gatePoints=jump.getGateCompensation();
    l.style=jump.getJudgesPoints();l.gate=jump.getGate();l.valid=!jump.getDNS() && !jump.getDSQ();l.fell=l.valid && jump.getLanding().getType()==::Landing::Fall;return l;
}
static QString code(const QString &country) {return CountryCodes::toFis(country);}
// Teams are called by the name of their country.
static QString countryName(const QString &country)
{
    static QHash<QString,QString> names;
    if(names.isEmpty())for(const auto &c:GlobalDatabase::get()->getCountries())names.insert(c.getAlpha3(),c.getName());
    return Lands::name(code(country),names.value(code(country),code(country)));
}

// The place of every jump in its round.
static void rankLeaps(QVector<Score> &scores,int rounds)
{
    for(int r=0;r<rounds;++r) {
        QVector<double> points;for(const auto &s:scores)if(s.leaps.size()>r && s.leaps[r].valid)points.append(s.leaps[r].points);
        for(auto &s:scores)if(s.leaps.size()>r && s.leaps[r].valid)s.leaps[r].place=1+int(std::count_if(points.cbegin(),points.cend(),[&](double p){return p>s.leaps[r].points+.04;}));
    }
}

Event event(const CompetitionInfo &source,int season,bool results)
{
    auto &info=const_cast<CompetitionInfo &>(source);Event e; // the getters of lists are not const; nothing is written
    e.id=e.group=info.getIDStr();e.kind=info.getSerieType()==CompetitionInfo::Training?Event::Training:info.getSerieType()==CompetitionInfo::TrialRound?Event::Trial:info.getSerieType()==CompetitionInfo::Qualifications?Event::Qualification:Event::Contest;
    auto *rules=info.getRulesPointer();e.team=rules->getCompetitionType()==CompetitionRules::Team;e.played=info.getPlayed();e.date=info.getScheduledDate();e.season=season;
    const auto &rounds=rules->getRoundsReference();e.rounds=std::max(1,int(rounds.size()));e.knockout=!rounds.isEmpty() && rounds.first().getKO();
    if(const auto *hill=info.getHill()){e.hill=hill->getName();e.country=code(hill->getCountryCode());e.k=hill->getKPoint();e.hs=hill->getHSPoint();}
    for(const auto *c:info.getClassificationsReference())if(c)e.tables.insert(c->getIDStr());
    if(!results)return e;
    const auto &all=info.getResultsReference().getResultsReference();const int size=e.team?std::max(1,int(rules->getJumpersInTeamCount())):1;int most=0;
    QVector<const CompetitionSingleResult *> order;
    for(const auto &result:all) {
        const auto &jumps=const_cast<CompetitionSingleResult &>(result).getJumpsReference();if(jumps.isEmpty())continue;
        Score s;s.place=result.getPosition();s.points=result.getPointsSum();s.out=result.isTeamDisqualified();
        if(e.team) {
            if(!result.getTeam())continue;
            s.id=s.country=code(result.getTeam()->getCountryCode());s.name=countryName(s.id);QHash<const Jumper *,int> seen;
            for(const auto &jump:jumps) {
                s.leaps.append(leap(jump));const auto *jumper=jump.getJumper();if(!jumper)continue;
                if(!seen.contains(jumper)){Score m;m.id=jumper->getIDStr();m.name=jumper->getNameAndSurname();m.country=s.country;seen.insert(jumper,e.members.size());e.members.append(m);}
                auto &m=e.members[seen[jumper]];m.leaps.append(leap(jump));if(m.leaps.last().valid)m.points+=jump.getPoints();
            }
        } else {
            if(!result.getJumper())continue;
            s.id=result.getJumper()->getIDStr();s.name=result.getJumper()->getNameAndSurname();s.country=code(result.getJumper()->getCountryCode());for(const auto &jump:jumps)s.leaps.append(leap(jump));
            s.out=std::none_of(s.leaps.cbegin(),s.leaps.cend(),[](const Leap &l){return l.valid;});
        }
        most=std::max(most,int(jumps.size())/size);e.scores.append(s);order.append(&result);
    }
    // Places after every round, also of those who did not go on.
    for(int r=0;r<most;++r) {
        const int count=(r+1)*size;QVector<qint64> points;
        for(const auto *result:order)points.append(result->getJumps().size()>=count?qRound64(result->pointsForJumps(count,r+1)*10):std::numeric_limits<qint64>::min());
        for(int i=0;i<order.size();++i)if(points[i]>std::numeric_limits<qint64>::min()) {
            // After a round of duels somebody with fewer points may go on: places are counted among those who do, as in the tables.
            const bool on=r+1<most && order[i]->getJumps().size()>count;int place=1;
            for(int j=0;j<order.size();++j)if(points[j]>points[i] && (!on || order[j]->getJumps().size()>count))++place;
            e.scores[i].after.append(place);
        }
    }
    for(auto &s:e.scores)if(!s.after.isEmpty() && s.after.size()==most && s.place>0)s.after.last()=s.place;
    if(!e.team)rankLeaps(e.scores,most);else rankLeaps(e.members,most);
    std::stable_sort(e.scores.begin(),e.scores.end(),[](const Score &a,const Score &b){if(a.out!=b.out)return b.out;if((a.place>0)!=(b.place>0))return a.place>0;return a.place!=b.place?a.place<b.place:a.points>b.points;});
    std::stable_sort(e.members.begin(),e.members.end(),[](const Score &a,const Score &b){return a.points>b.points;});
    for(int i=0;i<e.members.size();++i)e.members[i].place=i && std::abs(e.members[i].points-e.members[i-1].points)<.05?e.members[i-1].place:i+1;
    return e;
}

static const SimulationSave *saveOf(const CompetitionManagerWindow &window)
{
    if(window.getSingleCompetition())return nullptr;
    for(auto *p=window.parent();p;p=p->parent())if(auto *season=qobject_cast<SimulationSaveManagerWindow *>(p))return season->getSimulationSave();
    return nullptr;
}

static QHash<const Jumper *,QString> bibsFor(const SeasonCalendar &calendar,CompetitionInfo *event,const QVector<const Jumper *> &athletes)
{
    if(!event || event->getCancelled())return {};
    auto *main=calendar.getMainCompetitionForEvent(event);
    if(!main || main->getCancelled() || main->getPlayed())return {};
    if(main->getSerieType()==CompetitionInfo::Qualifications) {
        // A single qualification can serve two contests. Use the nearest one still to come.
        CompetitionInfo *target=nullptr;
        for(auto *candidate:calendar.getCompetitions()) {
            if(candidate && candidate->getSerieType()==CompetitionInfo::Competition
                && candidate->getAdvancementCompetition()==main && !candidate->getPlayed() && !candidate->getCancelled()) {
                target=candidate;
                break;
            }
        }
        if(!target)return {};
        main=target;
    }
    QHash<const Jumper *,QString> bibs;
    const auto &entered=main->getClassificationsReference();
    const bool teams=event->getRulesPointer()->getCompetitionType()==CompetitionRules::Team;
    for(auto *table:calendar.getClassifications()) {
        if(!table || (table->getClassificationType()==Classification::Team)!=teams || table->leaderBib().isEmpty() || !entered.contains(table))continue;
        for(auto *row:table->getRankedResults()) {
            if(row->getPosition()!=1 || row->getPointsSum()<=0)continue;
            if(table->getClassificationType()==Classification::Individual) {
                if(auto *j=row->getJumper();j && !bibs.contains(j))bibs.insert(j,table->leaderBib());
            } else if(!row->getTeamCode().isEmpty()) {
                const auto country=CountryCodes::toFis(row->getTeamCode());
                for(const auto *j:athletes)if(j && !bibs.contains(j) && CountryCodes::toFis(j->getCountryCode())==country)
                    bibs.insert(j,table->leaderBib());
            }
        }
    }
    return bibs;
}

QString leaderBib(const SeasonCalendar &calendar,CompetitionInfo *event,const Jumper *athlete)
{
    return athlete?bibsFor(calendar,event,{athlete}).value(athlete):QString();
}

QHash<const Jumper *,QString> startBibs(const CompetitionManagerWindow &window)
{
    const auto *save=saveOf(window);
    auto *calendar=save && save->getActualSeason()?save->getActualSeason()->getActualCalendar():nullptr;
    auto *manager=window.getManager();
    if(!calendar || !manager)return {};
    QVector<const Jumper *> athletes;
    for(const auto &status:manager->getStartListStatusesReference())athletes.append(status.getJumper());
    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(manager);teams && !teams->getRoundsTeamsReference().isEmpty())
        for(auto *team:teams->getRoundsTeamsReference().first())if(team)
            for(const auto *j:team->getJumpersReference())athletes.append(j);
    return bibsFor(*calendar,manager->getCompetitionInfo(),athletes);
}

QString leaderBib(const CompetitionManagerWindow &window,const Jumper *athlete)
{
    const auto *save=saveOf(window);
    auto *calendar=save && save->getActualSeason()?save->getActualSeason()->getActualCalendar():nullptr;
    return calendar && window.getManager()?leaderBib(*calendar,window.getManager()->getCompetitionInfo(),athlete):QString();
}

static Starter starter(const Jumper *jumper,int number)
{
    Starter s;s.id=jumper->getIDStr();s.name=jumper->getNameAndSurname();s.country=code(jumper->getCountryCode());s.number=number;s.birthYear=jumper->getBirthYear();s.birthDate=jumper->getBirthDate();
    s.personalBest=jumper->getPersonalBest();
    if(const auto profile=jumper->getSimulationProfile()){s.overall=profile->overall;s.form=profile->form;}
    else s.form=jumper->getJumperSkills().getForm();
    if(const auto photo=jumper->getImageFilePath();!photo.isEmpty() && QFileInfo::exists(photo))s.photo=QUrl::fromLocalFile(photo).toString();
    return s;
}

static Table table(Classification &source,SeasonCalendar &calendar,const CompetitionInfo *today)
{
    Table t;t.id=source.getIDStr();t.name=source.getName();t.teams=source.getClassificationType()==Classification::Team;
    QHash<QString,Table::Row> sums;double highest=0;int counted=0;
    const auto ranked=[](const QHash<QString,Table::Row> &from) {
        QVector<Table::Row> rows;for(const auto &r:from)if(r.points>0)rows.append(r);
        std::sort(rows.begin(),rows.end(),[](const Table::Row &a,const Table::Row &b){return a.points!=b.points?a.points>b.points:a.name!=b.name?a.name<b.name:a.id<b.id;});
        for(int i=0;i<rows.size();++i)rows[i].place=i && std::abs(rows[i].points-rows[i-1].points)<.01?rows[i-1].place:i+1;
        return rows;
    };
    for(auto *event:calendar.getCompetitionsReference()) {
        if(!event || !event->getClassificationsReference().contains(&source) || event->getCancelled())continue;
        if(event==today || !event->getPlayed()){++t.left;continue;}
        QHash<QString,double> gained;
        for(const auto &c:source.contributions(event)) {
            const QString id=t.teams?code(c.country):c.jumper?c.jumper->getIDStr():QString();if(id.isEmpty())continue;
            auto &r=sums[id];r.id=id;r.country=code(c.country);r.name=t.teams?countryName(id):c.jumper->getNameAndSurname();r.points+=c.points;gained[id]+=c.points;
        }
        for(double g:gained)highest=std::max(highest,g);
        ++counted;Table::Step step;step.event=event->getIDStr();step.top=ranked(sums).mid(0,15);t.steps.append(step);
    }
    // The rows come from the standings themselves: the season may have begun with points given by hand.
    QHash<QString,Table::Row> now;
    for(auto *result:source.getRankedResults()) {
        Table::Row r;r.id=t.teams?code(result->getTeamCode()):result->getJumper()?result->getJumper()->getIDStr():QString();if(r.id.isEmpty())continue;
        r.name=t.teams?countryName(r.id):result->getJumper()->getNameAndSurname();r.country=t.teams?r.id:code(result->getJumper()->getCountryCode());r.points=result->getPointsSum();now.insert(r.id,r);
    }
    t.rows=ranked(now);
    const auto points=source.getPointsForPlaces();t.scored=source.getPunctationType()!=Classification::PointsForPlaces;
    if(source.getPunctationType()==Classification::PointsForPlaces && !points.isEmpty()){t.paid=0;for(auto it=points.cbegin();it!=points.cend();++it)if(it.value()>0)t.paid=std::max(t.paid,it.key());if(!t.paid)t.paid=30;}
    if(t.teams || source.getPunctationType()!=Classification::PointsForPlaces)t.most=highest>0?highest*1.05:300;
    else {t.most=points.value(1);t.second=points.value(2);}
    Q_UNUSED(counted);return t;
}

Day day(const CompetitionManagerWindow &window)
{
    Day d;auto *manager=window.getManager();auto *info=manager?manager->getCompetitionInfo():nullptr;if(!info)return d;
    const auto *save=saveOf(window);const int season=save && save->getActualSeason()?save->getActualSeason()->getSeasonNumber():1;
    for(const auto &c:GlobalDatabase::get()->getCountries())d.countries.insert(c.getAlpha3(),Lands::name(code(c.getAlpha3()),c.getName()));
    d.today=event(*info,season,false);d.today.played=false;d.seed=quint32(qHash(info->getIDStr())&0x7fffffff)|1u;d.gate=manager->getRoundsStartingGates().value(0,manager->getActualGate());
    const auto &rounds=info->getRulesPointer()->getRoundsReference();
    d.today.advance=d.today.kind==Event::Qualification?manager->qualificationLimit():rounds.size()>1 && !d.today.knockout?rounds[1].getCount():0;
    // Who starts.
    const auto bibs=startBibs(window);
    const auto entrant=[&](const Jumper *j,int n){auto s=starter(j,n);s.leaderBib=bibs.value(j);return s;};
    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(manager)) {
        if(!teams->getRoundsTeamsReference().isEmpty()){int n=0;for(auto *team:teams->getRoundsTeamsReference().first())if(team){Starter s;s.id=s.country=code(team->getCountryCode());s.name=countryName(s.id);s.number=rounds.isEmpty()?n+1:rounds.first().bib(n,teams->getRoundsTeamsReference().first().size());++n;for(const auto *j:team->getJumpersReference())if(j)s.squad.append(entrant(j,s.number));d.starters.append(s);}}
    } else if(auto *single=dynamic_cast<IndividualCompetitionManager *>(manager);single && !single->getRoundsJumpersReference().isEmpty()) {
        int n=0;for(const auto *j:single->getRoundsJumpersReference().first()){++n;if(j)d.starters.append(entrant(j,rounds.isEmpty()?n:rounds.first().bib(n-1,single->getRoundsJumpersReference().first().size())));}
        if(d.today.knockout && !single->getRoundsKOGroupsReference().isEmpty() && single->getRoundsKOGroupsReference().first())
            for(const auto &group:*single->getRoundsKOGroupsReference().first()){const auto pair=group.getJumpers();if(pair.size()!=2 || !pair[0] || !pair[1]){d.pairs.clear();break;}d.pairs.append({pair[0]->getIDStr(),pair[1]->getIDStr()});}
    }
    // The hill.
    if(auto *hill=info->getHill()) {
        d.record=window.originalHillRecords.value(hill,hill->getRecord());d.metrePoints=hill->getPointsForMeter();d.windPoints=hill->getPointsForFrontWind();d.tailPoints=hill->getPointsForBackWind();d.gatePoints=hill->getPointsForGate();
        std::optional<Jump3D::HillCertificate> c;const auto &library=Jump3DView::certificates();
        if(const auto profile=hill->getSimulationProfile())c=library.geometry(*profile);else if(const auto *found=library.find(hill->getName(),hill->getKPoint(),hill->getHSPoint()))c=*found;
        if(c) {
            const Jump3D::HillGeometry shape(*c);const double left=shape.gateLeft(std::max(1,d.gate));
            d.shape.inrun=left;d.shape.longest=c->e1;d.shape.drop=shape.inrun(left).y()-shape.yU();d.shape.table=c->s;d.shape.inrunAngle=c->gamma;d.shape.landingAngle=c->beta;d.shape.speed=c->v0*3.6;d.shape.gates=c->gates;
            for(int i=0;i<=12;++i)d.shape.run.append(shape.inrun(left*(1-i/12.)));
            for(int i=0;i<=36;++i){const double x=shape.xEnd()*i/36;d.shape.hill.append({x,shape.landingY(x)});}
        }
    }
    // The wind of the first minutes, at every place of the hill.
    const double reach=std::max(60.,d.today.hs);QVector<double> heads;double cross=0,strength=0,low=0,high=0;int lows=0,highs=0;
    if(const auto field=window.raceWeather()) {
        for(int t=0;t<16;++t){double sum=0;int n=0;for(double x=5;x<=reach;x+=reach/9){const auto w=field->wind(x,window.raceSeconds()+t*15);sum+=w.head;cross+=w.cross;strength+=std::hypot(w.head,w.cross);if(x<reach*.35){low+=w.head;++lows;}else if(x>reach*.65){high+=w.head;++highs;}++n;}heads.append(sum/n);}
    } else for(const auto &wind:window.getActualWinds()){const double a=wind.getDirection()*3.14159265/180;heads.append(std::cos(a)*wind.getStrength());}
    if(!heads.isEmpty()) {
        double mean=0,square=0;for(double h:heads)mean+=h/heads.size();for(double h:heads)square+=(h-mean)*(h-mean);
        d.air.known=true;d.air.head=mean;d.air.swing=std::sqrt(square/heads.size())*2;
        const int samples=lows+highs;d.air.table=lows?low/lows:mean;d.air.landing=highs?high/highs:mean;if(samples){const int all=heads.size()*int(std::floor((reach-5)/(reach/9))+1);d.air.cross=cross/all;d.air.strength=strength/all;}else d.air.strength=std::abs(mean);
    }
    if(!save || !save->getActualSeason() || !save->getActualSeason()->getActualCalendar())return d;
    auto *calendar=save->getActualSeason()->getActualCalendar();d.season=true;
    // Which earlier events belong to today's one.
    QSet<const CompetitionInfo *> around;const auto gather=[&around](CompetitionInfo *main){if(!main)return;around.insert(main);if(main->getTrialRound())around.insert(main->getTrialRound());for(auto *t:main->getTrainingsReference())if(t)around.insert(t);};
    auto *main=calendar->getMainCompetitionForEvent(info);gather(main);if(main)gather(main->getAdvancementCompetition());
    for(const auto &s:const_cast<SimulationSave *>(save)->getSeasonsReference())for(auto *c:s.getCalendars()) {
        if(!c || (&s==save->getActualSeason()?c!=calendar:c->getName()!=calendar->getName()))continue;
        for(auto *e:c->getCompetitionsReference())if(e && e!=info && e->getPlayed() && !e->getCancelled()) {
            auto read=event(*e,s.getSeasonNumber());
            if(around.contains(e))read.group=d.today.id;else if(auto *owner=c->getMainCompetitionForEvent(e)){if(owner->getSerieType()==CompetitionInfo::Qualifications && !owner->getQualifyingCompetitionsReference().isEmpty())owner=owner->getQualifyingCompetitionsReference().first();read.group=owner->getIDStr();}
            if(!read.scores.isEmpty())d.past.append(read);
        }
    }
    const bool dates=save->getActualSeason()->getDatesEnabled();if(!dates){d.today.date=QDate();for(auto &e:d.past)if(e.season==season)e.date=QDate();}
    bool after=false;
    for(auto *e:calendar->getCompetitionsReference()) {
        if(!e || e->getCancelled())continue;
        const bool contest=e->getSerieType()==CompetitionInfo::Competition;if(contest)++d.contests;
        if(e==info){if(contest)d.number=d.contests;after=true;continue;}
        if(after && contest && !e->getPlayed() && d.ahead.size()<4 && e!=main){auto next=event(*e,season,false);if(!dates)next.date=QDate();d.ahead.append(next);}
    }
    if(info->getSerieType()==CompetitionInfo::Training && main && main->getTrainingsReference().size()>1)d.stage=QString::number(main->getTrainingsReference().indexOf(info)+1);
    // The standings in the order of the calendar; for a qualification those of the contest it belongs to.
    auto *counts=info;if(info->getSerieType()!=CompetitionInfo::Competition && main){counts=main;if(main->getSerieType()==CompetitionInfo::Qualifications && !main->getQualifyingCompetitionsReference().isEmpty())counts=main->getQualifyingCompetitionsReference().first();}
    for(auto *c:calendar->getClassificationsReference())if(c && counts->getClassificationsReference().contains(c))d.tables.append(table(*c,*calendar,info));
    return d;
}

Event now(const CompetitionManagerWindow &window)
{
    auto *manager=window.getManager();auto *info=manager->getCompetitionInfo();const auto *save=saveOf(window);
    auto e=event(*info,save && save->getActualSeason()?save->getActualSeason()->getSeasonNumber():1);
    const auto &rounds=info->getRulesPointer()->getRoundsReference();const int round=std::max(1,manager->getActualRound());
    e.advance=e.kind==Event::Qualification?manager->qualificationLimit():e.knockout?0:manager->checkCompetitionEnd()?(rounds.size()>1?rounds[1].getCount():0):round<rounds.size()?rounds[round].getCount():0;
    return e;
}

QVector<Moved> moved(const CompetitionManagerWindow &window)
{
    QVector<Moved> out;auto *manager=window.getManager();auto *info=manager->getCompetitionInfo();const auto *save=saveOf(window);
    if(!save || info->getSerieType()!=CompetitionInfo::Competition || !save->getActualSeason() || !save->getActualSeason()->getActualCalendar())return out;
    for(auto *c:save->getActualSeason()->getActualCalendar()->getClassificationsReference())if(c && info->getClassificationsReference().contains(c)) {
        Moved m;m.name=c->getName();m.teams=c->getClassificationType()==Classification::Team;
        for(const auto &r:VirtualStandings::rows(*c,*manager)) {
            if(r.points<=0)continue;
            const QString id=m.teams?code(r.country):r.jumper?r.jumper->getIDStr():QString();if(id.isEmpty())continue;
            m.rows.append({id,m.teams?countryName(id):r.jumper->getNameAndSurname(),code(r.country),r.points,r.gained,r.place,r.before});
        }
        out.append(m);
    }
    return out;
}

QString flag(const QString &country)
{
    const auto path=AppPaths::flagFile(CountryCodes::toIso(country));return QFileInfo::exists(path)?QUrl::fromLocalFile(path).toString():QString();
}

// The last touch of a language: an abbreviation at the end of a sentence has one full stop, not two, and
// English places are 1st, 2nd and 3rd.
static QString tidy(QString text,bool figure)
{
    static const QRegularExpression stops(QStringLiteral("(?<!\\.)\\.\\.(?!\\.)")),one(QStringLiteral("(?<![\\d.,])1 pts\\b")),place(QStringLiteral("(?<![\\d.])(\\d+)\\.(?=$| )"));
    text.replace(stops,".");if(QLocale().language()!=QLocale::English)return text;
    text.replace(one,"1 pt");
    if(figure)for(auto m=place.match(text);m.hasMatch();m=place.match(text)) {
        const int n=m.captured(1).toInt(),last=n%10;
        text.replace(m.capturedStart(),m.capturedLength(),m.captured(1)+(n%100>10 && n%100<14?"th":last==1?"st":last==2?"nd":last==3?"rd":"th"));
    }
    return text;
}
static void tidy(QVariantMap &card)
{
    for(const char *key:{"text","unit","figure"})if(const auto it=card.find(key);it!=card.end() && it->userType()==QMetaType::QString)*it=tidy(it->toString(),qstrcmp(key,"figure")==0);
    if(const auto it=card.find("rows");it!=card.end() && it->userType()==QMetaType::QVariantList){auto rows=it->toList();for(auto &r:rows)if(r.userType()==QMetaType::QVariantMap){auto m=r.toMap();if(const auto t=m.find("text");t!=m.end()){*t=tidy(t->toString(),false);r=m;}}*it=rows;}
}

QVariantList sample(const QString &part,const Plan &plan)
{
    // Athletes and hills of the player's own database, chosen evenly, so the cards look like theirs.
    static Sample season;static QString language;
    if(const auto now=QLocale().name();language!=now) { // the words of the standings are translated
        language=now;QVector<Starter> athletes;QVector<Event> hills;const auto people=GlobalDatabase::get()->getGlobalJumpers();const auto places=GlobalDatabase::get()->getGlobalHills();
        const int wanted=std::min(50,int(people.size()));QSet<QString> known;
        for(int i=0;i<wanted;++i){auto s=starter(&people[i*people.size()/wanted],0);if(!s.id.isEmpty() && !s.name.trimmed().isEmpty() && !known.contains(s.id)){known.insert(s.id);athletes.append(s);}}
        for(const auto &h:places)if(h.getHSPoint()>=125 && h.getHSPoint()<=150 && hills.size()<9){Event e;e.hill=h.getName();e.country=code(h.getCountryCode());e.k=h.getKPoint();e.hs=h.getHSPoint();hills.append(e);}
        season=SampleSeason::make(athletes,hills);
        for(const auto &c:GlobalDatabase::get()->getCountries())season.day.countries.insert(c.getAlpha3(),Lands::name(code(c.getAlpha3()),c.getName()));
    }
    Studio studio(season.day,flag,plan);auto out=part=="before"?studio.before():part=="between"?studio.between(season.half):studio.ending(season.whole,season.tables);
    for(auto &c:out){auto m=c.toMap();tidy(m);c=m;}
    return out;
}

QVariantList cards(CompetitionManagerWindow &window,const QString &part,const Plan &plan)
{
    if(!window.getManager() || !window.getManager()->getCompetitionInfo())return {};
    QSettings settings;auto told=settings.value("quickUi/broadcast/told").toStringList();
    // Settle the very same prices shown before the start, even after the
    // weather or the composition of the final round has changed.
    auto snapshot=window.property("broadcastPreEvent").value<Day>();
    if(snapshot.today.id.isEmpty() || snapshot.today.id!=window.getManager()->getCompetitionInfo()->getIDStr()){
        snapshot=day(window);
        window.setProperty("broadcastPreEvent",QVariant::fromValue(snapshot));
    }
    Studio studio(snapshot,flag,plan,told);QVariantList out;
    if(part=="before")out=studio.before();else if(part=="between")out=studio.between(now(window));else out=studio.ending(now(window),moved(window));
    for(auto &c:out){auto m=c.toMap();tidy(m);c=m;}
    told+=studio.told();settings.setValue("quickUi/broadcast/told",QStringList(told.mid(std::max(0,int(told.size())-60))));
    return out;
}

}
