#pragma once
#include "../source/balance/BalanceLabController.h"
#include "../source/balance/BalanceRuntime.h"
#include "../source/simulator/JumpSimulator.h"
#include <QSignalSpy>
#include <QQmlEngine>
#include <QQmlError>
#include <QUuid>

static QJsonObject smallBalanceConfig(){auto c=BalanceLab::initialConfig();c["competitions"]=8;c["athletes"]=8;c["focus"]=0;c["rounds"]=QJsonArray{8};c["sampleLimit"]=2;c["threads"]=2;return c;}
static void balanceProfileCompatibilityRegressions(){
    QString error;
    check(BalanceLab::validateProfile(BalanceRuntime::defaults(),error),qPrintable(error));
    const auto metres=[](double k){return BalanceRuntime::gameCapture(k)["flight.qualityMetresAtK120"].toDouble();};
    const double normal=metres(95);
    check(std::abs(metres(120)-normal*1.22)<1e-9,"large hills widen differences in distance");
    check(metres(105)>normal && metres(105)<metres(120),"the extra spread fades in between normal and large hills");
    check(metres(160)>normal && metres(160)<metres(120),"the extra spread fades out before flying hills");
    check(metres(200)==normal,"normal and flying hills stay outside the extra spread");
    check(BalanceLab::validateProfile(BalanceRuntime::gameCapture(120),error),qPrintable(error));
    check(BalanceLab::validateProfile({{"generator.global.spatialScale",.95}},error),qPrintable(error));
    for(int i=0;i<5;++i)check(BalanceLab::validateProfile({{QString("quality.competitionPenalty.%1").arg(i),2.5}},error),"retired perk coefficients remain readable");
    for(const auto &bad:QVector<QJsonObject>{{{"generator.global.spatialScale",-.01}},{{"generator.global.spatialScale",3.01}},{{"quality.competitionPenalty.0",-1}},{{"quality.competitionPenalty.5",1}},{{"quality.unknown",1}}})
        check(!BalanceLab::validateProfile(bad,error),"invalid and unknown coefficients are still rejected");
    qInfo()<<"PASS: saved balance compatibility, default registry coverage and strict invalid-value rejection";
}

static void balanceLabBackendRegressions(){

    QTemporaryDir storage;check(storage.isValid(),"private balance storage");const auto previousRoot=qApp->property("balanceLabStorageRoot");qApp->setProperty("balanceLabStorageRoot",storage.path()+"/balance-lab");
    {
        const auto root=storage.path()+"/balance-lab";QDir().mkpath(root);
        const auto workspace=root+"/workspace.json";const QByteArray broken="{broken workspace";
        {QFile file(workspace);check(file.open(QIODevice::WriteOnly) && file.write(broken)==broken.size(),"create corrupt workspace fixture");}
        {BalanceLabController controller;check(controller.workspaceRecoveryRequired(),"corrupt workspace has an explicit protected state");controller.setParameter("athlete.overall",72);}
        {QFile file(workspace);check(file.open(QIODevice::ReadOnly) && file.readAll()==broken,"opening and closing the lab preserves the original corrupt file");}
        {BalanceLabController controller;controller.recoverWorkspace();check(!controller.workspaceRecoveryRequired(),"explicit workspace recovery resumes persistence");}
        const auto backups=QDir(root).entryList({"workspace-corrupt-*.json"},QDir::Files);
        check(backups.size()==1,"workspace recovery preserves one independent original copy");
        {QFile file(root+"/"+backups.first());check(file.open(QIODevice::ReadOnly) && file.readAll()==broken,"recovery copy preserves the exact unreadable bytes");}
        QFile::remove(workspace);QFile::remove(root+"/"+backups.first());
    }
    {
        const auto filePath=storage.path()+"/balance-lab/active.json";const QByteArray broken="{broken active balance";
        {QFile file(filePath);check(file.open(QIODevice::WriteOnly) && file.write(broken)==broken.size(),"create corrupt active balance");}
        check(!BalanceRuntime::lastError().isEmpty() && !BalanceRuntime::activeName().isEmpty(),"corrupt active balance is distinguishable from an absent profile");
        QTimer dismiss;QObject::connect(&dismiss,&QTimer::timeout,[]{for(auto *widget:QApplication::allWidgets())if(auto *message=qobject_cast<QMessageBox *>(widget))message->accept();});dismiss.start(5);
        check(BalanceRuntime::capture()==BalanceRuntime::defaults(),"explicitly reported corrupt profile uses safe defaults");QTest::qWait(20);dismiss.stop();
        {QFile file(filePath);check(file.open(QIODevice::ReadOnly) && file.readAll()==broken,"reading a corrupt active balance preserves its bytes");}
        QString error;check(BalanceRuntime::reset(error) && BalanceRuntime::lastError().isEmpty(),"explicit standard profile restores a valid runtime state");
    }
    const auto oldName=QCoreApplication::applicationName();QCoreApplication::setApplicationName("BalanceLabRegression-"+QUuid::createUuid().toString(QUuid::WithoutBraces));
    for(auto row:Playground::parameters()) {
        const auto d=row.toObject();const auto help=d["help"].toString().section('\n',0,0).trimmed();
        check(!help.isEmpty(),qPrintable("missing field-specific help: "+d["key"].toString()));
        check(help.contains("Np."),qPrintable("missing concrete example: "+d["key"].toString()));
        if(d["key"].toString().startsWith("field.perk."))check(help.contains(QString::fromUtf8("pozostałych zawodników")) && !help.contains(QString::fromUtf8("tylko analizowanego")),"field perk help describes the other athletes rather than contradicting its scope");
    }
    QString error;check(BalanceRuntime::reset(error),"isolated default balance");auto c=smallBalanceConfig();check(Playground::validate(c,error),qPrintable(error));
    const QJsonObject spread{{"flight.largeHillSpreadStartK",155},{"flight.largeHillSpreadGain",.8},{"flight.largeHillSpreadExponent",2},{"flight.largeHillSpreadPivot",75}};
    check(BalanceLab::validateProfile(spread,error),"large-hill spread controls form a valid game balance profile");
    const auto spreadFlight=Playground::engineParameters(spread).flight;
    check(spreadFlight.largeHillSpreadStartK==155 && spreadFlight.largeHillSpreadGain==.8 && spreadFlight.largeHillSpreadExponent==2 && spreadFlight.largeHillSpreadPivot==75,"lab profile values reach all large-hill flight controls");
    auto badSpread=spread;badSpread["flight.largeHillSpreadGain"]=-1;check(!BalanceLab::validateProfile(badSpread,error),"invalid large-hill spread cannot be activated");
    QJsonObject options{{"view","curve"},{"axisX","athlete.overall"},{"fromX",50},{"toX",90},{"axisY","athlete.form"},{"fromY",40},{"toY",80},{"resolution",3},{"matrix",true},{"started",true}};
    auto single=c;single["threads"]=1;const auto duplicated=Playground::run(single,{});auto forced=single;auto distinct=forced["variants"].toArray();for(int i=0;i<distinct.size();++i){auto v=distinct[i].toObject();v["testDistinctTrial"]=i;distinct[i]=v;}forced["variants"]=distinct;const auto independent=Playground::run(forced,{});
    check(duplicated["variants"]==independent["variants"],"reusing identical seeded trials preserves complete reports and paired statistics");
    const auto before=c;auto progressControl=std::make_shared<Playground::Control>();auto grid=BalanceLab::evaluate(c,options,true,progressControl);check(progressControl->labProgress.phase==progressControl->labProgress.phases && progressControl->labProgress.stage==6,"progress reserves a final stage after base competitions and the complete map");check(c==before,"balance evaluation leaves input unchanged");check(grid["grid"].toArray().size()==9,"two-axis calibration produces complete grid");check(grid["summaries"].toArray().size()==3,"three comparison series");
    const auto cells=grid["grid"].toArray();check(cells[0].toObject()["values"].toArray().size()==3 && !cells[0].toObject().contains("error"),"valid matrix cells retain all variants");
    auto variants=c["variants"].toArray();auto current=variants[2].toObject();current["athleteEdits"]=QJsonArray{QJsonObject{{"index",0},{"overall",95},{"form",90}}};variants[2]=current;c["variants"]=variants;
    options["matrix"]=false;options["view"]="contest";auto group=BalanceLab::evaluate(c,options,true,{});check(group["report"].toObject()["variants"].toArray()[2].toObject()["pairedDistance"].toObject()["mean"].toDouble()>5,"group changes affect real simulated profiles");
    auto replay=Playground::replay(c,2,0);check(replay["jumps"].toArray()[0].isObject(),"real replay exists after roster edits");
    c["labTargets"]=QJsonArray{QJsonObject{{"name","landing"},{"variant",2},{"metric","fallProbability"},{"distance",134},{"minimum",0},{"maximum",100}}};options["view"]="landing";auto landing=BalanceLab::evaluate(c,options,false,{});check(landing["analyses"].toArray().size()==3,"landing compares three parameter sets");check(landing["analyses"].toArray()[2].toObject()["landing"].toArray().size()==81,"exact landing curves available");check(landing["targets"].toArray()[0].toObject()["result"].toObject()["exact"].toBool(),"landing goal uses exact probability");check(landing["targets"].toArray()[0].toObject()["state"]=="pass","exact target passes without pretending Monte Carlo uncertainty");
    auto frozen=c;frozen.remove("labTargets");frozen.remove("labScenarios");auto goals=c["labTargets"].toArray();auto goal=goals[0].toObject();goal["scenarioId"]="frozen";goals[0]=goal;c["labTargets"]=goals;c["labScenarios"]=QJsonObject{{"frozen",frozen}};auto p=c["parameters"].toObject();p["hill.realHs"]=160;p["landing.fallBase"]=.1;c["parameters"]=p;auto target=BalanceLab::evaluateTargets(c,landing)[0].toObject();auto expectedLanding=Playground::engineParameters(Playground::valuesFor(c,2)).landing;expectedLanding.fallBase=.1;const double expected=100*SimulationV2::LandingModel(expectedLanding).probabilities(134,134,0).values[3];check(std::abs(target["result"].toObject()["mean"].toDouble()-expected)<1e-10,"saved calibration scenario freezes inputs while following current engine coefficients");
    options["view"]="generator";auto generator=BalanceLab::evaluate(c,options,false,{});check(generator["generators"].toArray().size()==3 && generator["generators"].toArray()[2].toArray().size()==12,"all named weather scenarios plus automatic proposals");
    check(BalanceLab::validateProfile({{"generator.global.spatialScale",.95}},error),"stored spatial wind scale remains a valid balance parameter");
    check(BalanceLab::validateProfile(BalanceRuntime::defaults(),error),"every bundled default balance parameter is registered and valid");
    for(double invalid:{-.01,3.01})check(!BalanceLab::validateProfile({{"generator.global.spatialScale",invalid}},error),"invalid spatial scale is rejected");
    const auto ranges=SimulationV2::weatherGeneratorRanges();check(!ranges.empty(),"generator ranges are discoverable");const auto key=QString::fromStdString(ranges.front().key);check(!BalanceLab::validateProfile({{key+".min",50},{key+".max",1}},error),"reversed preset intervals rejected");
    const auto before=BalanceRuntime::gameCapture();JumpSimulator oldSimulator;check(BalanceRuntime::activate({{"quality.overallWeight",.25}},"test",error),qPrintable(error));JumpSimulator newSimulator;check(oldSimulator.simulationBalanceProfile()==before && newSimulator.simulationBalanceProfile()["quality.overallWeight"].toDouble()==.25,"applying balance affects new sessions while preserving existing snapshots");
    CompetitionInfo competition;competition.simulationBalance=BalanceRuntime::capture();check(CompetitionInfo::getJsonObject(competition)["simulation-balance"].toObject()["quality.overallWeight"].toDouble()==.25,"contest snapshot is persisted in save data");
    check(BalanceRuntime::reset(error),"restore standard settings in isolated test context");
    {
        BalanceLabController controller;check(controller.configure(smallBalanceConfig().toVariantMap()),"controller accepts canonical experiment");
        const auto present=[](QJsonObject values){for(const auto &key:values.keys())if(key.startsWith("quality.competitionPenalty."))values.remove(key);return values;}; // without the retired coefficients
        {
            auto stale=smallBalanceConfig();auto defaults=stale["defaults"].toObject();defaults["quality.overallWeight"]=.11;stale["defaults"]=defaults;
            auto variants=stale["variants"].toArray();auto base=variants[0].toObject();base["changes"]=QJsonObject{{"quality.overallWeight",.2}};variants[0]=base;auto own=variants[2].toObject();own["changes"]=QJsonObject{{"quality.overallWeight",.42}};variants[2]=own;stale["variants"]=variants;
            check(controller.configure(stale.toVariantMap()),"restored lab configuration accepted");
            auto current=QJsonObject::fromVariantMap(controller.config());check(present(BalanceLab::engineValues(Playground::valuesFor(current,0)))==present(BalanceRuntime::capture()),"game baseline ignores stale saved experiment engine values");check(controller.values()["quality.overallWeight"].toDouble()==.42,"synchronizing game baseline preserves user variant");
            controller.standardProfile();current=QJsonObject::fromVariantMap(controller.config());check(present(BalanceLab::engineValues(Playground::valuesFor(current,0)))==present(BalanceRuntime::defaults()),"standard profile does not inherit stale workspace defaults");check(controller.values()["quality.overallWeight"].toDouble()==.42,"resetting game profile does not discard user calibration");controller.resetCurrent();check(controller.values()["quality.overallWeight"]==BalanceRuntime::defaults()["quality.overallWeight"].toVariant(),"copy game balance aligns user variant with actual game");
            check(controller.configure(smallBalanceConfig().toVariantMap()),"restore ordinary controller fixture");
        }
controller.chooseQuestion(8);controller.editAthletes({0,1},"form",20,true);check(controller.values()["athlete.form"].toInt()==90,"group delta is visible in focused profile");controller.resetParameter("athlete.form");check(controller.values()["athlete.form"].toInt()==70,"parameter reset supersedes a group edit");controller.setParameter("athlete.form",60);check(controller.values()["athlete.form"].toInt()==60,"direct focus edit supersedes earlier group patch");controller.freeze();check(controller.config()["variants"].toList()[1].toMap()["changes"].toMap()["athlete.form"].toInt()==60,"frozen reference is a snapshot");controller.setParameter("athlete.form",80);controller.undo();check(controller.values()["athlete.form"].toInt()==60,"undo restores full experiment state");
        controller.saveProfile("saved test");check(!controller.profiles().isEmpty(),"named balance profile persists");controller.setParameter("athlete.form",75);controller.loadProfile(0);check(controller.values()["athlete.form"].toInt()==60,"profile restores data and engine configuration");
        controller.setFormat(2,2);auto teamConfig=QJsonObject::fromVariantMap(controller.config());check(Playground::validate(teamConfig,error),qPrintable(error));auto teams=Playground::run(teamConfig,{});check(teams["competitionType"]=="team" && teams["fieldSize"].toInt()==4,"synthetic test teams use real team manager");
        controller.setContext("teamAssignments",QVariantList{});check(!controller.config().contains("teamAssignments"),"national teams can replace custom assignments");check(controller.configure(teamConfig.toVariantMap()),"restore test teams");controller.setFormat(1,2);auto koConfig=QJsonObject::fromVariantMap(controller.config());check(Playground::validate(koConfig,error),qPrintable(error));auto ko=Playground::run(koConfig,{});check(ko["completed"].toInt()==8,"KO uses real advancement logic");controller.cancel();
    }
    {BalanceLabController restored;check(restored.question()==8 && restored.options()["started"].toBool(),"workspace restores last question and view");restored.cancel();}
    qApp->setProperty("balanceLabStorageRoot",previousRoot);QCoreApplication::setApplicationName(oldName);qInfo()<<"PASS: balance laboratory matrices, real roster edits, landing goals, generators, profiles, frozen sessions, KO, teams and workspace";
}
static void balanceLabUiRegressions(MainWindow &main){
    QTemporaryDir storage;check(storage.isValid(),"private balance UI storage");const auto previousRoot=qApp->property("balanceLabStorageRoot");qApp->setProperty("balanceLabStorageRoot",storage.path()+"/balance-lab");
    const auto oldName=QCoreApplication::applicationName();QCoreApplication::setApplicationName("BalanceLabUi-"+QUuid::createUuid().toString(QUuid::WithoutBraces));main.show();
    {
        BalanceLabWindow window(&main);auto *controller=window.findChild<BalanceLabController *>();check(controller,"balance controller exists");auto fixture=smallBalanceConfig();fixture["labTargets"]=QJsonArray{QJsonObject{{"name","Landing target"},{"variant",2},{"metric","fallProbability"},{"distance",140},{"minimum",0},{"maximum",100}}};check(controller->configure(fixture.toVariantMap()),"small laboratory UI fixture");render(&window,"balance-questions",true);QStringList qmlErrors;QObject::connect(scene(&window)->engine(),&QQmlEngine::warnings,&window,[&](const QList<QQmlError> &errors){for(const auto &error:errors)if(error.url().toString().contains("BalanceLab"))qmlErrors.append(error.toString());});check(item(scene(&window)->rootObject(),"balanceLabScreen"),"new laboratory has dedicated screen");
        controller->setPreviewEnabled(true);clickControl(scene(&window),"balanceQuestion0");QElapsedTimer timer;timer.start();while(controller->previewBusy() && timer.elapsed()<20000)QTest::qWait(20);check(controller->options()["started"].toBool() && controller->result().contains("report"),qPrintable("laboratory preview: "+controller->message()));render(&window,"balance-ability",true);
        presentation(&window)->resize(1440,900);QTest::qWait(100);
        auto *inputControls=item(scene(&window)->rootObject(),"balanceLabControls");
        check(inputControls,"input controls exist");inputControls->setProperty("panel",1);controller->setParameter("athlete.perk.2",3);QTest::qWait(50);
        auto *regularity=item(scene(&window)->rootObject(),"input-balance-athlete.perk.2");check(regularity,"regularity input exists");
        regularity->forceActiveFocus();QTest::keyClick(scene(&window),Qt::Key_A,Qt::ControlModifier);QTest::keyClicks(scene(&window),"-");
        controller->setOption("band",false);QTest::qWait(180);
        check(regularity->property("text").toString()=="-","background refresh preserves the unfinished negative value");
        QTest::keyClicks(scene(&window),"3");QTest::keyClick(scene(&window),Qt::Key_Tab);QTest::qWait(50);
        check(controller->values()["athlete.perk.2"].toInt()==-3,"typed negative regularity is committed without reverting");
        inputControls->setProperty("panel",2);QTest::qWait(40);
        auto *parameterSearch=item(scene(&window)->rootObject(),"balanceParameterSearch");check(parameterSearch,"simulation rule search exists");
        parameterSearch->setProperty("text","regularnosc");QTest::qWait(40);
        check(!inputControls->property("fullRegistry").toBool() && item(scene(&window)->rootObject(),"input-balance-athlete.perk.2"),"search finds parameters outside the selected topic without enabling all parameters");
        parameterSearch->setProperty("text","wind.mean");QTest::qWait(40);
        auto *windInput=item(scene(&window)->rootObject(),"input-balance-wind.mean");check(windInput,"global search finds wind parameter");
        windInput->forceActiveFocus();QTest::keyClick(scene(&window),Qt::Key_A,Qt::ControlModifier);QTest::keyClicks(scene(&window),"-");
        controller->setOption("band",true);QTest::qWait(180);
        check(item(scene(&window)->rootObject(),"input-balance-wind.mean")==windInput && windInput->property("text").toString()=="-","refresh does not recreate rule input or discard unfinished minus");
        QTest::keyClicks(scene(&window),"3,5");QTest::keyClick(scene(&window),Qt::Key_Tab);QTest::qWait(40);
        check(std::abs(controller->values()["wind.mean"].toDouble()+3.5)<1e-9,"negative fractional rule value survives commit and refresh");
        controller->setParameter("wind.mean",0);parameterSearch->setProperty("text","");inputControls->setProperty("panel",0);

        controller->chooseQuestion(8);timer.restart();while(controller->previewBusy() && timer.elapsed()<20000)QTest::qWait(20);check(controller->result()["analyses"].toList().size()==3,qPrintable("landing diagnostics: "+controller->message()));presentation(&window)->resize(1440,900);QTest::qWait(200);auto *controls=item(scene(&window)->rootObject(),"balanceLabControls");check(controls,"laboratory settings panel exists");controls->setProperty("panel",2);render(&window,"balance-landing",true);
        controller->chooseQuestion(3);timer.restart();while(controller->previewBusy() && timer.elapsed()<20000)QTest::qWait(20);check(controller->result()["analyses"].toList().size()==3,"wind diagnostics are visible");render(&window,"balance-wind",true);
        controller->chooseQuestion(2);timer.restart();while(controller->previewBusy() && timer.elapsed()<20000)QTest::qWait(20);check(controller->result().contains("generators"),"preset diagnostics available");render(&window,"balance-generator",true);
        controller->chooseQuestion(0);controller->start(true);timer.restart();while(controller->busy() && timer.elapsed()<30000){const auto progress=controller->progress();check(progress["fraction"].toDouble()<1 && progress["done"].toInt()<=progress["total"].toInt(),"running experiment progress stays bounded and below completion");QTest::qWait(20);}check(!controller->busy() && controller->fullResult().contains("grid"),qPrintable("full matrix: "+controller->message()));render(&window,"balance-map",true);const auto savedFull=controller->fullResult();controller->setParameter("athlete.form",75);QTest::qWait(200);check(!controller->previewBusy() && controller->previewResult().isEmpty(),"hidden preview does not consume background simulation work");controller->setPreviewEnabled(true);timer.restart();while(controller->previewBusy() && timer.elapsed()<20000)QTest::qWait(20);check(controller->result()["full"].toBool() && controller->result()["grid"]==savedFull["grid"] && controller->stale(),"last full result remains primary after an edited parameter and a completed preview");check(controller->previewResult().contains("report") && !controller->previewResult()["full"].toBool(),"quick preview is stored separately from full results");controller->loadHistory(0);check(!controller->previewBusy() && controller->previewResult().isEmpty(),"loading history never starts a replacement preview");
        controller->replayContest(0,2);timer.restart();while(controller->busy() && timer.elapsed()<30000)QTest::qWait(20);check(controller->replay().contains("jumps"),"full contest replay available");auto *results=item(scene(&window)->rootObject(),"balanceLabResults");check(results,"laboratory results item");results->setProperty("tab",2);render(&window,"balance-replay",true);results->setProperty("tab",3);render(&window,"balance-targets",true);auto *targets=item(scene(&window)->rootObject(),"balanceLabTargets");check(targets && targets->property("backend").value<QObject *>()==controller,"target controls receive the laboratory controller");auto *screen=item(scene(&window)->rootObject(),"balanceLabScreen");screen->setProperty("profilesOpen",true);render(&window,"balance-profiles",true);check(qmlErrors.isEmpty(),qPrintable(qmlErrors.join("\n")));window.reject();
    }
    qApp->setProperty("balanceLabStorageRoot",previousRoot);QCoreApplication::setApplicationName(oldName);qInfo()<<"PASS: laboratory question navigation, live curves, landing/wind/generator views, maps and replay";
}
