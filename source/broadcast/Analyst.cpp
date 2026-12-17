#include "Analyst.h"
#include "Lands.h"
#include <QLocale>
#include <QRegularExpression>
#include <algorithm>
#include <numeric>
#include <cmath>

namespace Broadcast {

QString Analyst::number(double value,int decimals) {return QLocale().toString(value,'f',decimals).replace('-',QChar(0x2212));} // a real minus, as on the other cards
int Analyst::form(int n)
{
    if(n==1)return 0;
    if(QLocale().language()==QLocale::Czech)return n>=2 && n<=4?1:2;
    return n%10>=2 && n%10<=4 && (n%100<12 || n%100>14)?1:2;
}
QString Analyst::contests(int n) {return (form(n)==0?tr("%1 konkurs"):form(n)==1?tr("%1 konkursy"):tr("%1 konkursów")).arg(n);}
QString Analyst::wins(int n) {return (form(n)==0?tr("%1 zwycięstwo"):form(n)==1?tr("%1 zwycięstwa"):tr("%1 zwycięstw")).arg(n);}
QString Analyst::podiums(int n) {return (form(n)==0?tr("%1 miejsce na podium"):form(n)==1?tr("%1 miejsca na podium"):tr("%1 miejsc na podium")).arg(n);}
QString Analyst::times(int n) {return (n==1?tr("%1 raz"):tr("%1 razy")).arg(n);}
QString Analyst::places(int n) {return (form(n)==0?tr("%1 miejsce"):form(n)==1?tr("%1 miejsca"):tr("%1 miejsc")).arg(n);}
QString Analyst::athletes(int n) {return QString::number(n)+" "+counted(n,tr("skoczek|skoczków|skoczków"));}
QString Analyst::persons(int n) {return (form(n)==0?tr("%1 osoba"):form(n)==1?tr("%1 osoby"):tr("%1 osób")).arg(n);}
QString Analyst::years(int n) {return (form(n)==0?tr("%1 rok"):form(n)==1?tr("%1 lata"):tr("%1 lat")).arg(n);}
QString Analyst::counted(int n,const QString &forms) {return forms.section('|',form(n),form(n));}

Analyst::Analyst(const Day &day):m_day(day),m_forecast(day)
{
    for(int i=0;i<m_day.past.size();++i) {
        const auto &e=m_day.past[i];if(e.kind!=Event::Contest || e.team)continue;
        m_every.append(i);const bool now=e.season==m_day.today.season;if(now)m_contests.append(i);
        for(const auto &s:e.scores) {
            auto &c=m_careers[s.id];c.all.append({i,&s});if(now)c.season.append({i,&s});
            if(s.place<1)continue;
            if(!c.best || s.place<c.best)c.best=s.place;
            if(s.place==1){++c.wins;if(now)++c.seasonWins;}
            if(s.place<=3){++c.podiums;if(now)++c.seasonPodiums;}
            if(s.place<=10)++c.tens;
        }
    }
}

const Analyst::Career &Analyst::career(const QString &id) const {static const Career none;const auto it=m_careers.constFind(id);return it==m_careers.cend()?none:*it;}
QString Analyst::name(const QString &id) const
{
    if(const auto *s=m_day.starter(id))return s->name;
    for(const auto &t:m_day.tables)if(const auto *r=t.of(id))return r->name;
    const auto &c=career(id);return c.all.isEmpty()?id:c.all.last().score->name;
}
QString Analyst::pick(const QStringList &variants,const QString &salt) const {return variants[int(qHash(salt,m_day.seed)%uint(variants.size()))];}

QVector<int> Analyst::lastPlaces(const QString &id,int most) const
{
    QVector<int> out;
    if(m_day.today.team) {
        for(const auto &e:m_day.past)if(e.team && e.kind==Event::Contest)if(const auto *s=e.of(id))out.append(s->place);
    } else for(const auto &s:career(id).all)out.append(s.score->place);
    return out.mid(std::max(0,int(out.size())-most));
}

// In lists a team is called by its country. In a sentence the country would need a verb in another number and
// often another case, so there it is "the team of". Names in brackets, after a colon and before one stay.
QString Analyst::spoken(const QString &text) const
{
    QSet<QString> codes;for(const auto &s:m_day.starters)codes.insert(s.country);for(const auto &t:m_day.tables)if(t.teams)for(const auto &r:t.rows)codes.insert(r.id);
    QString out=text;
    for(const auto &code:codes) {
        const QString land=m_day.country(code),team=Lands::team(code,land);if(land.isEmpty() || team==land)continue;
        const QRegularExpression word("(?<![\\w(])(?<!: )"+QRegularExpression::escape(land)+"(?![\\w:])",QRegularExpression::UseUnicodePropertiesOption);
        for(auto m=word.match(out);m.hasMatch();m=word.match(out,m.capturedStart()+team.size())) {
            const int at=m.capturedStart();const bool start=at==0 || (at>=2 && QStringLiteral(".!?").contains(out[at-2]));
            out.replace(at,land.size(),start?team.left(1).toUpper()+team.mid(1):team);
        }
    }
    return out;
}
QVector<Fact> Analyst::spoken(QVector<Fact> facts) const {if(m_day.today.team)for(auto &f:facts)f.text=spoken(f.text);return facts;}

// Everything about single athletes.
void Analyst::people(QVector<Fact> &out) const
{
    const auto add=[&out](const char *key,const char *family,const QString &person,double weight,int depth,const QString &title,const QString &text,const QString &figure={},const QString &unit={}) {
        out.append({key,family,person,weight,depth,title,text,figure,unit});};
    const auto &past=m_day.past;const auto &today=m_day.today;const int played=m_contests.size();
    const Table *main=m_day.tables.isEmpty() || m_day.tables.first().teams?nullptr:&m_day.tables.first();
    struct Extreme {QString id;double value=0;int count=0;};Extreme steady{{},99,0},wild,climber,diver,longest,overHill,marks,unlucky,lucky,fourths,behindHill,flyer;
    QHash<QString,int> qualified;QHash<QString,QVector<double>> practice; // victories in qualifications; strength in trainings
    for(const auto &e:past)if(e.season==today.season && !e.team) {
        if(e.kind==Event::Qualification && !e.scores.isEmpty())++qualified[e.scores.first().id];
        if(e.kind==Event::Training || e.kind==Event::Trial)for(const auto &s:e.scores)practice[s.id].append(strength(e,s));
    }
    for(const auto &s:m_day.starters) {
        const auto &c=career(s.id);const auto &all=c.all;const auto &now=c.season;const int n=all.size();
        const auto *row=main?main->of(s.id):nullptr;const double fame=std::min(3.,c.podiums*.5)+(row && row->place>0 && row->place<=10?1.5:row && row->place>0 && row->place<=30?.5:0);
        const auto last=[&](int back){return all[n-1-back].score->place;};
        // How long something has been going on.
        const auto run=[&](auto test){int k=0;while(k<n && test(last(k)))++k;return k;};
        if(n>=2) {
            const int won=run([](int p){return p==1;}),podium=run([](int p){return p>0 && p<=3;}),ten=run([](int p){return p>0 && p<=10;}),in=run([&](int p){return paid(p);}),without=run([&](int p){return !paid(p);});
            if(won>=2)add("streak-wins","streak",s.id,9+won,0,tr("Seria zwycięstw"),pick({tr("%1 wygrywa %2 z rzędu. Kto to dziś przerwie?").arg(s.name,contests(won)),tr("Ostatnie konkursy należą do jednej osoby: %1, %2 z rzędu.").arg(s.name,wins(won))},s.id),QString::number(won),counted(won,tr("wygrana z rzędu|wygrane z rzędu|wygranych z rzędu")));
            else if(podium>=3)add("streak-podium","streak",s.id,7+podium*.6,0,tr("Stałe miejsce na podium"),tr("%1 nie schodzi z podium od %2 konkursów.").arg(s.name).arg(podium),QString::number(podium),counted(podium,tr("konkurs z rzędu na podium|konkursy z rzędu na podium|konkursów z rzędu na podium")));
            else if(ten>=5)add("streak-ten","streak",s.id,5+ten*.3,0,tr("Zawsze w dziesiątce"),pick({tr("%1 kończy w pierwszej dziesiątce każdy z ostatnich %2 konkursów.").arg(s.name).arg(ten),tr("Dziesiątka bez przerwy od %2 konkursów: %1.").arg(s.name).arg(ten)},s.id),QString::number(ten),counted(ten,tr("dziesiątka z rzędu|dziesiątki z rzędu|dziesiątek z rzędu")));
            else if(in>=12)add("streak-points","streak",s.id,4.5+in*.12,1,tr("Punkty za każdym razem"),tr("%1 punktuje w %2 konkursach z rzędu. Ostatni raz bez punktów: %3.").arg(s.name).arg(in).arg(n>in?hill(past[all[n-1-in].event]):tr("jeszcze nigdy w tych wynikach")),QString::number(in),counted(in,tr("konkurs z punktami|konkursy z punktami|konkursów z punktami")));
            if(without>=3 && fame>=1 && n>without)add("drought-points","drought",s.id,5+std::min(6,without)*.5+fame*.6,0,tr("Czy przełamie złą passę?"),pick({tr("%1 nie zdobywa punktów od %2 konkursów. Czy dziś to się zmieni?").arg(s.name).arg(without),tr("%2 bez punktów: %1 przyzwyczaja do czegoś innego. Dziś kolejna szansa na przełamanie.").arg(s.name,contests(without))},s.id),QString::number(without),counted(without,tr("konkurs bez punktów|konkursy bez punktów|konkursów bez punktów")));
            if(c.wins>0 && won==0) {
                int since=0;while(since<n && last(since)!=1)++since;
                if(since>=10)add("drought-win","drought",s.id,4.5+std::min(40,since)*.07+fame*.4,0,tr("Dawno bez zwycięstwa"),pick({tr("Ostatnia wygrana: %2, %3 temu. %1 ma na koncie %4.").arg(s.name,hill(past[all[n-1-since].event]),contests(since),wins(c.wins)),tr("%1 ma na koncie %4, ale ostatnie z nich to już historia: %2, %3 temu.").arg(s.name,hill(past[all[n-1-since].event]),contests(since),wins(c.wins))},"2w"),QString::number(since),counted(since,tr("konkurs od ostatniej wygranej|konkursy od ostatniej wygranej|konkursów od ostatniej wygranej")));
            }
        }
        if(c.wins==0 && c.podiums>=3)add("first-win","first",s.id,6+std::min(8,c.podiums)*.45,0,tr("Wciąż bez zwycięstwa"),pick({tr("%1 ma %2 i ani jednej wygranej. Może dziś?").arg(s.name,podiums(c.podiums)),tr("Podium już było, %3. Najwyższego stopnia jeszcze nie: %1 czeka na pierwszą wygraną.").arg(s.name).arg(times(c.podiums))},s.id),QString::number(c.podiums),counted(c.podiums,tr("podium bez wygranej|podia bez wygranej|podiów bez wygranej")));
        if(c.podiums==0 && n>=8 && c.best>=4 && c.best<=6)add("first-podium","first",s.id,4.8+(7-c.best)*.5,1,tr("O krok od podium"),tr("Najlepszy wynik do tej pory: %2. miejsce. %1 wciąż czeka na pierwsze podium.").arg(s.name).arg(c.best),QString::number(c.best)+".",tr("najlepsze miejsce"));
        int fourth=0;for(const auto &x:now)if(x.score->place==4)++fourth;
        if(fourth>fourths.count)fourths={s.id,0,fourth};
        // Round numbers.
        for(const int target:{5,10,15,20,25,30,40,50,60,75,100})if(c.wins==target-1 && c.seasonWins>0)add("milestone-win","milestone",s.id,6.5+target*.03,0,tr("Okrągła liczba"),tr("%1 ma %2. Następna wygrana będzie numerem %3.").arg(s.name,wins(c.wins)).arg(target),QString::number(target)+".",tr("zwycięstwo w zasięgu"));
        for(const int target:{10,25,50,75,100,150,200})if(c.podiums==target-1)add("milestone-podium","milestone",s.id,5+target*.02,1,tr("Okrągła liczba"),tr("%1 ma %2. Dziś może dojść kolejne.").arg(s.name,podiums(c.podiums)),QString::number(target)+".",tr("podium w zasięgu"));
        for(const int target:{50,100,150,200,250,300,400,500})if(n==target-1)add("milestone-start","milestone",s.id,5.2+target*.008,1,tr("Jubileuszowy start"),tr("%1 startuje dziś w konkursie po raz %2.").arg(s.name).arg(target),QString::number(target)+".",tr("start w konkursie"));
        if(n==0 && m_every.size()>=6)add("debut","first",s.id,4.6,0,tr("Debiut"),tr("%1 zaczyna dziś zbierać wyniki: to pierwszy konkurs tej osoby w tym zapisie.").arg(s.name),"1.",tr("konkurs"));
        if(n>0 && c.season.isEmpty()==false) {
            int missed=0;for(int i=m_contests.size()-1;i>=0 && past[m_contests[i]].member(s.id)==nullptr;--i)++missed;
            if(missed>=5)add("return","first",s.id,4.4+fame*.5+missed*.1,0,tr("Powrót"),tr("%1 wraca do konkursu po przerwie. Ostatni start: %2.").arg(s.name,hill(past[all.last().event])),QString::number(missed),counted(missed,tr("opuszczony konkurs|opuszczone konkursy|opuszczonych konkursów")));
        }
        // This hill.
        int here=0,hereWins=0,herePodiums=0,hereBest=0;double hereSum=0;
        for(const auto &x:all)if(past[x.event].sameHill(today)){++here;hereSum+=x.score->place;if(x.score->place==1)++hereWins;if(x.score->place>0 && x.score->place<=3)++herePodiums;if(x.score->place>0 && (!hereBest || x.score->place<hereBest))hereBest=x.score->place;}
        if(hereWins>=2)add("hill-king","hill",s.id,7+hereWins,0,tr("Ulubiona skocznia"),pick({tr("%1 wygrywa na tej skoczni już %2. Dziś może być następny raz.").arg(s.name,times(hereWins)),tr("Są skocznie i są ulubione skocznie. %1 wygrywa tutaj już %2.").arg(s.name,times(hereWins))},"4w"),QString::number(hereWins),counted(hereWins,tr("wygrana na tej skoczni|wygrane na tej skoczni|wygranych na tej skoczni")));
        else if(hereWins==1)add("hill-won","hill",s.id,5.4,0,tr("Tu już smakowała wygrana"),herePodiums>1?tr("%1 wie, jak się tu wygrywa. Dorobek na tej skoczni (%2): jedno zwycięstwo, a razem %3.").arg(s.name,hill(today),podiums(herePodiums)):tr("%1 wie, jak się tu wygrywa. Dorobek na tej skoczni (%2): jedno zwycięstwo.").arg(s.name,hill(today)),"1.",tr("miejsce na tej skoczni"));
        else if(herePodiums>=2)add("hill-podium","hill",s.id,5,1,tr("Lubi tę skocznię"),tr("%1 ma tu %2 w %3 startach.").arg(s.name,podiums(herePodiums)).arg(here),QString::number(herePodiums),counted(herePodiums,tr("podium na tej skoczni|podia na tej skoczni|podiów na tej skoczni")));
        else if(here>=3 && hereBest>10 && row && row->place>0 && row->place<=8)add("hill-curse","hill",s.id,6,1,tr("Ta skocznia nie leży"),tr("%1 jest w czołówce sezonu, ale tu najlepszy wynik to %2. miejsce.").arg(s.name).arg(hereBest),QString::number(hereBest)+".",tr("najlepsze miejsce tutaj"));
        // How the results of this season look from the side.
        if(now.size()>=6) {
            double mean=0,square=0,climb=0;int risen=0,count=0;for(const auto &x:now){mean+=x.score->place;++count;if(x.score->after.size()>1 && x.score->place>0){climb+=x.score->gained();++risen;}}
            mean/=count;for(const auto &x:now)square+=(x.score->place-mean)*(x.score->place-mean);const double deviation=std::sqrt(square/count);
            if(mean<=15 && deviation<steady.value)steady={s.id,deviation,count};
            if(mean<=25 && deviation>wild.value)wild={s.id,deviation,count};
            if(risen>=5 && climb/risen>climber.value)climber={s.id,climb/risen,int(climb)};
            if(risen>=5 && climb/risen<diver.value)diver={s.id,climb/risen,int(climb)};
            double high[2]={0,0},usual[2]={0,0};int size[2]={0,0};Q_UNUSED(high);
            for(const auto &x:now){const int kind=past[x.event].size()==today.size()?1:0;usual[kind]+=x.score->place;++size[kind];}
            if(size[0]>=3 && size[1]>=2) {
                const double gap=usual[0]/size[0]-usual[1]/size[1];
                if(gap>=7 && usual[1]/size[1]<=15 && gap>flyer.value)flyer={s.id,gap,qRound(usual[1]/size[1])};
            }
        }
        int over=0;double best=0,style=0,wind=0;int jumps=0;
        for(const auto &x:now)for(const auto &l:x.score->leaps)if(l.valid){++jumps;if(past[x.event].hs>0 && l.distance>=past[x.event].hs)++over;best=std::max(best,l.distance);style+=l.style;wind+=l.windPoints;}
        if(over>overHill.count)overHill={s.id,0,over};
        if(best>longest.value)longest={s.id,best,0};
        if(jumps>=8){if(style/jumps>marks.value)marks={s.id,style/jumps,jumps};if(unlucky.id.isEmpty() || wind/jumps>unlucky.value)unlucky={s.id,wind/jumps,jumps};if(lucky.id.isEmpty() || wind/jumps<lucky.value)lucky={s.id,wind/jumps,jumps};}
        // Better or worse than lately.
        if(now.size()>=6) {
            const auto mean=[&](int from,int count){double sum=0;for(int i=0;i<count;++i)sum+=now[now.size()-1-from-i].score->place;return sum/count;};
            const double fresh=mean(0,3),before=mean(3,3);
            if(before-fresh>=9 && fresh<=20)add("form-up","trend",s.id,5.5+std::min(4.,(before-fresh)*.12),0,tr("Coraz wyżej"),pick({tr("%1: trzy ostatnie konkursy to średnio %2. miejsce, trzy wcześniejsze %3.").arg(s.name).arg(qRound(fresh)).arg(qRound(before)),tr("Forma idzie w górę i widać to w wynikach: %1, średnio %2. miejsce zamiast %3.").arg(s.name).arg(qRound(fresh)).arg(qRound(before))},"1w"),"↑ "+QString::number(qRound(before-fresh)),counted(qRound(before-fresh),tr("miejsce średnio wyżej|miejsca średnio wyżej|miejsc średnio wyżej")));
            if(fresh-before>=12 && before<=15)add("form-down","trend",s.id,5.2+std::min(3.,(fresh-before)*.08),0,tr("Coś się zacięło"),tr("%1: jeszcze niedawno średnio %3. miejsce, w trzech ostatnich konkursach %2.").arg(s.name).arg(qRound(fresh)).arg(qRound(before)),"↓ "+QString::number(qRound(fresh-before)),counted(qRound(fresh-before),tr("miejsce średnio niżej|miejsca średnio niżej|miejsc średnio niżej")));
        }
        if(qualified.value(s.id)>=2 && c.seasonWins==0)add("qualification-king","weekend",s.id,5.5,1,tr("Mistrz kwalifikacji"),tr("Wygrane kwalifikacje w tym sezonie: %2, wygrane konkursy: 0. %1 czeka na ten drugi krok.").arg(s.name).arg(qualified.value(s.id)),QString::number(qualified.value(s.id)),counted(qualified.value(s.id),tr("wygrane kwalifikacje|wygrane kwalifikacje|wygranych kwalifikacji")));
        if(const auto training=practice.value(s.id);training.size()>=5 && now.size()>=3) {
            double a=0,b=0;for(double v:training)a+=v/training.size();for(const auto &x:now)b+=strength(past[x.event],*x.score)/now.size();
            if(a-b>=7 && a>-10)add("training-world","weekend",s.id,4.4,2,tr("Mistrz treningów"),tr("%1 skacze w treningach średnio o %2 lepiej względem czołówki niż w konkursach.").arg(s.name,points(a-b)),"+"+number(a-b,1),tr("pkt na skok w treningach"));
            if(b-a>=7 && b>-12)add("contest-type","weekend",s.id,4.8,1,tr("Budzi się na konkurs"),tr("%1 w konkursach jest średnio o %2 na skok lepiej niż w treningach.").arg(s.name,points(b-a)),"+"+number(b-a,1),tr("pkt na skok w konkursach"));
        }
        if(today.date.isValid() && s.birthDate.isValid() && s.birthDate.month()==today.date.month() && s.birthDate.day()==today.date.day())
            add("birthday","person",s.id,9.5,0,tr("Urodziny na skoczni"),tr("%1 kończy dziś %2. Najlepszy prezent? Daleki skok.").arg(s.name,years(today.date.year()-s.birthDate.year())),QString::number(today.date.year()-s.birthDate.year())+".",tr("urodziny dokładnie dziś"));
        if(s.personalBest>0 && today.flying() && s.personalBest<today.hs && s.personalBest>today.k*.93 && row && row->place<=20 && row->place>0)
            add("personal-best","person",s.id,3.6,2,tr("Rekord życiowy do pobicia"),tr("Najdalszy skok w życiu: %2. Ta skocznia ma rozmiar %3, więc dziś można go poprawić. %1 ma na to szansę.").arg(s.name,metres(s.personalBest),metres(today.hs)),number(s.personalBest,1)+" m",tr("rekord życiowy"));
    }
    if(!steady.id.isEmpty() && played>=6)add("steady","profile",steady.id,4.8,1,tr("Jak w zegarku"),tr("Najrówniejsze wyniki sezonu: %1. Miejsca różnią się od średniej przeciętnie tylko o %2.").arg(name(steady.id),number(steady.value,1)),"±"+number(steady.value,1),tr("miejsca od średniej"));
    if(!wild.id.isEmpty() && wild.value>=12)add("wild","profile",wild.id,4.7,1,tr("Wszystko albo nic"),tr("Najbardziej nieprzewidywalne wyniki sezonu: %1. Raz blisko czołówki, raz daleko.").arg(name(wild.id)),"±"+number(wild.value,0),counted(qRound(wild.value),tr("miejsce od średniej|miejsca od średniej|miejsc od średniej")));
    if(!climber.id.isEmpty() && climber.value>=1.5)add("second-round-up","round",climber.id,5.2,1,tr("Ekspert od drugiej serii"),pick({tr("%1 zyskuje w ostatniej serii średnio %2 miejsca.").arg(name(climber.id),number(climber.value,1)),tr("Po pierwszej serii nic nie jest przesądzone: %1 przesuwa się w drugiej średnio o %2 miejsca w górę.").arg(name(climber.id),number(climber.value,1))},"5w"),"+"+number(climber.value,1),tr("miejsca w ostatniej serii"));
    if(!diver.id.isEmpty() && diver.value<=-1.5)add("second-round-down","round",diver.id,4.9,1,tr("Druga seria boli"),tr("%1 traci w ostatniej serii średnio %2 miejsca. Pierwszy skok to nie wszystko.").arg(name(diver.id),number(-diver.value,1)),"−"+number(-diver.value,1),tr("miejsca w ostatniej serii"));
    if(overHill.count>=4)add("over-hill","distance",overHill.id,5,1,tr("Za rozmiar skoczni"),tr("%1 ląduje w tym sezonie poza rozmiarem skoczni %2, najczęściej ze startujących.").arg(name(overHill.id),times(overHill.count)),QString::number(overHill.count),counted(overHill.count,tr("skok poza HS|skoki poza HS|skoków poza HS")));
    if(longest.value>0 && played>=4)add("longest","distance",longest.id,4.4,0,tr("Najdalszy skok sezonu"),tr("Najdalej w tym sezonie ląduje %1: %2.").arg(name(longest.id),metres(longest.value)),number(longest.value,1)+" m",tr("w konkursie"));
    if(!marks.id.isEmpty() && marks.value>0)add("style","profile",marks.id,4.6,2,tr("Najlepsze noty za styl"),tr("Najwyższe noty za styl ma w tym sezonie %1: średnio %2 za skok.").arg(name(marks.id),points(marks.value)),number(marks.value,1),tr("pkt za styl na skok"));
    if(!unlucky.id.isEmpty() && unlucky.value>=1.5)add("wind-unlucky","wind",unlucky.id,4.8,2,tr("Pechowe podmuchy"),tr("Najgorsze warunki sezonu ma %1: przelicznik wiatru dodaje średnio %2 za skok.").arg(name(unlucky.id),points(unlucky.value)),"+"+number(unlucky.value,1),tr("pkt za wiatr na skok"));
    if(!lucky.id.isEmpty() && lucky.value<=-1.5)add("wind-lucky","wind",lucky.id,4.6,2,tr("Wiatr zwykle sprzyja"),tr("%1 skacze w najlepszym wietrze ze wszystkich: przelicznik zabiera średnio %2 za skok.").arg(name(lucky.id),points(-lucky.value)),number(lucky.value,1),tr("pkt za wiatr na skok"));
    if(fourths.count>=2)add("fourth","profile",fourths.id,5,1,tr("Najgorsze z dobrych miejsc"),pick({tr("%1 kończy w tym sezonie na czwartym miejscu już %2.").arg(name(fourths.id),times(fourths.count)),tr("Czwarte miejsce już %2 w tym sezonie: %1 zna ten smak aż za dobrze.").arg(name(fourths.id),times(fourths.count))},"3w"),"4.",tr("miejsce, tuż za podium"));
    if(!flyer.id.isEmpty())add("hill-size","hill",flyer.id,5.2,1,today.flying()?tr("Stworzony do lotów"):tr("Skocznia w sam raz"),tr("Na skoczniach tej wielkości %1 zajmuje średnio %2. miejsce, na pozostałych o %3 gorsze.").arg(name(flyer.id)).arg(flyer.count).arg(qRound(flyer.value)),QString::number(flyer.count)+".",tr("średnie miejsce na takich skoczniach"));
    // The two best of the table against each other.
    if(main && main->rows.size()>=2) {
        const auto &a=main->rows[0],&b=main->rows[1];int first=0,second=0;
        for(int i:m_contests){const auto *x=past[i].of(a.id),*y=past[i].of(b.id);if(x && y && x->place>0 && y->place>0 && x->place!=y->place)++(x->place<y->place?first:second);}
        if(first+second>=4 && m_day.starter(a.id) && m_day.starter(b.id))add("head-to-head","duel",a.id,6+(std::abs(first-second)<=1?1.2:0),0,tr("Bezpośredni pojedynek"),tr("%1 i %2 w tym sezonie: kto kończył wyżej? Stan %3:%4.").arg(a.name,b.name).arg(first).arg(second),QString("%1:%2").arg(first).arg(second),tr("w bezpośrednich starciach"));
    }
    // Age.
    const Starter *young=nullptr,*old=nullptr;int known=0;for(const auto &s:m_day.starters)if(s.birthYear>0){++known;if(!young || s.birthYear>young->birthYear)young=&s;if(!old || s.birthYear<old->birthYear)old=&s;}
    if(known*2>m_day.starters.size() && known>=10 && today.date.isValid() && young && old && old->birthYear<young->birthYear-9) {
        const int year=today.date.year();
        add("age","person",old->id,4.2,0,tr("Doświadczenie i młodość"),tr("Najstarszy uczestnik ma %1 (%2), najmłodszy %3 (%4).").arg(years(year-old->birthYear),old->name,years(year-young->birthYear),young->name),QString::number(young->birthYear-old->birthYear),tr("różnica wieku w latach"));
    }
}

// The hill, earlier contests on it and the season as a whole.
void Analyst::hillAndSeason(QVector<Fact> &out) const
{
    const auto add=[&out](const char *key,const char *family,const QString &person,double weight,int depth,const QString &title,const QString &text,const QString &figure={},const QString &unit={}) {
        out.append({key,family,person,weight,depth,title,text,figure,unit});};
    const auto &past=m_day.past;const auto &today=m_day.today;QVector<int> here;QStringList winners;QHash<QString,int> won;
    for(int i:m_every)if(past[i].sameHill(today) && !past[i].scores.isEmpty())here.append(i);
    if(here.isEmpty() && m_every.size()>=8)add("hill-new","venue",{},4.4,0,tr("Nowe miejsce"),tr("%1 gości konkurs po raz pierwszy w tym zapisie. Nikt nie ma tu przewagi doświadczenia.").arg(hill(today)),"1.",tr("konkurs na tej skoczni"));
    if(here.size()>=1) {
        const auto &e=past[here.last()];const auto &w=e.scores.first();
        add("hill-last","venue",w.id,5,0,tr("Poprzednio w tym miejscu"),tr("Ostatnia wygrana na tej skoczni: %1, przewaga nad drugim miejscem %2.").arg(w.name,e.scores.size()>1?points(w.points-e.scores[1].points):points(0)),e.scores.size()>1?number(w.points-e.scores[1].points,1):"1.",tr("pkt przewagi"));
        double margin=0;int n=0,front=0,held=0;for(int i:here){const auto &x=past[i];if(x.scores.size()>1){margin+=x.scores[0].points-x.scores[1].points;++n;}if(!x.scores.first().after.isEmpty()){++held;if(x.scores.first().after.first()==1)++front;}for(const auto &s:x.scores)if(s.place==1)++won[s.id];}
        if(n>=3)add("hill-margin","venue",{},3.8,2,margin/n<4?tr("Tu wygrywa się o włos"):tr("Tu wygrywa się wyraźnie"),tr("Średnia przewaga zwycięzcy na tej skoczni to %1 (%2).").arg(points(margin/n),contests(n)),number(margin/n,1),tr("pkt średniej przewagi"));
        if(held>=3)add("hill-first-round","venue",{},4,2,tr("Czy prowadzenie wystarcza?"),tr("Na tej skoczni lider po pierwszej serii wygrywa konkurs w %1 z %2 przypadków.").arg(front).arg(held),QString::number(qRound(100.*front/held))+"%",tr("prowadzeń dowiezionych do końca"));
        if(won.size()==here.size() && here.size()>=3)add("hill-many","venue",{},4.6,1,tr("Za każdym razem ktoś inny"),tr("Dotychczasowe konkursy na tej skoczni: %1. Za każdym razem wygrywa ktoś inny.").arg(here.size()),QString::number(here.size()),counted(here.size(),tr("zwycięzca|różni zwycięzcy|różnych zwycięzców")));
    }
    if(m_day.record>0) {
        double longest=0;QString who;for(const auto &e:past)if(e.sameHill(today))for(const auto &s:e.team?e.members:e.scores)for(const auto &l:s.leaps)if(l.valid && l.distance>longest){longest=l.distance;who=s.name;}
        add("hill-record","venue",{},3.9,0,tr("Rekord do pobicia"),std::abs(longest-m_day.record)<.05 && !who.isEmpty()?tr("Rekord skoczni: %1, %2. Jej rozmiar to %3.").arg(who,metres(m_day.record),metres(today.hs)):tr("Rekord skoczni wynosi %1, czyli %2 za jej rozmiarem.").arg(metres(m_day.record),metres(std::max(0.,m_day.record-today.hs))),number(m_day.record,1)+" m",tr("rekord skoczni"));
    }
    if(m_contests.size()<3)return;
    const int n=m_contests.size();QHash<QString,int> wins,three;int margins=0,kept=0,heldOf=0,doubles=0,doublesOf=0;double least=1e9,sum=0;int tight=-1;QVector<double> wind;
    for(int i:m_contests) {
        const auto &e=past[i];if(e.scores.isEmpty())continue;
        ++wins[e.scores.first().id];for(int k=0;k<std::min(3,int(e.scores.size()));++k)++three[e.scores[k].id];
        if(e.scores.size()>1){const double m=e.scores[0].points-e.scores[1].points;sum+=m;++margins;if(m<least){least=m;tight=i;}}
        if(e.scores.first().after.size()>1){++heldOf;if(e.scores.first().after.first()==1)++kept;}
        double w=0;int c=0;for(const auto &s:e.scores)for(const auto &l:s.leaps)if(l.valid){w+=std::abs(l.wind);++c;}if(c)wind.append(w/c);
        for(const auto &q:past)if(q.kind==Event::Qualification && !q.team && q.group==e.id && !q.scores.isEmpty()){++doublesOf;if(q.scores.first().id==e.scores.first().id)++doubles;}
    }
    if(wins.size()>=4 && wins.size()>=n*.6)add("season-many","season",{},5,0,tr("Sezon bez dominatora"),tr("Konkursy w tym sezonie: %1, różni zwycięzcy: %2.").arg(n).arg(wins.size()),QString::number(wins.size()),counted(wins.size(),tr("zwycięzca|różni zwycięzcy|różnych zwycięzców")));
    for(auto it=wins.cbegin();it!=wins.cend();++it)if(it.value()>=3 && it.value()*2>=n && m_day.starter(it.key()))add("season-one","season",it.key(),7,0,tr("Sezon jednej osoby"),tr("%1 wygrywa %2 z %3 konkursów sezonu.").arg(name(it.key())).arg(it.value()).arg(n),QString::number(qRound(100.*it.value()/n))+"%",tr("wygranych konkursów"));
    if(three.size()>=8)add("season-podium","season",{},3.8,1,tr("Tłok na podium"),tr("Różne nazwiska na podium w tym sezonie: już %1.").arg(three.size()),QString::number(three.size()),counted(three.size(),tr("nazwisko na podium|nazwiska na podium|nazwisk na podium")));
    if(margins>=4)add("season-margin","season",{},3.9,2,tr("Ile zwykle wystarcza"),tr("Średnia przewaga zwycięzcy w tym sezonie: %1. Najmniejsza: %2 (%3).").arg(points(sum/margins),points(least),tight>=0?hill(past[tight]):QString()),number(sum/margins,1),tr("pkt średniej przewagi"));
    if(heldOf>=5)add("season-first-round","round",{},4.3,1,tr("Prowadzenie po pierwszej serii"),pick({tr("Lider po pierwszej serii wygrywa w tym sezonie %1 z %2 konkursów.").arg(kept).arg(heldOf),tr("Prowadzenie po pierwszej serii to jeszcze nie wygrana. W tym sezonie utrzymuje się w %1 z %2 konkursów.").arg(kept).arg(heldOf)},"6w"),QString::number(qRound(100.*kept/heldOf))+"%",tr("obronionych prowadzeń"));
    if(doublesOf>=4)add("season-double","weekend",{},4.2,2,tr("Czy kwalifikacje coś mówią?"),doubles?tr("Zwycięzca kwalifikacji wygrywa potem konkurs w %1 z %2 przypadków.").arg(doubles).arg(doublesOf):tr("W tym sezonie wygrane kwalifikacje jeszcze ani razu nie dały wygranej w konkursie. Dotychczasowe próby: %1.").arg(doublesOf),QString("%1/%2").arg(doubles).arg(doublesOf),tr("kwalifikacje i konkurs wygrane razem"));
    if(const auto &e=past[m_contests.last()];e.scores.size()>2) {
        if(e.scores[0].points-e.scores[2].points<=3)add("last-close","season",{},5.4,0,tr("Ostatnio o włos"),tr("Poprzedni konkurs (%1): całe podium mieści się w %2.").arg(hill(e),points(e.scores[0].points-e.scores[2].points)),number(e.scores[0].points-e.scores[2].points,1),tr("pkt między 1. a 3. miejscem"));
        else if(e.scores[0].points-e.scores[1].points>=15)add("last-clear","season",e.scores[0].id,5.2,0,tr("Ostatnio bez dyskusji"),tr("Poprzedni konkurs (%1) wygrywa %2 z przewagą %3.").arg(hill(e),e.scores[0].name,points(e.scores[0].points-e.scores[1].points)),number(e.scores[0].points-e.scores[1].points,1),tr("pkt przewagi"));
    }
    if(wind.size()>=4 && m_day.air.known) {
        double mean=0;for(double w:wind)mean+=w/wind.size();
        if(std::abs(m_day.air.head)>=mean*1.6 && std::abs(m_day.air.head)>.8)add("wind-strong","wind",{},5,1,tr("Wietrzniej niż zwykle"),tr("Średni wiatr w konkursach sezonu to %1 m/s, dziś przed startem %2 m/s.").arg(number(mean,1),number(std::abs(m_day.air.head),1)),number(std::abs(m_day.air.head),1),tr("m/s przed startem"));
        else if(std::abs(m_day.air.head)<=mean*.4 && m_day.air.swing<.5)add("wind-calm","wind",{},4.2,1,tr("Spokojniej niż zwykle"),tr("Średni wiatr w konkursach sezonu to %1 m/s. Dziś prawie go nie ma, więc decydują same skoki.").arg(number(mean,1)),number(std::abs(m_day.air.head),1),tr("m/s przed startem"));
    }
    if(m_day.contests>0 && m_day.number>0) {
        if(m_day.number*2==m_day.contests || m_day.number*2==m_day.contests+1)add("season-half","season",{},5.5,0,tr("Półmetek"),tr("To %1. z %2 konkursów sezonu: dokładnie połowa drogi.").arg(m_day.number).arg(m_day.contests),QString("%1/%2").arg(m_day.number).arg(m_day.contests),tr("konkurs sezonu"));
        if(m_day.number==m_day.contests && m_day.contests>2)add("season-last","season",{},8,0,tr("Ostatni konkurs sezonu"),tr("Po dzisiejszych skokach wszystkie miejsca będą już rozdane."),QString("%1/%2").arg(m_day.number).arg(m_day.contests),tr("konkurs sezonu"));
    }
}

void Analyst::nations(QVector<Fact> &out) const
{
    const auto add=[&out](const char *key,const char *family,const QString &person,double weight,int depth,const QString &title,const QString &text,const QString &figure={},const QString &unit={}) {
        out.append({key,family,person,weight,depth,title,text,figure,unit});};
    const auto &past=m_day.past;const auto &today=m_day.today;QHash<QString,QVector<const Starter *>> from;for(const auto &s:m_day.starters)from[s.country].append(&s);
    QString most;for(auto it=from.cbegin();it!=from.cend();++it)if(most.isEmpty() || it.value().size()>from[most].size() || (it.value().size()==from[most].size() && it.key()<most))most=it.key();
    if(from.size()>=3)add("nations-count","nations",most,3.8,0,tr("Skąd są dzisiejsi skoczkowie"),pick({tr("Kraje na liście startowej: %1. Najliczniejsza grupa: %2, %3.").arg(from.size()).arg(m_day.country(most),athletes(from[most].size())),tr("Dziś na belce zobaczymy skoczków z %1 krajów. Najliczniejsza grupa: %2, %3.").arg(from.size()).arg(m_day.country(most),athletes(from[most].size()))},"7w"),QString::number(from.size()),counted(from.size(),tr("kraj na starcie|kraje na starcie|krajów na starcie")));
    for(auto it=from.cbegin();it!=from.cend();++it)if(it.value().size()==1 && career(it.value().first()->id).podiums>0)add("nations-alone","nations",it.value().first()->id,4.8,1,tr("W pojedynkę za cały kraj"),tr("%2: dziś na starcie tylko jedno nazwisko, %1. Za to z dorobkiem: %3.").arg(it.value().first()->name,m_day.country(it.key()),podiums(career(it.value().first()->id).podiums)),"1",tr("osoba z tego kraju"));
    if(from.contains(today.country)) {
        QString best;int place=0;for(int i:m_contests)for(const auto &s:past[i].scores)if(s.country==today.country && s.place>0 && (!place || s.place<place)){place=s.place;best=s.name;}
        if(place)add("home-best","nations",today.country,5,0,tr("Przed własną publicznością"),pick({tr("Gospodarze na liście startowej: %1. Ich najlepszy wynik sezonu: %2. miejsce (%3).").arg(athletes(from[today.country].size())).arg(place).arg(best),tr("Miejscowi kibice mają komu dopingować: na starcie jest %1. Najlepszy wynik sezonu: %2. miejsce (%3).").arg(athletes(from[today.country].size())).arg(place).arg(best)},"8w"),QString::number(from[today.country].size()),counted(from[today.country].size(),tr("skoczek gospodarzy|skoczków gospodarzy|skoczków gospodarzy")));
        int homeWins=0,held=0;for(int i:m_every)if(past[i].sameHill(today) && !past[i].scores.isEmpty()){++held;if(past[i].scores.first().country==today.country)++homeWins;}
        if(held>=3)add("home-wins","nations",today.country,homeWins?4.6:5.2,1,homeWins?tr("Gospodarze umieją tu wygrywać"):tr("Gospodarze wciąż czekają"),homeWins?tr("Na tej skoczni kraj gospodarzy wygrywa %1 z %2 konkursów.").arg(homeWins).arg(held):tr("Dotychczasowe konkursy na tej skoczni: %1. Żadnego nie wygrał kraj gospodarzy.").arg(held),QString("%1/%2").arg(homeWins).arg(held),tr("wygranych gospodarzy"));
    }
    if(m_contests.size()>=4) {
        QHash<QString,int> wins,tens;QSet<QString> podium;int since=0;QHash<QString,int> lastPodium;
        for(int k=0;k<m_contests.size();++k)for(const auto &s:past[m_contests[k]].scores){if(s.place==1)++wins[s.country];if(s.place>0 && s.place<=10)++tens[s.country];if(s.place>0 && s.place<=3){podium.insert(s.country);lastPodium[s.country]=k+1;}}
        Q_UNUSED(since);QString best;for(auto it=wins.cbegin();it!=wins.cend();++it)if(best.isEmpty() || it.value()>wins[best] || (it.value()==wins[best] && it.key()<best))best=it.key();
        if(!best.isEmpty() && wins[best]>=2)add("nations-wins","nations",best,4.4,0,tr("Najwięcej wygranych"),tr("%1: %2 w sezonie, najwięcej ze wszystkich krajów.").arg(m_day.country(best),wins[best]?Analyst::wins(wins[best]):QString()),QString::number(wins[best]),counted(wins[best],tr("zwycięstwo w sezonie|zwycięstwa w sezonie|zwycięstw w sezonie")));
        QString strong;for(auto it=tens.cbegin();it!=tens.cend();++it)if(strong.isEmpty() || it.value()>tens[strong] || (it.value()==tens[strong] && it.key()<strong))strong=it.key();
        if(!strong.isEmpty())add("nations-ten","nations",strong,4,2,tr("Kto wypełnia dziesiątkę"),tr("%1: %2% wszystkich miejsc w pierwszych dziesiątkach sezonu.").arg(m_day.country(strong)).arg(qRound(100.*tens[strong]/(10.*m_contests.size()))),QString::number(qRound(100.*tens[strong]/(10.*m_contests.size())))+"%",tr("miejsc w dziesiątkach"));
        for(auto it=lastPodium.cbegin();it!=lastPodium.cend();++it){const int waiting=m_contests.size()-it.value();if(waiting>=6 && from.value(it.key()).size()>=3)add("nations-drought","nations",it.key(),5+waiting*.1,1,tr("Kraj bez podium"),tr("%1: od %2 konkursów bez podium.").arg(m_day.country(it.key())).arg(waiting),QString::number(waiting),counted(waiting,tr("konkurs bez podium|konkursy bez podium|konkursów bez podium")));}
    }
}

// Trainings, the trial round and the qualification of these days.
void Analyst::weekend(QVector<Fact> &out) const
{
    const auto add=[&out](const char *key,const char *family,const QString &person,double weight,int depth,const QString &title,const QString &text,const QString &figure={},const QString &unit={}) {
        out.append({key,family,person,weight,depth,title,text,figure,unit});};
    const auto &today=m_day.today;QHash<QString,QVector<int>> places;QHash<QString,double> power;int rounds=0;const Event *qualification=nullptr;double longest=0;QString farWho;int jumps=0,past=0;
    for(const auto &e:m_day.past)if(!today.group.isEmpty() && e.group==today.group && e.kind!=Event::Contest && !e.team) {
        ++rounds;for(const auto &s:e.scores){if(s.place>0)places[s.id].append(s.place);power[s.id]+=strength(e,s);for(const auto &l:s.leaps)if(l.valid){++jumps;if(l.distance>=today.k)++past;if(l.distance>longest){longest=l.distance;farWho=s.id;}}}
        if(e.kind==Event::Qualification)qualification=&e;
    }
    if(rounds>=2) {
        QString best,even;double mean=99;for(auto it=places.cbegin();it!=places.cend();++it)if(it.value().size()==rounds && m_day.starter(it.key())){double m=0;for(int p:it.value())m+=double(p)/rounds;if(m<mean || (m==mean && it.key()<best)){mean=m;best=it.key();}}
        if(!best.isEmpty())add("weekend-best","weekend",best,6.2,0,tr("Najlepiej w tych dniach"),tr("%1 ma najlepsze wyniki od przyjazdu na skocznię. Średnie miejsce z %3 serii: %2.").arg(name(best),number(mean,1)).arg(rounds),number(mean,1),tr("średnie miejsce w weekend"));
        for(auto it=places.cbegin();it!=places.cend();++it)if(it.value().size()==rounds && std::all_of(it.value().cbegin(),it.value().cend(),[](int p){return p==1;}))add("weekend-all","weekend",it.key(),8.5,0,tr("Komplet"),tr("%1 wygrywa tu każdą dotychczasową serię.").arg(name(it.key())),QString("%1/%1").arg(rounds),tr("wygranych serii"));
    }
    if(longest>0 && m_day.starter(farWho))add("weekend-far","distance",farWho,4.8,0,tr("Najdalej od początku"),tr("Najdłuższy skok tych dni: %1, %2.").arg(name(farWho),metres(longest)),number(longest,1)+" m",tr("w treningach i kwalifikacjach"));
    if(jumps>=30)add("weekend-k","distance",{},3.6,2,tr("Jak daleko się tu lata"),tr("Punkt K (%1) osiąga %2% dotychczasowych skoków.").arg(metres(today.k)).arg(qRound(100.*past/jumps)),QString::number(qRound(100.*past/jumps))+"%",tr("skoków do punktu K lub dalej"));
    if(!qualification || qualification->scores.size()<10)return;
    const Table *main=m_day.tables.isEmpty() || m_day.tables.first().teams?nullptr:&m_day.tables.first();
    const auto &w=qualification->scores.first();
    add("qualification-winner","qualification",w.id,5.6,0,tr("Najlepiej w kwalifikacjach"),tr("%1 wygrywa kwalifikacje z przewagą %2.").arg(w.name,points(w.points-qualification->scores[1].points)),number(w.points,1),tr("pkt w kwalifikacjach"));
    for(const auto &s:qualification->scores) {
        const auto &c=career(s.id);const auto *row=main?main->of(s.id):nullptr;
        if(s.place>0 && s.place<=6 && c.all.size()>=4 && c.best>10 && m_day.starter(s.id))add("qualification-surprise","qualification",s.id,6.4-s.place*.2,0,tr("Niespodzianka kwalifikacji"),tr("%1 kończy kwalifikacje na %2. miejscu. Najlepszy wynik w konkursie to dotąd %3. miejsce.").arg(s.name).arg(s.place).arg(c.best),QString::number(s.place)+".",tr("miejsce w kwalifikacjach"));
        if(row && row->place>0 && row->place<=8 && s.place>25)add("qualification-shock","qualification",s.id,6.8,0,tr("Kłopoty w kwalifikacjach"),m_day.starter(s.id)?tr("%1 jest na %2. miejscu klasyfikacji, a w kwalifikacjach dopiero %3.").arg(s.name).arg(row->place).arg(s.place):tr("Na liście startowej brakuje %2. miejsca klasyfikacji. %1 kończy kwalifikacje na %3. miejscu i odpada.").arg(s.name).arg(row->place).arg(s.place),QString::number(s.place)+".",tr("miejsce w kwalifikacjach"));
    }
}

void Analyst::standings(QVector<Fact> &out) const
{
    const auto add=[&out](const char *key,const char *family,const QString &person,double weight,int depth,const QString &title,const QString &text,const QString &figure={},const QString &unit={}) {
        out.append({key,family,person,weight,depth,title,text,figure,unit});};
    if(m_day.tables.isEmpty())return;
    const auto &t=m_day.tables.first();const auto &rows=t.rows;if(rows.size()<3 || t.steps.isEmpty())return;
    int reign=0;for(int i=t.steps.size()-1;i>=0 && !t.steps[i].top.isEmpty() && t.steps[i].top.first().id==rows[0].id;--i)++reign;
    QSet<QString> leaders;for(const auto &s:t.steps)if(!s.top.isEmpty())leaders.insert(s.top.first().id);
    if(reign>=4)add("leader-reign","table",rows[0].id,5.2+reign*.1,0,tr("Na czele od dawna"),tr("%1 prowadzi w klasyfikacji „%2” nieprzerwanie od %3 konkursów.").arg(rows[0].name,t.name).arg(reign),QString::number(reign),counted(reign,tr("konkurs na prowadzeniu|konkursy na prowadzeniu|konkursów na prowadzeniu")));
    else if(reign==1 && t.steps.size()>=3)add("leader-new","table",rows[0].id,6.5,0,tr("Nowy lider"),tr("%1 broni prowadzenia w klasyfikacji „%2” po raz pierwszy od zmiany na czele.").arg(rows[0].name,t.name),"1.",tr("miejsce, od ostatniego konkursu"));
    if(leaders.size()>=3)add("leader-many","table",{},5,1,tr("Prowadzenie przechodzi z rąk do rąk"),tr("Klasyfikacja „%1” ma w tym sezonie już %2 różnych liderów.").arg(t.name).arg(leaders.size()),QString::number(leaders.size()),counted(leaders.size(),tr("lider w sezonie|liderzy w sezonie|liderów w sezonie")));
    if(t.most>0 && !t.scored)for(const auto &r:rows) {
        if(r.place>25)break;
        const double target=(std::floor(r.points/500)+1)*500;
        if(target>=1000-1 && target-r.points<=t.most && (t.teams || m_day.starter(r.id)))add("table-round","milestone",r.id,4.7,1,tr("Okrągła suma"),tr("%1 ma %2. Do granicy %3 brakuje %4, czyli mniej niż za jedną wygraną.").arg(r.name,points(r.points),points(target),points(target-r.points)),number(target-r.points),tr("pkt do okrągłej sumy"));
    }
    double all=0,three=0;for(int i=0;i<rows.size();++i){all+=rows[i].points;if(i<3)three+=rows[i].points;}
    if(all>0)add("table-share","table",{},3.4,2,tr("Ile zabiera czołówka"),tr("Pierwsza trójka klasyfikacji „%1” zbiera %2% wszystkich punktów.").arg(t.name).arg(qRound(100*three/all)),QString::number(qRound(100*three/all))+"%",tr("punktów dla pierwszej trójki"));
    if(!t.teams)for(const auto &r:rows)if(r.place>0 && r.place<=12 && career(r.id).podiums==0 && m_day.starter(r.id)){add("table-no-podium","profile",r.id,5,1,tr("Wysoko bez podium"),tr("%1 jest na %2. miejscu klasyfikacji bez ani jednego podium w sezonie. To zasługa równych wyników.").arg(r.name).arg(r.place),QString::number(r.place)+".",tr("miejsce bez żadnego podium"));break;}
    if(t.steps.size()>=4 && !t.teams) {
        const auto &before=t.steps[t.steps.size()-4].top;QString who;int up=0;
        for(const auto &r:rows)if(r.place>0 && r.place<=10){int old=16;for(const auto &b:before)if(b.id==r.id)old=b.place;if(old-r.place>up){up=old-r.place;who=r.id;}}
        if(up>=4)add("table-climb","table",who,5.6+up*.1,0,tr("Marsz w górę klasyfikacji"),tr("%1 przesuwa się w trzech konkursach o co najmniej %2, teraz jest na %3. miejscu.").arg(name(who),places(up)).arg(t.of(who)->place),"↑ "+QString::number(up),counted(up,tr("miejsce w trzy konkursy|miejsca w trzy konkursy|miejsc w trzy konkursy")));
    }
}

void Analyst::teams(QVector<Fact> &out) const
{
    const auto add=[&out](const char *key,const char *family,const QString &person,double weight,int depth,const QString &title,const QString &text,const QString &figure={},const QString &unit={}) {
        out.append({key,family,person,weight,depth,title,text,figure,unit});};
    QVector<const Event *> events;for(const auto &e:m_day.past)if(e.team && e.kind==Event::Contest && !e.scores.isEmpty())events.append(&e);
    if(!events.isEmpty()) {
        const auto &last=*events.last();QHash<QString,int> wins,three;for(const auto *e:events)for(const auto &s:e->scores){if(s.place==1)++wins[s.id];if(s.place>0 && s.place<=3)++three[s.id];}
        add("team-last","venue",last.scores.first().id,5.2,0,tr("Poprzedni konkurs drużynowy"),tr("Ostatni zwycięzca: %1 (%2)%3.").arg(last.scores.first().name,hill(last),last.scores.size()>1?tr(", przewaga %1").arg(points(last.scores[0].points-last.scores[1].points)):QString()),"1.",last.scores.first().name);
        int run=0;while(run<events.size() && events[events.size()-1-run]->scores.first().id==last.scores.first().id)++run;
        if(run>=2)add("team-streak","streak",last.scores.first().id,8,0,tr("Drużyna nie do pokonania"),tr("%1 wygrywa konkursy drużynowe %2 z rzędu.").arg(last.scores.first().name,times(run)),QString::number(run),counted(run,tr("wygrana z rzędu|wygrane z rzędu|wygranych z rzędu")));
        for(auto it=three.cbegin();it!=three.cend();++it)if(it.value()>=3 && !wins.contains(it.key()))add("team-first-win","first",it.key(),6,0,tr("Drużyna bez wygranej"),tr("%1: %2 w konkursach drużynowych i wciąż bez zwycięstwa.").arg(m_day.country(it.key()),podiums(it.value())),QString::number(it.value()),counted(it.value(),tr("podium bez wygranej|podia bez wygranej|podiów bez wygranej")));
        double best=-99;const Score *hero=nullptr;for(const auto &m:last.members){const double v=strength(last,m);if(v>best){best=v;hero=&m;}}
        if(hero)add("team-hero","person",hero->id,5.4,1,tr("Najmocniejsze ogniwo"),tr("W poprzednim konkursie drużynowym najlepsze skoki oddaje %1 (%2).").arg(hero->name,m_day.country(hero->country)),hero->country,tr("drużyna najlepszego skoczka"));
        int closest=-1;double margin=1e9;for(int i=0;i<events.size();++i)if(events[i]->scores.size()>1){const double m=events[i]->scores[0].points-events[i]->scores[1].points;if(m<margin){margin=m;closest=i;}}
        if(closest>=0 && events.size()>=3)add("team-close","season",{},4.4,1,tr("Najciaśniejszy finał"),tr("Najmniejsza przewaga w konkursie drużynowym: %1 (%2).").arg(points(margin),hill(*events[closest])),number(margin,1),tr("pkt przewagi"));
    }
    const Starter *even=nullptr;double gap=1e9;const Starter *deep=nullptr;int deepest=0;
    for(const auto &t:m_day.starters) {
        double low=1e9,high=-1e9;int podiumed=0;for(const auto &m:t.squad){const int i=0;Q_UNUSED(i);const auto &c=career(m.id);if(c.podiums>0)++podiumed;double v=0;int n=0;for(int k=c.season.size()-1;k>=0 && n<5;--k,++n)v+=c.season[k].score->place;if(n){low=std::min(low,v/n);high=std::max(high,v/n);}}
        if(high>low && high-low<gap && high<30){gap=high-low;even=&t;}
        if(podiumed>deepest){deepest=podiumed;deep=&t;}
    }
    if(even)add("team-even","profile",even->id,4.8,1,tr("Najrówniejszy skład"),tr("Najrówniejszy skład ma %1. Różnica średnich miejsc najlepszego i najsłabszego skoczka to tylko %2.").arg(even->name,places(qRound(gap))),number(gap,0),counted(qRound(gap),tr("miejsce różnicy w składzie|miejsca różnicy w składzie|miejsc różnicy w składzie")));
    if(deep && deepest>=2)add("team-podiums","profile",deep->id,5.6,0,tr("Skład z doświadczeniem"),tr("%1: w składzie %2 z podium konkursu na koncie.").arg(deep->name,persons(deepest)),QString::number(deepest),counted(deepest,tr("osoba z podium na koncie|osoby z podium na koncie|osób z podium na koncie")));
    add("team-count","nations",{},3.6,0,tr("Ile drużyn walczy"),tr("Drużyny na starcie: %1. Druga seria jest dla %2 najlepszych.").arg(m_day.starters.size()).arg(m_day.today.advance>0?m_day.today.advance:8),QString::number(m_day.starters.size()),counted(m_day.starters.size(),tr("drużyna na starcie|drużyny na starcie|drużyn na starcie")));
}

QVector<Fact> Analyst::before() const {return spoken(known());}
QVector<Fact> Analyst::after(const Event &now,bool final) const {return spoken(seen(now,final));}

QVector<Fact> Analyst::known() const
{
    QVector<Fact> out;
    if(m_day.today.team){teams(out);teamsMore(out);}else {people(out);careers(out);line(out);nations(out);lands(out);weekend(out);theseDays(out);}
    hillAndSeason(out);venue(out);seasonNumbers(out);standings(out);tablesMore(out);return out;
}

// Names of those who can win the standings today and not only on paper: at least one time in twenty when
// the contest is played many times with the chances that come from the results.
QStringList Analyst::contenders(const Table &t) const
{
    QStringList names;const auto &r=t.rows;if(r.isEmpty())return names;
    if(t.teams!=m_day.today.team || m_forecast.isEmpty()) { // no forecast for them: close to the lead
        for(const auto &x:r)if(names.size()<3 && r[0].points-x.points<=t.swing()*.35)names.append(x.name);
        return names;
    }
    static const double shares[]={1,.8,.6,.5,.45,.4,.36,.32,.29,.26,.24,.22,.2,.18,.16,.15,.14,.13,.12,.11,.1,.09,.08,.07,.06,.05,.04,.03,.02,.01};
    struct One {const Table::Row *row;int runner;};QVector<One> near_;
    for(const auto &x:r)if(near_.size()<20 && r[0].points-x.points<=(t.scored?t.swing()*2:t.most))near_.append({&x,m_forecast.find(x.id)});
    QVector<int> won(near_.size(),0);int plays=0;
    m_forecast.chance([&](const QVector<int> &order,const QVector<float> &notes){ // every play counts for whoever wins it
        int best=-1;double most=-1e9;++plays;
        for(int i=0;i<near_.size();++i){const int place=near_[i].runner<0?-1:int(order.indexOf(near_[i].runner));const double sum=near_[i].row->points+(place<0?0:t.scored?notes[near_[i].runner]:place<30 && place<t.paid?shares[place]*t.most:0);if(sum>most){most=sum;best=i;}}
        if(best>=0)++won[best];
        return false;});
    QVector<int> order(near_.size());std::iota(order.begin(),order.end(),0);std::stable_sort(order.begin(),order.end(),[&](int a,int b){return won[a]>won[b];});
    QVector<int> real;for(int i:order)if(real.size()<3 && won[i]*20>=std::max(1,plays))real.append(i);
    std::sort(real.begin(),real.end());for(int i:real)names.append(near_[i].row->name); // in the order of the standings
    return names;
}

QVector<Battle> Analyst::battles() const
{
    QVector<Battle> out;
    for(int index=0;index<m_day.tables.size();++index) {
        const auto &t=m_day.tables[index];const auto &r=t.rows;if(r.size()<2 || t.most<=0 || t.steps.isEmpty())continue;
        const double share=index?.75:1;const bool last=t.left==1;const auto add=[&](const char *key,double weight,const QString &title,const QString &text,int from,int count,const QString &figure,const QString &unit) {
            out.append({{key,"battle",r[from].id,weight*share,0,title,t.teams?spoken(text):text,figure,unit},r.mid(from,count),t.name});};
        const double lead=r[0].points-r[1].points,possible=t.left*t.most;
        if(t.left>=1) {
            const auto real=contenders(t);
            if(lead>possible)add("title-won",last?7:4,tr("Wszystko jasne na szczycie"),tr("%1 ma już pewne zwycięstwo w klasyfikacji „%2”. Przewaga wynosi %3.").arg(r[0].name,t.name,points(lead)),0,std::min(3,int(r.size())),number(lead),tr("pkt przewagi"));
            else if(last) {
                // Only those who can really still win are named, not everybody whom the numbers allow.
                QString text;
                if(real.size()<=1)text=tr("Ostatni konkurs klasyfikacji „%1”. %2 prowadzi o %3 i tylko duża niespodzianka może to zmienić.").arg(t.name,r[0].name,points(lead));
                else if(real.size()==2)text=t.scored || t.teams?tr("Ostatni konkurs klasyfikacji „%1”. O zwycięstwo walczą %2 i %3. Przewaga lidera: %4.").arg(t.name,real[0],real[1],points(lead)):tr("Ostatni konkurs klasyfikacji „%1”. O zwycięstwo walczą %2 i %3. Przewaga lidera: %4, wygrana daje %5.").arg(t.name,real[0],real[1],points(lead),points(t.most));
                else text=t.scored || t.teams?tr("Ostatni konkurs klasyfikacji „%1”. O zwycięstwo walczą %2, %3 i %4. Przewaga lidera: %5.").arg(t.name,real[0],real[1],real[2],points(lead)):tr("Ostatni konkurs klasyfikacji „%1”. O zwycięstwo walczą %2, %3 i %4. Przewaga lidera: %5, wygrana daje %6.").arg(t.name,real[0],real[1],real[2],points(lead),points(t.most));
                int shown=2;for(int i=0;i<r.size() && i<6;++i)if(real.contains(r[i].name))shown=std::max(shown,i+1);
                add("title-today",12,tr("Dziś rozstrzyga się wszystko"),text,0,std::min(shown,int(r.size())),number(lead),tr("pkt przewagi lidera"));
            }
            else if(lead>=possible-t.most)add("title-near",8.5,tr("Tytuł w zasięgu ręki"),tr("%1 może już dziś zapewnić sobie zwycięstwo w klasyfikacji „%2”. Potem do końca: %3.").arg(r[0].name,t.name,contests(t.left-1)),0,2,number(lead),tr("pkt przewagi"));
            else if(lead<=t.swing()*.8 && lead>=0)add("lead",lead<=t.swing()*.3?8:5.5,tr("Walka o prowadzenie"),lead<.05?tr("%1 i %2 mają w klasyfikacji „%3” tyle samo punktów.").arg(r[0].name,r[1].name,t.name):tr("%2 traci do prowadzenia %4. W klasyfikacji „%3” lider (%1) może się dziś zmienić.").arg(r[0].name,r[1].name,t.name,points(lead)),0,std::min(3,int(r.size())),number(lead),tr("pkt różnicy na szczycie"));
        }
        // Pairs further down that have been close to each other for a long time.
        for(const int place:{2,3,5,10}) {
            if(r.size()<=place)continue;
            const auto &a=r[place-1],&b=r[place];const double gap=a.points-b.points;if(gap>t.swing()*(last?1.:.3))continue;
            int rivals=0;for(int i=t.steps.size()-1;i>=0;--i){double x=-1,y=-1;for(const auto &o:t.steps[i].top){if(o.id==a.id)x=o.points;if(o.id==b.id)y=o.points;}if(x<0 || y<0 || std::abs(x-y)>t.swing()*.6)break;++rivals;}
            int swaps=0;QString ahead;for(const auto &s:t.steps){int x=99,y=99;for(const auto &o:s.top){if(o.id==a.id)x=o.place;if(o.id==b.id)y=o.place;}if(x==99 || y==99 || x==y)continue;const QString now=x<y?a.id:b.id;if(!ahead.isEmpty() && now!=ahead)++swaps;ahead=now;}
            if(!last && rivals<3 && gap>t.swing()*.12)continue;
            QString text=tr("Miejsce %1. klasyfikacji „%2”: %3 ma %4 przewagi, za plecami jest %5.").arg(place).arg(t.name,a.name,gap<.05?points(0):points(gap),b.name);
            if(rivals>=4)text+=" "+tr("Ta walka trwa już %1.").arg(contests(rivals));
            if(swaps>=2)text+=" "+tr("Kolejność zmienia się w tym czasie już %1.").arg(times(swaps));
            add(place==3?"battle-third":place==2?"battle-second":place==5?"battle-fifth":"battle-tenth",(last?9.5:5.4)-(place>=5?1.4:0)+std::min(8,rivals)*.2+swaps*.3,place==3?tr("Walka o podium klasyfikacji"):place==2?tr("Walka o drugie miejsce"):place==5?tr("Walka o pierwszą piątkę"):tr("Walka o pierwszą dziesiątkę"),text,place-1,2,number(gap),tr("pkt różnicy"));
        }
    }
    std::stable_sort(out.begin(),out.end(),[](const Battle &a,const Battle &b){return a.fact.weight>b.fact.weight;});
    return out;
}

QStringList Analyst::reasons(const QString &id,int most) const
{
    QStringList out;const auto &today=m_day.today;
    const auto places=lastPlaces(id,5);
    if(places.size()>=2) {
        QStringList list;for(int p:places)list.append(p>0?QString::number(p)+".":QString::fromUtf8("–"));
        out.append(tr("Ostatnie konkursy: %1").arg(list.join("  ")));
    }
    QStringList weekend;for(const auto &e:m_day.past)if(!today.group.isEmpty() && e.group==today.group && e.kind!=Event::Contest && e.team==today.team)if(const auto *s=e.of(id);s && s->place>0)
        weekend.append((e.kind==Event::Qualification?tr("kwalifikacje %1."):e.kind==Event::Trial?tr("seria próbna %1."):tr("trening %1.")).arg(s->place));
    if(!weekend.isEmpty())out.append(tr("W tych dniach: %1").arg(weekend.mid(std::max(0,int(weekend.size())-4)).join(", ")));
    int here=0,best=0,won=0;for(const auto &e:m_day.past)if(e.kind==Event::Contest && e.team==today.team && e.sameHill(today))if(const auto *s=e.of(id);s && s->place>0){++here;if(!best || s->place<best)best=s->place;if(s->place==1)++won;}
    if(won)out.append(tr("Na tej skoczni: %1").arg(wins(won)));else if(here && best<=10)out.append(tr("Na tej skoczni najlepiej %1. miejsce").arg(best));
    if(!m_day.tables.isEmpty())for(const auto &t:m_day.tables)if(t.teams==today.team)if(const auto *r=t.of(id);r && r->place>0 && r->points>0){out.append(tr("%1: %2. miejsce, %3").arg(t.name).arg(r->place).arg(points(r->points)));break;}
    if(!today.team){const auto &c=career(id);if(c.seasonWins>0)out.append(tr("W sezonie: %1, %2").arg(wins(c.seasonWins),podiums(c.seasonPodiums)));else if(c.seasonPodiums>0)out.append(tr("W sezonie: %1").arg(podiums(c.seasonPodiums)));}
    return out.mid(0,most);
}

Analyst::Wave Analyst::rising() const
{
    Wave best;if(m_day.today.team)return best;
    QSet<QString> favourites;for(int i=0;i<std::min(3,int(m_forecast.runners().size()));++i)favourites.insert(m_forecast.runners()[i].id);
    for(const auto &s:m_day.starters) {
        if(favourites.contains(s.id))continue;
        const auto &c=career(s.id);QVector<double> values;QVector<int> places;
        for(int i=std::max(0,int(c.all.size())-6);i<c.all.size();++i){values.append(strength(m_day.past[c.all[i].event],*c.all[i].score));places.append(c.all[i].score->place);}
        double fresh=0,n=0;for(const auto &e:m_day.past)if(!m_day.today.group.isEmpty() && e.group==m_day.today.group && e.kind!=Event::Contest && !e.team)if(const auto *x=e.of(s.id)){fresh+=strength(e,*x)*.7;n+=.7;}
        if(values.size()<3)continue;
        const int recent=std::min(2,int(values.size())-1);for(int i=0;i<recent;++i){fresh+=values[values.size()-1-i];n+=1;}
        double before=0;const int old=values.size()-recent;for(int i=0;i<old;++i)before+=values[i]/old;
        const double gain=fresh/std::max(.1,n)-before;const double level=fresh/std::max(.1,n);
        if(level<-19 || gain<=1)continue; // a small step of somebody far behind is no news
        // Worth watching is somebody who may really mix in, not only somebody less behind.
        const int at=m_forecast.find(s.id);if(at<0 || m_forecast.podium(at)<.02)continue;
        const double score=gain*.6+std::max(0.,level+19)*.6;
        if(score>best.gain){best.gain=score;best.id=s.id;best.places=places;best.text=tr("%1 skacze ostatnio średnio o %2 na skok lepiej niż wcześniej w sezonie, licząc względem czołówki.").arg(s.name,points(gain));}
    }
    return best;
}

QVector<Bet> Analyst::bets() const
{
    QVector<Bet> all;const auto &runners=m_forecast.runners();const auto &today=m_day.today;const int n=runners.size();if(n<4)return all;
    const auto add=[&](const char *key,const QString &text,const Forecast::Claim &claim){const double chance=m_forecast.chance(claim);if(chance<.05 || chance>.80)return;all.append({text,key,Forecast::odds(chance),claim});};
    const auto where=[](const QVector<int> &order,int runner){return int(order.indexOf(runner))+1;};
    // Neighbours with about the same chance.
    int a=-1;double near_=9;for(int i=0;i+1<std::min(n,9);++i){const double d=std::abs(runners[i].rating-runners[i+1].rating);if(d<near_ && runners[i].country!=runners[i+1].country){near_=d;a=i;}}
    if(a>=0){const int x=a,y=a+1;add("duel",tr("Pojedynek: %1 wyżej niż %2").arg(runners[y].name,runners[x].name),[=](const QVector<int> &order,const QVector<float> &){return where(order,y)<where(order,x);});}
    add("close",tr("Pierwsze i drugie miejsce dzieli mniej niż 2 pkt"),[](const QVector<int> &order,const QVector<float> &points){return points[order[0]]-points[order[1]]<2;});
    if(n>=10)add("podium-countries",tr("Na podium trzy różne kraje"),[runners](const QVector<int> &order,const QVector<float> &){const auto &p=runners[order[0]].country,&q=runners[order[1]].country,&r=runners[order[2]].country;return p!=q && q!=r && p!=r;});
    if(!today.team && n>=10)add("podium-pair",tr("Na podium co najmniej dwie osoby z jednego kraju"),[runners](const QVector<int> &order,const QVector<float> &){const auto &p=runners[order[0]].country,&q=runners[order[1]].country,&r=runners[order[2]].country;return p==q || q==r || p==r;});
    if(!m_day.tables.isEmpty() && m_day.tables.first().teams==today.team && !m_day.tables.first().rows.isEmpty()) {
        const auto &t=m_day.tables.first();QSet<int> ten;for(const auto &r:t.rows)if(r.place>0 && r.place<=10)if(const int i=m_forecast.find(r.id);i>=0)ten.insert(i);
        if(!today.team && ten.size()>=8)add("outsider",tr("Wygrywa ktoś spoza pierwszej dziesiątki klasyfikacji „%1”").arg(t.name),[ten](const QVector<int> &order,const QVector<float> &){return !ten.contains(order[0]);});
        if(const int leader=m_forecast.find(t.rows.first().id);leader>=0) {
            add("leader-podium",tr("Lider klasyfikacji (%1) na podium").arg(t.rows.first().name),[=](const QVector<int> &order,const QVector<float> &){return where(order,leader)<=3;});
            if(!today.team && n>=20)add("leader-out",tr("Lider klasyfikacji (%1) poza pierwszą dziesiątką").arg(t.rows.first().name),[=](const QVector<int> &order,const QVector<float> &){return where(order,leader)>10;});
        }
    }
    for(const auto &e:m_day.past)if(e.kind==Event::Qualification && !today.group.isEmpty() && e.group==today.group && !e.scores.isEmpty())if(const int i=m_forecast.find(e.scores.first().id);i>=0)
        add("double",tr("Zwycięzca kwalifikacji (%1) wygrywa też konkurs").arg(e.scores.first().name),[=](const QVector<int> &order,const QVector<float> &){return order[0]==i;});
    if(!today.team) {
        QSet<int> fresh,home;for(int i=0;i<n;++i){if(career(runners[i].id).wins==0)fresh.insert(i);if(runners[i].country==today.country)home.insert(i);}
        if(m_every.size()>=5)add("first-winner",tr("Wygrywa ktoś, kto jeszcze nigdy nie wygrał konkursu"),[fresh](const QVector<int> &order,const QVector<float> &){return fresh.contains(order[0]);});
        if(home.size()>=2)for(const int wanted:{3,2,1}){const int before=all.size();add("home-ten",wanted==1?tr("Ktoś z gospodarzy w pierwszej dziesiątce"):tr("Co najmniej %1 z kraju gospodarzy w pierwszej dziesiątce").arg(persons(wanted)),[home,wanted](const QVector<int> &order,const QVector<float> &){int c=0;for(int i=0;i<std::min(10,int(order.size()));++i)c+=home.contains(order[i]);return c>=wanted;});if(all.size()>before)break;}
        // The country of the winner, not the one of the favourite.
        QHash<QString,QSet<int>> from;for(int i=0;i<n;++i)from[runners[i].country].insert(i);
        for(int i=1;i<std::min(n,8);++i)if(runners[i].country!=runners[0].country){const auto own=from[runners[i].country];add("winner-country",tr("Zwycięstwo dla kraju: %1").arg(m_day.country(runners[i].country)),[own](const QVector<int> &order,const QVector<float> &){return own.contains(order[0]);});break;}
        if(const auto wave=rising();!wave.id.isEmpty())if(const int i=m_forecast.find(wave.id);i>=0)add("wave-five",tr("%1 w pierwszej piątce").arg(runners[i].name),[=](const QVector<int> &order,const QVector<float> &){return where(order,i)<=5;});
    }
    std::stable_sort(all.begin(),all.end(),[&](const Bet &x,const Bet &y){return qHash(x.key,m_day.seed)<qHash(y.key,m_day.seed);});
    return all;
}

QVector<Fact> Analyst::choose(QVector<Fact> facts,int count,int depth,const QStringList &told,const QSet<QString> &spared) const
{
    // Good stories first, but not always the same ones: chance moves them, and what was told lately waits.
    // Of every pattern only the best example takes part, or the frequent ones would crowd out the rest.
    const auto chance=[this](const QString &of,uint salt){return double(qHash(of,m_day.seed*31u+salt)%1000u)/1000.;};
    QVector<QPair<double,int>> order;QHash<QString,int> example;
    for(int i=0;i<facts.size();++i) {
        const auto &f=facts[i];if(f.depth>depth)continue;
        double w=std::pow(std::max(.1,f.weight),.75)*(.88+.24*chance(f.key+f.person,7u));
        if(depth>=2 && f.depth==2)w*=1.5;else if(depth>=2 && f.depth==1)w*=1.2; // the mode for lovers of numbers
        if(const int back=told.lastIndexOf(f.key+":"+f.person);back>=0)w*=.25;
        if(!f.person.isEmpty() && spared.contains(f.person))w*=.45; // already on another card
        const auto known=example.constFind(f.key);if(known==example.cend()){example.insert(f.key,order.size());order.append({w,i});}else if(w>order[*known].first)order[*known]={w,i};
    }
    for(auto &o:order) {
        const auto &key=facts[o.second].key;o.first*=.64+.72*chance(key,91u);
        for(int back=told.size()-1;back>=0;--back)if(told[back].section(':',0,0)==key){o.first*=told.size()-back<=20?.4:told.size()-back<=60?.65:.85;break;}
    }
    std::stable_sort(order.begin(),order.end(),[](const auto &a,const auto &b){return a.first>b.first;});
    QVector<Fact> out;QSet<QString> families,people;
    for(const auto &o:order) {
        const auto &f=facts[o.second];if(out.size()>=count)break;
        if(families.contains(f.family) || (!f.person.isEmpty() && people.contains(f.person)))continue;
        out.append(f);families.insert(f.family);if(!f.person.isEmpty())people.insert(f.person);
    }
    return out;
}

QVector<Fact> Analyst::seen(const Event &now,bool final) const
{
    QVector<Fact> out;
    const auto add=[&out](const char *key,const char *family,const QString &person,double weight,int depth,const QString &title,const QString &text,const QString &figure={},const QString &unit={}) {
        out.append({key,family,person,weight,depth,title,text,figure,unit});};
    const auto &scores=now.scores;if(scores.size()<3)return out;
    finish(now,final,out);
    const auto &first=scores[0];const int rounds=first.after.size();const double margin=first.points-scores[1].points;
    const bool contest=now.kind==Event::Contest;
    // How far apart they are.
    if(!final) {
        int close=0;for(const auto &s:scores)if(s.place>1 && first.points-s.points<=6)++close; // further away it is not a fight any more
        if(margin<=1.5 && margin>.05)add("now-close","margin",first.id,7,0,tr("Na szczycie ciasno"),tr("Prowadzi %1, drugie miejsce: %2. Różnica to tylko %3.").arg(first.name,scores[1].name,points(margin)),number(margin,1),tr("pkt przewagi"));
        else if(margin>=8)add("now-clear","margin",first.id,6.6,0,tr("Duża przewaga"),tr("%1 ma już %2 przewagi. W przeliczeniu na odległość to około %3.").arg(first.name,points(margin),metres(std::round(margin/std::max(.5,m_day.metrePoints)*2)/2)),number(margin,1),tr("pkt przewagi"));
        if(close>=3 && close<=8)add("now-many","margin",{},5.8,0,tr("Sprawa otwarta"),tr("Nie dalej niż 6 pkt od prowadzenia: jeszcze %1.").arg(now.team?QString::number(close)+" "+counted(close,tr("drużyna|drużyny|drużyn")):persons(close)),QString::number(close),now.team?counted(close,tr("drużyna w zasięgu liderów|drużyny w zasięgu liderów|drużyn w zasięgu liderów")):counted(close,tr("osoba w zasięgu lidera|osoby w zasięgu lidera|osób w zasięgu lidera")));
        if(m_contests.size()>=5 && rounds==1){int kept=0,of=0;for(int i:m_contests){const auto &e=m_day.past[i];if(!e.scores.isEmpty() && e.scores.first().after.size()>1){++of;if(e.scores.first().after.first()==1)++kept;}}if(of>=5)add("now-keeps","round",first.id,5,1,tr("Czy to się utrzyma?"),tr("Lider po pierwszej serii wygrywa w tym sezonie %1 z %2 konkursów.").arg(kept).arg(of),QString::number(qRound(100.*kept/of))+"%",tr("obronionych prowadzeń"));}
    } else if(contest) {
        if(margin<=1 && margin>.05)add("end-close","margin",first.id,8,0,tr("O włos"),tr("%1 wygrywa z przewagą %2. Drugie miejsce: %3.").arg(first.name,points(margin),scores[1].name),number(margin,1),tr("pkt przewagi"));
        else if(margin>=15)add("end-clear","margin",first.id,7,0,tr("Bez dyskusji"),tr("%1 wygrywa z przewagą %2.").arg(first.name,points(margin)),number(margin,1),tr("pkt przewagi"));
        if(!now.team && !m_contests.isEmpty()) {
            double least=1e9,most=0;for(int i:m_contests){const auto &e=m_day.past[i];if(e.scores.size()>1){const double m=e.scores[0].points-e.scores[1].points;least=std::min(least,m);most=std::max(most,m);}}
            if(m_contests.size()>=4 && margin<least)add("end-closest","margin",first.id,9,0,tr("Najciaśniej w sezonie"),tr("Tak małej przewagi zwycięzcy jeszcze w tym sezonie nie było: %1.").arg(points(margin)),number(margin,1),tr("pkt, najmniej w sezonie"));
            if(m_contests.size()>=4 && margin>most)add("end-widest","margin",first.id,8.4,0,tr("Największa przewaga sezonu"),tr("%1 wygrywa o %2, najwyżej w tym sezonie.").arg(first.name,points(margin)),number(margin,1),tr("pkt, najwięcej w sezonie"));
            const auto &c=career(first.id);
            if(c.wins==0)add("end-first-win","first",first.id,10,0,tr("Pierwsze zwycięstwo"),c.podiums?tr("%1 wygrywa konkurs po raz pierwszy. Wcześniej: %2.").arg(first.name,podiums(c.podiums)):tr("%1 wygrywa konkurs po raz pierwszy, i to bez żadnego wcześniejszego podium.").arg(first.name),"1.",tr("wygrana w karierze"));
            else {
                int since=0;while(since<c.all.size() && c.all[c.all.size()-1-since].score->place!=1)++since;
                if(since==0){int run=1;while(run<=c.all.size() && c.all[c.all.size()-run].score->place==1)++run;add("end-streak","first",first.id,8+run*.5,0,tr("Seria trwa"),tr("%1 wygrywa %2 z rzędu.").arg(first.name,contests(run)),QString::number(run),counted(run,tr("wygrana z rzędu|wygrane z rzędu|wygranych z rzędu")));}
                else if(since>=10)add("end-return","first",first.id,8.4,0,tr("Powrót na szczyt"),tr("%1 wygrywa po %2 konkursach przerwy.").arg(first.name).arg(since),QString::number(since),counted(since,tr("konkurs czekania|konkursy czekania|konkursów czekania")));
                else add("end-count","first",first.id,5.6,0,tr("Kolejne zwycięstwo"),c.seasonWins==c.wins?tr("%1 ma teraz %2, wszystkie w tym sezonie.").arg(first.name,wins(c.wins+1)):tr("%1 ma teraz %2, z czego %3 w tym sezonie.").arg(first.name,wins(c.wins+1)).arg(c.seasonWins+1),QString::number(c.wins+1),counted(c.wins+1,tr("zwycięstwo w sumie|zwycięstwa w sumie|zwycięstw w sumie")));
            }
        }
    }
    if(!now.team) {
        const double line=rounds>1?30:0;Q_UNUSED(line);
        double longest=0,sumFirst=0,sumLast=0;const Score *farthest=nullptr,*stylish=nullptr,*fell=nullptr;int over=0,countFirst=0,countLast=0,falls=0,outs=0;double bestStyle=0;const Score *poor=nullptr,*helped=nullptr;double wind=-1e9,gift=1e9;
        for(const auto &s:scores) {
            for(int i=0;i<s.leaps.size();++i) {
                const auto &l=s.leaps[i];if(!l.valid){++outs;continue;}
                if(l.distance>longest){longest=l.distance;farthest=&s;}if(now.hs>0 && l.distance>=now.hs)++over;
                if(i==0){sumFirst+=l.distance;++countFirst;}if(i==rounds-1 && rounds>1){sumLast+=l.distance;++countLast;}
                if(i==rounds-1){if(l.style>bestStyle){bestStyle=l.style;stylish=&s;}if(l.fell){++falls;fell=&s;}}
            }
            if(s.place>0 && s.place<=15 && !s.leaps.isEmpty() && s.leaps.last().valid){const double w=s.leaps.last().windPoints;if(w>wind){wind=w;poor=&s;}if(w<gift){gift=w;helped=&s;}}
        }
        if(farthest)add("now-far","distance",farthest->id,longest>=now.hs?6.6:4.8,0,tr("Najdalej"),farthest==&first?tr("%1 skacze najdalej ze wszystkich: %2.").arg(farthest->name,metres(longest)):tr("Najdalej skacze %1: %2. Daje to %3. miejsce.").arg(farthest->name,metres(longest)).arg(farthest->place),number(longest,1)+" m",tr("najdłuższy skok"));
        if(over>=3)add("now-over","distance",{},5.2,1,tr("Skocznia robi się krótka"),tr("Skoki do rozmiaru skoczni (%1) lub dalej: %2.").arg(metres(now.hs)).arg(over),QString::number(over),counted(over,tr("skok do HS lub dalej|skoki do HS lub dalej|skoków do HS lub dalej")));
        if(m_day.record>0 && longest>m_day.record+.05 && farthest)add("now-record","distance",farthest->id,11,0,tr("Rekord skoczni"),tr("%1 poprawia rekord: %2, poprzedni wynosił %3.").arg(farthest->name,metres(longest),metres(m_day.record)),number(longest,1)+" m",tr("nowy rekord skoczni"));
        if(stylish && bestStyle>=55)add("now-style","style",stylish->id,bestStyle>=58?6.4:4,1,tr("Najładniejszy skok serii"),tr("Najwyższe noty dostaje %1: %2 za styl.").arg(stylish->name,points(bestStyle)),number(bestStyle,1),tr("pkt za styl"));
        if(countLast>=5 && countFirst>=5)if(const double step=std::abs(sumLast/countLast-sumFirst/countFirst);step>=1.5)add("now-rounds","distance",{},2.8+std::min(3.,step*.35),2,sumLast/countLast>sumFirst/countFirst?tr("W ostatniej serii dalej"):tr("W ostatniej serii krócej"),tr("Średnia odległość: %1 w pierwszej serii, %2 w ostatniej.").arg(metres(sumFirst/countFirst),metres(sumLast/countLast)),(sumLast/countLast>=sumFirst/countFirst?"+":"−")+number(std::abs(sumLast/countLast-sumFirst/countFirst),1)+" m",tr("różnicy średnich"));
        if(poor && helped && wind-gift>=5)add("now-wind","wind",poor->id,5.8,1,tr("Wiatr nie był dla wszystkich taki sam"),tr("%1 dostaje za wiatr %2, a %3 %4. Różnica to %5.").arg(poor->name,(wind>0?"+":"")+points(wind),helped->name,(gift>0?"+":"")+points(gift),points(wind-gift)),number(wind-gift,1),tr("pkt różnicy za wiatr"));
        if(falls)add("now-fall","trouble",fell?fell->id:QString(),5.4,0,tr("Trudne lądowania"),falls==1 && fell?tr("Jeden upadek w tej serii: %1, %2. miejsce.").arg(fell->name).arg(fell->place):tr("Upadki w tej serii: %1.").arg(falls),QString::number(falls),counted(falls,tr("upadek|upadki|upadków")));
        // Somebody who jumps shorter and still wins.
        if(scores[0].leaps.size()==scores[1].leaps.size()){double a=0,b=0;for(const auto &l:scores[0].leaps)a+=l.distance;for(const auto &l:scores[1].leaps)b+=l.distance;if(b-a>=2)add("now-shorter","distance",first.id,6.2,1,final?tr("Krócej, a wygrywa"):tr("Krócej, a prowadzi"),tr("%1 skacze łącznie o %2 krócej niż %3. O wyniku decydują noty, wiatr i belka.").arg(first.name,metres(b-a),scores[1].name),"−"+number(b-a,1)+" m",tr("łącznie krócej"));}
        // A country together near the top.
        QHash<QString,int> ten,five;for(const auto &s:scores)if(s.place>0 && s.place<=10){++ten[s.country];if(s.place<=3)++five[s.country];}
        for(auto it=five.cbegin();it!=five.cend();++it)if(it.value()>=2)add("now-nation-podium","nations",it.key(),it.value()==3?10:6.6,0,it.value()==3?tr("Całe podium dla jednego kraju"):tr("Dwa miejsca na podium"),tr("%1: w pierwszej trójce %2.").arg(m_day.country(it.key()),athletes(it.value())),QString::number(it.value()),counted(it.value(),tr("skoczek w pierwszej trójce|skoczków w pierwszej trójce|skoczków w pierwszej trójce")));
        for(auto it=ten.cbegin();it!=ten.cend();++it)if(it.value()>=4)add("now-nation-ten","nations",it.key(),5.6+it.value()*.2,0,tr("Siła drużyny"),tr("%1: w pierwszej dziesiątce %2.").arg(m_day.country(it.key()),athletes(it.value())),QString::number(it.value()),counted(it.value(),tr("skoczek w pierwszej dziesiątce|skoczków w pierwszej dziesiątce|skoczków w pierwszej dziesiątce")));
        if(contest && final)for(const auto &s:scores) {
            const auto &c=career(s.id);if(s.place<1)continue;
            if(s.place<=3 && s.place>1 && c.podiums==0 && m_every.size()>=3)add("end-first-podium","first",s.id,8.2,0,tr("Pierwszy raz na podium"),tr("%1 kończy na %2. miejscu. Wcześniej najlepszy wynik: %3.").arg(s.name).arg(s.place).arg(c.best?tr("%1. miejsce").arg(c.best):tr("brak")),QString::number(s.place)+".",tr("miejsce, pierwsze podium"));
            int without=0;while(without<c.all.size() && !paid(c.all[c.all.size()-1-without].score->place))++without;
            if(paid(s.place) && without>=3 && c.podiums>0)add("end-drought-over","drought",s.id,7.4+without*.2,0,tr("Zła passa przełamana"),tr("%1 zdobywa punkty pierwszy raz od %2 konkursów: %3. miejsce.").arg(s.name).arg(without+1).arg(s.place),QString::number(s.place)+".",tr("miejsce i koniec złej passy"));
            if(!paid(s.place) && without>=4 && c.podiums>0)add("end-drought","drought",s.id,5,1,tr("Przełamania nie ma"),tr("%1 nadal bez punktów. Licznik pokazuje już %2.").arg(s.name,contests(without+1)),QString::number(without+1),counted(without+1,tr("konkurs bez punktów|konkursy bez punktów|konkursów bez punktów")));
            if(s.place<=15 && c.all.size()>=8 && c.best>s.place && c.podiums==0 && s.place>3)add("end-life-best","person",s.id,6-s.place*.1,0,tr("Najlepszy wynik"),tr("To najlepszy wynik w karierze: %1, %2. miejsce. Dotychczas najwyżej %3.").arg(s.name).arg(s.place).arg(c.best),QString::number(s.place)+".",tr("najlepsze miejsce w karierze"));
            if(s.after.size()>1 && s.after.first()>=15 && s.place<=8)add("end-from-far","round",s.id,7.6,0,tr("Z daleka do czołówki"),tr("Po pierwszej serii %2. miejsce, na końcu %3. Taki marsz w górę ma za sobą %1.").arg(s.name).arg(s.after.first()).arg(s.place),"↑ "+QString::number(s.after.first()-s.place),counted(s.after.first()-s.place,tr("miejsce od pierwszej serii|miejsca od pierwszej serii|miejsc od pierwszej serii")));
        }
        if(contest && final && rounds>1) {
            const Score *round=nullptr;double best=-1e9;for(const auto &s:scores)if(s.leaps.size()==rounds && s.leaps.last().valid && s.leaps.last().points>best){best=s.leaps.last().points;round=&s;}
            if(round && round->place>3)add("end-best-round","round",round->id,6,1,tr("Najlepszy skok na pocieszenie"),tr("Ostatnią serię wygrywa %1, ale w całym konkursie to %2. miejsce.").arg(round->name).arg(round->place),number(best,1),tr("pkt w ostatniej serii"));
            if(first.after.first()>1)add("end-comeback-win","round",first.id,7.2,0,tr("Zwycięstwo z ataku"),tr("%1 po pierwszej serii jest na %2. miejscu. Drugi skok wystarcza do wygranej.").arg(first.name).arg(first.after.first()),QString("%1. → 1.").arg(first.after.first()),tr("od pierwszej serii"));
            for(const auto &s:scores)if(s.after.first()==1 && s.place>1)add("end-lost-lead","round",s.id,6.6+std::min(10,s.place)*.15,0,tr("Prowadzenie stracone"),tr("%1 prowadzi po pierwszej serii i kończy na %2. miejscu.").arg(s.name).arg(s.place),QString("1. → %1.").arg(s.place),tr("po ostatniej serii"));
            if(now.advance>0)for(const auto &s:scores)if(s.after.first()>=now.advance-1 && s.place>0 && s.place<=12)add("end-last-in","round",s.id,7,0,tr("Rzutem na taśmę"),tr("%1 ledwo wchodzi do drugiej serii (%2. miejsce), a kończy na %3.").arg(s.name).arg(s.after.first()).arg(s.place),QString("%1. → %2.").arg(s.after.first()).arg(s.place),tr("od pierwszej serii"));
        }
    } else if(now.members.size()>=4) {
        QVector<Score> members=now.members;std::stable_sort(members.begin(),members.end(),[&](const Score &a,const Score &b){return strength(now,a)>strength(now,b);});
        const auto &m=members.first();add("team-best","person",m.id,7.4,0,tr("Najlepsze skoki dnia"),tr("Gdyby liczyć osobno, wygrywa %1 (%2).").arg(m.name,m_day.country(m.country)),m.country,tr("drużyna najlepszego skoczka"));
        for(const auto &s:scores){int best=0;for(int i=0;i<std::min(5,int(members.size()));++i)best+=members[i].country==s.id;if(best>=2 && s.place>2)add("team-not-enough","nations",s.id,5.8,1,tr("Dwa dobre wyniki to za mało"),tr("%1 ma co najmniej dwa z pięciu najlepszych wyników indywidualnych, a zajmuje %2. miejsce.").arg(s.name).arg(s.place),QString::number(s.place)+".",tr("miejsce drużyny"));}
    }
    if(!final || !contest || m_forecast.isEmpty())return out;
    // What was expected and what happened.
    const auto &favourite=m_forecast.runners().first();const auto *own=now.of(favourite.id);const int winner=m_forecast.find(first.id);
    if(own && own->place>0 && own->id!=first.id && own->place>5)add("end-favourite","forecast",own->id,6.8,0,tr("Dzień nie dla faworyta"),tr("Najniższy kurs przed konkursem, a na mecie %2. miejsce: %1.").arg(own->name).arg(own->place),QString::number(own->place)+".",tr("miejsce faworyta"));
    if(winner>7)add("end-surprise","forecast",first.id,9,0,tr("Niespodzianka dnia"),(now.team?tr("Kurs na wygraną przed konkursem: %2. Mało kto stawiał na ten kraj: %1."):tr("Kurs na wygraną przed konkursem: %2. Mało kto stawiał na to nazwisko: %1.")).arg(first.name,Forecast::written(Forecast::odds(m_forecast.win(winner)))),Forecast::written(Forecast::odds(m_forecast.win(winner))),tr("kurs na zwycięstwo"));
    return out;
}

QString Analyst::air(const Air &air)
{
    if(!air.known)return tr("Wiatr jest dziś nieznany");
    const double head=air.head,strong=std::abs(head);
    if(strong<.25 && air.strength<.5 && air.swing<.5)return tr("Prawie bezwietrznie");
    const QString size=strong<.8?tr("Lekki"):strong<1.8?tr("Wyraźny"):strong<3?tr("Mocny"):tr("Bardzo mocny");
    QString text=strong<.25?tr("Wiatr głównie z boku"):head>0?tr("%1 wiatr pod narty").arg(size):tr("%1 wiatr w plecy").arg(size);
    if(air.swing>=1.1)text+=tr(", bardzo zmienny");else if(air.swing>=.6)text+=tr(", zmienny");else if(strong>=.25)text+=tr(", równy");
    return text;
}

QString Analyst::airAdvice(const Air &air)
{
    if(!air.known)return {};
    if(air.swing>=1.1)return tr("Kolejne osoby mogą trafić na zupełnie inne warunki. Liczą się szczęście i przelicznik.");
    if(air.table*air.landing<0 && std::abs(air.table-air.landing)>=.8)return air.table>0?tr("Nad progiem pomaga, niżej dociska do zeskoku. Odległości będą krótsze, niż zapowiada wybicie."):tr("Nad progiem dociska, niżej pomaga. Kto przetrwa początek lotu, odleci daleko.");
    if(air.head>=1.8)return tr("Taki wiatr niesie daleko. Jury może obniżać belkę, a przelicznik odejmie sporo punktów.");
    if(air.head>=.5)return tr("Wiatr pomaga dłużej utrzymać się w powietrzu. Przelicznik odejmuje za to punkty.");
    if(air.head<=-1.5)return tr("Trudne warunki: wiatr dociska do zeskoku. Dalekie skoki będą rzadkie, przelicznik dodaje punkty.");
    if(air.head<=-.4)return tr("Wiatr skraca skoki. Najwięcej zyskują ci, którzy mocno się wybijają.");
    if(std::abs(air.cross)>=1.2)return tr("Boczny wiatr utrudnia prowadzenie nart, ale przelicznik go nie widzi.");
    return tr("Warunki równe dla wszystkich. Decydują same skoki.");
}

}
