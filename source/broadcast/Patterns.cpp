#include "Analyst.h"
#include <algorithm>
#include <cmath>

// The second book of patterns: more questions that an analyst may ask the same results. The first one is
// in Analyst.cpp. Every pattern keeps quiet when there are too few results to say anything honest.
namespace Broadcast {

namespace {
struct Put {
    QVector<Fact> &out;
    void operator()(const char *key,const char *family,const QString &person,double weight,int depth,const QString &title,const QString &text,const QString &figure={},const QString &unit={}) const {
        out.append({key,family,person,weight,depth,title,text,figure,unit});}
};
// Somebody who stands out from the rest; two equal ones are no story.
struct Top {
    QString id;double value=-1e9;int count=0,event=-1;bool alone=true;
    void offer(const QString &who,double v,int n=0,int where=-1){if(v>value+1e-9){id=who;value=v;count=n;event=where;alone=true;}else if(std::abs(v-value)<1e-9 && who!=id)alone=false;}
};
QString whole(double v) {return QString::number(qRound(v));}
QString arrow(const QVector<int> &places) {QStringList out;for(int p:places)out.append(p>0?QString::number(p):QString::fromUtf8("–"));return out.join(QString::fromUtf8(" → "));}
}

// Single athletes: habits, streaks of another kind, coincidences.
void Analyst::careers(QVector<Fact> &out) const
{
    const Put add{out};const auto &past=m_day.past;const auto &today=m_day.today;
    const Table *main=m_day.tables.isEmpty() || m_day.tables.first().teams?nullptr:&m_day.tables.first();
    const auto finalist=[&](const Start &x){return past[x.event].rounds>1 && x.score->leaps.size()>=past[x.event].rounds;};
    QHash<int,int> finals;for(int i:m_contests)for(const auto &s:past[i].scores)if(past[i].rounds>1 && s.leaps.size()>=past[i].rounds)++finals[i];
    Top tens,podium,metresFlown,overK,fallen,climb,drop,rounds,complete,narrow,widest,jump,gate,floor,hot;QStringList always;
    for(const auto &s:m_day.starters) {
        const auto &c=career(s.id);const auto &all=c.all;const auto &now=c.season;const int n=all.size(),m=now.size();if(!n)continue;
        const auto *row=main?main->of(s.id):nullptr;const double fame=std::min(3.,c.podiums*.5)+(row && row->place>0 && row->place<=10?1.5:row && row->place>0 && row->place<=30?.5:0);
        const auto place=[&](int back){return back<n?all[n-1-back].score->place:0;};
        // After a victory.
        if(place(0)==1) {
            double sum=0;int times=0;for(int i=0;i+1<n;++i)if(all[i].score->place==1 && all[i+1].score->place>0){sum+=all[i+1].score->place;++times;}
            if(times>=3)add("after-win","streak",s.id,6.2,1,tr("Co po wygranej?"),tr("Po zwycięstwie %1 kończy następny konkurs przeciętnie na miejscu %2.").arg(s.name,number(sum/times,1)),number(sum/times,1),tr("średnie miejsce po wygranej"));
            const int last=all.last().event;if(!m_contests.isEmpty() && last==m_contests.last() && past[last].sameHill(today))add("day-after","streak",s.id,7.6,0,tr("Dwa razy z rzędu?"),pick({tr("Poprzedni konkurs na tej skoczni wygrywa %1. Dziś druga próba w tym samym miejscu.").arg(s.name),tr("%1 wie, jak tu wygrać: poprzedni konkurs na tej skoczni był najlepszym dowodem.").arg(s.name)},s.id),"1.",tr("miejsce w poprzednim konkursie"));
        }
        // This season against the earlier ones.
        if(m>=6 && n-m>=10) {
            double before=0,fresh=0;int a=0,b=0;for(const auto &x:all)if(x.score->place>0){if(past[x.event].season==today.season){fresh+=x.score->place;++b;}else{before+=x.score->place;++a;}}
            if(a>=8 && b>=5) {
                before/=a;fresh/=b;
                if(before-fresh>=8 && fresh<=20)add("season-of-life","trend",s.id,6+std::min(3.,(before-fresh)*.1),0,tr("Sezon życia"),tr("%1 zajmuje w tym sezonie średnio %2. miejsce. W poprzednich było to %3.").arg(s.name).arg(qRound(fresh)).arg(qRound(before)),QString::fromUtf8("↑ ")+whole(before-fresh),counted(qRound(before-fresh),tr("miejsce lepiej niż dawniej|miejsca lepiej niż dawniej|miejsc lepiej niż dawniej")));
                if(fresh-before>=9 && before<=15)add("season-hard","trend",s.id,5.4,1,tr("Trudniejszy sezon"),tr("%1: dawniej średnio %2. miejsce, w tym sezonie %3. Wynik w dziesiątce byłby dziś dobrym znakiem.").arg(s.name).arg(qRound(before)).arg(qRound(fresh)),QString::fromUtf8("↓ ")+whole(fresh-before),counted(qRound(fresh-before),tr("miejsce gorzej niż dawniej|miejsca gorzej niż dawniej|miejsc gorzej niż dawniej")));
            }
        }
        int ten=0,three=0,second=0,edge=0,short_=0,final=0,worst=0,fell=0,out_=0,lost=0,won=0,full=0,tight=0,jumps=0;double flown=0,reach=0,gates=0;
        for(const auto &x:now) {
            const auto &r=*x.score;const auto &e=past[x.event];
            if(r.place>0 && r.place<=10)++ten;if(r.place>0 && r.place<=3)++three;if(r.place==2)++second;if(r.place==11 || r.place==12)++edge;
            if(finals.value(x.event) && r.place==finals.value(x.event)+1)++short_;
            final+=finalist(x);worst=std::max(worst,r.place>0?r.place:99);out_+=r.out;if(r.after.size()>1 && r.after.first()==1 && r.place>1)++lost;
            int own=0;for(const auto &l:r.leaps){fell+=l.fell;if(!l.valid)continue;own+=l.place==1;flown+=l.distance;if(e.k>0)reach+=l.distance/e.k;gates+=l.gatePoints;++jumps;jump.offer(s.id,l.points,qRound(l.distance*10),x.event);}
            won+=own;if(r.place==1 && e.rounds>1 && own==e.rounds)++full;
            if(r.place==1 && e.scores.size()>1){const double margin=r.points-e.scores[1].points;if(margin<2)++tight;widest.offer(s.id,margin,0,x.event);}
            if(r.after.size()>1 && r.place>0){climb.offer(s.id,r.gained(),r.after[r.after.size()-2],x.event);drop.offer(s.id,-r.gained(),r.after[r.after.size()-2],x.event);}
        }
        if(m){tens.offer(s.id,ten);podium.offer(s.id,three);metresFlown.offer(s.id,flown,jumps);rounds.offer(s.id,won,c.seasonWins);complete.offer(s.id,full);narrow.offer(s.id,tight);fallen.offer(s.id,fell);}
        if(jumps>=8){overK.offer(s.id,reach/jumps,jumps);gate.offer(s.id,gates/jumps,jumps);}
        if(m>=6)floor.offer(s.id,-worst,m);
        if(m>=8 && final==m)always.append(s.name);
        if(m>=3){double sum=0;bool every=true;for(int i=0;i<3;++i){const int p=now[m-1-i].score->place;every=every && p>0;sum+=p;}if(every)hot.offer(s.id,-sum/3,3);}
        if(second>=3 && second>c.seasonWins)add("always-second","profile",s.id,5.6+second*.2,0,tr("Ciągle drugie miejsce"),tr("%1 kończy w tym sezonie na drugim miejscu już %2. Wygrane: %3.").arg(s.name,times(second)).arg(c.seasonWins),QString::number(second),counted(second,tr("drugie miejsce w sezonie|drugie miejsca w sezonie|drugich miejsc w sezonie")));
        if(edge>=3)add("behind-ten","profile",s.id,4.6+fame*.2,2,tr("Tuż za dziesiątką"),tr("%1 zajmuje 11. lub 12. miejsce w tym sezonie już %2. Do dziesiątki brakuje drobiazgu.").arg(s.name,times(edge)),QString::number(edge),counted(edge,tr("wynik tuż za dziesiątką|wyniki tuż za dziesiątką|wyników tuż za dziesiątką")));
        if(short_>=2)add("one-place-short","drought",s.id,4.9,1,tr("O jedno miejsce za mało"),tr("%1 już %2 w tym sezonie kończy pierwszą serię o jedno miejsce za nisko.").arg(s.name,times(short_)),QString::number(short_),counted(short_,tr("raz tuż pod kreską|razy tuż pod kreską|razy tuż pod kreską")));
        if(m>=7 && final==0)add("never-final","drought",s.id,3.9,1,tr("Druga seria wciąż czeka"),tr("%1 ma w tym sezonie %2, ale jeszcze ani jednej drugiej serii.").arg(s.name,contests(m)),"0",tr("drugich serii w sezonie"));
        if(c.tens==0 && c.best>=11 && c.best<=14 && n>=10)add("ten-waiting","first",s.id,4.4+(15-c.best)*.2,1,tr("Dziesiątka na horyzoncie"),tr("%1 czeka na debiut w pierwszej dziesiątce konkursu. Najlepszy wynik do tej pory: %2. miejsce.").arg(s.name).arg(c.best),QString::number(c.best)+".",tr("najlepsze miejsce"));
        if(n>=5 && (!c.best || !paid(c.best)))add("first-points","first",s.id,4+std::min(1.5,n*.05),1,tr("Polowanie na pierwsze punkty"),tr("%1 ma za sobą %2 i wciąż czeka na pierwsze punkty.").arg(s.name,contests(n)),QString::number(n),counted(n,tr("start bez punktów|starty bez punktów|startów bez punktów")));
        if(n>=7 && !(place(0)>0 && place(0)<=10)){int run=0;while(run+1<n && place(run+1)>0 && place(run+1)<=10)++run;if(run>=6)add("streak-cut","streak",s.id,5.6+run*.1,0,tr("Piękna seria przerwana"),(place(0)>0?tr("Po %2 konkursach z rzędu w dziesiątce przyszło %3. miejsce. %1 zaczyna liczyć od nowa.").arg(s.name).arg(run).arg(place(0)):tr("Po %2 konkursach z rzędu w dziesiątce ostatni kończy się bez miejsca w wynikach. %1 zaczyna liczyć od nowa.").arg(s.name).arg(run)),QString::number(run),counted(run,tr("dziesiątka z rzędu do tamtego dnia|dziesiątki z rzędu do tamtego dnia|dziesiątek z rzędu do tamtego dnia")));}
        if(row && row->place>0 && row->place<=5 && m>=5 && place(0)==worst && place(0)>15 && place(0)<99)add("slip","trend",s.id,6.4,0,tr("Wypadek przy pracy?"),tr("Ostatnie %2. miejsce to najgorszy wynik tego sezonu. %1 jest jednak w klasyfikacji na %3. pozycji.").arg(s.name).arg(place(0)).arg(row->place),QString::number(place(0))+".",tr("najgorsze miejsce w sezonie"));
        if(n>=8 && place(0)>0 && place(0)<=20 && place(0)==c.best){bool only=true;for(int i=1;i<n;++i)only=only && place(i)!=c.best;if(only)add("after-best","trend",s.id,6.1-place(0)*.05,0,tr("Po wyniku życia"),tr("%1 przyjeżdża prosto z najlepszego wyniku w karierze: to %2. miejsce w ostatnim konkursie.").arg(s.name).arg(place(0)),QString::number(place(0))+".",tr("najlepsze miejsce w karierze"));}
        // Stairs, plateaus.
        if(m>=4) {
            int up=0,down=0,same=0;while(up+1<m && place(up)>0 && place(up+1)>place(up))++up;while(down+1<m && place(down+1)>0 && place(down)>place(down+1))++down;while(same+1<m && place(0)>1 && place(same+1)==place(0))++same;
            const auto steps=[&](int k){QVector<int> list;for(int i=std::min(k,4);i>=0;--i)list.append(place(i));return arrow(list);};
            if(up>=3 && place(0)<=25)add("stairs-up","trend",s.id,6+up*.4,0,tr("Po schodach w górę"),tr("Każdy konkurs lepszy od poprzedniego: %1, %2.").arg(s.name,steps(up)),QString::number(up),counted(up,tr("lepszy wynik z rzędu|lepsze wyniki z rzędu|lepszych wyników z rzędu")));
            if(down>=3 && place(down)<=12)add("stairs-down","trend",s.id,5.2+down*.3,1,tr("Po schodach w dół"),tr("Każdy konkurs trochę gorszy od poprzedniego: %1, %2. Pora to zatrzymać.").arg(s.name,steps(down)),QString::number(down),counted(down,tr("gorszy wynik z rzędu|gorsze wyniki z rzędu|gorszych wyników z rzędu")));
            if(same>=2 && place(0)<=30)add("same-place","profile",s.id,5.8,1,tr("Zaczarowane miejsce"),tr("%1 od %2 konkursów kończy dokładnie na tym samym, %3. miejscu.").arg(s.name).arg(same+1).arg(place(0)),QString::number(place(0))+".",tr("miejsce, ciągle to samo"));
        }
        // Where it began.
        if(c.wins>=2)for(const auto &x:all)if(x.score->place==1){if(past[x.event].sameHill(today))add("first-win-here","hill",s.id,6.6,0,tr("Tu wszystko się zaczęło"),tr("Pierwsze zwycięstwo w karierze właśnie na tej skoczni. %1 ma dziś na koncie %2.").arg(s.name,wins(c.wins)),QString::number(c.wins),counted(c.wins,tr("zwycięstwo w karierze|zwycięstwa w karierze|zwycięstw w karierze")));break;}
        if(c.wins==0 && c.podiums>=2)for(const auto &x:all)if(x.score->place>0 && x.score->place<=3){if(past[x.event].sameHill(today))add("first-podium-here","hill",s.id,5.5,1,tr("Miejsce dobrych wspomnień"),tr("Na tej skoczni %1 ma za sobą pierwsze podium w karierze.").arg(s.name),QString::number(x.score->place)+".",tr("miejsce, pierwsze podium"));break;}
        if(out_>=2)add("no-result","trouble",s.id,4.2,1,tr("Pech z protokołu"),tr("%1 już %2 w tym sezonie kończy konkurs bez ważnego skoku.").arg(s.name,times(out_)),QString::number(out_),counted(out_,tr("konkurs bez ważnego skoku|konkursy bez ważnego skoku|konkursów bez ważnego skoku")));
        if(lost>=2 && c.seasonWins==0)add("lead-lost","round",s.id,6.3,0,tr("Prowadzenie, które ucieka"),tr("%1 prowadzi w tym sezonie po pierwszej serii już %2, ale żadnego z tych konkursów nie wygrywa.").arg(s.name,times(lost)),QString::number(lost),counted(lost,tr("stracone prowadzenie|stracone prowadzenia|straconych prowadzeń")));
        if(won>=2 && c.seasonWins==0)add("rounds-no-win","round",s.id,5.5,1,tr("Wygrywa serie, nie konkursy"),tr("%1 ma w tym sezonie najlepszy skok serii już %2, a mimo to ani jednej wygranej.").arg(s.name,times(won)),QString::number(won),counted(won,tr("wygrana seria|wygrane serie|wygranych serii")));
        // In front of the own crowd.
        if(today.country==s.country) {
            double home=0,away=0;int a=0,b=0,homeWins=0;for(const auto &x:all)if(x.score->place>0){if(past[x.event].country==s.country){home+=x.score->place;++a;homeWins+=x.score->place==1;}else{away+=x.score->place;++b;}}
            if(a>=3 && b>=6 && away/b-home/a>=5)add("home-better","nations",s.id,5.6,0,tr("U siebie najlepiej"),tr("%1 zajmuje przed własną publicznością średnio %2. miejsce, a poza krajem %3.").arg(s.name).arg(qRound(home/a)).arg(qRound(away/b)),whole(home/a)+".",tr("średnie miejsce u siebie"));
            if(a>=3 && b>=6 && home/a-away/b>=6 && away/b<=20)add("home-worse","nations",s.id,5.1,1,tr("Własne trybuny ciążą"),tr("%1 skacze w kraju gorzej niż za granicą: średnio %2. miejsce zamiast %3.").arg(s.name).arg(qRound(home/a)).arg(qRound(away/b)),whole(home/a)+".",tr("średnie miejsce u siebie"));
            if(c.wins>=3 && homeWins==0 && a>=2)add("home-win-waiting","first",s.id,6.7,0,tr("Brakuje tylko wygranej u siebie"),tr("%1 ma na koncie %2, ale żadnego we własnym kraju.").arg(s.name,wins(c.wins)),"0",tr("wygranych we własnym kraju"));
        }
        // Age and dates.
        if(today.date.isValid() && s.birthDate.isValid()) {
            int age=today.date.year()-s.birthDate.year();if(QDate(today.date.year(),s.birthDate.month(),std::min(s.birthDate.day(),28))>today.date)--age;
            int seasonBest=0;for(const auto &x:now)if(x.score->place>0 && (!seasonBest || x.score->place<seasonBest))seasonBest=x.score->place;
            if(age<20 && age>12 && seasonBest>0 && seasonBest<=15)add("teenager","person",s.id,5.7,0,tr("Młodość w czołówce"),tr("%1 ma dopiero %2 i już %3. miejsce w konkursie na koncie.").arg(s.name,years(age)).arg(seasonBest),QString::number(age),tr("wiek w latach"));
            if(age>=35 && seasonBest>0 && seasonBest<=10)add("veteran","person",s.id,5.5,0,tr("Wiek to tylko liczba"),tr("%1 ma %2 i w tym sezonie nadal kończy konkursy w dziesiątce. Najlepiej: %3. miejsce.").arg(s.name,years(age)).arg(seasonBest),QString::number(age),tr("wiek w latach"));
            const QDate next(today.date.year(),s.birthDate.month(),std::min(s.birthDate.day(),28));const int wait=int(today.date.daysTo(next));
            if(wait>=1 && wait<=4 && s.birthDate.day()<=28 && fame>=.5)add("birthday-soon","person",s.id,4.9,0,tr("Urodziny tuż-tuż"),tr("%1 za chwilę kończy %2. Dobry wynik byłby prezentem przed czasem.").arg(s.name,years(today.date.year()-s.birthDate.year())),QString::number(wait),counted(wait,tr("dzień do urodzin|dni do urodzin|dni do urodzin")));
        }
        int leaps=0;for(const auto &x:all)leaps+=x.score->leaps.size();
        for(const int target:{100,200,300,400,500,750,1000})if(leaps<target && leaps+today.rounds>=target)add("milestone-leap","milestone",s.id,4.3+target*.002,2,tr("Okrągły skok"),tr("%1 może dziś oddać skok numer %2 w konkursach z tego zapisu.").arg(s.name).arg(target),QString::number(target)+".",tr("skok w konkursach"));
    }
    const int played=m_contests.size();if(played>=5) {
        if(tens.value>=5 && tens.alone)add("tens-king","profile",tens.id,5.2,1,tr("Dziesiątka to drugi dom"),tr("Najczęściej w pierwszej dziesiątce: %1. Tak kończy się %2 z %3 konkursów sezonu.").arg(name(tens.id),whole(tens.value)).arg(played),whole(tens.value),counted(qRound(tens.value),tr("miejsce w dziesiątce|miejsca w dziesiątce|miejsc w dziesiątce")));
        if(podium.value>=3 && podium.alone)add("podium-king","profile",podium.id,5.6,0,tr("Stały gość na podium"),tr("Nikt nie stoi w tym sezonie na podium częściej: %1, już %2.").arg(name(podium.id),times(qRound(podium.value))),whole(podium.value),counted(qRound(podium.value),tr("podium w sezonie|podia w sezonie|podiów w sezonie")));
        if(metresFlown.value>0)add("metres-flown","distance",metresFlown.id,3.9,2,tr("Najwięcej metrów w powietrzu"),tr("%1 ma w konkursach tego sezonu łącznie %2 m skoków. To najwięcej ze wszystkich.").arg(name(metresFlown.id),number(metresFlown.value)),number(metresFlown.value/1000,2)+" km",tr("łączna długość skoków"));
        if(overK.value>.98)add("over-k","distance",overK.id,4.5,2,tr("Średnio najdalej"),tr("%1 ląduje w tym sezonie średnio na %2% odległości punktu K. Nikt nie skacze równie daleko.").arg(name(overK.id),number(overK.value*100,1)),number(overK.value*100,1)+"%",tr("punktu K średnio"));
        if(fallen.value>=2 && fallen.alone)add("falls-most","trouble",fallen.id,4,1,tr("Lądowanie do poprawy"),tr("%1 ma w tym sezonie najwięcej upadków: %2.").arg(name(fallen.id),whole(fallen.value)),whole(fallen.value),counted(qRound(fallen.value),tr("upadek w konkursach|upadki w konkursach|upadków w konkursach")));
        if(climb.value>=12 && climb.event>=0)add("climb-season","round",climb.id,5.4,0,tr("Awans sezonu"),tr("%1 ma największy skok w górę w jednej serii: z %2. na %3. miejsce (%4).").arg(name(climb.id)).arg(climb.count).arg(climb.count-qRound(climb.value)).arg(hill(past[climb.event])),QString::fromUtf8("↑ ")+whole(climb.value),counted(qRound(climb.value),tr("miejsce w jednej serii|miejsca w jednej serii|miejsc w jednej serii")));
        if(drop.value>=12 && drop.event>=0 && drop.count<=8)add("drop-season","round",drop.id,4.9,1,tr("Spadek sezonu"),tr("Najboleśniejsza druga seria sezonu: %1, z %2. na %3. miejsce (%4).").arg(name(drop.id)).arg(drop.count).arg(drop.count+qRound(drop.value)).arg(hill(past[drop.event])),QString::fromUtf8("↓ ")+whole(drop.value),counted(qRound(drop.value),tr("miejsce w jednej serii|miejsca w jednej serii|miejsc w jednej serii")));
        if(rounds.value>=3 && rounds.alone)add("rounds-won","round",rounds.id,5,1,tr("Najlepsze pojedyncze skoki"),tr("%1 ma najwięcej wygranych serii w tym sezonie: %2.").arg(name(rounds.id),whole(rounds.value)),whole(rounds.value),counted(qRound(rounds.value),tr("wygrana seria|wygrane serie|wygranych serii")));
        if(complete.value>=2 && complete.alone)add("complete-wins","round",complete.id,5.8,1,tr("Zwycięstwo bez skazy"),tr("%1 już %2 w tym sezonie wygrywa konkurs z najlepszym skokiem w każdej serii.").arg(name(complete.id),times(qRound(complete.value))),whole(complete.value),counted(qRound(complete.value),tr("konkurs z kompletem wygranych serii|konkursy z kompletem wygranych serii|konkursów z kompletem wygranych serii")));
        if(narrow.value>=2 && narrow.alone)add("narrow-wins","margin",narrow.id,5.2,1,tr("Wygrywa o włos"),tr("%1 wygrywa w tym sezonie już %2 z przewagą mniejszą niż 2 pkt.").arg(name(narrow.id),times(qRound(narrow.value))),whole(narrow.value),counted(qRound(narrow.value),tr("wygrana o włos|wygrane o włos|wygranych o włos")));
        if(widest.value>=12 && widest.event>=0)add("widest-win","margin",widest.id,5,0,tr("Najwyraźniejsza wygrana sezonu"),tr("%1 wygrywa (%2) z przewagą %3. Większej w tym sezonie nie ma.").arg(name(widest.id),hill(past[widest.event]),points(widest.value)),number(widest.value,1),tr("pkt przewagi"));
        if(jump.event>=0 && jump.value>100)add("best-jump","person",jump.id,4.7,1,tr("Najlepiej oceniony skok sezonu"),tr("%1 dostaje za jeden skok %2: %3, %4.").arg(name(jump.id),points(jump.value),metres(jump.count/10.),hill(past[jump.event])),number(jump.value,1),tr("pkt za jeden skok"));
        if(gate.value>=1.5)add("low-gate","profile",gate.id,4.1,2,tr("Z niższej belki"),tr("%1 najwięcej zyskuje na przeliczniku za belkę: średnio %2 za skok.").arg(name(gate.id),points(gate.value)),"+"+number(gate.value,1),tr("pkt za belkę na skok"));
        if(-floor.value<=15 && floor.alone)add("never-lower","profile",floor.id,6,0,tr("Poniżej tego miejsca nie schodzi"),tr("Najsłabszy wynik w tym sezonie: %2. miejsce. Takim spokojem może się pochwalić tylko %1.").arg(name(floor.id),whole(-floor.value)),whole(-floor.value)+".",tr("najgorsze miejsce w sezonie"));
        if(!always.isEmpty() && always.size()<=6)add("always-final","profile",{},4.4,1,tr("Druga seria jak w banku"),tr("W każdym konkursie sezonu w drugiej serii: %1.").arg(always.join(", ")),QString::number(always.size()),counted(always.size(),tr("nazwisko bez wpadki|nazwiska bez wpadki|nazwisk bez wpadki")));
        if(hot.value>=-6 && hot.alone)add("hot-three","trend",hot.id,5.9,0,tr("Najgorętsze nazwisko tygodni"),tr("Najlepsza średnia miejsc z trzech ostatnich konkursów: %1 (%2).").arg(name(hot.id),number(-hot.value,1)),number(-hot.value,1),tr("średnie miejsce w trzech konkursach"));
        // Two who always finish next to each other.
        QHash<QString,int> together;for(int i:m_contests){const auto &e=past[i].scores;for(int k=0;k+1<e.size() && k<30;++k)if(e[k].place>0 && e[k+1].place>0 && m_day.starter(e[k].id) && m_day.starter(e[k+1].id)){QStringList both{e[k].id,e[k+1].id};both.sort();++together[both.join('|')];}}
        QString pair;for(auto it=together.cbegin();it!=together.cend();++it)if(pair.isEmpty() || it.value()>together[pair] || (it.value()==together[pair] && it.key()<pair))pair=it.key();
        if(!pair.isEmpty() && together[pair]>=3)add("side-by-side","duel",pair.section('|',0,0),4.8,2,tr("Zawsze obok siebie"),tr("%1 i %2 już %3 w tym sezonie sąsiadują w wynikach konkursu.").arg(name(pair.section('|',0,0)),name(pair.section('|',1,1)),times(together[pair])),QString::number(together[pair]),counted(together[pair],tr("raz obok siebie w wynikach|razy obok siebie w wynikach|razy obok siebie w wynikach")));
    }
}

// The start list: names, numbers, birthdays, those who are missing, and what the odds say about all of them.
void Analyst::line(QVector<Fact> &out) const
{
    const Put add{out};const auto &list=m_day.starters;const auto &today=m_day.today;if(list.size()<10)return;
    const Table *main=m_day.tables.isEmpty() || m_day.tables.first().teams?nullptr:&m_day.tables.first();
    const auto surname=[](const QString &full){return full.section(' ',-1);};
    QHash<QString,QVector<const Starter *>> names,days;QHash<int,QVector<const Starter *>> born;double age=0;int aged=0;const Starter *longest=nullptr;
    for(const auto &s:list) {
        names[surname(s.name)].append(&s);if(s.birthDate.isValid())days[s.birthDate.toString("MM-dd")].append(&s);
        if(s.birthYear>0){born[s.birthYear].append(&s);if(today.date.isValid()){age+=today.date.year()-s.birthYear;++aged;}}
        if(!longest || surname(s.name).size()>surname(longest->name).size())longest=&s;
    }
    const auto chosen=[](const auto &from){const QVector<const Starter *> *best=nullptr;for(auto it=from.cbegin();it!=from.cend();++it)if(it.value().size()>=2 && (!best || it.value().size()>best->size() || (it.value().size()==best->size() && it.value().first()->number<best->first()->number)))best=&it.value();return best;};
    if(const auto *same=chosen(names))add("same-surname","line",(*same)[0]->id,5.6,0,tr("To samo nazwisko"),tr("Na liście startowej dwa razy widnieje nazwisko %1: %2 i %3.").arg(surname((*same)[0]->name),(*same)[0]->name,(*same)[1]->name),QString::number(same->size()),counted(same->size(),tr("osoba o tym nazwisku|osoby o tym nazwisku|osób o tym nazwisku")));
    if(const auto *same=chosen(days))add("same-birthday","line",(*same)[0]->id,4.3,2,tr("Wspólne urodziny"),tr("%1 i %2 świętują urodziny tego samego dnia.").arg((*same)[0]->name,(*same)[1]->name),(*same)[0]->birthDate.toString("dd.MM."),tr("wspólny dzień urodzin"));
    if(aged*2>list.size()) {
        int year=0;for(auto it=born.cbegin();it!=born.cend();++it)if(!year || it.value().size()>born[year].size() || (it.value().size()==born[year].size() && it.key()<year))year=it.key();
        if(born[year].size()>=5)add("birth-year","line",{},3.9,2,tr("Mocny rocznik"),tr("Najwięcej osób na starcie urodziło się w roku %1: %2.").arg(year).arg(born[year].size()),QString::number(year),tr("najliczniejszy rocznik"));
        add("mean-age","line",{},3.4,2,tr("Ile lat ma stawka"),tr("Średni wiek na liście startowej to %1 roku.").arg(number(age/aged,1)),number(age/aged,1),tr("średni wiek"));
    }
    if(longest && surname(longest->name).size()>=13)add("long-name","line",longest->id,3.1,2,tr("Komentator bierze oddech"),tr("Najdłuższe nazwisko dnia ma %1 liter: %2.").arg(surname(longest->name).size()).arg(longest->name),QString::number(surname(longest->name).size()),counted(surname(longest->name).size(),tr("litera w nazwisku|litery w nazwisku|liter w nazwisku")));
    add("opens","line",list.first().id,3.3,1,tr("Kto zaczyna"),tr("Z numerem 1 startuje %1. Potem już tylko coraz wyższe numery i zwykle coraz lepsze wyniki.").arg(list.first().name),"1",tr("numer startowy"));
    if(list.last().number>0 && main && main->of(list.last().id))add("closes","line",list.last().id,3.8,1,tr("Na końcu listy"),tr("Listę startową zamyka %1 z numerem %2. Najdłuższe czekanie na belkę.").arg(list.last().name).arg(list.last().number),QString::number(list.last().number),tr("numer startowy"));
    // Who is missing.
    if(main && today.kind==Event::Contest)for(const auto &r:main->rows)if(r.place>0 && r.place<=10 && !m_day.starter(r.id)){add("absent-top","line",r.id,7.4-r.place*.15,0,tr("Kogo dziś brakuje"),tr("Na liście startowej nie ma nazwiska z czołówki: %1, %2. miejsce w klasyfikacji.").arg(r.name).arg(r.place),QString::number(r.place)+".",tr("miejsce w klasyfikacji"));break;}
    for(int k=m_every.size()-1;k>=0;--k)if(const auto &e=m_day.past[m_every[k]];e.sameHill(today) && !e.scores.isEmpty()){if(!m_day.starter(e.scores.first().id))add("absent-winner","venue",{},5.6,0,tr("Bez ostatniego zwycięzcy"),tr("Ostatnia wygrana na tej skoczni: %1. Tego nazwiska nie ma dziś na starcie, więc wygra ktoś inny.").arg(e.scores.first().name),"1",tr("tron do zajęcia"));break;}
    // What the odds say.
    const auto &f=m_forecast;if(f.isEmpty() || !f.runners().first().samples || today.kind!=Event::Contest)return;
    const auto &r=f.runners();const double best=f.win(0);double three=0;for(int i=0;i<std::min(3,int(r.size()));++i)three+=f.win(i);
    if(best<.2)add("odds-open","forecast",{},5.8,0,tr("Nikt nie odstaje"),tr("Nawet najniższy kurs dnia to %1. Z wyników nie da się dziś wskazać wyraźnego faworyta.").arg(Forecast::written(Forecast::odds(best))),Forecast::written(Forecast::odds(best)),tr("najniższy kurs na wygraną"));
    if(best>.5)add("odds-clear","forecast",r[0].id,5.9,0,tr("Wszyscy kontra jedno nazwisko"),tr("%1 ma według wyników większą szansę na wygraną niż cała reszta razem.").arg(r[0].name),whole(best*100)+"%",tr("szansy na wygraną"));
    if(r.size()>=3 && three>=.7 && best<=.5)add("odds-three","forecast",{},5,1,tr("Trzy nazwiska i reszta"),tr("%1, %2 i %3 mają razem %4% szans na zwycięstwo.").arg(r[0].name,r[1].name,r[2].name,whole(three*100)),whole(three*100)+"%",tr("szans dla trzech nazwisk"));
    if(main && main->rows.size()>=10 && !main->steps.isEmpty()) {
        const auto &lead=main->rows.first();const int at=f.find(lead.id);
        if(at>0)add("odds-leader","forecast",lead.id,5.7,0,tr("Lider nie jest faworytem"),tr("W klasyfikacji prowadzi %1, ale kurs na wygraną niższy ma dziś %2.").arg(lead.name,r[0].name),Forecast::written(Forecast::odds(f.win(at))),tr("kurs lidera na wygraną"));
        for(int i=0;i<std::min(8,int(r.size()));++i){const auto *x=main->of(r[i].id);if((!x || x->place>i+15) && f.podium(i)>.06){add("dark-horse","forecast",r[i].id,6.2,0,tr("Czarny koń"),x?tr("%1 jest w klasyfikacji dopiero na %2. miejscu, ale kolejność według kursów na wygraną to dziś %3. miejsce.").arg(r[i].name).arg(x->place).arg(i+1):tr("%1 nie ma jeszcze punktów w klasyfikacji, ale kolejność według kursów na wygraną to dziś %2. miejsce.").arg(r[i].name).arg(i+1),Forecast::written(Forecast::odds(f.podium(i))),tr("kurs na podium"));break;}}
        for(int i=0;i<5 && i<main->rows.size();++i){const int here=f.find(main->rows[i].id);if(here>=i+12){add("table-against-odds","forecast",main->rows[i].id,5.3,1,tr("Tabela mówi jedno, kursy drugie"),tr("%1 jest w klasyfikacji na %2. miejscu, a w dzisiejszych kursach dopiero na %3. Ostatnie wyniki są słabsze.").arg(main->rows[i].name).arg(i+1).arg(here+1),Forecast::written(Forecast::odds(f.podium(here))),tr("kurs na podium"));break;}}
    }
}

// The hill once more, its neighbourhood in the calendar, and a little arithmetic for those who love numbers.
void Analyst::venue(QVector<Fact> &out) const
{
    const Put add{out};const auto &past=m_day.past;const auto &today=m_day.today;QVector<int> here;
    for(int i:m_every)if(past[i].sameHill(today) && !past[i].scores.isEmpty())here.append(i);
    const auto windOf=[](const Event &e){double sum=0;int n=0;for(const auto &s:e.scores)for(const auto &l:s.leaps)if(l.valid){sum+=std::abs(l.wind);++n;}return n?sum/n:-1.;};
    if(here.size()>=2) {
        const int held=here.size();double won=0,reach=0,wind=0,other=0;int wonJumps=0,jumps=0,over=0,beyond=0,falls=0,windy=0,others=0,from=0,fromEvent=-1;Top high,climb;QHash<QString,int> lands;QSet<QString> names;
        for(int i:here) {
            const auto &e=past[i];const auto &w=e.scores.first();for(const auto &l:w.leaps)if(l.valid){won+=l.distance;++wonJumps;}
            high.offer(w.id,w.points,0,i);if(!w.after.isEmpty() && w.after.first()>from){from=w.after.first();fromEvent=i;}
            for(const auto &s:e.scores){if(s.place>0 && s.place<=3){++lands[s.country];names.insert(s.id);}if(s.after.size()>1 && s.place>0)climb.offer(s.id,s.after.first()-s.place,s.after.first(),i);for(const auto &l:s.leaps){falls+=l.fell;if(!l.valid)continue;++jumps;reach+=l.distance;over+=e.hs>0 && l.distance>=e.hs;beyond+=e.k>0 && l.distance>=e.k;}}
            if(const double v=windOf(e);v>=0){wind+=v;++windy;}
        }
        for(int i:m_every)if(!past[i].sameHill(today))if(const double v=windOf(past[i]);v>=0){other+=v;++others;}
        if(held>=4)add("hill-total","venue",{},4,1,tr("Stały adres"),tr("To %1. konkurs na tej skoczni w tym zapisie. Niewiele miejsc widziało ich tyle.").arg(held+1),QString::number(held+1)+".",tr("konkurs na tej skoczni"));
        if(wonJumps>=4)add("hill-win-distance","distance",{},4.3,1,tr("Ile trzeba skoczyć, żeby wygrać"),tr("Zwycięzcy na tej skoczni lądują średnio na %1.").arg(metres(won/wonJumps)),number(won/wonJumps,1)+" m",tr("średni skok zwycięzcy"));
        if(jumps>=100) {
            add("hill-k-share","distance",{},3.8,2,tr("Jak często pada punkt K"),tr("Punkt K (%1) osiąga tu %2% skoków w konkursach.").arg(metres(today.k)).arg(qRound(100.*beyond/jumps)),whole(100.*beyond/jumps)+"%",tr("skoków za punkt K"));
            if(over>=4)add("hill-over","distance",{},4.6,1,tr("Tu lata się na całego"),tr("Skoki do rozmiaru skoczni lub dalej w dotychczasowych konkursach tutaj: %1.").arg(over),QString::number(over),counted(over,tr("skok do HS lub dalej|skoki do HS lub dalej|skoków do HS lub dalej")));
            if(falls>=3)add("hill-falls","trouble",{},4.4,1,tr("Uwaga na lądowanie"),tr("Upadki w dotychczasowych konkursach na tej skoczni: %1.").arg(falls),QString::number(falls),counted(falls,tr("upadek na tej skoczni|upadki na tej skoczni|upadków na tej skoczni")));
        }
        if(windy>=2 && others>=4 && other>0 && wind/windy>=1.35*other/others)add("hill-windy","wind",{},5,1,tr("Skocznia znana z wiatru"),tr("W konkursach wieje tu średnio %1 m/s, na innych skoczniach %2 m/s.").arg(number(wind/windy,1),number(other/others,1)),number(wind/windy,1),tr("m/s średnio w konkursach"));
        if(windy>=2 && others>=4 && wind/windy<=.65*other/others)add("hill-still","wind",{},4.3,1,tr("Osłonięte miejsce"),tr("W konkursach wieje tu średnio tylko %1 m/s, na innych skoczniach %2 m/s.").arg(number(wind/windy,1),number(other/others,1)),number(wind/windy,1),tr("m/s średnio w konkursach"));
        QString land;for(auto it=lands.cbegin();it!=lands.cend();++it)if(land.isEmpty() || it.value()>lands[land] || (it.value()==lands[land] && it.key()<land))land=it.key();
        if(!land.isEmpty() && lands[land]>=4)add("hill-land","nations",land,4.7,0,tr("Kto tu zbiera podia"),tr("%1: %2 na tej skoczni, najwięcej ze wszystkich krajów.").arg(m_day.country(land),podiums(lands[land])),QString::number(lands[land]),counted(lands[land],tr("podium na tej skoczni|podia na tej skoczni|podiów na tej skoczni")));
        if(names.size()>=6 && held>=3)add("hill-names","venue",{},3.7,2,tr("Podium dla wielu"),tr("Różne nazwiska na podium tej skoczni: już %1.").arg(names.size()),QString::number(names.size()),counted(names.size(),tr("nazwisko na podium|nazwiska na podium|nazwisk na podium")));
        if(held>=3)add("hill-high","venue",high.id,3.9,2,tr("Najwyższa nota w tym miejscu"),tr("Rekordowy wynik konkursu na tej skoczni to %1: %2.").arg(points(high.value),past[high.event].scores.first().name),number(high.value,1),tr("pkt w jednym konkursie"));
        if(from>=5 && fromEvent>=0)add("hill-from-far","round",{},5.1,1,tr("Tu da się odrobić straty"),tr("Wygrana z %2. miejsca po pierwszej serii? Tutaj to możliwe. Ma ją na koncie %1.").arg(past[fromEvent].scores.first().name).arg(from),QString("%1. → 1.").arg(from),tr("po pierwszej serii i na końcu"));
        if(climb.value>=14)add("hill-climb","round",climb.id,4.5,2,tr("Rekordowy awans na tej skoczni"),tr("Największy skok w górę klasyfikacji konkursu: %1, z %2. na %3. miejsce.").arg(name(climb.id)).arg(climb.count).arg(climb.count-qRound(climb.value)),QString::fromUtf8("↑ ")+whole(climb.value),counted(qRound(climb.value),tr("miejsce w drugiej serii|miejsca w drugiej serii|miejsc w drugiej serii")));
        for(int k=here.size()-1;k>=0;--k)if(past[here[k]].season==today.season-1){const auto &w=past[here[k]].scores.first();add("year-ago","venue",w.id,4.9,0,tr("Rok temu tutaj"),tr("Zwycięstwo w poprzednim sezonie: %1.").arg(w.name)+(w.leaps.size()>1?" "+tr("Skoki: %1 i %2.").arg(metres(w.leaps[0].distance),metres(w.leaps[1].distance)):QString()),"1.",tr("miejsce rok temu"));break;}
        // Today's gate beside the last one.
        const auto &e=past[here.last()];double gates=0;int n=0;for(const auto &s:e.scores)if(!s.leaps.isEmpty() && s.leaps.first().valid && s.leaps.first().gate>0){gates+=s.leaps.first().gate;++n;}
        if(n>=10 && m_day.gate>0 && std::abs(gates/n-m_day.gate)>=2)add("gate-compare","physics",{},4.6,1,m_day.gate<gates/n?tr("Belka niżej niż ostatnio"):tr("Belka wyżej niż ostatnio"),tr("W poprzednim konkursie na tej skoczni startowano średnio z belki %1, dziś jest to belka %2.").arg(qRound(gates/n)).arg(m_day.gate),(m_day.gate>gates/n?"+":QString::fromUtf8("−"))+whole(std::abs(gates/n-m_day.gate)),tr("różnica w belkach"));
    }
    // The shape of the hill in everyday measures.
    const auto &shape=m_day.shape;
    if(shape.drop>30)add("floors","physics",{},4,0,tr("Jak wysoki blok"),tr("Od belki do końca zeskoku jest %1 różnicy wysokości. To tyle, ile ma budynek o %2 piętrach.").arg(metres(qRound(shape.drop))).arg(qRound(shape.drop/3)),whole(shape.drop/3),tr("wysokość w piętrach"));
    if(shape.inrun>20 && shape.speed>40)add("inrun-time","physics",{},3.9,1,tr("Kilka sekund do progu"),tr("Rozbieg ma %1. Przejazd trwa około %2 s, a na progu jest już %3 km/h.").arg(metres(qRound(shape.inrun)),number(2*shape.inrun/(shape.speed/3.6),1)).arg(qRound(shape.speed)),number(2*shape.inrun/(shape.speed/3.6),1)+" s",tr("na rozbiegu"));
    if(shape.landingAngle>30)add("steepness","physics",{},3.6,1,tr("Stromo jak mało gdzie"),tr("Zeskok ma nachylenie %1°, czyli około %2%. Bardzo strome drogi w górach mają około 15%.").arg(number(shape.landingAngle,0)).arg(qRound(std::tan(shape.landingAngle*.0174533)*100)),whole(std::tan(shape.landingAngle*.0174533)*100)+"%",tr("nachylenia zeskoku"));
    if(m_day.metrePoints>0) {
        if(m_day.gatePoints>0)add("gate-worth","physics",{},3.8,2,tr("Ile warta jest jedna belka"),tr("Start o belkę niżej daje %1, czyli tyle, co %2 odległości.").arg(points(m_day.gatePoints),metres(std::round(m_day.gatePoints/m_day.metrePoints*10)/10)),number(m_day.gatePoints,1),tr("pkt za jedną belkę"));
        if(m_day.windPoints>0)add("wind-worth","physics",{},3.8,2,tr("Ile wart jest wiatr"),tr("Metr na sekundę wiatru pod narty to %1 mniej. Żeby to odrobić, trzeba skoczyć o %2 dalej.").arg(points(m_day.windPoints),metres(std::round(m_day.windPoints/m_day.metrePoints*10)/10)),number(m_day.windPoints,1),tr("pkt za 1 m/s wiatru"));
        add("style-worth","physics",{},3.6,2,tr("Cena telemarku"),tr("Gorsze lądowanie potrafi kosztować 3 pkt za styl. Na tej skoczni to tyle, co %1 odległości.").arg(metres(std::round(3/m_day.metrePoints*10)/10)),number(3/m_day.metrePoints,1)+" m",tr("wart jest telemark"));
    }
    if(m_day.record>today.hs+4.9 && today.hs>0)add("record-beyond","distance",{},4.5,1,tr("Rekord daleko za rozmiarem"),tr("Rekord skoczni to %1, aż %2 dalej niż jej rozmiar.").arg(metres(m_day.record),metres(m_day.record-today.hs)),"+"+number(m_day.record-today.hs,1)+" m",tr("za rozmiarem skoczni"));
    if(m_day.record>0)for(const auto &e:past)if(e.sameHill(today))for(const auto &s:e.team?e.members:e.scores)for(const auto &l:s.leaps)if(l.valid && std::abs(l.distance-m_day.record)<.05 && m_day.starter(s.id) && !out.isEmpty() && out.last().key!="record-holder"){add("record-holder","distance",s.id,5.8,0,tr("Rekordzista na starcie"),tr("Rekord tej skoczni (%2) należy do nazwiska z dzisiejszej listy: %1.").arg(s.name,metres(m_day.record)),number(m_day.record,1)+" m",tr("rekord skoczni"));}
    // The calendar.
    if(!m_contests.isEmpty()) {
        const auto &before=past[m_contests.last()];const double step=today.hs-before.hs;
        if(std::abs(step)>=35 && today.hs>0 && before.hs>0)add("scale-change","venue",{},5.3,0,step>0?tr("Przesiadka na dużo większą skocznię"):tr("Przesiadka na dużo mniejszą skocznię"),step>0?tr("Ostatni konkurs: HS%1, dziś HS%2. Dłuższy lot, inna cierpliwość po wyjściu z progu.").arg(qRound(before.hs)).arg(qRound(today.hs)):tr("Ostatni konkurs: HS%1, dziś HS%2. Krótki lot, więc wybicie waży więcej niż zwykle.").arg(qRound(before.hs)).arg(qRound(today.hs)),(step>0?"+":QString::fromUtf8("−"))+whole(std::abs(step))+" m",tr("różnicy rozmiaru"));
        const auto none=[&](auto test){return std::none_of(m_contests.cbegin(),m_contests.cend(),[&](int i){return test(past[i]);});};
        if(today.flying() && none([](const Event &e){return e.flying();}))add("first-flights","venue",{},6.6,0,tr("Pierwsze loty sezonu"),tr("To pierwszy konkurs na skoczni mamuciej w tym sezonie. Wyniki z mniejszych skoczni mówią dziś mniej niż zwykle."),"HS"+whole(today.hs),tr("skocznia do lotów"));
        if(today.size()==1 && m_contests.size()>=4 && none([](const Event &e){return e.size()==1;}))add("first-normal","venue",{},5.6,0,tr("Pierwsza normalna skocznia sezonu"),tr("Po samych większych obiektach przychodzi czas na technikę i mocne wybicie."),"HS"+whole(today.hs),tr("normalna skocznia"));
        int host=0;for(int i:m_contests)host+=past[i].country==today.country;
        if(host>=3)add("host-count","nations",today.country,3.9,1,tr("Gospodarz na okrągło"),tr("%1: to już %2. konkurs tego sezonu w tym kraju.").arg(m_day.country(today.country)).arg(host+1),QString::number(host+1)+".",tr("konkurs w tym kraju"));
        if(today.date.isValid() && before.date.isValid()) {
            const int rest=int(before.date.daysTo(today.date));
            if(rest>=10)add("long-break","season",{},5.2,0,tr("Po przerwie"),tr("Ostatni konkurs był %1 dni temu. Kto dobrze wykorzystał ten czas?").arg(rest),QString::number(rest),counted(rest,tr("dzień bez konkursu|dni bez konkursu|dni bez konkursu")));
            int week=0;for(int i:m_contests)week+=past[i].date.isValid() && past[i].date.daysTo(today.date)<=8 && past[i].date<=today.date;
            if(week>=3)add("busy-week","season",{},4.8,1,tr("Tydzień bez odpoczynku"),tr("To %1. konkurs w ciągu dziewięciu dni. Świeże nogi mogą dziś znaczyć więcej niż forma.").arg(week+1),QString::number(week+1),counted(week+1,tr("konkurs w dziewięć dni|konkursy w dziewięć dni|konkursów w dziewięć dni")));
            if(today.date.year()!=before.date.year() && !(today.date.month()==1 && today.date.day()==1))add("year-first","season",{},5.4,0,tr("Pierwszy konkurs roku"),tr("Nowy rok, nowe otwarcie. Ostatnia wygrana starego roku: %1.").arg(before.scores.isEmpty()?QString::fromUtf8("–"):before.scores.first().name),QString::number(today.date.year()),tr("nowy rok"));
        }
    }
    if(today.date.isValid() && today.date.month()==1 && today.date.day()==1)add("new-year","season",{},7,0,tr("Noworoczny konkurs"),tr("Pierwszy dzień roku i od razu skoki. Tego dnia patrzą nawet ci, którzy zwykle nie patrzą."),"1.01.",tr("data konkursu"));
    if(today.date.isValid() && !m_day.ahead.isEmpty() && m_day.ahead.first().date.isValid() && m_day.ahead.first().date.year()>today.date.year())add("year-last","season",{},5.3,0,tr("Ostatni konkurs roku"),tr("Następne skoki konkursowe dopiero w styczniu. Kto zamknie rok wygraną?"),QString::number(today.date.year()),tr("koniec roku"));
}

// What the contests of this season have in common.
void Analyst::seasonNumbers(QVector<Fact> &out) const
{
    const Put add{out};const auto &past=m_day.past;const int n=m_contests.size();if(n<4)return;
    double moved=0,flown=0,cut=0,gap=0;int movers=0,held=0,podiums_=0,farthest=0,withFarthest=0,falls=0,outs=0,tight=0,repeats=0,jumps=0,over=0,cuts=0,gaps=0,firstWins=0,leaderWins=0,leaderOf=0;
    QSet<QString> winLands,podiumLands,firstLeaders,known;Top wind,marks;QHash<QString,int> podiumOf;
    for(int i:m_every)if(past[i].season!=m_day.today.season && !past[i].scores.isEmpty())known.insert(past[i].scores.first().id);
    QString before;const Table *main=m_day.tables.isEmpty() || m_day.tables.first().teams?nullptr:&m_day.tables.first();
    for(int at=0;at<n;++at) {
        const auto &e=past[m_contests[at]];if(e.scores.isEmpty())continue;const auto &w=e.scores.first();double longest=0;QString who;QHash<QString,int> lands;
        winLands.insert(w.country);if(w.id==before)++repeats;before=w.id;if(!known.contains(w.id)){known.insert(w.id);++firstWins;}
        if(e.scores.size()>2 && w.points-e.scores[2].points<=5)++tight;
        if(e.scores.size()>9 && e.scores[9].place>0){gap+=w.points-e.scores[9].points;++gaps;}
        int finalists=0;
        for(const auto &s:e.scores) {
            outs+=s.out;if(s.place>0 && s.place<=3){podiumLands.insert(s.country);if(++lands[s.country]==3)podiumOf[s.country]=m_contests[at];}
            if(s.after.size()>1 && s.place>0){if(s.after.first()==1)firstLeaders.insert(s.id);if(s.place<=10){moved+=std::abs(s.after.first()-s.place);++movers;}if(s.after.first()<=3){++podiums_;held+=s.place<=3;}}
            if(e.rounds>1 && s.leaps.size()>=e.rounds)++finalists;
            for(const auto &l:s.leaps){falls+=l.fell;if(!l.valid)continue;++jumps;flown+=l.distance;over+=e.hs>0 && l.distance>=e.hs;if(l.distance>longest){longest=l.distance;who=s.id;}wind.offer(s.id,l.windPoints,0,m_contests[at]);marks.offer(s.id,l.style,0,m_contests[at]);}
        }
        // The last ticket to the second round, as a share of the K point.
        if(finalists>=20 && e.k>0)for(const auto &s:e.scores)if(s.leaps.size()>=e.rounds && !s.after.isEmpty() && s.after.first()==finalists && s.leaps.first().valid){cut+=s.leaps.first().distance/e.k;++cuts;break;}
        ++withFarthest;farthest+=who==w.id;
        if(main && at>0)for(int k=1;k<main->steps.size();++k)if(main->steps[k].event==e.id && !main->steps[k-1].top.isEmpty()){++leaderOf;leaderWins+=main->steps[k-1].top.first().id==w.id;}
    }
    if(movers>=30)add("rounds-mix","round",{},4.2,2,moved/movers>=3?tr("Druga seria wywraca wyniki"):tr("Druga seria niewiele zmienia"),tr("Skoczkowie z dziesiątki przesuwają się w drugiej serii średnio o %1 miejsca.").arg(number(moved/movers,1)),QString::fromUtf8("±")+number(moved/movers,1),tr("miejsca w drugiej serii"));
    if(podiums_>=12)add("podium-hold","round",{},4.3,1,tr("Ile warte jest podium na półmetku"),tr("Z miejsc na podium po pierwszej serii do końca utrzymuje się w tym sezonie %1%.").arg(qRound(100.*held/podiums_)),whole(100.*held/podiums_)+"%",tr("obronionych miejsc na podium"));
    if(withFarthest>=5)add("farthest-wins","distance",{},4.4,1,tr("Czy wygrywa najdłuższy skok?"),tr("Najdłuższy skok konkursu należy do zwycięzcy w %1 z %2 przypadków.").arg(farthest).arg(withFarthest),QString("%1/%2").arg(farthest).arg(withFarthest),tr("najdalej i na pierwszym miejscu"));
    if(falls>=5)add("season-falls","trouble",{},3.8,1,tr("Upadki tego sezonu"),tr("Upadki w konkursach tego sezonu: %1. Każdy kosztuje kilkanaście punktów.").arg(falls),QString::number(falls),counted(falls,tr("upadek w konkursach|upadki w konkursach|upadków w konkursach")));
    if(outs>=5)add("season-outs","trouble",{},3.5,2,tr("Protokół bywa surowy"),tr("Starty bez ważnego skoku w konkursach tego sezonu: %1.").arg(outs),QString::number(outs),counted(outs,tr("start bez wyniku|starty bez wyniku|startów bez wyniku")));
    if(wind.value>=12 && wind.event>=0)add("wind-extreme","wind",wind.id,4.7,2,tr("Najdroższy wiatr sezonu"),tr("Największa rekompensata za wiatr: %1 za jeden skok, %2 (%3).").arg(points(wind.value),name(wind.id),hill(past[wind.event])),"+"+number(wind.value,1),tr("pkt za wiatr w jednym skoku"));
    if(marks.value>=57.5 && marks.event>=0)add("style-max","profile",marks.id,4.4,1,tr("Najładniejszy skok sezonu"),tr("Najwyższe noty za styl: %1, %2 na 60 możliwych (%3).").arg(name(marks.id),points(marks.value),hill(past[marks.event])),number(marks.value,1),tr("pkt za styl"));
    if(tight>=2)add("tight-podiums","margin",{},4.5,1,tr("Ciasne podia"),tr("W %1 z %2 konkursów sezonu pierwsze i trzecie miejsce dzieliło najwyżej 5 pkt.").arg(tight).arg(n),QString("%1/%2").arg(tight).arg(n),tr("ciasne podia"));
    if(n>=6)add("repeats","season",{},4.1,1,repeats?tr("Jak trudno o powtórkę"):tr("Nikt nie wygrywa dwa razy z rzędu"),repeats?tr("Ten sam zwycięzca w dwóch kolejnych konkursach: w tym sezonie %1.").arg(times(repeats)):tr("W tym sezonie żadne zwycięstwo nie zostaje powtórzone w następnym konkursie."),QString::number(repeats),counted(repeats,tr("powtórzona wygrana|powtórzone wygrane|powtórzonych wygranych")));
    if(winLands.size()>=3)add("win-lands","nations",{},4,1,tr("Hymny tego sezonu"),tr("Kraje ze zwycięstwem w tym sezonie: %1. Kraje z podium: %2.").arg(winLands.size()).arg(podiumLands.size()),QString::number(winLands.size()),counted(winLands.size(),tr("kraj ze zwycięstwem|kraje ze zwycięstwem|krajów ze zwycięstwem")));
    if(!podiumOf.isEmpty()){QString land;for(auto it=podiumOf.cbegin();it!=podiumOf.cend();++it)if(land.isEmpty() || it.value()>podiumOf[land])land=it.key();add("whole-podium","nations",land,5.1,0,tr("Podium tylko dla jednego kraju"),tr("%1: całe podium jednego konkursu w tym sezonie (%2).").arg(m_day.country(land),hill(past[podiumOf[land]])),"3/3",tr("miejsca na podium"));}
    if(firstLeaders.size()>=4)add("first-leaders","round",{},3.9,2,tr("Kto prowadzi na półmetku?"),tr("Różni liderzy po pierwszej serii w tym sezonie: już %1.").arg(firstLeaders.size()),QString::number(firstLeaders.size()),counted(firstLeaders.size(),tr("lider po pierwszej serii|liderzy po pierwszej serii|liderów po pierwszej serii")));
    if(cuts>=4)add("last-ticket","distance",{},4.1,2,tr("Bilet do drugiej serii"),tr("Ostatni awansujący skacze w tym sezonie średnio na %1% punktu K. Na tej skoczni to około %2.").arg(qRound(100*cut/cuts)).arg(metres(std::round(2*m_day.today.k*cut/cuts)/2)),metres(std::round(2*m_day.today.k*cut/cuts)/2),tr("tyle zwykle wystarcza"));
    if(gaps>=4)add("ten-gap","margin",{},3.7,2,tr("Od pierwszego do dziesiątego"),tr("Zwycięzcę i dziesiąte miejsce dzieli w tym sezonie średnio %1.").arg(points(std::round(gap/gaps*10)/10)),number(gap/gaps,1),tr("pkt średniej różnicy"));
    if(firstWins>=2 && m_every.size()>n)add("new-winners","first",{},4.6,1,tr("Nowe nazwiska na szczycie"),tr("Pierwsze zwycięstwo w karierze odniesione w tym sezonie: %1.").arg(persons(firstWins)),QString::number(firstWins),counted(firstWins,tr("pierwsze zwycięstwo w karierze|pierwsze zwycięstwa w karierze|pierwszych zwycięstw w karierze")));
    if(leaderOf>=5)add("leader-wins","table",{},4.2,2,tr("Jak skacze się w koszulce lidera"),tr("Lider klasyfikacji wygrywa następny konkurs w %1 z %2 przypadków.").arg(leaderWins).arg(leaderOf),QString("%1/%2").arg(leaderWins).arg(leaderOf),tr("wygrane lidera"));
    if(jumps>=300)add("season-jumps","season",{},3.6,2,tr("Sezon w powietrzu"),tr("W konkursach tego sezonu oddano %1 ważnych skoków. Razem to %2 km lotu.").arg(number(jumps),number(flown/1000,0)),number(flown/1000,0)+" km",tr("w powietrzu"));
    if(over>=10)add("season-over","distance",{},3.8,2,tr("Skocznie robią się krótkie"),tr("Skoki do rozmiaru skoczni lub dalej w tym sezonie: %1, czyli %2% wszystkich.").arg(over).arg(number(100.*over/jumps,1)),QString::number(over),counted(over,tr("skok do HS lub dalej|skoki do HS lub dalej|skoków do HS lub dalej")));
}

// More about countries.
void Analyst::lands(QVector<Fact> &out) const
{
    const Put add{out};const auto &past=m_day.past;const int n=m_contests.size();if(n<3)return;
    QHash<QString,QVector<const Starter *>> from;for(const auto &s:m_day.starters)from[s.country].append(&s);
    QHash<QString,QVector<double>> best;QHash<QString,QSet<QString>> stars;QHash<QString,int> wins_,podiums_;
    for(int i:m_contests){QHash<QString,int> top;for(const auto &s:past[i].scores){if(s.place<1)continue;if(!top.contains(s.country))top[s.country]=s.place;if(s.place<=3){stars[s.country].insert(s.id);++podiums_[s.country];}if(s.place==1)++wins_[s.country];}for(auto it=top.cbegin();it!=top.cend();++it)best[it.key()].append(it.value());}
    const auto mean=[](const QVector<double> &v,int back,int count){double sum=0;for(int i=0;i<count;++i)sum+=v[v.size()-1-back-i];return sum/count;};
    Top rise,fall,depth;const auto &last=past[m_contests.last()];
    for(auto it=from.cbegin();it!=from.cend();++it) {
        const QString land=it.key(),title=m_day.country(land);const int size=it.value().size();const auto &b=best.value(land);
        if(b.size()>=6){const double now=mean(b,0,3),before=mean(b,3,3);rise.offer(land,before-now,qRound(now));fall.offer(land,now-before,qRound(now));}
        depth.offer(land,stars.value(land).size());
        int scored=0,started=0;for(const auto &s:last.scores)if(s.country==land){++started;scored+=paid(s.place);}
        if(started>=4 && scored==started)add("land-full","nations",land,5,1,tr("Komplet punktujących"),tr("%1: w ostatnim konkursie punktują wszyscy, %2 z %3.").arg(title).arg(scored).arg(started),QString("%1/%2").arg(scored).arg(started),tr("z punktami w ostatnim konkursie"));
        if(started>=4 && scored==0)add("land-empty","nations",land,5.4,0,tr("Pusty konkurs za nimi"),tr("%1: w ostatnim konkursie ani jednego punktu. Dziś na starcie: %2.").arg(title,athletes(size)),"0",tr("punktów w ostatnim konkursie"));
        if(wins_.value(land)==0 && podiums_.value(land)>=3)add("land-no-win","nations",land,4.8,1,tr("Podium tak, zwycięstwo nie"),tr("%1: %2 w tym sezonie, ale wciąż bez wygranej.").arg(title,podiums(podiums_.value(land))),QString::number(podiums_.value(land)),counted(podiums_.value(land),tr("podium bez wygranej|podia bez wygranej|podiów bez wygranej")));
        double age=0;int aged=0;if(m_day.today.date.isValid())for(const auto *s:it.value())if(s->birthYear>0){age+=m_day.today.date.year()-s->birthYear;++aged;}
        if(aged>=4 && age/aged<=21.5)add("land-young","nations",land,4.3,1,tr("Młoda kadra"),tr("%1: postawiono na młodość, średnia wieku to %2 roku.").arg(title,number(age/aged,1)),number(age/aged,1),tr("średni wiek kadry"));
        if(size<=2)for(const auto *s:it.value())if(const auto *main=m_day.tables.isEmpty() || m_day.tables.first().teams?nullptr:&m_day.tables.first())if(const auto *r=main->of(s->id);r && r->place>0 && r->place<=10)add("land-tiny","nations",s->id,5.2,0,tr("Mała ekipa, duże nazwisko"),tr("%2: na starcie %3. Mimo to %1 jest w klasyfikacji na %4. miejscu.").arg(s->name,title,athletes(size)).arg(r->place),QString::number(r->place)+".",tr("miejsce w klasyfikacji"));
    }
    if(rise.value>=6)add("land-up","nations",rise.id,4.9,1,tr("Kraj w górę"),tr("%1: najlepszy wynik kraju to w trzech ostatnich konkursach średnio %2. miejsce, o %3 wyżej niż wcześniej.").arg(m_day.country(rise.id)).arg(rise.count).arg(qRound(rise.value)),QString::fromUtf8("↑ ")+whole(rise.value),counted(qRound(rise.value),tr("miejsce wyżej|miejsca wyżej|miejsc wyżej")));
    if(fall.value>=8)add("land-down","nations",fall.id,4.6,1,tr("Kraj szuka formy"),tr("%1: najlepszy wynik kraju spadł w trzech ostatnich konkursach średnio na %2. miejsce.").arg(m_day.country(fall.id)).arg(fall.count),QString::fromUtf8("↓ ")+whole(fall.value),counted(qRound(fall.value),tr("miejsce niżej|miejsca niżej|miejsc niżej")));
    if(depth.value>=4 && depth.alone)add("land-depth","nations",depth.id,4.8,0,tr("Nie jedna gwiazda"),tr("%1: już %2 na podium w tym sezonie. Żaden kraj nie ma ich więcej.").arg(m_day.country(depth.id),whole(depth.value)+" "+counted(qRound(depth.value),tr("nazwisko|nazwiska|nazwisk"))),whole(depth.value),counted(qRound(depth.value),tr("nazwisko na podium|nazwiska na podium|nazwisk na podium")));
    // Wins in a row for one country, with different names.
    {int row=0;QSet<QString> names;const QString land=last.scores.isEmpty()?QString():last.scores.first().country;for(int k=n-1;k>=0 && !past[m_contests[k]].scores.isEmpty() && past[m_contests[k]].scores.first().country==land;--k){++row;names.insert(past[m_contests[k]].scores.first().id);}
    if(row>=3 && names.size()>=2)add("land-row","nations",land,6.3,0,tr("Hymn na okrągło"),tr("%1: %2 z rzędu, i to nie jednej osoby.").arg(m_day.country(land),wins(row)),QString::number(row),counted(row,tr("wygrana kraju z rzędu|wygrane kraju z rzędu|wygranych kraju z rzędu")));}
    // Two countries at the top.
    QVector<QPair<int,QString>> order;for(auto it=wins_.cbegin();it!=wins_.cend();++it)order.append({-it.value(),it.key()});std::sort(order.begin(),order.end());
    if(order.size()>=2 && -order[1].first>=2 && order[1].first-order[0].first<=1)add("land-duel","nations",order[0].second,5,1,tr("Pojedynek krajów"),tr("%1 i %2 idą łeb w łeb: zwycięstwa w sezonie %3:%4.").arg(m_day.country(order[0].second),m_day.country(order[1].second)).arg(-order[0].first).arg(-order[1].first),QString("%1:%2").arg(-order[0].first).arg(-order[1].first),tr("w wygranych konkursach"));
    // What the main standings say about countries.
    if(const auto *main=m_day.tables.isEmpty() || m_day.tables.first().teams?nullptr:&m_day.tables.first();main && main->rows.size()>=15) {
        QHash<QString,double> sum,top;QHash<QString,QString> star;QHash<QString,int> thirty;QSet<QString> ten;
        for(const auto &r:main->rows){sum[r.country]+=r.points;if(r.points>top.value(r.country)){top[r.country]=r.points;star[r.country]=r.name;}if(r.place<=30)++thirty[r.country];if(r.place<=10)ten.insert(r.country);}
        QString one,most;for(auto it=sum.cbegin();it!=sum.cend();++it){if(it.value()>=100 && top[it.key()]/it.value()>=.75 && from.value(it.key()).size()>=3 && (one.isEmpty() || it.value()>sum[one]))one=it.key();if(most.isEmpty() || thirty[it.key()]>thirty[most] || (thirty[it.key()]==thirty[most] && it.key()<most))most=it.key();}
        if(!one.isEmpty())add("land-star","nations",one,5.1,1,tr("Jedno nazwisko, cały dorobek"),tr("%1: %2% punktów kraju w klasyfikacji zdobywa %3.").arg(m_day.country(one)).arg(qRound(100*top[one]/sum[one])).arg(star[one]),whole(100*top[one]/sum[one])+"%",tr("punktów kraju"));
        if(!most.isEmpty() && thirty[most]>=5)add("land-thirty","nations",most,4.1,2,tr("Najszersza czołówka"),tr("%1: w pierwszej trzydziestce klasyfikacji %2, najwięcej ze wszystkich krajów.").arg(m_day.country(most),athletes(thirty[most])),QString::number(thirty[most]),counted(thirty[most],tr("skoczek w pierwszej trzydziestce|skoczków w pierwszej trzydziestce|skoczków w pierwszej trzydziestce")));
        if(ten.size()>=5)add("lands-ten","table",{},4.2,1,tr("Dziesiątka z całego świata"),tr("W pierwszej dziesiątce klasyfikacji są skoczkowie z %1 krajów.").arg(ten.size()),QString::number(ten.size()),counted(ten.size(),tr("kraj w dziesiątce|kraje w dziesiątce|krajów w dziesiątce")));
    }
}

// More of these days: trial round, trainings, the qualification.
void Analyst::theseDays(QVector<Fact> &out) const
{
    const Put add{out};const auto &today=m_day.today;const Event *trial=nullptr,*cut=nullptr;QVector<const Event *> trainings;
    for(const auto &e:m_day.past)if(e.group==today.group && !e.team && !e.scores.isEmpty()){if(e.kind==Event::Trial)trial=&e;else if(e.kind==Event::Qualification)cut=&e;else if(e.kind==Event::Training)trainings.append(&e);}
    const Table *main=m_day.tables.isEmpty() || m_day.tables.first().teams?nullptr:&m_day.tables.first();
    if(trial) {
        const auto &w=trial->scores.first();add("trial-winner","weekend",w.id,5.6,0,tr("Najlepiej na próbie generalnej"),tr("Serię próbną wygrywa %1%2. Teraz te same skoki trzeba powtórzyć, gdy liczą się punkty.").arg(w.name,w.leaps.isEmpty()?QString():" ("+metres(w.leaps.first().distance)+")"),"1.",tr("miejsce w serii próbnej"));
        if(main && !main->rows.isEmpty())if(const auto *l=trial->of(main->rows.first().id);l && l->place>=20)add("trial-leader","weekend",l->id,5.1,1,tr("Lider chowa karty?"),tr("%1 prowadzi w klasyfikacji, a serię próbną kończy na %2. miejscu.").arg(l->name).arg(l->place),QString::number(l->place)+".",tr("miejsce w serii próbnej"));
    }
    if(cut) {
        QHash<QString,int> ten;const Score *last=nullptr,*longest=nullptr;double far_=0;for(const auto &s:cut->scores){if(s.place>0 && s.place<=10)++ten[s.country];if(m_day.starter(s.id) && s.place>0)last=&s;for(const auto &l:s.leaps)if(l.valid && l.distance>far_){far_=l.distance;longest=&s;}}
        if(last && last->place>=30 && !last->leaps.isEmpty())add("cut-points","qualification",{},4,2,tr("Tyle kosztował awans"),tr("Ostatnim awansującym z kwalifikacji jest %1: %2 i %3.").arg(last->name,metres(last->leaps.first().distance),points(last->points)),number(last->points,1),tr("pkt dawało awans"));
        QString land;for(auto it=ten.cbegin();it!=ten.cend();++it)if(land.isEmpty() || it.value()>ten[land] || (it.value()==ten[land] && it.key()<land))land=it.key();
        if(!land.isEmpty() && ten[land]>=4)add("cut-land","qualification",land,4.8,0,tr("Kwalifikacje pod jedną flagą"),tr("%1: w dziesiątce kwalifikacji %2.").arg(m_day.country(land),athletes(ten[land])),QString::number(ten[land]),counted(ten[land],tr("skoczek w dziesiątce kwalifikacji|skoczków w dziesiątce kwalifikacji|skoczków w dziesiątce kwalifikacji")));
        if(longest && longest->place>3 && far_>0)add("cut-long","qualification",longest->id,4.3,1,tr("Najdalej, ale nie najwyżej"),tr("Najdłuższy skok kwalifikacji oddaje %1: %2. Wystarcza to tylko na %3. miejsce.").arg(longest->name,metres(far_)).arg(longest->place),number(far_,1)+" m",tr("najdłuższy skok kwalifikacji"));
        if(cut->scores.size()>2 && cut->scores[0].points-cut->scores[2].points<=2)add("cut-tight","qualification",{},4.5,1,tr("Ciasno już w kwalifikacjach"),tr("Pierwszą trójkę kwalifikacji dzieli tylko %1. Dziś może być podobnie.").arg(points(cut->scores[0].points-cut->scores[2].points)),number(cut->scores[0].points-cut->scores[2].points,1),tr("pkt między 1. a 3. miejscem"));
        if(!m_forecast.isEmpty() && m_forecast.runners().first().samples)if(const auto *f=cut->of(m_forecast.runners().first().id);f && f->place>=15)add("cut-favourite","qualification",f->id,5.4,0,tr("Faworyt oszczędza siły?"),tr("%1 ma dziś najniższy kurs na wygraną, a kwalifikacje kończy na %2. miejscu.").arg(f->name).arg(f->place),QString::number(f->place)+".",tr("miejsce w kwalifikacjach"));
    }
    if(m_day.record>0) {
        double longest=0;QString who;for(const auto *e:trainings)for(const auto &s:e->scores)for(const auto &l:s.leaps)if(l.valid && l.distance>longest){longest=l.distance;who=s.name;}
        if(longest>=m_day.record-1.5 && longest>0)add("record-close","distance",{},5.6,0,tr("Rekord wisi w powietrzu"),tr("Najdłuższy skok treningów: %1, %2. Rekord skoczni to %3.").arg(who,metres(longest),metres(m_day.record)),number(longest,1)+" m",tr("najdłuższy skok treningów"));
    }
    if(trainings.size()>=2) {
        Top up;QHash<QString,int> threes;for(const auto *e:trainings)for(const auto &s:e->scores)if(s.place>0 && s.place<=3)++threes[s.id];
        const auto *a=trainings.first(),*b=trainings.last();for(const auto &s:b->scores)if(const auto *o=a->of(s.id);o && o->place>0 && s.place>0 && s.place<=10)up.offer(s.id,o->place-s.place,s.place);
        if(up.value>=12)add("training-up","weekend",up.id,5,1,tr("Z treningu na trening lepiej"),tr("%1 zaczyna treningi od %2. miejsca, a kończy na %3. Skocznia już nie ma tajemnic.").arg(name(up.id)).arg(up.count+qRound(up.value)).arg(up.count),QString::fromUtf8("↑ ")+whole(up.value),counted(qRound(up.value),tr("miejsce między treningami|miejsca między treningami|miejsc między treningami")));
        for(const auto &s:m_day.starters)if(threes.value(s.id)==trainings.size() && trainings.size()>=2 && trainings.first()->scores.first().id!=s.id){add("training-three","weekend",s.id,4.9,1,tr("Zawsze w trójce"),tr("%1 kończy w pierwszej trójce każdy trening na tej skoczni.").arg(s.name),QString::number(trainings.size()),counted(trainings.size(),tr("trening w trójce|treningi w trójce|treningów w trójce")));break;}
        QSet<QString> winners;for(const auto *e:trainings)winners.insert(e->scores.first().id);
        if(winners.size()==trainings.size() && trainings.size()>=3)add("training-many","weekend",{},4,2,tr("Każdy trening dla kogoś innego"),tr("Treningi: %1, różni zwycięzcy: tyle samo. Trudno o wskazówkę.").arg(trainings.size()),QString::number(trainings.size()),counted(trainings.size(),tr("nazwisko na czele|różne nazwiska na czele|różnych nazwisk na czele")));
    }
}

// More about the main standings.
void Analyst::tablesMore(QVector<Fact> &out) const
{
    const Put add{out};if(m_day.tables.isEmpty())return;const auto &t=m_day.tables.first();const auto &r=t.rows;const auto &steps=t.steps;const int held=steps.size();if(r.size()<5 || held<4 || t.most<=0)return;
    add("table-average","table",r[0].id,4,2,tr("Tempo lidera"),tr("%1 zdobywa średnio %2 na konkurs klasyfikacji „%3”.").arg(r[0].name,points(std::round(r[0].points/held*10)/10),t.name),number(r[0].points/held,1),tr("pkt na konkurs"));
    if(!t.teams && !t.scored && r[0].points/(held*t.most)<=1)add("table-possible","table",r[0].id,4.1,2,tr("Ile z pełnej puli?"),tr("%1 ma %2% wszystkich punktów, które mógł dotąd zdobyć jeden skoczek.").arg(r[0].name).arg(qRound(100*r[0].points/(held*t.most))),whole(100*r[0].points/(held*t.most))+"%",tr("możliwych punktów"));
    if(t.left>=3)add("table-pace","table",r[0].id,3.8,2,tr("Dokąd prowadzi to tempo"),tr("W takim tempie %1 skończy sezon z wynikiem około %2.").arg(r[0].name,points(qRound(r[0].points/held*(held+t.left)/10)*10)),QString::fromUtf8("≈ ")+QString::number(qRound(r[0].points/held*(held+t.left)/10)*10),tr("pkt na koniec przy tym tempie"));
    const auto placeIn=[](const Table::Step &s,const QString &id){for(const auto &x:s.top)if(x.id==id)return x.place;return 0;};
    Top jump;for(const auto &x:steps[held-1].top)if(x.place<=10){const int before=placeIn(steps[held-2],x.id);if(!before || before>10)add("table-newcomer","table",x.id,5.5,0,tr("Nowe nazwisko w dziesiątce"),tr("Po ostatnim konkursie do pierwszej dziesiątki klasyfikacji wchodzi %1, teraz %2. miejsce.").arg(x.name).arg(x.place),QString::number(x.place)+".",tr("miejsce w klasyfikacji"));}
    for(const auto &x:steps[held-2].top)if(x.place<=10){const int now=placeIn(steps[held-1],x.id),shown=now?now:16;jump.offer(x.id,shown-x.place,x.place);}
    if(jump.value>=3)add("table-dropper","table",jump.id,4.9,1,tr("Krok w tył"),tr("%1 traci w ostatnim konkursie najwięcej z czołówki: %2. miejsce to już przeszłość.").arg(name(jump.id)).arg(jump.count),QString::fromUtf8("↓ ")+whole(jump.value),counted(qRound(jump.value),tr("miejsce po ostatnim konkursie|miejsca po ostatnim konkursie|miejsc po ostatnim konkursie")));
    // How the lead changes.
    QVector<double> leads;for(int k=held-1;k>=0 && k>=held-5;--k){const auto &top=steps[k].top;if(top.size()<2 || top.first().id!=r[0].id)break;leads.append(top[0].points-top[1].points);}
    if(leads.size()>=4) {
        const bool grows=leads[0]>leads[1] && leads[1]>leads[2] && leads[2]>leads[3],melts=leads[0]<leads[1] && leads[1]<leads[2] && leads[2]<leads[3];
        if(grows)add("lead-grows","table",r[0].id,5.6,0,tr("Ucieczka lidera"),tr("%1 powiększa przewagę od trzech konkursów: z %2 do %3.").arg(r[0].name,points(leads[3]),points(leads[0])),"+"+whole(leads[0]-leads[3]),tr("pkt w trzy konkursy"));
        if(melts)add("lead-melts","table",r[0].id,6.2,0,tr("Przewaga topnieje"),tr("%1 nadal prowadzi, ale przewaga maleje od trzech konkursów: z %2 do %3.").arg(r[0].name,points(leads[3]),points(leads[0])),QString::fromUtf8("−")+whole(leads[3]-leads[0]),tr("pkt w trzy konkursy"));
    }
    {int same=1;const auto three=[&](int k){QSet<QString> out;for(const auto &x:steps[k].top)if(x.place<=3)out.insert(x.id);return out;};while(same<held && three(held-1-same)==three(held-1))++same;
    if(same>=4)add("table-same-three","table",{},4.4,1,tr("Zamknięta trójka"),tr("Podium klasyfikacji nie zmienia się już %1: %2, %3 i %4.").arg(contests(same)).arg(r[0].name,r[1].name,r[2].name),QString::number(same),counted(same,tr("konkurs bez zmiany trójki|konkursy bez zmiany trójki|konkursów bez zmiany trójki")));}
    if(!t.teams)add("table-scorers","table",{},3.5,2,tr("Ilu już punktuje"),tr("Z punktami w klasyfikacji „%1”: już %2.").arg(t.name,athletes(r.size())),QString::number(r.size()),counted(r.size(),tr("skoczek z punktami w sezonie|skoczków z punktami w sezonie|skoczków z punktami w sezonie")));
    for(const int round:{1500,1000,500})if(!t.teams){int over=0;for(const auto &x:r)over+=x.points>=round;if(over>=1 && over<=6){add("table-hundred","table",over==1?r[0].id:QString(),4,1,tr("Klub wielkich liczb"),over==1?tr("Barierę %1 pkt przekracza w tym sezonie na razie tylko jedna osoba: %2.").arg(round).arg(r[0].name):tr("Barierę %1 pkt przekracza w tym sezonie na razie tylko %2.").arg(round).arg(athletes(over)),QString::number(round),tr("pkt w klasyfikacji"));break;}}
    // What a win is worth.
    if(!t.teams && !t.scored){Top leap;for(int i=3;i<r.size() && i<25;++i)if(m_day.starter(r[i].id)){int place=1;for(int k=0;k<i;++k)place+=r[k].points>=r[i].points+t.most;const double chance=m_forecast.find(r[i].id)>=0?m_forecast.podium(m_forecast.find(r[i].id)):0;if(chance>.04)leap.offer(r[i].id,r[i].place-place,r[i].place);}
    if(leap.value>=4)add("win-worth","table",leap.id,4.8,1,tr("Ile może dać jedna wygrana"),tr("%1 jest na %2. miejscu klasyfikacji. Wygrana dałaby dziś awans nawet na %3.").arg(name(leap.id)).arg(leap.count).arg(leap.count-qRound(leap.value)),QString::fromUtf8("↑ ")+whole(leap.value),counted(qRound(leap.value),tr("miejsce do zyskania|miejsca do zyskania|miejsc do zyskania")));}
    if(r.size()>=6 && r[2].points-r[3].points>=t.swing()*.9)add("table-three","table",{},4.5,1,tr("Wielka trójka i reszta"),tr("Trzecie i czwarte miejsce klasyfikacji dzieli aż %1. Czołówka odjechała.").arg(points(r[2].points-r[3].points)),whole(r[2].points-r[3].points),tr("pkt za trzecim miejscem"));
    if(!t.teams && r.size()>=20) {
        int most=0,from=0;for(int i=8;i<r.size() && i<30;++i){int near_=0;for(int k=i;k<r.size();++k)if(r[i].points-r[k].points<=t.swing()*.15)++near_;if(near_>most){most=near_;from=i;}}
        if(most>=6)add("table-dense","table",{},4.2,2,tr("Najgęstsze miejsce tabeli"),tr("Od %1. miejsca w dół aż %2 mieści się w %3. Jeden dobry skok zmienia tu wszystko.").arg(r[from].place).arg(athletes(most),points(qRound(t.swing()*.15))),QString::number(most),counted(most,tr("skoczek obok siebie|skoczków obok siebie|skoczków obok siebie")));
    }
}

// More about teams.
void Analyst::teamsMore(QVector<Fact> &out) const
{
    const Put add{out};const auto &past=m_day.past;const auto &today=m_day.today;QVector<const Event *> held;for(const auto &e:past)if(e.team && e.kind==Event::Contest && e.season==today.season && !e.scores.isEmpty())held.append(&e);
    if(!held.isEmpty()) {
        const auto &last=*held.last();Top changed;QString who;
        for(const auto &t:m_day.starters) {
            QSet<QString> before,now;for(const auto &m:last.members)if(m.country==t.id)before.insert(m.id);for(const auto &m:t.squad)now.insert(m.id);if(before.isEmpty() || now.size()<2)continue;
            int fresh=0;for(const auto &id:now)fresh+=!before.contains(id);changed.offer(t.id,fresh,now.size());
        }
        if(changed.value>=2)add("team-changed","teams",changed.id,5.2,1,tr("Przebudowany skład"),tr("%1 zmienia od ostatniego konkursu drużynowego %2 z %3 nazwisk.").arg(m_day.country(changed.id)).arg(qRound(changed.value)).arg(changed.count),QString("%1/%2").arg(qRound(changed.value)).arg(changed.count),tr("nowe nazwiska w składzie"));
        if(held.size()>=2) {
            QSet<QString> winners;double margin=0;int n=0;QHash<QString,int> second;for(const auto *e:held){winners.insert(e->scores.first().id);if(e->scores.size()>1){margin+=e->scores[0].points-e->scores[1].points;++n;++second[e->scores[1].id];}}
            if(winners.size()==held.size())add("team-many","teams",{},4.6,1,tr("Drużynówki bez jednego pana"),tr("Konkursy drużynowe sezonu: %1. Za każdym razem wygrywa inny kraj.").arg(held.size()),QString::number(winners.size()),counted(winners.size(),tr("zwycięzca|różni zwycięzcy|różnych zwycięzców")));
            if(n)add("team-margin","teams",{},4,2,tr("O ile wygrywa się drużynowo"),tr("Średnia przewaga zwycięskiej drużyny w tym sezonie: %1.").arg(points(std::round(margin/n*10)/10)),number(margin/n,1),tr("pkt średniej przewagi"));
            for(auto it=second.cbegin();it!=second.cend();++it)if(it.value()>=2 && std::none_of(held.cbegin(),held.cend(),[&](const Event *e){return e->scores.first().id==it.key();})){add("team-second","teams",it.key(),5.4,0,tr("Wiecznie za zwycięzcą"),tr("%1 już %2 w tym sezonie kończy konkurs drużynowy na drugim miejscu i ani razu na pierwszym.").arg(m_day.country(it.key()),times(it.value())),QString::number(it.value()),counted(it.value(),tr("drugie miejsce drużyny|drugie miejsca drużyny|drugich miejsc drużyny")));break;}
        }
    }
    // The line-ups of today.
    Top young,old,form;for(const auto &t:m_day.starters) {
        double age=0,place=0;int aged=0,placed=0;for(const auto &m:t.squad){if(m.birthYear>0 && today.date.isValid()){age+=today.date.year()-m.birthYear;++aged;}const auto &c=career(m.id);if(!c.season.isEmpty()){for(int i=std::max(0,int(c.season.size())-3);i<c.season.size();++i){const int p=c.season[i].score->place;place+=p>0?p:50;++placed;}}}
        if(aged>=3 && aged==t.squad.size()){young.offer(t.id,-age/aged,aged);old.offer(t.id,age/aged,aged);}if(placed>=8)form.offer(t.id,-place/placed,placed);
    }
    if(!young.id.isEmpty() && young.id!=old.id && old.value+young.value>=4)add("team-age","teams",young.id,4.3,1,tr("Młodość przeciw doświadczeniu"),tr("Najmłodszy skład: %1, średnio %2 roku. Najstarszy: %3, średnio %4.").arg(m_day.country(young.id),number(-young.value,1),m_day.country(old.id),number(old.value,1)),number(old.value+young.value,1),tr("roku różnicy średniego wieku"));
    if(!form.id.isEmpty() && form.alone)add("team-form","teams",form.id,5.5,0,tr("Najlepiej z ostatnich tygodni"),tr("Najlepsza średnia miejsc z ostatnich startów indywidualnych: %1 (%2).").arg(m_day.country(form.id),number(-form.value,1)),number(-form.value,1),tr("średnie miejsce czwórki"));
    if(const auto *host=m_day.starter(today.country)){int best=0;for(const auto *e:held)if(const auto *s=e->of(host->id);s && s->place>0 && (!best || s->place<best))best=s->place;
        if(best)add("team-host","teams",host->id,4.7,0,tr("Gospodarze w drużynie"),tr("%1 skacze dziś u siebie. Najlepszy wynik drużynowy sezonu: %2. miejsce.").arg(m_day.country(host->id)).arg(best),QString::number(best)+".",tr("najlepsze miejsce drużyny"));}
    if(!m_forecast.isEmpty() && m_forecast.runners().first().samples && today.kind==Event::Contest) {
        const double best=m_forecast.win(0);const auto &f=m_forecast.runners().first();
        if(best>.55)add("team-clear","forecast",f.id,5.5,0,tr("Wszyscy gonią jedną drużynę"),tr("Według ostatnich wyników %1 wygrywa dziś w %2 przypadkach na 100.").arg(m_day.country(f.id)).arg(qRound(best*100)),whole(best*100)+"%",tr("szansy na wygraną"));
        if(best<.35)add("team-open","forecast",{},5.6,0,tr("Drużynówka bez faworyta"),tr("Kursy czołowych drużyn są dziś bardzo blisko siebie. Jeden słabszy skok może odwrócić wszystko."),Forecast::written(Forecast::odds(best)),tr("najniższy kurs na wygraną"));
    }
}

// After a round or the whole event: the second book.
void Analyst::finish(const Event &now,bool final,QVector<Fact> &out) const
{
    const Put add{out};const auto &scores=now.scores;if(scores.size()<3)return;const auto &first=scores[0];const int rounds=first.after.size();const bool contest=now.kind==Event::Contest;
    const Table *main=m_day.tables.isEmpty() || m_day.tables.first().teams!=now.team?nullptr:&m_day.tables.first();const QString country=m_day.country(first.country);
    // The line of the advance.
    const int through=final?0:now.advance;
    if(through>0 && scores.size()>through && scores[through-1].place>0 && scores[through].place>0) {
        const double gap=scores[through-1].points-scores[through].points;const auto &out_=scores[through];
        if(gap<=1.5)add("now-line","line",out_.id,6.3,0,tr("O włos od awansu"),tr("%1 traci do ostatniego miejsca dającego awans tylko %2.").arg(out_.name,points(gap)),number(gap,1),tr("pkt pod kreską"));
        add("now-ticket","line",scores[through-1].id,4,2,tr("Ostatni z awansem"),tr("Do drugiej serii wystarcza dziś %1. Ostatni bilet ma %2.").arg(points(scores[through-1].points),scores[through-1].name),number(scores[through-1].points,1),tr("pkt dało awans"));
        for(int i=through;i<scores.size();++i)if(main)if(const auto *r=main->of(scores[i].id);r && r->place>0 && r->place<=10){add("now-top-out","line",scores[i].id,7.6-r->place*.15,0,now.team?tr("Czołowa drużyna za burtą"):tr("Czołowe nazwisko za burtą"),tr("%1, %2. miejsce w klasyfikacji, nie wchodzi do drugiej serii. Dziś tylko %3. miejsce.").arg(scores[i].name).arg(r->place).arg(scores[i].place),QString::number(scores[i].place)+".",tr("miejsce po pierwszej serii"));break;}
        if(!now.team){QHash<QString,QPair<int,int>> lands;for(const auto &s:scores){auto &l=lands[s.country];++l.first;l.second+=s.place>0 && s.place<=through;}for(auto it=lands.cbegin();it!=lands.cend();++it)if(it.value().first>=4 && it.value().second==0){add("now-land-out","nations",it.key(),6.1,0,tr("Cała kadra poza drugą serią"),tr("%1: żaden skoczek nie wchodzi do drugiej serii. Na starcie było ich %2.").arg(m_day.country(it.key())).arg(it.value().first),QString("0/%1").arg(it.value().first),tr("awanse kraju"));break;}
            for(auto it=lands.cbegin();it!=lands.cend();++it)if(it.value().first>=4 && it.value().second==it.value().first){add("now-land-all","nations",it.key(),5.3,1,tr("Komplet w drugiej serii"),tr("%1: w drugiej serii wszyscy, którzy byli na starcie. Razem %2.").arg(m_day.country(it.key())).arg(it.value().first),QString("%1/%1").arg(it.value().first),tr("awanse kraju"));break;}}
    }
    // The whole field in the last round.
    const auto &field=now.team?now.members:scores;int beyond=0,valid=0,lowest=0,highest=0;double wind=0,distance=0;
    for(const auto &s:field)if(now.team || s.leaps.size()==rounds)for(int i=now.team?0:s.leaps.size()-1;i>=0 && i<s.leaps.size();++i){const auto &l=s.leaps[i];if(!l.valid)continue;++valid;beyond+=now.k>0 && l.distance>=now.k;wind+=l.wind;distance+=l.distance;if(l.gate>0){lowest=lowest?std::min(lowest,l.gate):l.gate;highest=std::max(highest,l.gate);}}
    if(valid>=15) {
        add("now-k","distance",{},4,2,tr("Ile skoków za punkt K"),tr("W tej serii do punktu K lub dalej ląduje %1% skoków. Średnia odległość: %2.").arg(qRound(100.*beyond/valid)).arg(metres(std::round(distance/valid*10)/10)),whole(100.*beyond/valid)+"%",tr("skoków za punkt K"));
        if(highest-lowest>=2)add("now-gates","trouble",{},5,1,tr("Jury pracuje bez przerwy"),tr("Belka zmienia się w tej serii między %1 a %2. Przelicznik wyrównuje różnice.").arg(lowest).arg(highest),QString::number(highest-lowest),tr("różnica w belkach"));
        if(std::abs(wind/valid)>=1)add("now-wind-mean","wind",{},4.8,1,wind>0?tr("Seria pod wiatr"):tr("Seria z wiatrem w plecy"),tr("Średni wiatr w tej serii: %1 m/s %2.").arg(number(std::abs(wind/valid),1),wind>0?tr("pod narty"):tr("w plecy")),number(std::abs(wind/valid),1),tr("m/s średnio"));
    }
    for(int i=0;i+1<std::min(10,int(scores.size()));++i)if(scores[i].place>0 && scores[i].place==scores[i+1].place){add("now-tie","margin",{},scores[i].place<=3?8.4:5.4,0,tr("Ex aequo"),tr("Co do dziesiątej części punktu równo. Miejsce %3. dzielą %1 i %2.").arg(scores[i].name,scores[i+1].name).arg(scores[i].place),QString("%1. = %1.").arg(scores[i].place),tr("ten sam wynik"));break;}
    if(now.team)return;
    QSet<QString> countries;for(const auto &s:scores)if(s.place>0 && s.place<=10)countries.insert(s.country);
    if(countries.size()>=7)add("now-countries","nations",{},4.6,1,tr("Dziesiątka z wielu krajów"),tr("W pierwszej dziesiątce są skoczkowie z %1 krajów.").arg(countries.size()),QString::number(countries.size()),counted(countries.size(),tr("kraj w dziesiątce|kraje w dziesiątce|krajów w dziesiątce")));
    for(const auto &s:scores)if(s.country==m_day.today.country && s.place>0){if(s.place<=15 && s.id!=first.id)add("now-host","nations",s.id,4.9,0,tr("Najlepiej z gospodarzy"),tr("Najwięcej radości miejscowym kibicom daje dziś %1: %2. miejsce.").arg(s.name).arg(s.place),QString::number(s.place)+".",tr("miejsce najlepszego gospodarza"));break;}
    for(const auto &s:scores)if(const auto *b=m_day.starter(s.id);b && b->number>0 && b->number<=10 && s.place>0 && s.place<=10 && m_day.starters.size()>=30){add("now-low-number","line",s.id,s.place<=3?7:5.5,0,tr("Z niskim numerem wysoko"),tr("%1 startuje z numerem %2, a jest na %3. miejscu.").arg(s.name).arg(b->number).arg(s.place),"#"+QString::number(b->number),tr("numer startowy"));break;}
    if(!final && contest) {
        if(!m_forecast.isEmpty() && m_forecast.runners().first().samples)if(const auto *f=now.of(m_forecast.runners().first().id);f && f->place>0) {
            if(f->place>=2 && f->place<=8)add("half-favourite","forecast",f->id,5.2,0,tr("Faworyt w grze"),tr("Najniższy kurs przed konkursem i %2. miejsce po pierwszej serii: %1. Strata do prowadzenia: %3.").arg(f->name).arg(f->place).arg(points(first.points-f->points)),number(first.points-f->points,1),tr("pkt straty do prowadzenia"));
            if(f->place>15)add("half-favourite-low","forecast",f->id,6.4,0,tr("Faworyt daleko"),tr("Najniższy kurs dnia i dopiero %2. miejsce po pierwszej serii: %1.").arg(f->name).arg(f->place),QString::number(f->place)+".",tr("miejsce faworyta"));
        }
        if(main && !main->rows.isEmpty())if(const auto *l=now.of(main->rows.first().id);l && l->place>0 && l->id!=first.id)add("half-leader","table",l->id,4.8,0,tr("Co robi lider klasyfikacji"),tr("%1 po pierwszej serii: %2. miejsce.").arg(l->name).arg(l->place),QString::number(l->place)+".",tr("miejsce lidera klasyfikacji"));
        const auto &c=career(first.id);int led=0,won=0;for(const auto &x:c.all)if(x.score->after.size()>1 && x.score->after.first()==1){++led;won+=x.score->place==1;}
        if(led>=3)add("half-holds","round",first.id,5.6,1,tr("Czy potrafi bronić prowadzenia?"),tr("%1 nie prowadzi po raz pierwszy. Wcześniejsze prowadzenia po pierwszej serii: %2, dowiezione do końca: %3.").arg(first.name).arg(led).arg(won),QString("%1/%2").arg(won).arg(led),tr("obronione prowadzenia"));
        if(c.wins==0 && m_every.size()>=5)add("half-first-win","first",first.id,7,0,tr("Krok od pierwszego zwycięstwa"),tr("%1 prowadzi i nadal czeka na pierwszą wygraną w karierze. Został jeden skok.").arg(first.name),"0",tr("dotychczasowych wygranych"));
    }
    if(!final || !contest)return;
    // The end of a contest.
    const auto &c=career(first.id);QSet<QString> three;for(const auto &s:scores)if(s.place>0 && s.place<=3)three.insert(s.id);
    if(rounds>1 && std::all_of(first.leaps.cbegin(),first.leaps.cend(),[](const Leap &l){return l.place==1;}))add("end-complete","round",first.id,6.5,0,tr("Komplet: najlepszy skok w każdej serii"),tr("%1 wygrywa obie serie i cały konkurs.").arg(first.name),QString("%1/%1").arg(rounds),tr("wygrane serie"));
    for(const auto &e:m_day.past)if(e.kind==Event::Qualification && e.group==m_day.today.group && !e.team && !e.scores.isEmpty() && e.scores.first().id==first.id){add("end-double","weekend",first.id,5.9,0,tr("Kwalifikacje i konkurs dla jednej osoby"),tr("%1 wygrywa najpierw kwalifikacje, a potem konkurs.").arg(first.name),"2/2",tr("wygrane na tej skoczni"));break;}
    int hereWins=0;for(const auto &x:c.all)hereWins+=m_day.past[x.event].sameHill(now) && x.score->place==1;
    if(hereWins>=1)add("end-here-again","hill",first.id,5.8+hereWins*.2,0,tr("To miejsce przynosi szczęście"),tr("%1 wygrywa na tej skoczni już po raz %2.").arg(first.name).arg(hereWins+1),QString::number(hereWins+1),counted(hereWins+1,tr("wygrana na tej skoczni|wygrane na tej skoczni|wygranych na tej skoczni")));
    if(!m_contests.isEmpty()) {
        const auto &last=m_day.past[m_contests.last()];QSet<QString> old;for(const auto &s:last.scores)if(s.place>0 && s.place<=3)old.insert(s.id);
        if(old==three && three.size()==3)add("end-same-podium","season",{},8,0,tr("Te same trzy nazwiska"),tr("Podium składa się z tych samych osób co w poprzednim konkursie."),"3/3",tr("powtórzone miejsca na podium"));
        if(!last.scores.isEmpty() && last.scores.first().id!=first.id)if(const auto *s=now.of(last.scores.first().id);s && s->place>15)add("end-winner-down","trend",s->id,5.7,0,tr("Z góry na dół w jeden konkurs"),tr("Po wygranej w poprzednim konkursie %1 kończy ten na %2. miejscu.").arg(s->name).arg(s->place),QString("1. → %1.").arg(s->place),tr("od ostatniego konkursu"));
    }
    double high=0;for(int i:m_contests)if(!m_day.past[i].scores.isEmpty())high=std::max(high,m_day.past[i].scores.first().points);
    if(m_contests.size()>=5 && first.points>high && high>0)add("end-high-score","season",first.id,5.4,1,tr("Najwyższa nota sezonu"),tr("%1 zdobywa %2. Tylu punktów nikt jeszcze w tym sezonie nie miał.").arg(first.name,points(first.points)),number(first.points,1),tr("pkt w konkursie"));
    if(first.country==m_day.today.country)add("end-host-wins","nations",first.id,7.4,0,tr("Wygrana przed własną publicznością"),tr("%1 wygrywa u siebie. Trybuny nie mogły marzyć o lepszym końcu.").arg(first.name),"1.",tr("miejsce gospodarzy"));
    {int lands=0;for(int i:m_contests)lands+=!m_day.past[i].scores.isEmpty() && m_day.past[i].scores.first().country==first.country;if(lands>=2 && c.seasonWins<lands)add("end-land-wins","nations",first.country,4.9,1,tr("Kolejny raz ten sam hymn"),tr("%1: razem już %2 w tym sezonie.").arg(country,wins(lands+1)),QString::number(lands+1),counted(lands+1,tr("wygrana kraju w sezonie|wygrane kraju w sezonie|wygranych kraju w sezonie")));}
    Top fall,sum;for(const auto &s:scores) {
        const auto &k=career(s.id);if(s.place<1)continue;const int n=k.all.size();
        if(s.after.size()>1)fall.offer(s.id,-s.gained(),s.after[s.after.size()-2],s.place);
        if(s.place==2 && k.wins==0 && k.podiums>=2)add("end-second-again","drought",s.id,6.4,0,tr("Znów tak blisko"),tr("%1 kończy na drugim miejscu i nadal czeka na pierwszą wygraną. Podia do tej pory: %2.").arg(s.name).arg(k.podiums+1),QString::number(k.podiums+1),counted(k.podiums+1,tr("podium bez wygranej|podia bez wygranej|podiów bez wygranej")));
        if(s.place==4 && scores[2].points-s.points<=2 && scores[2].points-s.points>.05)add("end-fourth","margin",s.id,6.2,0,tr("Najgorsze z dobrych miejsc"),tr("%1 przegrywa podium o %2.").arg(s.name,points(scores[2].points-s.points)),number(scores[2].points-s.points,1),tr("pkt do podium"));
        if(paid(s.place) && n>=4 && (k.best==0 || !paid(k.best)))add("end-first-points","first",s.id,6.6,0,tr("Pierwsze punkty"),tr("%1 punktuje po raz pierwszy w karierze: %2. miejsce.").arg(s.name).arg(s.place),QString::number(s.place)+".",tr("miejsce i pierwsze punkty"));
        if(s.place<=10 && s.place>3 && n>=6 && k.tens==0)add("end-first-ten","first",s.id,6.3,0,tr("Pierwszy raz w dziesiątce"),tr("%1 po raz pierwszy w karierze kończy konkurs w pierwszej dziesiątce: %2. miejsce.").arg(s.name).arg(s.place),QString::number(s.place)+".",tr("miejsce, pierwsza dziesiątka"));
        int won=0;while(won<n && k.all[n-1-won].score->place==1)++won;int podium=0;while(podium<n && k.all[n-1-podium].score->place>0 && k.all[n-1-podium].score->place<=3)++podium;int in=0;while(in<n && paid(k.all[n-1-in].score->place))++in;
        if(won>=2 && s.place>1)add("end-streak-over","streak",s.id,7.2,0,tr("Seria zwycięstw dobiega końca"),tr("%1 po %2 wygranych z rzędu kończy na %3. miejscu.").arg(s.name).arg(won).arg(s.place),QString::number(won),counted(won,tr("wygrana z rzędu do dziś|wygrane z rzędu do dziś|wygranych z rzędu do dziś")));
        else if(podium>=4 && s.place>3)add("end-podium-over","streak",s.id,6.3,0,tr("Pierwszy raz od dawna poza podium"),tr("%1 schodzi z podium po %2 konkursach: dziś %3. miejsce.").arg(s.name).arg(podium).arg(s.place),QString::number(podium),counted(podium,tr("konkurs na podium z rzędu|konkursy na podium z rzędu|konkursów na podium z rzędu")));
        else if(in>=12 && !paid(s.place))add("end-points-over","streak",s.id,6,1,tr("Pierwszy raz od dawna bez punktów"),tr("Po %2 konkursach z punktami z rzędu %1 dziś nie punktuje.").arg(s.name).arg(in),QString::number(in),counted(in,tr("konkurs z punktami z rzędu|konkursy z punktami z rzędu|konkursów z punktami z rzędu")));
        if(s.place==3 && k.podiums>0){int since=0;while(since<n && !(k.all[n-1-since].score->place>0 && k.all[n-1-since].score->place<=3))++since;if(since>=12)add("end-podium-return","drought",s.id,6.5,0,tr("Powrót na podium"),tr("%1 staje na podium po raz pierwszy od %2 konkursów.").arg(s.name).arg(since+1),QString::number(since+1),counted(since+1,tr("konkurs przerwy|konkursy przerwy|konkursów przerwy")));}
        if(const auto *b=m_day.starter(s.id);b && s.place<=3 && b->birthYear>0 && m_day.today.date.isValid()) {
            const int age=m_day.today.date.year()-b->birthYear;
            if(age<20 && age>12)add("end-teen","person",s.id,7,0,tr("Podium przed dwudziestką"),tr("%1 ma %2 i kończy na %3. miejscu.").arg(s.name,years(age)).arg(s.place),QString::number(age),tr("wiek w latach"));
            if(age>=35)add("end-veteran","person",s.id,6.8,0,tr("Doświadczenie na podium"),tr("%1 ma %2 i nadal staje na podium: dziś %3. miejsce.").arg(s.name,years(age)).arg(s.place),QString::number(age),tr("wiek w latach"));
        }
        if(const int i=m_forecast.isEmpty()?-1:m_forecast.find(s.id);i>=0 && s.place>1 && s.place<=8 && m_forecast.runners().first().samples)sum.offer(s.id,i+1-s.place,s.place);
    }
    if(fall.value>=8 && fall.count<=10)add("end-big-fall","round",fall.id,6.1,0,tr("Druga seria nie wybacza"),tr("%1 spada w ostatniej serii z %2. na %3. miejsce.").arg(name(fall.id)).arg(fall.count).arg(fall.event),QString::fromUtf8("↓ ")+whole(fall.value),counted(qRound(fall.value),tr("miejsce w ostatniej serii|miejsca w ostatniej serii|miejsc w ostatniej serii")));
    if(sum.value>=10)add("end-better-than-odds","forecast",sum.id,6.3,0,tr("Więcej, niż mówiły kursy"),tr("%1 w kursach przed konkursem dopiero na %2. miejscu, a na mecie %3.").arg(name(sum.id)).arg(sum.count+qRound(sum.value)).arg(sum.count),QString::fromUtf8("↑ ")+whole(sum.value),counted(qRound(sum.value),tr("miejsce lepiej niż w kursach|miejsca lepiej niż w kursach|miejsc lepiej niż w kursach")));
    if(main && main->rows.size()>=2) {
        const auto *a=now.of(main->rows[0].id),*b=now.of(main->rows[1].id);
        if(a && b && a->place>0 && b->place>0 && a->place!=b->place && a->id!=first.id)add("end-duel","duel",a->place<b->place?a->id:b->id,5.5,0,tr("Pojedynek o szczyt klasyfikacji"),tr("Dziś wyżej jest %1 (%2. miejsce), a %3 kończy na %4.").arg(a->place<b->place?a->name:b->name).arg(std::min(a->place,b->place)).arg(a->place<b->place?b->name:a->name).arg(std::max(a->place,b->place)),QString("%1. : %2.").arg(a->place).arg(b->place),tr("lider i drugie miejsce klasyfikacji"));
        if(a && !paid(a->place))add("end-leader-zero","table",a->id,7,0,tr("Lider bez punktów"),tr("%1 prowadzi w klasyfikacji, ale dziś zostaje bez punktów.").arg(a->name),"0",tr("pkt lidera dzisiaj"));
    }
    {double best=-1e9,second=-1e9;QString who;QHash<QString,double> total;int held=0;for(int i:m_contests)if(const auto &e=m_day.past[i];e.sameHill(now) && e.date.isValid() && now.date.isValid() && e.date.daysTo(now.date)<=4){++held;for(const auto &s:e.scores)total[s.id]+=s.points;}
    if(held>=1){for(const auto &s:scores){const double all=total.value(s.id)+s.points;if(!total.contains(s.id))continue;if(all>best){second=best;best=all;who=s.id;}else second=std::max(second,all);}if(!who.isEmpty() && second>0)add("end-weekend","weekend",who,5.3,1,tr("Najlepiej w tych dniach"),tr("Gdyby zsumować konkursy na tej skoczni z ostatnich dni, wygrywa %1 z przewagą %2.").arg(name(who),points(std::round((best-second)*10)/10)),number(best,1),tr("pkt razem"));}}
}

}
