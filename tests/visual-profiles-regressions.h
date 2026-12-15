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
    athlete.appearance.height=194;
    athlete.appearance.rightFoot=true;
    athlete.appearance.suit="#5a338c";
    check(AthleteProfile::fromJson(athlete.toJson(),restored,error) &&
          restored.appearance.toJson()==athlete.appearance.toJson(),"custom appearance survives a pack round trip");
    const auto style=Jump3DScript::flightStyle(restored.appearance);
    check(style.parallelSkis<0 && style.forwardLean>1 && style.bodyHeight==194 && style.rightFootFirst &&
          Jump3DScript::outfit(restored.appearance)["legs"]=="#5a338c","appearance maps to the 3D jump");
    auto invalid=athlete.toJson();
    auto appearance=invalid["appearance"].toObject();
    appearance["skis"]=7;
    invalid["appearance"]=appearance;
    check(!AthleteProfile::fromJson(invalid,restored,error),"out-of-range appearance is rejected");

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
    for(double side:{-1.,1.}) {
        Jump3D::JumpScript script;
        script.k=125;script.hs=140;script.distance=135.5;script.gate=7;script.seed=1234;
        script.style.asymmetry=side;
        const Jump3D::JumpAnimation flight(script,hill);
        const auto landing=flight.at(flight.landing());
        check(landing.position.z()*side>.8 && std::abs(hill.distanceAt(landing.position.x())-script.distance)<.05,
              "lateral style moves the landing across the hill without altering the scored distance");
    }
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
    clickControl(view,"athleteProfileTab0");
    window.findChild<QTabWidget *>()->setCurrentIndex(1);
    QTest::qWait(160);
    clickControl(view,"hillShapeToggle");
    QTest::qWait(140);
    auto *shape=item(view->rootObject(),"hillShapeEditor");
    const auto preview=shape?shape->property("preview").value<QJSValue>().toVariant().toMap():QVariantMap{};
    check(shape && !preview["landing"].toList().isEmpty(),"the hill editor displays a sampled 3D profile");
    check(QMetaObject::invokeMethod(shape,"setLevel",Q_ARG(QVariant,0),Q_ARG(QVariant,2),Q_ARG(QVariant,true)),
          "the hill editor accepts a simple profile edit");
    const auto geometry=hills->profile()["geometry"].toMap();
    check(geometry["mode"]=="simple" && geometry["levels"].toList().value(0).toInt()==2,
          "changing the inrun slider stores its own level in the pack");
    view->grabFramebuffer().save(output+"/hill-shape-editor.png");
    qInfo()<<"PASS: visual athlete and hill editors";
}
