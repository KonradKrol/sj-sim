// A competition saved after one of its rounds is the same competition when it is taken up again.
static void pausedCompetitionRegressions(MainWindow &main)
{
    QTemporaryDir data;check(data.isValid(),"storage of the season");auto *database=GlobalDatabase::get();const auto originalSaves=database->getEditableGlobalSimulationSaves();const bool loaded=database->getLoadedSimulationSaves();
    const auto oldName=QCoreApplication::applicationName();QCoreApplication::setApplicationName("PausedTest-"+QUuid::createUuid().toString(QUuid::WithoutBraces));database->getEditableGlobalSimulationSaves().clear();database->setLoadedSimulationSaves(true);
    qApp->setProperty("exampleSeasonStorageRoot",data.path());main.show();main.resize(1280,800);auto *bridge=main.findChild<QuickBridge *>();bridge->refresh();
    QString pressed="Wyjdź bez zapisywania";QStringList told;
    QTimer boxes;QObject::connect(&boxes,&QTimer::timeout,&main,[&]{for(auto *w:QApplication::allWidgets())if(auto *box=qobject_cast<QMessageBox *>(w);box && box->isVisible()){
        told.append(box->text());for(auto *button:box->buttons())if(button->text()==pressed){button->click();return;}
        auto *answer=box->button(QMessageBox::Yes);if(!answer)answer=box->button(QMessageBox::Ok);if(answer)answer->click();else box->accept();return;}});boxes.start(20);
    bridge->launch("example");SimulationSaveManagerWindow *season=nullptr;QElapsedTimer clock;clock.start();while(!season && clock.elapsed()<30000){QTest::qWait(20);for(auto *w:main.findChildren<SimulationSaveManagerWindow *>())if(w->isVisible())season=w;}
    check(season,"the example season opens");auto *save=season->getSimulationSave();

    std::function<void(CompetitionManagerWindow *)> act;QSet<CompetitionManagerWindow *> done;bool busy=false;int opened=0,settings=0;QTimer watcher;
    QObject::connect(&watcher,&QTimer::timeout,&main,[&]{
        if(busy)return;
        for(auto *window:season->findChildren<CompetitionManagerWindow *>())if(window->isVisible() && !done.contains(window)){busy=true;++opened;done.insert(window);act(window);busy=false;return;}
        for(auto *config:season->findChildren<CompetitionConfigWindow *>())if(config->isVisible()){busy=true;++settings;if(settings>40)check(false,"the preparation lets the competition begin: "+(told.isEmpty()?QString():told.last()));QMetaObject::invokeMethod(config,"on_pushButton_submit_clicked",Qt::DirectConnection);busy=false;return;}
    });watcher.start(30);
    const auto play=[&](std::function<void(CompetitionManagerWindow *)> what){act=std::move(what);done.clear();const int before=opened;QMetaObject::invokeMethod(season,"on_pushButton_competitionConfig_clicked",Qt::DirectConnection);check(opened==before+1,"the competition opens");};
    // Every jump with its points, in an order that does not depend on ties.
    const auto score=[](CompetitionInfo &event){
        QMap<QString,QJsonObject> all;for(const auto &value:CompetitionInfo::getJsonObject(event)["results"].toObject()["results"].toArray()){auto one=value.toObject();all[one["jumper-id"].toString()+one["team-id"].toString()]=one;}
        QJsonArray list;for(const auto &one:all)list.append(one);return list;
    };
    const auto jumps=[](CompetitionInfo &event){QStringList list;for(const auto &r:event.getResultsReference().getResultsReference())for(const auto &j:r.getJumps())list.append(QString("%1 %2 %3 %4").arg(j.getJumper()?j.getJumper()->getIDStr():QString()).arg(j.getDistance()).arg(j.getPoints()).arg(j.getGate()));list.sort();return list;};
    const auto started=[](CompetitionManagerWindow &window){QStringList list;for(const auto &s:window.getManager()->getStartListStatusesReference())list.append(s.getJumper()->getIDStr());return list;};
    const auto next=[](CompetitionManagerWindow &window){auto *button=window.findChild<QPushButton *>("pushButton_goToNext");check(button && button->isEnabled(),"the way to the next round is open");button->click();QTest::qWait(30);};
    const auto simulate=[](CompetitionManagerWindow &window,const QString &part,int count=1){window.setJump3DOpen(true);window.simulateIn3D(part,count);window.setJump3DOpen(false);};
    const auto wait=[&](const std::function<bool()> &ready,int limit){QElapsedTimer t;t.start();while(!ready() && t.elapsed()<limit)QTest::qWait(20);return ready();};

    struct Plan {QString name;bool team;QString rounds;};
    for(const auto &plan:QVector<Plan>{{"pairs and points from zero",false,"50k2/1 30r 10r"},{"groups of five",false,"50k5/2 25r 10"},{"teams",true,""}}) {
        if(qEnvironmentVariableIsSet("SJ_PLAN") && !plan.name.startsWith(qEnvironmentVariable("SJ_PLAN")))continue;
        for(int i=0;i<80 && save->getNextCompetition() && !(save->getNextCompetition()->getSerieType()==CompetitionInfo::Competition && (save->getNextCompetition()->getRules().getCompetitionType()==CompetitionRules::Team)==plan.team);++i)season->simulateSeasonEvents(1);
        auto *event=save->getNextCompetition();check(event && !event->getPlayed(),"a competition for: "+plan.name);if(!event)continue;
        if(!plan.rounds.isEmpty()) {
            QVector<RoundInfo> rounds;
            for(const auto &text:plan.rounds.split(' ')) {
                static const QRegularExpression form("^(\\d+)(r?)(?:k(\\d+)/(\\d+))?$");const auto m=form.match(text);RoundInfo round(m.captured(1).toInt(),true);round.setResetPoints(!m.captured(2).isEmpty());
                if(!m.captured(3).isEmpty()){round.setKO(true);round.setCountInKOGroup(m.captured(3).toInt());round.setAdvancingFromKOGroup(m.captured(4).toInt());round.setKoGroupsSelectionType(KOGroup::Classic);}
                rounds.append(round);
            }
            auto rules=event->getRules();rules.setRounds(rounds);event->setRules(rules);
        }
        const int count=event->getRulesPointer()->getRoundsReference().size();check(count>=2,"more than one round: "+plan.name);
        QJsonArray first;QStringList second,later,bests;int gate=0;double seconds=0,record=event->getHill()->getRecord();
        const auto best=[&]{QStringList list;for(auto *jumper:save->getJumpersReference())list.append(QString::number(jumper->getPersonalBest()));return list;};bests=best();
        play([&](CompetitionManagerWindow *window){
            auto *manager=window->getManager();check(!window->canPutAside(),"nothing to save before the first jump");
            simulate(*window,"jumps",3);check(!window->canPutAside(),"a round has to end first");
            simulate(*window,"round");check(manager->checkRoundEnd() && window->canPutAside(),"a finished round can be saved: "+plan.name);
            first=score(*event);gate=manager->getActualGate();seconds=window->getSimulationSeconds();
            check(wait([&]{auto *quick=scene(window);auto *button=quick?item(quick->quickWindow()->contentItem(),"racePutAside"):nullptr;return button && button->isVisible();},3000),"the button on the screen of the results");
            window->findChild<QPushButton *>("pushButton_putAside")->click();
        });
        check(!event->getPlayed() && event->getResultsReference().getResultsReference().isEmpty() && PausedCompetition::rounds(event->paused)==1,"the event waits with its first round: "+plan.name);
        check(best()==bests && event->getHill()->getRecord()==record,"records wait for the end of the competition");
        QQuickItem *play3D=nullptr;check(wait([&]{auto *quick=scene(season);play3D=quick?item(quick->quickWindow()->contentItem(),"playUpcomingEvent"):nullptr;return play3D && play3D->property("text").toString()=="Wznów konkurs";},3000),"the season offers to go on: "+(play3D?play3D->property("text").toString():QString()));

        { // the file on the disk: the game may have been closed in between
            const QString path=UserDataPaths::path("Saves/")+save->getName()+".json";std::unique_ptr<SimulationSave> copy(SimulationSave::loadFromFile(path));check(bool(copy),"the season was written: "+path);
            if(copy) {
                copy->updateNextCompetitionIndex();auto *same=copy->getNextCompetition();check(same && same->getIDStr()==event->getIDStr() && same->paused==event->paused,"the saved rounds are in the file");
                IdentifiableObjectsStorage storage;storage.add(copy->getJumpersReference());storage.add(copy->getHillsReference());QString error;
                const auto manager=PausedCompetition::restore(same->paused,*same,storage,error);check(bool(manager) && error.isEmpty(),"restored after the file was read: "+error);
                check(score(*same)==first,"every jump of the first round is there: "+plan.name);
                IdentifiableObjectsStorage nobody;CompetitionInfo lost=*event;check(!PausedCompetition::restore(event->paused,lost,nobody,error) && !error.isEmpty(),"athletes that are gone are told");
            }
        }

        const int settingsBefore=settings;
        play([&](CompetitionManagerWindow *window){
            auto *manager=window->getManager();check(manager->getActualRound()==1 && manager->checkRoundEnd() && score(*event)==first,"the same results after coming back: "+plan.name);
            check(manager->getActualGate()==gate && window->getSimulationSeconds()==seconds,"the same gate and weather");
            next(*window);check(manager->getActualRound()==2 && !manager->checkRoundEnd() && !window->canPutAside(),"the second round");second=started(*window);
            simulate(*window,count==2?"jumps":"round");later=jumps(*event);pressed="Wyjdź bez zapisywania";told.clear();window->close();
            check(!told.isEmpty() && told.first().contains("od ostatniego zapisu"),"what is lost is told: "+told.join(" | "));
        });
        check(settings==settingsBefore,"no preparation for a competition that has begun");
        check(!event->getPlayed() && PausedCompetition::rounds(event->paused)==1,"leaving without saving goes back to the last save");
        play([&](CompetitionManagerWindow *window){
            auto *manager=window->getManager();next(*window);check(started(*window)==second && !second.isEmpty(),"the same athletes in the second round: "+plan.name);
            simulate(*window,count==2?"jumps":"round");check(jumps(*event)==later,"the weather and the form are the same again: "+plan.name);
            if(count>2){check(window->canPutAside(),"the second round can be saved too");pressed="Zapisz i wróć później";window->close();pressed="Wyjdź bez zapisywania";return;}
            simulate(*window,"round");check(manager->checkCompetitionEnd() && !window->canPutAside(),"the end");next(*window);
        });
        if(count>2) {
            check(PausedCompetition::rounds(event->paused)==2,"saved after the second round: "+plan.name);
            check(season->simulateSeasonEvents(1)==1,"the rest is simulated from the season");
        }
        check(event->getPlayed() && event->paused.isEmpty(),"finished: "+plan.name);const auto all=jumps(*event);
        for(const auto &jump:later)check(all.contains(jump),"the earlier rounds stay in the final results: "+plan.name);
        qInfo()<<"PASS: saved after a round and finished later:"<<plan.name;
    }
    watcher.stop();boxes.stop();
    QSettings().clear();season->reject();QTest::qWait(80);qDeleteAll(database->getEditableGlobalSimulationSaves());database->getEditableGlobalSimulationSaves()=originalSaves;database->setLoadedSimulationSaves(loaded);QCoreApplication::setApplicationName(oldName);qApp->setProperty("exampleSeasonStorageRoot",{});
}

// The same for a competition without a season: there is one place for it, with the athletes and the hill of its own.
static void pausedSingleRegressions(MainWindow &main)
{
    QTemporaryDir data;check(data.isValid(),"storage of the saved competition");const auto oldRoot=qApp->property("sjSimDataRoot");qApp->setProperty("sjSimDataRoot",data.path());const QString path=UserDataPaths::path("PausedCompetition.json");
    main.show();main.resize(1280,800);QVector<Jumper *> pool;for(auto &jumper:GlobalDatabase::get()->getEditableGlobalJumpers())pool.append(&jumper);check(pool.size()>20,"athletes of a single competition");
    QString pressed="Wyjdź bez zapisywania";QStringList told;QTimer boxes;
    QObject::connect(&boxes,&QTimer::timeout,&main,[&]{for(auto *w:QApplication::allWidgets())if(auto *box=qobject_cast<QMessageBox *>(w);box && box->isVisible()){
        told.append(box->text());for(auto *button:box->buttons())if(button->text()==pressed){button->click();return;}
        auto *answer=box->button(QMessageBox::Yes);if(!answer)answer=box->button(QMessageBox::Ok);if(answer)answer->click();else box->accept();return;}});boxes.start(20);
    CompetitionConfigWindow config(CompetitionConfigWindow::SingleCompetition,&main,nullptr,CompetitionConfigWindow::DataSource::LegacyCompatibility);config.setCompetitionJumpers(pool.mid(0,12));config.show();QTest::qWait(200);
    std::function<void(CompetitionManagerWindow *)> act;QSet<CompetitionManagerWindow *> done;bool busy=false;int opened=0;QTimer watcher;
    QObject::connect(&watcher,&QTimer::timeout,&main,[&]{if(busy)return;for(auto *window:config.findChildren<CompetitionManagerWindow *>())if(window->isVisible() && !done.contains(window)){busy=true;++opened;done.insert(window);act(window);busy=false;return;}});watcher.start(30);
    const auto play=[&](const char *slot,std::function<void(CompetitionManagerWindow *)> what){act=std::move(what);done.clear();const int before=opened;if(QString(slot).startsWith("on_"))QMetaObject::invokeMethod(&config,slot,Qt::DirectConnection);else config.findChild<QPushButton *>(slot)->click();check(opened==before+1,QString("the competition opens: %1").arg(told.join(" | ")));};
    const auto simulate=[](CompetitionManagerWindow &window,const QString &part){window.setJump3DOpen(true);window.simulateIn3D(part,1);window.setJump3DOpen(false);};
    const auto jumps=[](CompetitionManagerWindow &window){QStringList list;for(const auto &r:window.getManager()->getResults()->getResultsReference())for(const auto &j:r.getJumps())list.append(QString("%1 %2 %3").arg(r.getJumper()?r.getJumper()->getIDStr():QString()).arg(j.getDistance()).arg(j.getPoints()));list.sort();return list;};
    check(config.savedCompetition().isEmpty(),"nothing is saved at the beginning");QStringList first;int gate=0;
    play("on_pushButton_submit_clicked",[&](CompetitionManagerWindow *window){simulate(*window,"round");check(window->canPutAside(),"a single competition can be saved after a round");first=jumps(*window);gate=window->getManager()->getActualGate();window->putAside();});
    check(!first.isEmpty() && QFileInfo::exists(path) && config.savedRounds()==1 && !config.savedCompetition().isEmpty(),"the competition waits in its file");
    config.findChild<QuickBridge *>()->refresh();QTest::qWait(150);auto *card=item(scene(&config)->quickWindow()->contentItem(),"savedCompetition");check(card && card->isVisible(),"the preparation shows the saved competition");
    { // another one asks before it takes the place
        QFile file(path);check(file.open(QIODevice::ReadOnly),"the saved competition");const auto before=file.readAll();file.close();pressed="Wróć";told.clear();
        play("on_pushButton_submit_clicked",[&](CompetitionManagerWindow *window){simulate(*window,"round");window->putAside();check(window->stateAside().isEmpty() && window->isVisible() && told.join(" ").contains(config.savedCompetition()),"it asks before replacing: "+told.join(" | "));pressed="Wyjdź bez zapisywania";window->close();});
        check(file.open(QIODevice::ReadOnly) && file.readAll()==before,"the earlier competition stays");file.close();
    }
    config.setCompetitionJumpers(pool.mid(12,6)); // it does not need the lists of this window
    play("resumeSavedCompetition",[&](CompetitionManagerWindow *window){check(jumps(*window)==first && window->getManager()->getActualGate()==gate && window->getManager()->checkRoundEnd(),"the same results after coming back to a single competition");window->close();});
    check(config.savedRounds()==1,"leaving keeps the save");
    play("resumeSavedCompetition",[&](CompetitionManagerWindow *window){
        for(int i=0;i<6 && !window->getManager()->checkCompetitionEnd();++i){window->findChild<QPushButton *>("pushButton_goToNext")->click();QTest::qWait(30);simulate(*window,"round");}
        check(window->getManager()->checkCompetitionEnd() && jumps(*window).size()>first.size(),"the resumed competition reaches its end");window->findChild<QPushButton *>("pushButton_goToNext")->click();});
    check(config.savedCompetition().isEmpty() && !QFileInfo::exists(path),"a finished competition no longer waits");
    watcher.stop();boxes.stop();config.reject();QTest::qWait(60);qApp->setProperty("sjSimDataRoot",oldRoot);
    qInfo()<<"PASS: a single competition saved after a round and finished later";
}
