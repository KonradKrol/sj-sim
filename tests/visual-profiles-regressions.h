#pragma once
#include <tuple>

static void visualProfileRegressions()
{
    auto athlete=AthleteProfile::create();
    QString error;
    AthleteProfile restored;
    auto legacy=athlete.toJson();
    legacy.remove("appearance");
    check(AthleteProfile::fromJson(legacy,restored,error) && restored.appearance.height==177 &&
          restored.appearance.helmet=="#ffffff","legacy athlete uses the default appearance");
    athlete.appearance.skis=-6;
    athlete.appearance.lean=6;
    athlete.appearance.entrySpeed=6;
    athlete.appearance.skiAsymmetry=-6;
    athlete.appearance.armHeight=6;
    athlete.appearance.height=194;
    athlete.appearance.rightFoot=true;
    athlete.appearance.suit="#5a338c";
    check(AthleteProfile::fromJson(athlete.toJson(),restored,error) &&
          restored.appearance.toJson()==athlete.appearance.toJson(),"custom appearance survives a pack round trip");
    const auto style=Jump3DScript::flightStyle(restored.appearance);
    check(style.parallelSkis<0 && style.forwardLean>.55 && style.forwardLean<.9 && style.bodyHeight==194 && style.rightFootFirst &&
          Jump3DScript::outfit(restored.appearance)["legs"]=="#5a338c","appearance maps to the 3D jump");
    AthleteAppearance outfit;
    check(AthleteAppearance::fromJson({{"suit","#123456"}},outfit) &&
          outfit.sleeves=="#123456" && outfit.sleevesBack=="#123456" && outfit.legsBack=="#123456",
          "old single-colour suits cover all four panels");
    outfit.sleeves="#c212aa";outfit.sleevesBack="#483182";outfit.legsBack="#2134ae";outfit.boots="#121212";
    athlete.appearance=outfit;
    check(AthleteProfile::fromJson(athlete.toJson(),restored,error) &&
          restored.appearance.toJson()==outfit.toJson(),"all suit panels and boots survive a pack round trip");
    const auto colours=Jump3DScript::outfit(restored.appearance);
    check(colours["sleeves"]==outfit.sleeves && colours["sleevesBack"]==outfit.sleevesBack &&
          colours["legs"]==outfit.suit && colours["legsBack"]==outfit.legsBack && colours["boots"]==outfit.boots,
          "competition outfit maps all four fabric panels and boots");
    for(const auto &key:{"suit","legsBack","sleeves","sleevesBack","boots","helmet","skiColour"})
        check(!outfit.toJson(false).contains(key),"copying only flight style preserves each colour");
    auto invalid=athlete.toJson();
    auto appearance=invalid["appearance"].toObject();
    appearance["skis"]=7;
    invalid["appearance"]=appearance;
    check(!AthleteProfile::fromJson(invalid,restored,error),"out-of-range appearance is rejected");

    for(int previous:{140,215}){
        auto old=athlete.toJson();
        auto oldAppearance=old["appearance"].toObject();
        oldAppearance["height"]=previous;
        old["appearance"]=oldAppearance;
        check(AthleteProfile::fromJson(old,restored,error) && restored.appearance.height==qBound(150,previous,205),
              "older profiles with extreme heights are loaded at the new limits");
    }

    const auto neutral=Jump3DScript::flightStyle(AthleteAppearance{});
    check(std::abs(neutral.skiSpread-(7./12.+5./72.))<1e-8 && std::abs(neutral.forwardLean-.62)<1e-8,
          "neutral stance uses previous spread +1 and lean +2");
    AthleteAppearance limits;
    limits.skis=-6;limits.spread=-6;limits.lean=6;
    const auto extreme=Jump3DScript::flightStyle(limits);
    check(extreme.skiSpread==0 && std::abs(extreme.parallelSkis-(.5-7.*.55/6.))<1e-8 &&
          std::abs(extreme.forwardLean-.8125)<1e-8,
          "deep V and flattest position extend to former levels -7 and +7.5");
    check(style.entrySpeed==1 && style.skiAsymmetry==-1 && neutral.entryTime(.3)==.3,
          "entry and ski opening map to independent visual controls");
    check(style.armHeight==1 && neutral.armHeight==0,"arm height maps from the athlete profile");
    const auto wrists=[&](double level){
        auto variant=neutral;variant.armHeight=level;
        return Jump3D::pointsOf(Jump3D::solvePose(Jump3D::flightPose(variant),{}));
    };
    const auto lowHands=wrists(-1),usualHands=wrists(0),highHands=wrists(1);
    for(int i=0;i<2;++i)check(lowHands.wrist[i].y()<usualHands.wrist[i].y() &&
        usualHands.wrist[i].y()<highHands.wrist[i].y(),"both hands rise behind the back");
    check(std::abs(highHands.wrist[0].y()-highHands.wrist[1].y())<.001f,
          "arm height keeps the neutral pose symmetric");
    const auto tucked=Jump3D::flightPose(style);
    const auto shortSkier=Jump3D::pointsOf(Jump3D::solvePose(tucked,{},150.f/177));
    const auto tallSkier=Jump3D::pointsOf(Jump3D::solvePose(tucked,{},205.f/177));
    const auto shoulders=[](const auto &body){return (body.shoulder[0]-body.shoulder[1]).length();};
    check(std::abs(shoulders(shortSkier)/shoulders(tallSkier)-150.f/205)<.001f,
          "changing height preserves relative shoulder width");
    const auto length=[](const auto &body){return (body.skiTip[0]-body.skiTail[0]).length();};
    check(std::abs(length(shortSkier)-Jump3D::Skeleton::skiLength*150/177)<.001f &&
          std::abs(length(tallSkier)-Jump3D::Skeleton::skiLength*205/177)<.001f &&
          (shortSkier.head-tallSkier.head).length()>.25f,"ski length follows stature as in competition");
    for(const auto &body:{shortSkier,tallSkier}) {
        const float overlap=(body.skiTail[0].z()-body.skiTail[1].z())/length(body);
        check(tucked.vHalf>14 && overlap>.035f && overlap<.045f &&
              (body.skiTip[1]-body.skiTip[0]).length()>1,"maximum V keeps its proportions across heights");
        check(body.neck.y()>.11f && body.head.y()>.2f,"maximum forward position keeps the head above the ski plane");
    }

    const auto &library=Jump3DView::certificates();
    for(const auto &profileData:{std::make_tuple(QString("Vikersund"),200.,225.),
                                 std::make_tuple(QString("Ruka"),120.,142.),
                                 std::make_tuple(QString("Własna"),10.,14.)}) {
        auto profile=HillProfile::create();
        std::tie(profile.name,profile.k,profile.hs)=profileData;
        const auto initial=library.geometry(profile);
        check(bool(initial),profile.name+" has a usable profile");
        if(const auto *reference=library.find(profile.name,profile.k,profile.hs))
            check(initial->id==reference->id,profile.name+" uses its reference shape unchanged");
        for(int level:{-3,3}) {
            profile.geometry={{"mode","simple"},{"levels",QJsonArray{level,level,level,level,level,level}}};
            const auto custom=library.geometry(profile);
            check(bool(custom) && custom->id!=initial->id,profile.name+" generates a distinct outline");
            const Jump3D::HillGeometry hill(*custom);
            check(hill.xP()>0 && hill.xP()<hill.xL() && hill.xL()<hill.xU() &&
                  std::abs(hill.distanceAt(custom->n)-profile.k)<.001 &&
                  std::abs(hill.distanceAt(hill.xL())-profile.hs)<.08,profile.name+" preserves K, HS and the order of the sections");
            HillProfile imported;
            profile.geometry={{"mode","custom"},{"certificate",custom->toJson()}};
            check(HillProfile::fromJson(profile.toJson(),imported,error),profile.name+" reimports its exported profile: "+error);
        }
    }

    const auto *certificate=library.find("Engelberg",125,140);
    check(certificate,"lateral flight has a reference hill");
    const Jump3D::HillGeometry hill(*certificate);
    {
        Jumper who;
        athlete.appearance=outfit;
        athlete.appearance.lean=4;
        check(who.setSimulationProfile(athlete,error),"set athlete for replay");
        Hill venue("Engelberg","SUI",125,140);
        JumpData jump(&who,&venue);
        jump.setDistance(132.5);jump.setGate(9);jump.setJudges({17,18,18,18,17.5});
        jump.setSimulationV2Data({{"seed","45892"},{"startSeconds",234.25}});
        auto field=std::make_shared<SimulationV2::ContinuousWeather>(914);
        SimulationV2::EngineParameters model;
        const auto live=Jump3DScript::from(jump,125,140,field,model);
        Jump3DScript::remember(jump,field,model,18,"#ffff00");
        const auto bytes=QJsonDocument(jump.getSimulationV2Data()).toJson(QJsonDocument::Compact);
        jump.setSimulationV2Data(QJsonDocument::fromJson(bytes).object());
        athlete.appearance=AthleteAppearance{};
        check(who.setSimulationProfile(athlete,error),"change athlete after competition");
        const auto replay=Jump3DScript::from(jump,125,140,nullptr,model);
        check(replay.outfit.value("legs")==outfit.suit && replay.outfit.value("leaderBib")=="#ffff00",
              "replay preserves the original suit and leader bib");
        const Jump3D::JumpAnimation left(live,hill),right(replay,hill);
        for(double t=left.takeoff();t<left.landing();t+=.1){
            const auto x=left.at(t),y=right.at(t);
            check(x.position==y.position && x.pose.lean==y.pose.lean && x.wind.head==y.wind.head &&
                  x.wind.cross==y.wind.cross,"replay reproduces flight and gusts after a profile edit");
        }
    }
    {
        Jump3D::JumpScript a;
        a.k=125;a.hs=140;a.distance=135.5;a.gate=7;
        a.style.entrySpeed=-1;a.style.skiAsymmetry=-1;
        const Jump3D::JumpAnimation slow(a,hill);
        a.style.entrySpeed=1;a.style.skiAsymmetry=1;
        const Jump3D::JumpAnimation fast(a,hill);
        const double off=slow.takeoff(),mid=(off+slow.landing())*.5;
        check(std::abs(slow.at(off+.22).pose.lean-fast.at(off+.22).pose.lean)>.1,
              "entry speed changes the early flight pose");
        const auto l=slow.at(mid).pose,r=fast.at(mid).pose;
        check(l.openLeft>r.openLeft && l.openRight<r.openRight,"ski asymmetry opens the requested side");
        check(slow.landing()==fast.landing() && slow.at(slow.landing()).position==fast.at(fast.landing()).position,
              "visual controls preserve landing time and position");
    }
    double shortest=10,longest=0;
    for(quint64 seed:{2,13,49,1234})for(double side:{-1.,1.}) {
        Jump3D::JumpScript script;
        script.k=125;script.hs=140;script.distance=135.5;script.gate=7;script.seed=seed;
        script.style.asymmetry=side;
        const Jump3D::JumpAnimation flight(script,hill);
        const auto landing=flight.at(flight.landing());
        const auto takeoff=flight.at(flight.takeoff()+.13);
        const double offset=landing.position.z()*side;
        check(std::abs(takeoff.position.z())<.12 && offset>.25 &&
              std::abs(hill.distanceAt(landing.position.x())-script.distance)<.05,
              "lateral drift develops in flight and does not change scored distance");
        shortest=std::min(shortest,offset);longest=std::max(longest,offset);
    }
    check(longest-shortest>.35,"the same style drifts by different amounts across jumps");
}

static void visualEditorRegressions(MainWindow &main)
{
    QTemporaryDir storage;
    check(storage.isValid(),"private 3D editor test data");
    main.resize(1280,800);
    main.show();
    DatabaseEditorWindow window(&main);
    auto *athletes=new AthleteStudioController(&window,storage.path()+"/athletes",SimulationV2::ProfilePackListing{});
    auto *hills=new HillStudioController(&window,storage.path()+"/hills");
    window.setProperty("athleteStudio",QVariant::fromValue(static_cast<QObject *>(athletes)));
    window.setProperty("hillStudio",QVariant::fromValue(static_cast<QObject *>(hills)));
    athletes->add();
    hills->add();hills->setValue("name","Testowa");
    window.show();
    QTest::qWait(220);
    auto *view=scene(&window);
    clickControl(view,"athleteProfileTab1");
    QTest::qWait(100);
    auto *portrait=qobject_cast<Jump3DView *>(item(view->rootObject(),"athleteAppearancePreview"));
    check(portrait && portrait->isVisible() && portrait->height()>100,"the athlete appearance opens in the real database editor");
    QElapsedTimer picture;picture.start();
    while(!portrait->ready() && portrait->error().isEmpty() && picture.elapsed()<15000)QTest::qWait(50);
    check(portrait->ready(),"the athlete preview draws its first frame: "+portrait->error());
    qInfo()<<"Athlete preview first frame in"<<picture.elapsed()+100<<"ms";
    view->grabFramebuffer().save(output+"/appearance-editor.png");
    for(const auto &key:{"sleeves","sleevesBack","suit","legsBack","helmet","boots","skiColour"}) {
        const auto *panel=item(view->rootObject(),"athleteColour-"+QString::fromLatin1(key));
        check(panel && panel->isVisible(),"all equipment colours are available beside the flight controls");
    }
    clickControl(view,"athleteColour-sleevesBack");
    auto *hex=item(view->quickWindow()->contentItem(),"athleteColourPickerCode");
    check(hex && hex->isVisible(),"a fabric panel opens the colour picker");
    hex->setProperty("text","#ee3322");
    QMetaObject::invokeMethod(hex,"editingFinished");
    QTest::qWait(220);
    auto appearance=athletes->profile()["appearance"].toMap();
    check(appearance["sleevesBack"]=="#ee3322" && appearance["sleeves"]=="#282d35" &&
          appearance["legsBack"]=="#282d35","only the selected fabric panel changes");
    view->grabFramebuffer().save(output+"/appearance-palette.png");
    QTest::keyClick(view,Qt::Key_Escape);
    QTest::qWait(160);
    athletes->setAppearance({{"legsBack","#1a62cb"},{"suit","#f7df1e"},{"sleeves","#01935c"}});
    QTest::qWait(250);
    view->grabFramebuffer().save(output+"/appearance-split.png");
    clickControl(view,"athleteProfileTab0");
    window.findChild<QTabWidget *>()->setCurrentIndex(1);
    QTest::qWait(160);
    auto *scroll=item(view->rootObject(),"hillEditorScroll");
    auto *shape=item(view->rootObject(),"hillShapeEditor");
    auto *perks=item(view->rootObject(),"hillLandingThreshold");
    check(scroll && shape && shape->isVisible() && perks && shape->mapToScene({}).y()>perks->mapToScene({}).y(),
          "3D profile opens expanded below the hill perks");
    scroll->setProperty("contentY",std::max(0.,scroll->property("contentHeight").toDouble()-double(scroll->height())));
    QTest::qWait(140);
    const auto preview=shape?shape->property("preview").value<QJSValue>().toVariant().toMap():QVariantMap{};
    check(shape && !preview["landing"].toList().isEmpty(),"the hill editor displays a sampled 3D profile");
    check(QMetaObject::invokeMethod(shape,"setLevel",Q_ARG(QVariant,0),Q_ARG(QVariant,2),Q_ARG(QVariant,true)),
          "the hill editor accepts a simple profile edit");
    const auto geometry=hills->profile()["geometry"].toMap();
    check(geometry["mode"]=="simple" && geometry["levels"].toList().value(0).toInt()==2,
          "changing the inrun slider stores its own level in the pack");
    view->grabFramebuffer().save(output+"/hill-shape-editor.png");
    hills->setGeometry({{"mode","custom"},{"certificate",preview["certificate"]}});
    shape->setProperty("technical",true);
    QTest::qWait(150);
    const auto keys=QStringLiteral("K HS e1 e2 es gates gateSpacing t gamma alpha r1 s h n P l1 l2 beta0 betaP beta betaL rL r2L r2 zU a delta ru b1 b2 bK bU V0 d q inrunCurve").split(' ');
    for(const auto &key:keys) {
        const auto *help=item(shape,"hillHelp-"+key);
        check(help && help->isVisible() && !help->property("explanation").toString().isEmpty(),
              "advanced hill parameter has help: "+key);
    }
    scroll->setProperty("contentY",std::max(0.,scroll->property("contentHeight").toDouble()-double(scroll->height())));
    QTest::qWait(120);
    view->grabFramebuffer().save(output+"/hill-shape-parameters.png");
    qInfo()<<"PASS: visual athlete and hill editors";
}
