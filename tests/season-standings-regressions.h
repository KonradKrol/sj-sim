#pragma once
#include "../source/seasons/VirtualStandings.h"
#include "../source/UI/Quick/QuickRaceStandings.h"

// The standings of the season during a competition: every athlete gets the worst place that is still possible.
static void seasonStandingsRegressions(MainWindow &main) {
    constexpr int Count=18;
    QVector<Jumper> athletes;athletes.reserve(Count);QVector<Jumper *> pointers;QString error;
    const QStringList names{"Adam Nowak","Jan Kowalski","Piotr Zieliński","Johann Huber","Stefan Gruber","Ryoyu Sato","Halvor Berg","Marius Dahl","Karl Weber","Andreas Schmidt","Timi Novak","Anže Kos","Daniel Tande","Kamil Wolny","Dawid Lis","Peter Horvat","Simon Egger","Robert Vik"};
    const QStringList countries{"POL","POL","POL","AUT","AUT","JPN","NOR","NOR","GER","GER","SLO","SLO","NOR","POL","POL","SLO","SUI","NOR"};
    for(int i=0;i<Count;++i) {
        auto profile=AthleteProfile::create();profile.name=names[i].section(' ',0,0);profile.surname=names[i].section(' ',1);profile.country=countries[i];profile.personalBest=500;
        Jumper jumper;check(jumper.setSimulationProfile(profile,error),"season athlete fixture");athletes.append(jumper);pointers.append(&athletes.last());
    }
    auto profile=HillProfile::create();profile.name="Engelberg";profile.k=125;profile.hs=140;profile.record=500;profile.pointsAtK=HillProfile::automaticPointsAtK(125);profile.pointsPerMetre=HillProfile::automaticPointsPerMetre(125);
    Hill hill;check(hill.setSimulationProfile(profile,error),"season hill fixture");
    CompetitionInfo info(&hill);CompetitionRules rules;rules.setCompetitionType(CompetitionRules::Individual);
    rules.setHasDsq(false);rules.setHasJudgesPoints(true);rules.setHasWindCompensations(true);rules.setHasGateCompensations(true);rules.setWindAverageCalculatingType(WindsCalculator::Original);
    rules.setRounds({RoundInfo(Count,true),RoundInfo(10,true)});info.setRules(rules);
    Classification cup("Puchar Świata"),total("Suma punktów za skoki"),nations("Puchar Narodów");
    QMap<int,double> points;const QVector<int> scale{100,80,60,50,45,40,36,32,29,26,24,22,20,18,16,15,14,13};for(int i=0;i<scale.size();++i)points.insert(i+1,scale[i]);
    cup.setPointsForPlaces(points);total.setPunctationType(Classification::CompetitionPoints);nations.setClassificationType(Classification::Team);nations.setAltPointsForPlaces(points);
    for(auto *classification:{&cup,&total}) {
        for(int i=0;i<Count-2;++i){auto row=std::make_unique<ClassificationSingleResult>(classification,pointers[i]);row->setPointsSum(200-9*i);classification->getResultsReference().append(classification->ownResult(std::move(row)));}
        classification->sortInDescendingOrder();
    }
    for(const auto &country:{"POL","AUT","NOR"}){auto row=std::make_unique<ClassificationSingleResult>(&nations,QString(country));row->setPointsSum(500);nations.getResultsReference().append(nations.ownResult(std::move(row)));}
    nations.sortInDescendingOrder();
    info.setClassifications({&cup,&total,&nations});
    IndividualCompetitionManager manager;manager.setCompetitionInfo(&info);manager.setCompetitionRules(info.getRulesPointer());manager.setResults(&info.getResultsReference());
    manager.setActualRound(1);manager.setActualGate(12);manager.getRoundsStartingGatesReference().append(12);
    info.getRoundsKOGroupsReference().append(QVector<KOGroup>());manager.getRoundsKOGroupsReference().append(&info.getRoundsKOGroupsReference().first());
    QVector<Jumper *> order=pointers;std::reverse(order.begin(),order.end());
    manager.setFirstRoundJumpers(order);manager.setupStartListStatusesForActualRound();manager.setActualStartListIndex(0);manager.setActualJumperToNextUnfinished();
    SimulationWeatherSetup setup;setup.setHill(profile);setup.applyPreset(2);
    GlobalAppSettings::get()->setLiveCompetition(false);QSettings().remove("quickUi/virtualStandings");
    CompetitionManagerWindow window(&manager,&main,false);window.bindWeatherSetup(&setup,4242);window.resize(1280,800);window.show();QTest::qWait(400);
    auto *bridge=window.findChild<QuickBridge *>();auto *quick=scene(&window);auto *content=quick->quickWindow()->contentItem();
    QTimer dialogs;QObject::connect(&dialogs,&QTimer::timeout,&window,[]{for(auto *widget:QApplication::topLevelWidgets())if(auto *box=qobject_cast<QMessageBox *>(widget);box && box->isVisible()) {
        auto *answer=box->button(QMessageBox::Yes);if(!answer)answer=box->button(QMessageBox::Ok);if(answer)answer->click();else box->accept();}});dialogs.start(20);
    const auto season=[&]{return bridge->context().value("seasonStandings").toMap();};
    const auto row=[&](const QVector<VirtualStandings::Row> &rows,const Jumper *jumper){for(const auto &entry:rows)if(entry.jumper==jumper)return entry;return VirtualStandings::Row();};
    bridge->refresh();check(season()["names"].toStringList()==QStringList({"Puchar Świata","Suma punktów za skoki","Puchar Narodów"}) && !season().contains("rows"),"the virtual standings are offered, but off");
    check(item(content,"raceStartList")->isVisible() && !item(content,"raceSeasonStandings")->isVisible(),"the start list is shown as usual");
    const auto jump=[&]{check(QMetaObject::invokeMethod(&window,"on_pushButton_jump_clicked",Qt::DirectConnection),"season jump");};
    for(int i=0;i<7;++i)jump();
    // Seven have jumped, eleven are still to go: the seventh place may still become the eighteenth.
    auto rows=VirtualStandings::rows(cup,manager);const auto ranked=QuickRaceStandings::ranking(manager);check(ranked.size()==7,"seven results");
    for(const auto *result:ranked) {
        const auto entry=row(rows,result->getJumper());const int worst=result->getPosition()+Count-7;
        const int index=pointers.indexOf(result->getJumper());const double before=index<Count-2?200-9*index:0;
        check(entry.gained==points.value(worst) && entry.points==before+points.value(worst) && !entry.waiting,"points of the worst place that is still possible");
        check(entry.before==(index<Count-2?index+1:0),"the place before the competition");
    }
    check(row(rows,pointers[0]).waiting && row(rows,pointers[0]).gained==0 && row(rows,pointers[0]).points==200,"nothing yet for those who have not jumped");
    rows=VirtualStandings::rows(total,manager);check(qFuzzyCompare(row(rows,ranked.first()->getJumper()).gained,ranked.first()->getPointsSum()),"points of the jump itself in standings of points");
    const auto teams=VirtualStandings::rows(nations,manager);double sum=0;for(const auto &entry:teams)sum+=entry.gained;double expected=0;for(const auto *result:ranked)expected+=points.value(result->getPosition()+Count-7);
    check(qAbs(sum-expected)<1e-6,"countries get the points of their athletes");
    QMetaObject::invokeMethod(item(content,"raceSeasonTitle"),"clicked");bridge->refresh();QTest::qWait(500);
    check(item(content,"raceSeasonStandings")->isVisible() && season()["rows"].toList().size()>=Count-2,"the standings take the place of the start list");
    const auto folder=qEnvironmentVariable("SJ_SMOKE_PICTURES");if(!folder.isEmpty())quick->grabFramebuffer().save(folder+"/season-standings.png");
    while(!manager.checkRoundEnd())jump();
    rows=VirtualStandings::rows(cup,manager);for(const auto *result:QuickRaceStandings::ranking(manager))check(row(rows,result->getJumper()).gained==points.value(result->getPosition()),"after the round the places are certain");
    auto *next=window.findChild<QPushButton *>("pushButton_goToNext");next->click();QTest::qWait(300);
    check(manager.getActualRound()==2,"second round");jump();jump();
    rows=VirtualStandings::rows(cup,manager);int waiting=0,tenth=0;
    for(const auto &entry:rows){waiting+=entry.waiting;tenth+=entry.waiting && entry.gained==points.value(10);}
    check(waiting==8 && tenth==8,"those who wait for their second jump may still be the last ones of the round");
    for(const auto *result:QuickRaceStandings::ranking(manager))if(result->getJumps().size()==1 && result->getPosition()>10)check(!row(rows,result->getJumper()).waiting && row(rows,result->getJumper()).gained==points.value(result->getPosition()),"the place of those who are out is certain");
    bridge->chooseVirtualStandings(nations.getIDStr());QTest::qWait(300);bridge->refresh();check(season()["selected"].toInt()==2,"another classification");
    if(!folder.isEmpty())quick->grabFramebuffer().save(folder+"/season-nations.png");
    QMetaObject::invokeMethod(item(content,"raceStartListTitle"),"clicked");QTest::qWait(100);check(item(content,"raceStartList")->isVisible(),"back to the start list");
    // In the 3D window the same standings take the place of the results, until they are switched off again.
    main.resize(1240,790);main.show();const auto shown=[&](const char *name){auto *found=item(content,name);return found && found->isVisible();};
    const auto waitFor=[&](const std::function<bool()> &ready,int limit){QElapsedTimer timer;timer.start();while(!ready() && timer.elapsed()<limit)QTest::qWait(20);return ready();};
    QMetaObject::invokeMethod(item(content,"raceJump3D"),"clicked");check(waitFor([&]{return shown("jump3DSeasonButton");},12000) && !shown("jump3DSeason"),"the 3D window offers the standings of the season, switched off");
    QMetaObject::invokeMethod(item(content,"jump3DSeasonButton"),"clicked");check(waitFor([&]{return shown("jump3DSeason");},4000),"they appear over the picture");QTest::qWait(1500);
    if(!folder.isEmpty())quick->grab().save(folder+"/season-3d.png");
    QMetaObject::invokeMethod(item(content,"jump3DSeasonButton"),"clicked");check(waitFor([&]{return !shown("jump3DSeason");},4000),"and go away");
    // The lists on the picture can be read further than the first places, the camera does not move then.
    auto *scene=item(content,"jump3DScene");const auto wheel=[&](QQuickItem *over,int delta) {
        const QPointF at=over->mapToScene({over->width()/2,over->height()/2});QWheelEvent event(at,quick->mapToGlobal(at.toPoint()),{},{0,delta},Qt::NoButton,Qt::NoModifier,Qt::NoScrollPhase,false);QCoreApplication::sendEvent(quick,&event);};
    const auto readable=[&](const char *name,const char *reading,const char *button) {
        auto *board=item(content,name),*reader=item(content,reading);check(board && reader,"the list has a reader");
        if(!board->isVisible())QMetaObject::invokeMethod(item(content,button),"clicked");
        check(waitFor([&]{return board->isVisible() && board->opacity()>.9;},4000),QString("the list is shown: ")+name);
        board->setProperty("longest",4);QTest::qWait(300);const int all=board->property("rows").toList().size();check(all>4 && reader->property("longer").toBool(),QString("there is more to read: %1 %2").arg(name).arg(all));
        const double zoom=scene->property("zoom").toDouble(),height=board->height(),width=board->width();check(reader->property("first").toInt()==0,"it begins with the first place");
        wheel(board,-120);check(waitFor([&]{return reader->property("first").toInt()==std::min(3,all-4);},2000),QString("the wheel moves the list: %1 %2").arg(name).arg(reader->property("first").toInt()));
        if(!folder.isEmpty())quick->grab().save(folder+"/scroll-"+name+".png");
        bridge->refresh();QTest::qWait(150);check(reader->property("first").toInt()==std::min(3,all-4),"new data do not take the reader away");
        for(int i=0;i<20;++i)wheel(board,-120);check(waitFor([&]{return reader->property("first").toInt()==all-4;},2000),QString("to the last place: %1 %2 of %3").arg(name).arg(reader->property("first").toInt()).arg(all));
        check(qFuzzyCompare(scene->property("zoom").toDouble(),zoom),"the camera stays where it is");
        check(std::abs(board->height()-height)<1 && std::abs(board->width()-width)<1,QString("reading does not change the size of the list: %1 %2 -> %3").arg(name).arg(height).arg(board->height()));
        wheel(board,120*20);check(waitFor([&]{return reader->property("first").toInt()==0;},2000),"and back to the first one");
        wheel(board,-120);check(waitFor([&]{return reader->property("first").toInt()==0 && !reader->property("reading").toBool();},9000),"a list that nobody reads goes back by itself");
        board->setProperty("longest",12);
    };
    readable("jump3DStandings","jump3DStandingsReader","jump3DTable");readable("jump3DStartList","jump3DStartListReader","jump3DStartListButton");readable("jump3DSeason","jump3DSeasonReader","jump3DSeasonButton");
    QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");waitFor([&]{return !shown("jump3DSeasonButton");},4000);
    info.setClassifications({});
    qInfo()<<"PASS: virtual standings of the season";
}
