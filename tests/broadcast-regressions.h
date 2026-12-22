#pragma once
#include "../source/UI/Quick/QuickBroadcast.h"
#include "../source/broadcast/Sample.h"
#include "../source/competitions/PlaceMovement.h"

// The analyst knows only results, so a season made by hand is enough to check what it says.
static Broadcast::Day broadcastSeason(int played,quint32 seed=7)
{
    using namespace Broadcast;Day day;day.season=true;day.seed=seed;day.contests=20;day.number=played+1;day.record=142;day.gate=12;day.metrePoints=1.8;day.windPoints=9;day.gatePoints=7;
    const QStringList names{"Adam Nowak","Jan Kowalski","Piotr Zima","Johann Huber","Stefan Gruber","Ryo Sato","Halvor Berg","Marius Dahl","Karl Weber","Timi Novak","Andreas Schmidt","Peter Hribar","Nils Dahl","Ole Moen","Max Lang"};
    const QStringList countries{"POL","POL","POL","AUT","AUT","JPN","NOR","NOR","GER","SLO","GER","SLO","NOR","NOR","GER"};
    for(int i=0;i<names.size();++i){Starter s;s.id=QString::number(i);s.name=names[i];s.country=countries[i];s.number=i+1;s.birthYear=1990+i;day.starters.append(s);}
    QMap<int,double> scale;const QVector<int> points{100,80,60,50,45,40,36,32,29,26,24,22,20,18,16};Table table;table.id="cup";table.name="Puchar";table.most=100;table.second=80;table.left=20-played;
    QHash<int,double> sums;
    const auto make=[&](int number,Event::Kind kind) {
        Event e;e.id=QString("%1-%2").arg(int(kind)).arg(number);e.group=QString::number(number);e.kind=kind;e.played=true;e.season=1;e.hill=QString("Hill %1").arg(number%4);e.country="AUT";e.k=120;e.hs=134;e.rounds=kind==Event::Contest?2:1;e.tables.insert("cup");
        struct One {int who;double p;};QVector<One> order;
        // The first one is always ahead by much; the ninth gets better from week to week.
        for(int i=0;i<names.size();++i)order.append({i,130-3.*i+(i==9?3.2*number:0)+((i*7+number*5)%11)*.6});
        std::sort(order.begin(),order.end(),[](const One &a,const One &b){return a.p>b.p;});
        for(int i=0;i<order.size();++i){Score s;s.id=QString::number(order[i].who);s.name=names[order[i].who];s.country=countries[order[i].who];s.place=i+1;s.points=order[i].p*e.rounds;
            for(int r=0;r<e.rounds;++r){Leap l;l.distance=100+order[i].p*.2;l.points=order[i].p;l.place=i+1;s.leaps.append(l);s.after.append(i+1);}e.scores.append(s);}
        return e;
    };
    for(int n=0;n<played;++n) {
        day.past.append(make(n,Event::Training));const auto contest=make(n,Event::Contest);day.past.append(contest);
        for(int i=0;i<contest.scores.size();++i)sums[contest.scores[i].id.toInt()]+=points[i];
        QVector<Table::Row> rows;for(auto it=sums.cbegin();it!=sums.cend();++it)rows.append({QString::number(it.key()),names[it.key()],countries[it.key()],it.value(),0});
        std::sort(rows.begin(),rows.end(),[](const Table::Row &a,const Table::Row &b){return a.points!=b.points?a.points>b.points:a.id<b.id;});for(int i=0;i<rows.size();++i)rows[i].place=i+1;
        table.rows=rows;table.steps.append({contest.id,rows});
    }
    day.today=make(played,Event::Contest);day.today.played=false;day.today.scores.clear();day.tables.append(table);day.air={true,-.8,.2,.9,.3,-.4,-1.1};
    return day;
}

static void broadcastAnalystRegressions()
{
    using namespace Broadcast;
    const auto day=broadcastSeason(8);const Forecast forecast(day);const auto &runners=forecast.runners();check(runners.size()==15,"everybody on the start list has a chance");
    double sum=0,podium=0;for(int i=0;i<runners.size();++i){sum+=forecast.win(i);podium+=forecast.podium(i);if(i)check(forecast.win(i)<=forecast.win(i-1),"the favourites come first");}
    check(std::abs(sum-1)<.001 && std::abs(podium-3)<.003,QString("one winner, three on the podium: %1, %2").arg(sum).arg(podium));
    check(runners.first().id=="0" || runners.first().id=="9","the favourite comes from the results: "+runners.first().name);
    check(forecast.win(0)<.9 && forecast.win(0)>.12,QString("no chance is certain: %1").arg(forecast.win(0)));
    { // the form that only the simulation knows has at most a fifth of the say
        auto blind=day;for(auto &s:blind.starters)s.form=s.id=="14"?100:1;const Forecast other(blind);check(Forecast::formShare<=.2,"the share of the form");
        check(other.find("14")>5,"a hidden form does not make a favourite out of the last one");
        auto fresh=day;fresh.past.clear();fresh.tables.clear();const Forecast none(fresh);check(std::abs(none.win(0)-1./15)<.05,"without results everybody has a similar chance");
    }
    check(Forecast::odds(.5)<2 && Forecast::odds(.5)>1.5 && Forecast::odds(.01)>Forecast::odds(.1) && Forecast::odds(0)<=1001,"odds follow the chance");
    const Analyst analyst(day);const auto facts=analyst.before();check(facts.size()>=15,QString("a season gives many facts: %1").arg(facts.size()));
    QSet<QString> keys;for(const auto &f:facts){keys.insert(f.key);check(!f.text.isEmpty() && !f.title.isEmpty() && !f.text.contains(QRegularExpression("%\\d")) && !f.title.contains('%'),"complete sentence: "+f.key+" "+f.title+" "+f.text);check(f.depth>=0 && f.depth<=2,"depth of "+f.key);}
    check(keys.size()>=12,QString("of many kinds: %1").arg(keys.size()));
    const auto chosen=analyst.choose(facts,4,2,{},{});QSet<QString> families;for(const auto &f:chosen)families.insert(f.family);check(chosen.size()==4 && families.size()==4,"chosen facts are about different things");
    QStringList told;for(const auto &f:chosen)told.append(f.key+":"+f.person);for(const auto &f:analyst.choose(facts,4,2,told,{}))check(!told.contains(f.key+":"+f.person),"a told story is not repeated at once: "+f.key);
    const auto wave=analyst.rising();check(wave.id=="9",QString("somebody better every week is worth watching: %1").arg(wave.id));
    const auto bets=analyst.bets();check(bets.size()>=2,"two curious bets");for(const auto &b:bets)check(!b.text.contains('%') && b.odds>1,"bet: "+b.text);
    check(Analyst::contests(1)!=Analyst::contests(3) && Analyst::contests(3)!=Analyst::contests(7) && Analyst::contests(12).startsWith("12 "),"numbers agree with their words");
    // Programme before the contest.
    const auto flag=[](const QString &country){return "flag:"+country;};
    const auto kinds=[](const QVariantList &cards){QStringList k;for(const auto &c:cards)k.append(c.toMap()["kind"].toString());return k;};
    const auto seconds=[](const QVariantList &cards){double t=0;for(const auto &c:cards){const auto m=c.toMap();const int rows=m["rows"].toList().size(),per=m["perPage"].toInt();t+=per>0?m["pageSeconds"].toDouble()*std::max(1,(rows+per-1)/per):m["seconds"].toDouble();}return t;};
    Studio television(day,flag,Studio::Television),numbers(day,flag,Studio::Numbers),brief(day,flag,Studio::Short);
    const auto usual=television.before(),rich=numbers.before(),quick=brief.before();
    for(const auto *kind:{"title","hill","weather","calendar","rows","person","fact","odds","starters"})check(kinds(usual).contains(kind),QString("the preview has the card %1").arg(kind));
    check(Studio::screens(usual)<=14 && Studio::screens(rich)<=20 && Studio::screens(quick)<=8 && Studio::screens(rich)>Studio::screens(usual),QString("a preview is not too long: %1, %2, %3 screens").arg(Studio::screens(usual)).arg(Studio::screens(rich)).arg(Studio::screens(quick)));
    check(kinds(usual).first()=="title" && kinds(usual).last()=="starters","from the hill to the start list");
    check(seconds(usual)>55 && seconds(usual)<125,QString("about a minute and a half: %1").arg(seconds(usual)));check(seconds(rich)>seconds(usual) && seconds(quick)<45,QString("longer with statistics, much shorter in brief: %1, %2").arg(seconds(rich)).arg(seconds(quick)));
    // Odds have one card; beside the favourite they stand only when that card is missing.
    const auto priced=[](const QVariantList &cards){int n=0;for(const auto &card:cards){const auto c=card.toMap();n+=c["kind"]=="odds" || (c["kind"]=="person" && c.contains("figure"));}return n;};
    check(priced(usual)==1 && priced(rich)==1 && priced(quick)==1,QString("the odds are shown once: %1, %2, %3").arg(priced(usual)).arg(priced(rich)).arg(priced(quick)));
    for(const auto &card:usual)if(const auto c=card.toMap();c["kind"]=="odds"){double least=0;for(const auto &r:c["rows"].toList()){const double win=r.toMap()["value"].toString().toDouble(),podium=r.toMap()["note"].toString().toDouble();check(win>=least && podium<=win && podium>=1,"lower odds for the better ones and for the easier task");least=win;}}
    for(const auto &list:{usual,quick})for(const auto &card:list)for(const char *word:{"przelicznik","Przelicznik"})check(!card.toMap()["text"].toString().contains(word) && !QJsonDocument::fromVariant(card.toMap()["rows"]).toJson().contains(word),"plain words about the wind");
    for(const auto &card:usual)if(const auto c=card.toMap();c["slot"]=="watch"){ // what was before and what is now
        bool recent=false,order=true;int now=0,old=0;for(const auto &x:c["form"].toList()){const bool r=x.toMap()["recent"].toBool();order=order && !(recent && !r);recent=r;(r?now:old)++;check(!x.toMap()["hill"].toString().isEmpty(),"the hill of a result");}
        check(order && now>0 && old>0,"recent results stand after the earlier ones");
    }
    // Trainings are modest. Qualifications retain the standings and full start list.
    auto training=day;training.today.kind=Event::Training;Studio modest(training,flag,Studio::Television);check(modest.before().size()<=3 && seconds(modest.before())<16,"a training begins almost at once");
    auto qualification=day;qualification.today.kind=Event::Qualification;qualification.today.advance=10;Studio between(qualification,flag,Studio::Television);const auto cards=between.before();check(kinds(cards).contains("field") && !kinds(cards).contains("odds"),"a qualification is about the advance");
    check(kinds(cards).last()=="starters" && seconds(cards)<seconds(usual),"a short qualification preview ends with the full start list");
    for(const auto &c:cards)if(c.toMap()["kind"]=="field")check(c.toMap()["starters"].toInt()==15 && c.toMap()["through"].toInt()==10 && c.toMap()["out"].toInt()==5,"who goes on and who goes home");
    auto earlier=qualification.past.last();
    earlier.kind=Event::Qualification;
    qualification.past.append(earlier);
    for(int i=15;i<80;++i) {
        Starter s;
        s.id=QString::number(i);s.name=s.id;s.number=i+1;
        qualification.starters.append(s);
    }
    Studio large(qualification,flag,Studio::Television);
    const auto programme=large.before();
    check(programme.last().toMap()["rows"].toList().size()==80,"the start list is kept in full even with a large field");
    int standings=0,previous=0;
    for(const auto &card:programme) {
        const auto c=card.toMap();
        if(c["slot"]=="table")standings=c["rows"].toList().size();
        if(c["slot"]=="qualification")previous=c["rows"].toList().size();
    }
    check(standings==5 && previous==3 && !kinds(programme).contains("person"),"five leaders and three results from the previous qualification are enough");
    // The very first event of a season: nothing is known, nothing breaks.
    auto first=broadcastSeason(0);first.tables.clear();Studio opening(first,flag,Studio::Numbers);check(kinds(opening.before()).contains("starters"),"the first contest of a season has its preview");
    Studio nothing(Day(),flag,Studio::Television);nothing.before();nothing.between(Event());nothing.ending(Event(),{});
    // After the contest: somebody comes from the ninth place to the second.
    auto now=day.past.last();now.id=day.today.id;now.group=day.today.group;now.scores[1].after={9,2};now.scores[2].after={2,3};Studio end(day,flag,Studio::Television);
    const auto ending=end.ending(now,{});check(kinds(ending).first()=="rows" && kinds(ending).contains("settled") && kinds(ending).contains("person"),"results first, then the rise and the odds: "+kinds(ending).join(","));
    const auto rows=ending.first().toMap()["rows"].toList();check(rows[1].toMap()["change"].toInt()==7 && rows[1].toMap()["best"].toBool() && !rows[2].toMap().contains("best") && rows[2].toMap()["change"].toInt()==-1,"the biggest rise stands out");
    qInfo()<<"PASS: television preview, facts, odds and cards from results only";
}

// Every card can be taken away or added, the tempo and the number of curiosities are chosen by the viewer.
static void broadcastPlanRegressions()
{
    using namespace Broadcast;
    const auto flag=[](const QString &country){return "flag:"+country;};const auto sample=SampleSeason::make({},{});
    check(sample.day.starters.size()>=12 && sample.day.past.size()>30 && sample.day.tables.size()==2 && sample.whole.scores.size()==sample.day.starters.size() && sample.half.scores.first().after.size()==1 && sample.whole.scores.first().after.size()==2,"the made-up season is complete");
    const auto make=[&](const Plan &plan,const QString &part){Studio studio(sample.day,flag,plan);return part=="before"?studio.before():part=="between"?studio.between(sample.half):studio.ending(sample.whole,sample.tables);};
    const auto slots_=[](const QVariantList &cards){QStringList list;for(const auto &c:cards)list.append(c.toMap()["slot"].toString());return list;};
    const auto lasting=[](const QVariantList &cards){double sum=0;for(const auto &c:cards)sum+=c.toMap()["seconds"].toDouble()+c.toMap()["pageSeconds"].toDouble();return sum;};
    const QVector<QPair<QString,QStringList>> parts{{"before",Plan::before()},{"between",Plan::between()},{"ending",Plan::ending()}};
    for(const auto &[part,keys]:parts)for(const auto &key:keys) {
        if(key=="break.rise")continue; // nobody can rise in the first round
        Plan all(Plan::Numbers);const bool shown=slots_(make(all,part)).contains(key);check(shown || key=="battles",QString("the card is in the programme: %1 of %2").arg(key,slots_(make(all,part)).join(",")));
        all.cards.remove(key);check(!slots_(make(all,part)).contains(key),"a card that is switched off is not shown: "+key);
        Plan one(Plan::Short);one.cards={key};const auto only=slots_(make(one,part));for(const auto &slot:only)check(slot==key || slot.isEmpty(),"nothing else is shown: "+key+" "+only.join(","));
        check(!shown || key=="battles" || only.contains(key),"a card can be added to the short style: "+key);
    }
    for(int style=0;style<3;++style) {
        Plan plan(style),quick(style),calm(style);quick.tempo=.7;calm.tempo=1.35;
        check(plan.cards==Plan::usual(style),"the usual cards of a style");
        for(const auto &part:parts){const double usual=lasting(make(plan,part.first));check(std::abs(lasting(make(quick,part.first))-usual*.7)<.1 && std::abs(lasting(make(calm,part.first))-usual*1.35)<.1,"the tempo of the cards");}
    }
    Plan few,many;few.curious=Plan::Few;many.curious=Plan::Many;check(slots_(make(few,"before")).count("facts")<=2 && slots_(make(many,"before")).count("facts")>=3,"less or more curiosities");
    Plan quiet;quiet.silent.insert(Event::Contest);for(const auto &part:parts)check(make(quiet,part.first).isEmpty(),"no cards before events that are switched off");
    Plan modest;modest.prices=false;for(const auto &c:make(modest,"before"))if(c.toMap()["slot"]=="favourite" || c.toMap()["slot"]=="watch")check(!c.toMap().contains("figure") && !c.toMap().contains("prices"),"no odds beside the favourite");
    { // in the last contest only those who can really win the standings are named
        auto last=sample.day;for(auto &t:last.tables)t.left=1;last.number=last.contests;
        for(int gap:{0,40,99}) {
            auto day=last;auto &rows=day.tables[0].rows;for(int i=0;i<rows.size();++i)rows[i].points=1000-(i?gap+i*.5:0);
            const Analyst analyst(day);const auto real=analyst.contenders(day.tables[0]);check(!real.isEmpty() && real.size()<=3,QString("a few contenders: %1").arg(real.size()));
            {auto notes=day;auto &t=notes.tables[0];t.scored=true;t.most=340;const Analyst other(notes);const auto able=other.contenders(t);check(!able.isEmpty() && able.size()<=3,"contenders by notes");if(gap==99)check(able.size()==1,"99 points of notes cannot be made up: "+able.join(", "));
                for(const auto &b:other.battles())check(b.table!=t.name || !b.fact.text.contains("wygrana daje"),"a win brings no fixed points there: "+b.fact.text);}
            if(gap==99)check(real.size()==1 && real.first()==rows.first().name,"a big lead leaves one: "+real.join(", "));
            for(const auto &b:analyst.battles())check(!b.fact.text.contains(QRegularExpression("[1-9][0-9] (zawodnik|osób|kraj)")),"no crowd of contenders: "+b.fact.text);
        }
    }
    // The choice is kept in the settings, separately for every style, and can be taken back.
    QSettings settings;settings.remove("quickUi/broadcast");
    {
        QuickAppearance first;check(!first.broadcastPlan()["own"].toBool() && first.programme().cards==Plan::usual(0),"nothing is changed at first");
        first.switchBroadcast("cards","odds",false);first.switchBroadcast("events","training",false);first.switchBroadcast("shotKinds","fans",false);first.setBroadcastPlan("tempo",2);first.setBroadcastPlan("nonsense",2);first.switchBroadcast("cards","nonsense",true);
        QuickAppearance later;const auto plan=later.programme();check(!plan.cards.contains("odds") && plan.silent==QSet<int>{Event::Training} && plan.tempo<.8 && !later.broadcastPlan()["shotKinds"].toMap()["fans"].toBool() && later.broadcastPlan()["own"].toBool(),"the choice survives a restart");
        later.setBroadcastMode(1);check(later.programme().cards==Plan::usual(1),"another style has its own cards");later.setBroadcastMode(0);check(!later.programme().cards.contains("odds"),"and the first one keeps its choice");
        later.switchBroadcast("cards","odds",true);check(later.programme().cards==Plan::usual(0),"the card comes back");later.switchBroadcast("cards","power",true);check(later.programme().cards.contains("power"),"a card of another style can be added");
        later.resetBroadcast();check(!later.broadcastPlan()["own"].toBool() && later.programme().cards==Plan::usual(0) && later.programme().silent.isEmpty() && later.programme().tempo==1,"back to the usual programme");
    }
    for(const auto &part:parts)check(QuickBroadcast::sample(part.first,Plan()).size()>=2,"the sample of the settings: "+part.first);
    qInfo()<<"PASS: the programme as the viewer wants it";
}

// A whole weekend of a real season, played in the windows of the program.
// The first standings of a calendar are the main ones of a preview: their order can be changed and the change taken back.
static void standingsOrderRegressions()
{
    SimulationSave fixture;fixture.setHills({new Hill("Order hill","POL",120,134)});CompetitionRules rules("Order");rules.setRounds({RoundInfo(50,true)});fixture.setCompetitionRules({rules});
    auto *cal=new SeasonCalendar("Order of standings");auto *event=new CompetitionInfo(fixture.getHillsReference().first());event->setRules(rules);cal->setCompetitions({event});
    auto *cup=new Classification("Cup"),*tour=new Classification("Tour");cal->getClassificationsReference()={cup,tour};
    Season season;season.setSeasonNumber(2026);season.setCalendars({cal});season.setActualCalendar(cal);fixture.setSeasons({season});fixture.setActualSeason(&fixture.getSeasonsReference().first());
    CalendarEditorTableModel model(cal,&fixture.getHillsReference(),&fixture.getCompetitionRulesReference());CalendarEditorWidget editor(&model,&cal->getClassificationsReference());editor.setSave(&fixture);QuickCalendar planner(&editor,&editor);
    const auto names=[&]{QStringList list;for(const auto &e:planner.classEntries())list.append(e.toMap()["name"].toString());return list.join(" ");};
    check(names()=="Cup Tour","the order of standings: "+names());planner.selectClass(tour->getIDStr());planner.classAction("down");check(names()=="Cup Tour","the last standings cannot go lower");
    planner.classAction("up");check(names()=="Tour Cup","standings move up: "+names());planner.classAction("up");check(names()=="Tour Cup","the first standings stay first");
    planner.undo();check(names()=="Cup Tour","the change of the order is taken back: "+names());
    planner.setLeaderBib("13abcf");check(tour->leaderBib()=="#13ABCF","HEX input is normalized");
    planner.undo();check(tour->leaderBib()=="#FFD700","bib colour is undoable");
    planner.redo();check(tour->leaderBib()=="#13ABCF","bib colour can be restored");
    IdentifiableObjectsStorage storage;
    const auto restored=[&](Classification *table){
        std::unique_ptr<Classification> copy(Classification::getFromJson(Classification::getJsonObject(table),&storage));
        return copy->leaderBib();
    };
    check(restored(tour)=="#13ABCF","custom leader bib survives save and load");
    cup->setLeaderBib("");check(restored(cup).isEmpty(),"disabled leader bib survives save and load");
    cup->setLeaderBib("#ffd700");
    Jumper leader("Adam","A","POL"),tie("Jan","B","POL"),other("Max","C","AUT");
    ClassificationSingleResult first(cup,&leader),second(cup,&tie),country(tour,QStringLiteral("POL"));
    for(auto *row:{&first,&second,&country}){row->setPosition(1);row->setPointsSum(100);}
    cup->setResults({&first,&second});tour->setClassificationType(Classification::Team);tour->setResults({&country});
    event->setSerieType(CompetitionInfo::Competition);event->setClassifications({tour,cup});
    const auto bib=[&](CompetitionInfo *e,Jumper *j){return QuickBroadcast::leaderBib(*cal,e,j);};
    check(bib(event,&leader)=="#FFD700" && bib(event,&tie)=="#FFD700" && bib(event,&other).isEmpty(),"tied leaders wear the highest priority colour");
    cal->getClassificationsReference().move(1,0);
    check(bib(event,&leader)=="#FFD700","national standings never dress individual entrants");
    event->getRulesPointer()->setCompetitionType(CompetitionRules::Team);
    check(bib(event,&leader)=="#13ABCF","country leaders use calendar priority");
    event->getRulesPointer()->setCompetitionType(CompetitionRules::Individual);
    tour->setLeaderBib("");check(bib(event,&leader)=="#FFD700","skip disabled colours");
    CompetitionInfo qualifier(event->getHill()),practice(event->getHill()),trial(event->getHill());
    qualifier.setSerieType(CompetitionInfo::Qualifications);practice.setSerieType(CompetitionInfo::Training);trial.setSerieType(CompetitionInfo::TrialRound);
    qualifier.setTrainings({&practice});event->setAdvancementCompetition(&qualifier);event->setTrialRound(&trial);
    cal->setCompetitions({&practice,&qualifier,&trial,event});
    for(auto *e:{&practice,&qualifier,&trial})check(bib(e,&leader)=="#FFD700","the parent contest decides the leader bib");
    event->setPlayed(true);check(bib(&qualifier,&leader).isEmpty(),"no leader bib after the final contest");
    event->setPlayed(false);event->setClassifications({tour});check(bib(&trial,&leader).isEmpty(),"unrelated competition has no leader bib");
    cal->setCompetitions({event});event->setTrialRound(nullptr);event->setAdvancementCompetition(nullptr);
    cup->setResults({});tour->setResults({});
    qInfo()<<"PASS: the order of standings and leader bibs in a calendar";
}

static void broadcastSeasonRegressions(MainWindow &main)
{
    const QString folder=qEnvironmentVariable("SJ_BROADCAST_GRABS");
    QTemporaryDir data;check(data.isValid(),"broadcast season storage");auto *database=GlobalDatabase::get();const auto originalSaves=database->getEditableGlobalSimulationSaves();const bool loaded=database->getLoadedSimulationSaves();
    const auto oldName=QCoreApplication::applicationName();QCoreApplication::setApplicationName("BroadcastTest-"+QUuid::createUuid().toString(QUuid::WithoutBraces));database->getEditableGlobalSimulationSaves().clear();database->setLoadedSimulationSaves(true);
    qApp->setProperty("exampleSeasonStorageRoot",data.path());main.show();main.resize(1280,800);auto *bridge=main.findChild<QuickBridge *>();bridge->refresh();
    // Only for pictures that are looked at: the language of the numbers, another size of the window and another kind of preview.
    if(!folder.isEmpty())QLocale::setDefault(QLocale(QLocale::Polish,QLocale::Poland));
    if(const auto size=qEnvironmentVariable("SJ_BROADCAST_SIZE").split('x');size.size()==2)main.resize(size[0].toInt(),size[1].toInt());
    if(qEnvironmentVariableIsSet("SJ_BROADCAST_DARK"))qApp->findChild<QuickAppearance *>()->setDark(true);
    if(qEnvironmentVariableIsSet("SJ_BROADCAST_MODE"))qApp->findChild<QuickAppearance *>()->setBroadcastMode(qEnvironmentVariableIntValue("SJ_BROADCAST_MODE"));
    QFile dump(folder.isEmpty()?data.path()+"/cards.txt":folder+"/cards.txt");check(dump.open(QIODevice::WriteOnly),"dump of the cards");QTextStream out(&dump);
#if QT_VERSION < QT_VERSION_CHECK(6,0,0)
    out.setCodec("UTF-8");
#endif

    QTimer boxes;QObject::connect(&boxes,&QTimer::timeout,&main,[&]{for(auto *w:QApplication::allWidgets())if(auto *box=qobject_cast<QMessageBox *>(w);box && box->isVisible()){qInfo()<<"MESSAGE"<<box->text().left(200);auto *answer=box->button(QMessageBox::Yes);if(!answer)answer=box->button(QMessageBox::Ok);if(answer)answer->click();else box->accept();return;}});boxes.start(30);
    bridge->launch("example");SimulationSaveManagerWindow *season=nullptr;QElapsedTimer clock;clock.start();while(!season && clock.elapsed()<30000){QTest::qWait(20);for(auto *w:main.findChildren<SimulationSaveManagerWindow *>())if(w->isVisible())season=w;}
    check(season,"the example season opens");
    const int skip=qEnvironmentVariableIntValue("SJ_BROADCAST_SKIP"),watched=qEnvironmentVariableIsSet("SJ_BROADCAST_EVENTS")?qEnvironmentVariableIntValue("SJ_BROADCAST_EVENTS"):6;
    const auto write=[&](const QString &title,const QVariantList &cards){
        out<<"\n=== "<<title<<"\n";
        for(const auto &c:cards){const auto m=c.toMap();out<<"["<<m["kind"].toString()<<"] "<<m["title"].toString()<<" | "<<m["name"].toString()<<" | "<<m["figure"].toString()<<" "<<m["unit"].toString()<<" | "<<m["text"].toString()<<" | "<<m["subtitle"].toString()<<m["note"].toString()<<"\n";
            int n=0;for(const auto &r:m["rows"].toList()){if(n++>=(m["kind"]=="starters"?3:12))break;const auto x=r.toMap();if(x.isEmpty())out<<"     - "<<r.toString()<<"\n";else{out<<"     ";for(auto it=x.cbegin();it!=x.cend();++it)if(it.key()!="flag" && it.key()!="winnerFlag")out<<it.key()<<"="<<(it.value().canConvert<QStringList>() && it.value().toString().isEmpty()?it.value().toStringList().join(", "):it.value().toString())<<"; ";out<<"\n";}}
            for(const auto &r:m["prices"].toList())out<<"     $ "<<r.toMap()["text"].toString()<<" "<<r.toMap()["value"].toString()<<"\n";for(const auto &r:m["rivals"].toList())out<<"     > "<<r.toMap()["name"].toString()<<" "<<r.toMap()["value"].toString()<<"\n";
            for(const auto &r:m["curious"].toList())out<<"     * "<<r.toMap()["text"].toString()<<" "<<r.toMap()["value"].toString()<<"\n";
            const auto text=m["text"].toString()+m["title"].toString();check(!text.contains("%1") && !text.contains("%2") && !text.contains("nan"),"complete words: "+text);}
        out.flush();
    };
    int seen=0;bool busy=false,prepared=false;int chosenSky=-1;QElapsedTimer pressed;const int chosenEvent=qEnvironmentVariableIsSet("SJ_BROADCAST_PICTURED")?qEnvironmentVariableIntValue("SJ_BROADCAST_PICTURED"):0;QSet<CompetitionManagerWindow *> done;QTimer watcher;
    QObject::connect(&watcher,&QTimer::timeout,&main,[&]{
        if(busy)return;
        if(auto windows=season->findChildren<CompetitionManagerWindow *>();!windows.isEmpty()) {
            auto *window=windows.first();if(done.contains(window) || !window->isVisible())return;
            busy=true;prepared=false;done.insert(window);auto *manager=window->getManager();const auto name=manager->getCompetitionInfo()->getHill()->getName()+" "+manager->getCompetitionInfo()->getLongSerieTypeText();
            QElapsedTimer time;time.start();const auto day=QuickBroadcast::day(*window);const auto read=time.restart();const auto before=QuickBroadcast::cards(*window,"before",0);const auto took=time.elapsed();
            check(took<1500,QString("the preview is ready soon: %1 ms, the season %2 ms").arg(took).arg(read));check(!day.starters.isEmpty() && day.season,"the day of the season is known");
            for(const auto &t:day.tables)if(!t.rows.isEmpty() && !t.steps.isEmpty())check(std::abs(t.rows.first().points-t.steps.last().top.first().points)<.05 && t.rows.first().id==t.steps.last().top.first().id,"the history of the standings ends with the standings: "+t.name);
            write(name+QString(" · TV (%1 ms)").arg(took),before);write(name+" · STATYSTYKI",QuickBroadcast::cards(*window,"before",1));write(name+" · SKRÓT",QuickBroadcast::cards(*window,"before",2));
            // The window itself: the cards lie on the 3D picture, one after another.
            const bool pictured=seen==(qEnvironmentVariableIsSet("SJ_BROADCAST_PICTURED")?qEnvironmentVariableIntValue("SJ_BROADCAST_PICTURED"):0);QQuickItem *content=nullptr,*show=nullptr;bool wheeled=false;auto *quick=scene(window);
            const auto until=[&](const std::function<bool()> &ready,int limit){QElapsedTimer t;t.start();while(!ready() && t.elapsed()<limit)QTest::qWait(20);return ready();};
            const auto watch=[&](const QString &part) {
                check(until([&]{show=item(content,"jump3DBroadcast");return show && show->property("active").toBool() && show->property("part").toString()==part;},12000),"the cards come by themselves: "+part);
                const int count=show->property("slides").toList().size();check(count>=1,"there are cards: "+part);show->setProperty("held",true);
                for(int i=0;i<count;++i) {
                    check(until([&]{return show->property("index").toInt()==i;},2000),"cards are turned by hand");QTest::qWait(folder.isEmpty()?60:1700);
                    if(!folder.isEmpty())quick->grab().save(folder+QString("/%1-%2-%3.png").arg(seen).arg(part).arg(i,2,10,QChar('0')));
                    // The wheel over a long list turns its pages and stays within it.
                    if(const auto slide=show->property("slide").toMap();!wheeled && slide["pages"].toInt()>1 && slide["page"].toInt()==1) {
                        wheeled=true;const QPointF at(quick->width()*.2,quick->height()*.72);const auto turn=[&](int delta){QWheelEvent event(at,quick->mapToGlobal(at.toPoint()),{},{0,delta},Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);QCoreApplication::sendEvent(quick,&event);};
                        turn(120);QTest::qWait(60);check(show->property("index").toInt()==i,"the wheel does not leave the list");
                        turn(-120);check(until([&]{return show->property("index").toInt()==i+1;},1000),"the wheel turns a page of a long list");turn(120);check(until([&]{return show->property("index").toInt()==i;},1000),"and back");
                    }
                    if(i<count-1)QMetaObject::invokeMethod(show,"next");
                }
                if(part=="before") { // the settings over the preview: a card is switched off there and the preview begins again without it
                    auto *style=qApp->findChild<QuickAppearance *>();const auto has=[&](const QString &slot){for(const auto &s:show->property("slides").toList())if(s.toMap()["card"].toMap()["slot"]==slot)return true;return false;};
                    QMetaObject::invokeMethod(show,"customizeRequested");QQuickItem *sample=nullptr;
                    check(until([&]{sample=item(content,"broadcastSample");return sample && sample->property("active").toBool();},4000),"the settings show a sample");
                    check(show->property("held").toBool(),"the preview waits behind the settings");const int all=sample->property("slides").toList().size();QTest::qWait(folder.isEmpty()?100:900);
                    if(!folder.isEmpty())quick->grab().save(folder+"/settings-1.png");
                    const QString slot=has("hill")?"hill":has("weather")?"weather":"last";check(all>=3 && has(slot),"cards of the preview");
                    QMetaObject::invokeMethod(item(content,"broadcastCard-"+slot),"clicked");check(until([&]{for(const auto &s:sample->property("slides").toList())if(s.toMap()["card"].toMap()["slot"]==slot)return false;return sample->property("slides").toList().size()>2;},2000) && !style->programme().cards.contains(slot),"the sample follows the choice"); // another card may take its place
                    QMetaObject::invokeMethod(item(content,"broadcastCard-power"),"clicked");check(until([&]{return sample->property("card").toMap()["slot"]=="power";},2000) || style->broadcastMode()==1,"a new card is shown at once");
                    if(!folder.isEmpty()){QTest::qWait(900);quick->grab().save(folder+"/settings-2.png");QMetaObject::invokeMethod(item(content,"broadcastPart-2"),"clicked");QTest::qWait(1200);quick->grab().save(folder+"/settings-3.png");}
                    QMetaObject::invokeMethod(item(content,"broadcastReset"),"clicked");check(until([&]{return !style->broadcastPlan()["own"].toBool();},1000),"the usual cards come back");
                    style->switchBroadcast("cards",slot,false);
                    QMetaObject::invokeMethod(item(content,"broadcastDone"),"clicked");check(until([&]{return !item(content,"broadcastSample") && show->property("active").toBool() && !has(slot);},4000),"the preview begins again without the card");
                    style->resetBroadcast();
                }
                QMetaObject::invokeMethod(show,"end",Q_ARG(QVariant,false));check(!show->property("active").toBool(),"the cards leave the picture");
            };
            if(pictured) {
                content=quick->quickWindow()->contentItem();check(item(content,"raceJump3D"),"the 3D view is offered");const auto view=[&]{return qobject_cast<Jump3DView *>(item(content,"jump3DScene"));};
                using Shot=Jump3D::ProgrammeShot;qApp->setProperty("jump3DShots",QVariantList{int(Shot::Fans),int(Shot::Forerunner),int(Shot::Flight),int(Shot::ForerunnerEyes)});
                // Chosen on the screen before the competition: the view opens by itself, in the chosen weather.
                check(until([&]{return view();},8000),"the competition begins in 3D at once");until([&]{return view() && view()->ready();},60000);check(view()->presenting(),"the hill is shown behind the cards");check(chosenSky<0 || view()->environment()["weather"].toInt()==chosenSky,"the weather chosen before the competition");if(const auto hour=qEnvironmentVariable("SJ_BROADCAST_HOUR");!hour.isEmpty())view()->setScenery(hour);
                watch("before");check(!view()->presenting(),"and leaves the place to the jumps");
                check(until([&]{return view() && view()->waiting();},8000),"then the first athlete sits on the beam");
                // One jump is watched, the rest of the round passes quickly.
                check(until([&]{auto *go=item(content,"jump3DPrimary");return go && go->isEnabled();},8000),"the athlete may go");QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");check(until([&]{return view()->hasJump();},20000),QString("the first jump: waiting %1, stage %2, the button %3 %4").arg(view()->waiting()).arg(window->getLiveStage()).arg(item(content,"jump3DPrimary")->isEnabled()).arg(item(content,"jump3DPrimary")->property("text").toString()));view()->skipToResult();until([&]{return !view()->playing() && window->getLiveStage()==0;},20000);
                QObject *flow=nullptr;for(auto *o:quick->rootObject()->findChildren<QObject *>("jump3DWindow"))flow=o;check(flow,"the window of the 3D view");
                const auto simulate=[&](const QString &part,int count){check(until([&]{return flow->property("canJump").toBool();},20000),"the jumps may be simulated: "+part);QMetaObject::invokeMethod(flow,"simulate",Q_ARG(QVariant,part),Q_ARG(QVariant,count));check(until([&]{return !flow->property("simulating").toBool();},60000),"the simulation ends: "+part);};
                auto *teams=dynamic_cast<TeamCompetitionManager *>(manager);
                if(!teams && static_cast<IndividualCompetitionManager *>(manager)->getActualRoundJumpersReference().size()>8) {
                    const int at=manager->getActualStartListIndex();simulate("jumps",3);check(manager->getActualStartListIndex()==at+3,QString("three jumps are simulated in the 3D view: %1 after %2").arg(manager->getActualStartListIndex()).arg(at));
                    check(until([&]{return view()->waiting();},20000),"and the next athlete sits on the beam");
                }
                const int round=manager->getActualRound();simulate("round",0);check(manager->checkRoundEnd() && manager->getActualRound()==round,"the whole round is simulated in the 3D view");
                if(!manager->checkCompetitionEnd()) {
                    QTest::qWait(1500);check(!show->property("active").toBool(),"the break waits for its button");
                    check(until([&]{auto *go=item(content,"jump3DPrimary");return go && go->isEnabled();},8000),"the button of the next round");QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");
                    watch("between");check(until([&]{return manager->getActualRound()==round+1;},4000),"the next round begins after the cards");check(!window->automaticPlayback(),"and waits for the first jump");
                    if(manager->getActualRound()==manager->effectiveRoundsCount())simulate("competition",0);
                }
            }
            int guard=0;const bool step=qEnvironmentVariableIsSet("SJ_BROADCAST_STEP");if(step)GlobalAppSettings::get()->setLiveCompetition(false); // jump after jump
            while(!manager->checkCompetitionEnd() && guard++<900) {
                if(manager->checkRoundEnd() || (dynamic_cast<TeamCompetitionManager *>(manager) && static_cast<TeamCompetitionManager *>(manager)->checkGroupEnd())) {
                    if(manager->checkRoundEnd()) {
                        const auto now=QuickBroadcast::now(*window);int through=0;for(const auto &s:now.scores)if(!s.out && now.advance>0 && s.place<=now.advance)++through;
                        write(name+QString(" · PRZERWA, dalej %1 z %2").arg(now.advance).arg(now.scores.size()),QuickBroadcast::cards(*window,"between",0));if(now.advance>0)check(through>=std::min(now.advance,int(now.scores.size())),"the line of the advance");
                    }
                    check(QMetaObject::invokeMethod(window->findChild<QPushButton *>("pushButton_goToNext"),"click"),"next round");
                } else if(step){QMetaObject::invokeMethod(window,"on_pushButton_jump_clicked");QTest::qWait(1);}
                else window->autoSimulateRound();
                QCoreApplication::processEvents();
            }
            check(manager->checkCompetitionEnd(),"the event ends: "+name);
            if(const auto end=QuickBroadcast::now(*window);manager->getCompetitionRules()->getRoundsReference().size()>1) { // the arrows of the tables tell the same as the cards
                int same=0,other=0;QString which;const auto &list=manager->getResults()->getResultsReference();
                for(const auto &r:list)for(const auto &s:end.scores)if((r.getJumper() && s.id==r.getJumper()->getIDStr()) || (r.getTeam() && s.id==CountryCodes::toFis(r.getTeam()->getCountryCode()))) {
                    if(s.after.size()<2 || s.out)continue;
                    const int change=s.after[s.after.size()-2]-s.after.last(),shown=PlaceMovement::sincePreviousRound(*manager->getResults(),r);if(s.after.size()==end.rounds && change==shown)++same;else if(s.after.size()==end.rounds){++other;which+=QString(" %1: %2->%3, place %4, %5 points, the table tells %6;").arg(s.name).arg(s.after[s.after.size()-2]).arg(s.after.last()).arg(r.getPosition()).arg(s.points,0,'f',3).arg(shown);}
                }
                // The reset-points fixture ends in a four-person final. Check all four there.
                const int finalists=manager->getCompetitionRules()->getRoundsReference().last().getCount();
                check(same>=(finalists>0?qMin(6,finalists):6) && other==0,QString("arrows in the tables: %1 the same, %2 different").arg(same).arg(other)+which);
            }
            write(name+" · KONIEC",QuickBroadcast::cards(*window,"ending",0));
            if(pictured){watch("ending");const auto view=qobject_cast<Jump3DView *>(item(content,"jump3DScene"));if(manager->getCompetitionInfo()->getSerieType()==CompetitionInfo::Competition)check(until([&]{return view->celebrating();},6000),"the podium comes after the results");}
            for(const auto &m:QuickBroadcast::moved(*window))for(const auto &r:m.rows)check(r.gained<=r.points+.01,"gained points belong to the sum");
            ++seen;busy=false;window->done(QDialog::Accepted);return;
        }
        for(auto *config:season->findChildren<CompetitionConfigWindow *>())if(config->isVisible() && prepared){check(pressed.elapsed()<20000,"the button begins the competition");return;}
        else if(config->isVisible() && seen==chosenEvent && !folder.contains("plain")) {
            // One screen: how it is played and in what weather, then the button.
            busy=true;prepared=true;auto *quick=scene(config);auto *style=qApp->findChild<QuickAppearance *>();const auto wait=[&](const std::function<bool()> &ready,int limit=4000){QElapsedTimer t;t.start();while(!ready() && t.elapsed()<limit)QTest::qWait(20);return ready();};
            const auto part=[&](const char *name){return item(quick->quickWindow()->contentItem(),name);};const auto caption=[&]{auto *go=part("startCompetition");return go?go->property("text").toString():QString();};
            check(wait([&]{return part("playWay3D") && part("playWayTables") && part("startCompetition") && part("startCompetition")->isEnabled();}),"the two ways of playing and the button");
            QMetaObject::invokeMethod(part("playWayTables"),"clicked");check(wait([&]{return !style->playIn3D() && caption()=="Rozegraj" && !part("jump3DWeather");}),"in tables the sky is not asked for: "+caption());
            if(!folder.isEmpty()){QTest::qWait(400);quick->grab().save(folder+"/start-tables.png");}
            QMetaObject::invokeMethod(part("playWay3D"),"clicked");check(wait([&]{return style->playIn3D() && caption()=="Rozegraj w 3D" && part("jump3DWeather") && part("jump3DScenery");}),"in 3D the time of the day and the weather belong to it: "+caption());
            if(auto *weather=config->getWeatherSetup()) {
                check(part("startWind"),"the wind is chosen on the first screen");QMetaObject::invokeMethod(part("startWind"),"activated",Q_ARG(int,5));
                check(wait([&]{return weather->values()["preset"].toInt()==4 && part("startWind")->property("currentIndex").toInt()==5;}),"a scenario of the wind");
                QMetaObject::invokeMethod(part("startWindRandom"),"clicked");check(wait([&]{return weather->values()["preset"].toInt()!=4;}),"and the usual wind of the hill");
            }
            if(!folder.isEmpty()){QTest::qWait(600);quick->grab().save(folder+"/start-3d.png");}
            if(folder.isEmpty()) { // the sky of this competition only
                QMetaObject::invokeMethod(part("jump3DWeather"),"activated",Q_ARG(int,3));check(wait([&]{return part("jump3DWeather")->property("currentIndex").toInt()==3;}),"the weather of the picture");chosenSky=4;
            }
            check(wait([&]{return part("startCompetition")->isEnabled();}),"the button is ready");QMetaObject::invokeMethod(part("startCompetition"),"clicked");pressed.start();busy=false;return;
        }
        for(auto *config:season->findChildren<CompetitionConfigWindow *>())if(config->isVisible()){busy=true;QMetaObject::invokeMethod(config,"on_pushButton_submit_clicked",Qt::DirectConnection);busy=false;return;}
    });watcher.start(30);
    qInfo()<<"season open after"<<clock.elapsed();clock.restart();check(season->simulateSeasonEvents(skip?skip:7)==(skip?skip:7),"a few events are played before");
    if(qEnvironmentVariableIsSet("SJ_BROADCAST_CONTEST"))for(int i=0;i<60;++i){auto *next=season->getSimulationSave()->getNextCompetition();if(!next || (next->getSerieType()==CompetitionInfo::Competition && next->getRules().getCompetitionType()==(qEnvironmentVariable("SJ_BROADCAST_CONTEST")=="team"?CompetitionRules::Team:CompetitionRules::Individual)))break;season->simulateSeasonEvents(1);}
    if(const QString file=qEnvironmentVariable("SJ_BROADCAST_SEASON");!file.isEmpty()) { // results of the season, for choosing the weights of the forecast
        QJsonArray list;auto *calendar=season->getSimulationSave()->getActualSeason()->getActualCalendar();
        for(auto *e:calendar->getCompetitionsReference())if(e->getPlayed()) {
            const auto x=QuickBroadcast::event(*e,1);auto *owner=calendar->getMainCompetitionForEvent(e);QJsonArray scores;
            for(const auto &one:x.team?x.members:x.scores){QJsonArray points;for(const auto &l:one.leaps)points.append(l.valid?QJsonValue(l.points):QJsonValue());scores.append(QJsonArray{one.id,one.place,points});}
            list.append(QJsonObject{{"kind",int(x.kind)},{"group",owner?owner->getIDStr():x.id},{"id",x.id},{"team",x.team},{"rounds",x.rounds},{"hs",x.hs},{"scores",scores}});
        }
        QFile out(file);check(out.open(QIODevice::WriteOnly),"season results");out.write(QJsonDocument(list).toJson(QJsonDocument::Compact));
    }
    qInfo()<<"played before in"<<clock.elapsed();
    for(int i=0;i<watched;++i){const int before=seen;QMetaObject::invokeMethod(season,"on_pushButton_competitionConfig_clicked",Qt::DirectConnection);check(seen==before+1,"one event is played in the windows");}
    { // Pairs, then four rounds that begin from zero: the groups of the first round are still there in every later break.
        auto *save=season->getSimulationSave();const auto wanted=[&]{auto *next=save->getNextCompetition();return next && next->getSerieType()==CompetitionInfo::Competition && next->getRules().getCompetitionType()==CompetitionRules::Individual;};
        for(int i=0;i<60 && save->getNextCompetition() && !wanted();++i)season->simulateSeasonEvents(1);
        if(wanted() && (qEnvironmentVariableIsEmpty("SJ_BROADCAST_GRABS") || qEnvironmentVariableIsSet("SJ_BROADCAST_RESETS"))) {
            // "50k2/1" is a round of 50 in groups of two, one goes on; "r" begins from zero.
            const auto plan=qEnvironmentVariable("SJ_BROADCAST_RESETS","50k2/1 30r 24r 16rk2/1 12r 8r 4r").split(' ');QVector<RoundInfo> rounds;
            for(const auto &text:plan) {
                static const QRegularExpression form("^(\\d+)(r?)(?:k(\\d+)/(\\d+))?$");const auto m=form.match(text);RoundInfo round(m.captured(1).toInt(),true);round.setResetPoints(!m.captured(2).isEmpty());
                if(!m.captured(3).isEmpty()){round.setKO(true);round.setCountInKOGroup(m.captured(3).toInt());round.setAdvancingFromKOGroup(m.captured(4).toInt());round.setKoGroupsSelectionType(KOGroup::Classic);}
                rounds.append(round);
            }
            auto rules=save->getNextCompetition()->getRules();rules.setRounds(rounds);save->getNextCompetition()->setRules(rules);const int before=seen;qApp->setProperty("playIn3D",qEnvironmentVariableIsSet("SJ_BROADCAST_PICTURED")?QVariant(true):QVariant());
            QMetaObject::invokeMethod(season,"on_pushButton_competitionConfig_clicked",Qt::DirectConnection);check(seen==before+1,"a contest in many rounds with the points reset before each");
        }
    }
    watcher.stop();out.flush();
    QSettings().clear();season->reject();QTest::qWait(80);qDeleteAll(database->getEditableGlobalSimulationSaves());database->getEditableGlobalSimulationSaves()=originalSaves;database->setLoadedSimulationSaves(loaded);QCoreApplication::setApplicationName(oldName);qApp->setProperty("exampleSeasonStorageRoot",{});
    qInfo()<<"PASS: previews, breaks and endings of a real season";
}
