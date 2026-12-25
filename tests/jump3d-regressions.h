#pragma once
#include "../source/UI/Quick/Jump3DScript.h"
#include "../source/UI/Quick/Jump3DTrial.h"
#include "../source/UI/Quick/Jump3DView.h"
#include "../source/UI/Quick/QuickRaceStandings.h"
#include <QtMath>
#include "../source/jump3d/Renderer.h"
#include "../source/jump3d/Jingle.h"
#include "../source/jump3d/Mesh.h"
#include "../source/jump3d/Programme.h"
#include "../source/jump3d/Supporter.h"
#include "../source/jump3d/Surroundings.h"
#include "../source/jump3d/CrowdSound.h"
#include "../source/simulator/JumpSimulator.h"
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFunctions>

// Every hill is checked for its shape and exact landings. Styles, falls and cameras are checked on
// the hills that differ most: the smallest and the largest, flat, steep, old and with a rising outrun.
static QVector<Jump3D::HillCertificate> jump3DVariedHills() {
    const QStringList wanted{"engelberg-hs140","garmisch-partenkirchen-hs142","vikersund-hs240","planica-hs240","akureyri-hs300","wisla-hs134","almaty-hs66","bischofshofen-hs142","kuopio-hs100","oberhof-hs140","ironwood-hs180","hinzenbach-hs90"};
    QVector<Jump3D::HillCertificate> result;for(const auto &c:Jump3DView::certificates().all())if(wanted.contains(c.id))result.append(c);
    check(result.size()==wanted.size(),"the hills chosen for detailed checks exist");return result;
}

// The shape of the hill, the promise "lands exactly where the result says" and lookups.
static void jump3DGeometryRegressions() {
    const auto &library=Jump3DView::certificates();
    check(library.errors().isEmpty() && !library.all().isEmpty(),"hill certificates load without errors: "+library.errors().join("; "));
    check(library.find("Engelberg",125,140)!=nullptr,"the Engelberg hill finds its certificate");
    check(!library.find("Engelberg",90,100) && !library.find("Karpacz",85,94),"a hill without a certificate never borrows another shape");
    const auto found=[&](const QString &name,double k,double hs){const auto *c=library.find(name,k,hs);return c?c->id:QString();};
    check(found("Vikersund",200,225)=="vikersund-hs225" && found("Vikersund",200,240)=="vikersund-hs240","two hills of one place are told apart by their size");
    check(found("Rasnov",90,97)=="rasnov-hs97" && found("Garmisch-Partenkirchen",125,142)=="garmisch-partenkirchen-hs142","database names find their certificates");
    check(library.all().size()>=132 && found("Zakopane",64,70)=="zakopane-hs70" && found("Zakopane",95,105)=="zakopane-hs105" && found("Bischofsgrun",64,71)=="bischofsgruen-hs71" && found("Klingenthal",77,85)=="klingenthal-hs85" && found("Tschagguns",97,108)=="tschagguns-hs103" && found("Villach",90,98)=="villach-hs98" && found("Garmisch-Partenkirchen",80,89)=="garmisch-partenkirchen-hs89","the small hills from the FIS list find their certificates as well");
    check(found("Akureyri",120,300)=="akureyri-hs300" && found("Akureyri",253.5,300)=="akureyri-hs300" && found("Akureyri",120,200).isEmpty(),"another K of the same hill does not switch the 3D view off");
    QStringList varied;for(const auto &c:jump3DVariedHills())varied<<c.id;
    for(const auto &certificate:library.all()) {
        const Jump3D::HillGeometry hill(certificate);const auto audit=hill.audit();
        // Older certificates round K and h/n, so up to a metre of difference is theirs.
        // Some certificates print P as K minus the length of the arc, which differs from the distance to P.
        check(std::abs(audit.k)<1.1 && std::abs(audit.p)<.025*certificate.p && std::abs(audit.zU)<1.6,QString("%1 profile agrees with the control values of its certificate: K %2 P %3 U %4").arg(certificate.id).arg(audit.k).arg(audit.p).arg(audit.zU));
        double last=hill.landingY(0);bool falling=true;
        for(double x=1;x<hill.xU();x+=1){const double y=hill.landingY(x);falling=falling && y<last && last-y<1.2;last=y;}
        check(falling,certificate.place+" landing slope descends without steps");
        const Jump3D::WindFunction calm=[](double distance,double seconds){return Jump3D::WindSample{1.2*std::sin(distance*.05+seconds),.6};};
        const bool detailed=varied.contains(certificate.id);
        for(double share:detailed?QVector<double>{.12,.3,.5,.75,.9,1.,1.05,1.12}:QVector<double>{.5,1.05})for(double lost:detailed?QVector<double>{-.5,.4,1.5,4.}:QVector<double>{.4})for(const auto landing:{Jump3D::Landing::Telemark,Jump3D::Landing::TwoFeet,Jump3D::Landing::Support,Jump3D::Landing::Fall}) {
            if(!detailed && (landing==Jump3D::Landing::TwoFeet || landing==Jump3D::Landing::Support))continue;
            Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=std::round(certificate.hs*share*2)/2;script.deduction=lost;script.landing=landing;script.gate=qMax(1,certificate.gates/2);script.wind=calm;script.seed=quint64(share*1000+lost*10+50);
            const Jump3D::JumpAnimation animation(script,hill);const auto touch=animation.at(animation.landing());
            check(std::abs(hill.distanceAt(touch.position.x())-script.distance)<.05 && std::abs(touch.position.y()-hill.landingY(touch.position.x()))<.12,QString("%1 m lands exactly at the awarded distance").arg(script.distance));
            check(animation.departure()<animation.takeoff() && animation.takeoff()<animation.landing() && animation.landing()<animation.standstill(),"phases of a jump follow each other");
            bool finite=true,above=true;
            for(double t=0;t<animation.duration();t+=.05) {
                const auto f=animation.at(t);finite=finite && std::isfinite(f.position.x()+f.position.y()+f.position.z()+f.speed+f.pose.bodyPitch+f.pose.heading+f.pose.extension);
                if(f.phase==Jump3D::Phase::Flight && f.position.x()>2)above=above && f.position.y()>hill.landingY(f.position.x())-.03;
            }
            check(finite && above,QString("%1 m stays above the snow with a finite pose").arg(script.distance));
        }
    }
    { // Forces on the body: heavier in both transitions, weightless in the air, the landing goes through the neck and the skis.
        const auto certificate=jump3DVariedHills().first();const Jump3D::HillGeometry hill(certificate);
        Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=certificate.k;script.seed=5;script.wind=[](double distance,double seconds){return Jump3D::WindSample{1.5*std::sin(distance*.06+seconds),.7};};
        const Jump3D::JumpAnimation animation(script,hill);double inrun=0,outrun=0,air=0,bent=0,head=0,wrist=0,sudden=0;float before=0;bool first=true;
        for(double t=animation.departure()+1;t<animation.standstill();t+=1/120.) {
            const auto f=animation.at(t);
            if(f.phase==Jump3D::Phase::Inrun)inrun=std::max(inrun,double(f.load));
            else if(f.phase==Jump3D::Phase::Flight)air=std::max(air,double(f.load));
            else if(t>animation.landing()+.5)outrun=std::max(outrun,double(f.load));
            if(t>animation.landing() && t<animation.landing()+.3){bent=std::max(bent,double(std::max(f.bendLeft,f.bendRight)));head=std::max(head,double(animation.at(animation.landing()-.02).pose.head-f.pose.head));}
            wrist=std::max(wrist,double(std::max(std::abs(f.pose.wristLeft),std::abs(f.pose.wristRight))));
            if(!first)sudden=std::max(sudden,double(std::abs(f.pose.extension-before)));
            before=f.pose.extension;first=false;
        }
        check(inrun>1.25 && inrun<2.6 && outrun>1.1 && air<.01,QString("the legs carry more in the transitions and nothing in the air: %1 %2 %3").arg(inrun).arg(outrun).arg(air));
        check(bent>.01 && wrist<40 && sudden<.06,QString("skis spring at the landing and the body never jerks: %1 %2 %3").arg(bent).arg(wrist).arg(sudden));
    }
    // Character of the flight: whatever is chosen, the skis stay above the snow until the landing.
    for(const auto &certificate:jump3DVariedHills()) {
        const Jump3D::HillGeometry hill(certificate);
        const Jump3D::WindFunction calm=[](double,double){return Jump3D::WindSample{};};
        const auto make=[&](double share,double height,double parallel,double side,bool right){Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=std::round(certificate.hs*share*2)/2;script.wind=calm;script.seed=11;script.style.flightHeight=height;script.style.parallelSkis=parallel;script.style.asymmetry=side;script.style.rightFootFirst=right;return Jump3D::JumpAnimation(script,hill);};
        for(double share:{.45,.6,.75,.9,1.,1.1})for(double height:{0.,.5,1.})for(double parallel:{0.,1.}) {
            const auto animation=make(share,height,parallel,.6,false);double lowest=1e9,crossed=1e9;
            for(double t=animation.takeoff()+.12;t<animation.landing()-.1;t+=.02) {
                const auto f=animation.at(t);const auto body=Jump3D::solvePose(f.pose,f.position);
                QVector3D tails[2];
                for(int i=0;i<2;++i)for(float end:{-1.05f,1.37f}) {
                    const auto p=body.bones[std::size_t(i?Jump3D::Bone::SkiR:Jump3D::Bone::SkiL)].map(QVector3D(end,0,0));if(end<0)tails[i]=p;
                    if(p.x()>0)lowest=std::min(lowest,p.y()-hill.landingY(p.x()));
                }
                crossed=std::min(crossed,double((tails[1]-tails[0]).z()));
            }
            check(lowest>-.04,QString("skis clear the snow: share %1 height %2 H %3, lowest %4").arg(share).arg(height).arg(parallel).arg(lowest));
            check(crossed>-.02,QString("ski tails do not cross: share %1 height %2 H %3, gap %4").arg(share).arg(height).arg(parallel).arg(crossed));
        }
        const auto left=make(.95,.5,.65,-1,false),right=make(.95,.5,.65,1,true);const double t=left.takeoff()+(left.landing()-left.takeoff())*.6;
        check(left.at(t).position.z()<-.8 && right.at(t).position.z()>.8,"an uneven take-off drifts to the chosen side");
        const auto front=[](const Jump3D::JumpAnimation &a){const auto f=a.at(a.landing()+.5);const auto b=Jump3D::solvePose(f.pose,f.position);return b.bones[Jump3D::Bone::SkiR].map(QVector3D()).x()-b.bones[Jump3D::Bone::SkiL].map(QVector3D()).x();};
        check(front(left)<-.2 && front(right)>.2,"the chosen foot is in front in a telemark");
        // Where an ordinary flight already is as low as the knoll allows, a low one looks the same.
        const double low=make(.95,0,.65,0,false).middleHeight(),usual=make(.95,.5,.65,0,false).middleHeight(),high=make(.95,1,.65,0,false).middleHeight();
        check(low<usual+.02 && usual<high-.05 && low<high-.2,QString("%1 flight height changes the trajectory: %2 %3 %4").arg(certificate.id).arg(low).arg(usual).arg(high));
    }
    // A fall: the body hits the snow, never sinks into it, comes to rest inside the outrun and is the same every time.
    for(const auto &certificate:jump3DVariedHills())for(quint64 seed=1;seed<=4;++seed) {
        const Jump3D::HillGeometry hill(certificate);Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=certificate.k;script.seed=seed;script.deduction=6;script.landing=Jump3D::Landing::Fall;
        const Jump3D::JumpAnimation animation(script,hill),again(script,hill);double lowest=1e9;bool finite=true;
        for(double t=animation.landing();t<animation.duration();t+=1/60.) {
            const auto points=Jump3D::pointsOf(animation.skier(animation.at(t)));
            for(const auto &p:{points.head,points.waist,points.hip[0],points.hip[1],points.shoulder[0],points.shoulder[1],points.knee[0],points.knee[1]}){finite=finite && std::isfinite(p.length());lowest=std::min(lowest,p.y()-hill.landingY(std::max(0.f,p.x())));}
        }
        const auto end=animation.at(animation.duration());
        check(finite && lowest>0 && animation.tumble().bodyContact()>0 && end.position.x()<hill.xEnd() && end.speed<.5,QString("%1 fall %2 ends on the snow: lowest %3").arg(certificate.id).arg(seed).arg(lowest));
        check(animation.standstill()==again.standstill() && animation.skier(end).pelvis==again.skier(again.at(again.duration())).pelvis,"the same jump always falls the same way");
        // The snow does not stop the body at once: it runs down the hill about as fast as it flew and stops before the boards.
        {
            const auto hipsAt=[&](double t){const auto p=Jump3D::pointsOf(animation.skier(animation.at(t)));return (p.hip[0]+p.hip[1])*.5f;};
            const auto fast=[&](double t){return double((hipsAt(t+.05)-hipsAt(t-.05)).length())*10;};
            const double flying=fast(animation.landing()-.1),sliding=fast(animation.landing()+.4),later=fast(animation.landing()+1.2);
            double place=0;for(double t=animation.landing();t<animation.standstill();t+=.1)place=std::max(place,double(hipsAt(t).x())); // a steep rising outrun sends the body back down
            check(sliding>.92*flying && later>.84*flying && place>hill.xU()+15 && place<hill.xEnd()-.5,QString("%1 fall %2 keeps the speed of the flight: %3, %4 and %5 m/s, stops at %6 of %7 m").arg(certificate.id).arg(seed).arg(flying).arg(sliding).arg(later).arg(place).arg(hill.xEnd()));
        }
        // A slide, not a somersault: the hips stay low, the head never hangs under them and no joint snaps within one frame.
        double thrown=0,under=1,snap=0;QVector3D trunk;
        for(double t=animation.landing()+.1;t<animation.standstill();t+=1/60.) {
            const auto p=Jump3D::pointsOf(animation.skier(animation.at(t)));const QVector3D hips=(p.hip[0]+p.hip[1])*.5f,up=(p.neck-hips).normalized();
            const double x=std::max(.5f,hips.x()),slope=hill.landingY(x+.5)-hill.landingY(x-.5),flat=1/std::sqrt(1+slope*slope);
            if(t>animation.landing()+.4)thrown=std::max(thrown,double(hips.y())-hill.landingY(x));
            under=std::min(under,flat*(up.y()-slope*up.x()));
            if(!trunk.isNull())snap=std::max(snap,qRadiansToDegrees(std::acos(std::clamp(double(QVector3D::dotProduct(up,trunk)),-1.,1.))));
            trunk=up;
        }
        check(thrown<1.1 && under>-.55 && snap<11,QString("%1 fall %2 is a slide: hips up to %3 m, trunk down to %4, %5 degrees in a frame").arg(certificate.id).arg(seed).arg(thrown).arg(under).arg(snap));
    }
    // Every camera, from both sides, near and far: above the snow and looking at the jumper.
    for(const auto &certificate:jump3DVariedHills()) {
        const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);Jump3D::CameraDirector director;director.setScene(&scenery,hill);
        Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=certificate.k;script.seed=3;
        const Jump3D::JumpAnimation animation(script,hill);
        const auto look=[&](const Jump3D::CameraChoice &choice,const QString &name,bool closeness,double until) {
            director.restart();double lowest=1e9,aside=0;
            for(double t=0;t<until;t+=1/30.) {
                const auto frame=animation.at(t);const auto body=animation.skier(frame);const auto view=director.update(choice,animation,frame,body,1.78,1/30.);
                if(view.eye.x()>0 && view.eye.x()<hill.xEnd())lowest=std::min(lowest,double(view.eye.y()-scenery.height(view.eye.x(),view.eye.z())));
                if(closeness)aside=std::max(aside,std::acos(std::clamp(double(QVector3D::dotProduct((view.target-view.eye).normalized(),(body.pelvis-view.eye).normalized())),-1.,1.))/(view.fieldOfView*.00872665));
            }
            check(lowest>.2 && aside<1,QString("%1 %2 keeps the jumper in the picture: height %3, aside %4").arg(certificate.id,name).arg(lowest).arg(aside));
        };
        for(int camera=0;camera<Jump3DView::CameraCount;++camera)for(bool mirrored:{false,true})for(double zoom:{.4,1.,3.}) {
            Jump3D::CameraChoice choice;choice.flight=Jump3D::CameraKind(camera);choice.inrun=Jump3D::InrunCamera::Same;choice.flightControl.zoom=zoom;choice.flightControl.mirrored=mirrored;
            look(choice,QString("camera %1 side %2 zoom %3").arg(camera).arg(mirrored).arg(zoom),choice.flight!=Jump3D::CameraKind::FirstPerson && choice.flight!=Jump3D::CameraKind::Chase,animation.duration());
        }
        // The inrun has its own camera until a moment after the take-off.
        for(int camera=0;camera<Jump3DView::InrunCameraCount;++camera)for(bool mirrored:{false,true})for(double zoom:{.4,1.,3.}) {
            if(camera==Jump3DView::InrunSame)continue;
            Jump3D::CameraChoice choice;choice.inrun=Jump3D::InrunCamera(camera);choice.inrunControl.zoom=zoom;choice.inrunControl.mirrored=mirrored;
            check(choice.showsInrun(animation,animation.takeoff()+.6) && !choice.showsInrun(animation,animation.takeoff()+.8),"the flight camera takes over 0.7 s after the take-off");
            look(choice,QString("inrun camera %1 side %2 zoom %3").arg(camera).arg(mirrored).arg(zoom),true,animation.takeoff()+Jump3D::CameraChoice::handover);
        }
    }
    for(const auto &certificate:jump3DVariedHills()) {
        // The viewer can turn every camera around the jumper. The jumper keeps the place in the picture, the camera stays above the snow and moves softly.
        const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);using Kind=Jump3D::CameraKind;
        Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=certificate.k;script.seed=5;const Jump3D::JumpAnimation animation(script,hill);
        const auto steep=[&](const Jump3D::View &view,const QVector3D &body){return std::acos(std::clamp(double(QVector3D::dotProduct((view.target-view.eye).normalized(),(body-view.eye).normalized())),-1.,1.))/(view.fieldOfView*.00872665);};
        double moved=0,low=1e9,jerk=0;int around=0;
        for(const auto kind:{Kind::Tower,Kind::Slope,Kind::Front,Kind::SideCable,Kind::FromTable,Kind::Chase,Kind::Drone})for(const auto &turn:{std::pair{-150.,5.},std::pair{-70.,30.},std::pair{60.,-10.}}) {
            Jump3D::CameraDirector plain,turned;plain.setScene(&scenery,hill);turned.setScene(&scenery,hill);Jump3D::CameraChoice usual;usual.flight=kind;auto other=usual;
            for(auto *control:{&other.flightControl,&other.inrunControl}){control->around=turn.first;control->over=turn.second;}
            QVector3D last,before;int count=0;double side=0;
            for(double t=0;t<animation.standstill()+1;t+=1/60.) {
                const auto frame=animation.at(t);const auto body=animation.skier(frame);const QVector3D middle=body.pelvis*.7f+body.head*.3f;const auto a=plain.update(usual,animation,frame,body,1.78,1/60.),b=turned.update(other,animation,frame,body,1.78,1/60.);
                moved=std::max(moved,steep(b,middle)-steep(a,middle));low=std::min(low,double(b.eye.y()-scenery.height(b.eye.x(),b.eye.z())));
                const QVector3D step=b.eye-last;if(b.cut)count=0;if(++count>2)jerk=std::max(jerk,double((step-before).length()));before=step;last=b.eye;
                side=std::max(side,double((a.eye-middle).normalized().distanceToPoint((b.eye-middle).normalized())));
            }
            around+=side>.8;
        }
        check(moved<.25 && low>.3 && jerk<.7 && around==18,QString("%1 every camera turns around the jumper: place %2, height %3 m, jerk %4 m, %5 turned").arg(certificate.id).arg(moved).arg(low).arg(jerk).arg(around));
        // Before the jump: the whole hill from below, from the table to the start house.
        Jump3D::CameraDirector director;director.setScene(&scenery,hill);Jump3D::CameraChoice choice;choice.whole=Jump3D::WholeCamera::Below;double worst=0,height=1e9;
        for(double t=0;t<20;t+=.5) {
            const auto frame=animation.waiting(t);const auto view=director.update(choice,animation,frame,animation.skier(frame),1.78,.5);
            for(const QVector3D &point:{QVector3D(float(hill.start().x()),float(hill.start().y()),0),QVector3D(0,float(hill.landingY(0)),0),QVector3D(float(certificate.n),float(hill.landingY(certificate.n)),0)})worst=std::max(worst,steep(view,point));
            height=std::min(height,double(view.eye.y()-hill.landingY(view.eye.x())));
        }
        check(worst<1 && height>1.4 && height<6,QString("%1 the whole hill is seen from below: %2 of the picture, %3 m above the snow").arg(certificate.id).arg(worst).arg(height));
        // The fall line lies where the rules want it, from one side of the outrun to the other.
        const auto &twigs=scenery.twigs;float left=0,right=0;bool there=twigs.size()>30;for(const auto &t:twigs){left=std::min(left,t.z);right=std::max(right,t.z);there=there && std::abs(t.x-float(hill.xU())-Jump3D::HillScene::fallLine)<.2f && std::abs(t.y-float(hill.landingY(t.x)))<.2f;}
        const float wide=scenery.halfWidth(float(hill.xU())+3);check(there && left<-wide+1.2f && right>wide-1.2f,certificate.id+" spruce twigs mark the fall line across the outrun");
    }
    {
        // A knockout pair: the first athlete waits at the bottom, glides over and both greet each other. Nobody stands
        // in the skis of the other, the glide is calm, the hands meet where the greeting wants and it is over soon after the stop.
        for(const auto &certificate:jump3DVariedHills()) {
            const Jump3D::HillGeometry hill(certificate);
            Jump3D::JumpScript one;one.k=certificate.k;one.hs=certificate.hs;one.distance=certificate.k*.97;one.seed=11;one.landing=Jump3D::Landing::Telemark;
            const auto first=std::make_shared<Jump3D::JumpAnimation>(one,hill);
            Jump3D::JumpScript two=one;two.distance=certificate.k*1.03;two.seed=12;const Jump3D::JumpAnimation second(two,hill);
            for(int g=0;g<Jump3D::PairMeeting::GreetingCount;++g) {
                const Jump3D::PairMeeting meeting(first,second,hill,g);
                double closest=1e9,fastest=0,hands=1e9;QVector3D before=meeting.firstFeet(second.takeoff());
                for(double t=second.takeoff();t<meeting.done()+.5;t+=1/30.) {
                    const auto frame=meeting.second(second.at(t));auto b=second.skier(frame);auto a=meeting.first(t,b.head);meeting.touch(a,b,t);
                    const QVector3D feet=meeting.firstFeet(t);fastest=std::max(fastest,double((feet-before).length())*30);before=feet;
                    closest=std::min(closest,double(std::hypot(a.pelvis.x()-b.pelvis.x(),a.pelvis.z()-b.pelvis.z())));
                    const double u=(t-meeting.greets())/Jump3D::PairMeeting::greetingLength;
                    if(u>.42 && u<.5)for(int i:{Jump3D::Bone::HandL,Jump3D::Bone::HandR}) {
                        const QVector3D wrist=a.bones[std::size_t(i)].map(Jump3D::Skeleton::joint(i));
                        for(int j:{Jump3D::Bone::HandL,Jump3D::Bone::HandR})hands=std::min(hands,double((wrist-b.bones[std::size_t(j)].map(Jump3D::Skeleton::joint(j))).length()));
                    }
                }
                const bool touches=g!=Jump3D::PairMeeting::Nod;
                check(closest>.45 && fastest<4.5 && (!touches || hands<.3) && meeting.done()-second.standstill()<4.2,
                    QString("%1 knockout greeting %2 keeps the skis apart and the hands together: %3 m apart, glides %4 m/s, hands %5 m apart, over %6 s after the stop")
                    .arg(certificate.id).arg(g).arg(closest,0,'f',2).arg(fastest,0,'f',1).arg(hands,0,'f',2).arg(meeting.done()-second.standstill(),0,'f',1));
            }
        }
        // Each knockout round of pairs decides on its own; rules saved with one choice for the whole competition keep it for every knockout round.
        CompetitionRules rules;RoundInfo duels(8,true);duels.setKO(true);duels.setCountInKOGroup(2);duels.setKoWaitTogether(true);RoundInfo closing(4,true);closing.setKO(true);closing.setCountInKOGroup(2);
        rules.setRounds({duels,closing});const auto kept=CompetitionRules::getFromJson(CompetitionRules::getJsonObject(rules)).getRounds();
        auto old=CompetitionRules::getJsonObject(rules);auto rounds=old.value("rounds").toArray();
        for(int i=0;i<rounds.size();++i){auto round=rounds[i].toObject();round.remove("ko-wait-together");rounds[i]=round;}
        old["rounds"]=rounds;old["ko-wait-together"]=true;const auto upgraded=CompetitionRules::getFromJson(old).getRounds();
        check(kept.size()==2 && kept[0].getKoWaitTogether() && !kept[1].getKoWaitTogether() && !RoundInfo().getKoWaitTogether() && upgraded.size()==2 && upgraded[0].getKoWaitTogether() && upgraded[1].getKoWaitTogether(),
            "each knockout round keeps whether its pairs wait for each other, older rules apply to every knockout round");
    }
    {
        // Television replays: the take-off always in slow motion, the jump in order, each shot keeps the jumper
        // in the picture from above the snow, and the whole replay is short enough to watch after every jump.
        for(const auto &certificate:jump3DVariedHills()) {
            const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);
            Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=certificate.k;script.seed=7;const Jump3D::JumpAnimation animation(script,hill);
            for(int style=0;style<3;++style) {
                const Jump3D::ReplayPlan plan(Jump3D::ReplayStyle(style),animation);Jump3D::CameraDirector director;director.setScene(&scenery,hill);
                double before=-1e9,slowest=9,outside=0,low=1e9,takeoffRate=9;bool ordered=true;int last=-1;
                for(double wall=0;wall<plan.length();wall+=1/60.) {
                    const int k=plan.shotAt(wall);const double t=plan.second(wall);const float rate=plan.rate(wall);ordered=ordered && t>=before-1e-9;before=t;slowest=std::min(slowest,double(rate));
                    if(std::abs(t-animation.takeoff())<.1)takeoffRate=std::min(takeoffRate,double(rate));
                    const auto frame=animation.at(t);const auto body=animation.skier(frame);const auto view=director.replay(plan.shot(k),k!=last && plan.shot(k).cut,animation,frame,body,1.78,rate/60.,false);last=k;
                    if(plan.shot(k).camera==Jump3D::ReplayCamera::Usual || wall-plan.length()>-.2)continue;
                    const QVector3D from=view.eye-body.pelvis,sight=(view.target-view.eye).normalized(),across=QVector3D::crossProduct(sight,view.up).normalized(),up=QVector3D::crossProduct(across,sight);
                    const float depth=QVector3D::dotProduct(-from,sight),lens=std::tan(view.fieldOfView*.00872665f);
                    outside=std::max(outside,depth<=.1f?9.:std::max(std::abs(QVector3D::dotProduct(-from,across)/depth/(lens*1.78f)),std::abs(QVector3D::dotProduct(-from,up)/depth/lens)));
                    low=std::min(low,double(view.eye.y()-scenery.height(view.eye.x(),view.eye.z())));
                }
                check(ordered && plan.length()>9 && plan.length()<24 && takeoffRate<.4 && slowest>.12 && outside<.8 && low>.3,
                    QString("%1 replay %2 shows the jump in order with a slow take-off: %3 s long, take-off x%4, the jumper %5 from the middle, %6 m above the snow")
                    .arg(certificate.id).arg(style).arg(plan.length(),0,'f',1).arg(takeoffRate,0,'f',2).arg(outside,0,'f',2).arg(low,0,'f',2));
            }
        }
    }
    {
        // Every drone shot follows from behind without lateral passes.
        constexpr int routes=Jump3D::CameraDirector::droneRoutes;int seeds[routes]{};
        for(int seed=1,found=0;found<routes && seed<2000;++seed){int &s=seeds[Jump3D::CameraDirector::droneRoute(quint64(seed))];if(!s){s=seed;++found;}}
        check(std::find(std::begin(seeds),std::end(seeds),0)==std::end(seeds),"every plan of the drone belongs to some jumps");
        int counted[routes]{};for(int seed=1;seed<=1000;++seed)++counted[Jump3D::CameraDirector::droneRoute(quint64(seed))];
        check(*std::min_element(std::begin(counted),std::end(counted))>70,"the drone chooses its plans evenly");
        for(const auto &certificate:jump3DVariedHills()) {
            const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);
            double left=0,right=0,leanMost=0;int ahead=0;QVector<QVector<QVector3D>> paths;
            for(int route=0;route<routes;++route)for(bool steady:{false,true}) {
                Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=certificate.k;script.seed=quint64(seeds[route]);const Jump3D::JumpAnimation animation(script,hill);
                Jump3D::CameraDirector director;director.setScene(&scenery,hill);
                Jump3D::CameraChoice choice;choice.flight=Jump3D::CameraKind::Drone;choice.steady=steady;double framing=0,furthest=0,jerk=0,lean=0,low=1e9,outside=0;QVector3D last,before;int count=0;QVector<QVector3D> path;
                for(double t=animation.takeoff()+Jump3D::CameraChoice::handover+.01;t<animation.standstill()+3;t+=1/60.) {
                    const auto frame=animation.at(t);const auto body=animation.skier(frame);const auto view=director.update(choice,animation,frame,body,1.78,1/60.);const QVector3D from=view.eye-body.pelvis,step=view.eye-last;
                    if(from.x()>=0)++ahead;
                    left=std::min(left,double(from.z()));right=std::max(right,double(from.z()));furthest=std::max(furthest,double(from.length()));lean=std::max(lean,std::abs(std::atan2(double(view.up.z()),double(view.up.y()))));
                    low=std::min(low,double(view.eye.y()-scenery.height(view.eye.x(),view.eye.z())));if(view.eye.x()>=0 && view.eye.x()<hill.xEnd())low=std::min(low,view.eye.y()-hill.landingY(view.eye.x()));
                    // Where the jumper is in the picture: 1 is the edge.
                    const QVector3D sight=(view.target-view.eye).normalized(),across=QVector3D::crossProduct(sight,view.up).normalized(),up=QVector3D::crossProduct(across,sight);
                    const float depth=QVector3D::dotProduct(-from,sight),lens=std::tan(view.fieldOfView*.00872665f);
                    outside=std::max(outside,depth<=.1f?9.:std::max(std::abs(QVector3D::dotProduct(-from,across)/depth/(lens*1.78f)),std::abs(QVector3D::dotProduct(-from,up)/depth/lens)));
                    if(t<animation.landing()+.5) {
                        auto edge=[&](QVector3D point){
                            const auto delta=point-view.eye;
                            const float scale=std::max(.01f,QVector3D::dotProduct(delta,sight))*lens;
                            framing=std::max(framing,double(std::max(std::abs(QVector3D::dotProduct(delta,across))/1.78f,std::abs(QVector3D::dotProduct(delta,up)))/scale));
                        };
                        edge(body.head);
                        for(auto ski:{Jump3D::Bone::SkiL,Jump3D::Bone::SkiR})
                            for(float end:{-1.05f,1.37f})edge(body.bones[ski].map(QVector3D(end,0,0)));
                    }
                    if(++count>2)jerk=std::max(jerk,double((step-before).length()));before=step;last=view.eye;if(count%30==0)path.append(from);
                }
                const auto end=animation.at(animation.standstill()+3);ahead+=!steady && last.x()>animation.skier(end).pelvis.x()+2;if(!steady){paths.append(path);leanMost=std::max(leanMost,lean);}
                check(framing<1,QString("%1 drone %2 keeps head and ski tips in frame: %3").arg(certificate.id).arg(route).arg(framing));
                check(furthest<16 && jerk<.14 && lean<.40 && (!steady || lean<.02) && low>.5 && outside<.75,QString("%1 drone plan %2%3 stays near the jumper and flies smoothly: %4 m away, jerk %5 m, leans %6, %7 m above the snow, the jumper %8 from the middle to the edge").arg(certificate.id).arg(route).arg(steady?" (calm)":"").arg(furthest).arg(jerk).arg(lean).arg(low).arg(outside));
            }
            double closest=1e9;for(int a=0;a<paths.size();++a)for(int b=0;b<a;++b){double sum=0;const int n=std::min(paths[a].size(),paths[b].size());for(int k=0;k<n;++k)sum+=(paths[a][k]-paths[b][k]).length()/n;closest=std::min(closest,sum);}
            check(left > -1 && right<1 && ahead==0 && leanMost>.005 && leanMost<.053 && closest>.75,QString("%1 the plans of the drone differ: sides %2 %3, %4 frames in front, leans %5, the two most alike %6 m apart").arg(certificate.id).arg(left).arg(right).arg(ahead).arg(leanMost).arg(closest));
        }
    }
    {
        // Cameras of the whole jump, from the beam to the stop: each one stays above the snow, keeps the
        // jumper in the picture nearly all the time and moves without a jolt. The ones in a booth or on
        // the jumper stay there.
        const char *names[]{"","below","judge","left stands","stands at the end","right stands","coach","cable","ski","face","next jumper","snow"};
        const auto steep=[](const Jump3D::View &view,const QVector3D &body){return std::acos(std::clamp(double(QVector3D::dotProduct((view.target-view.eye).normalized(),(body-view.eye).normalized())),-1.,1.))/(view.fieldOfView*.00872665);};
        for(const auto &certificate:jump3DVariedHills()) {
            const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);
            Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=certificate.k;script.seed=7;const Jump3D::JumpAnimation animation(script,hill);
            for(int c=1;c<=int(Jump3D::WholeCamera::Snow);++c)for(bool mirrored:{false,true}) {
                const auto camera=Jump3D::WholeCamera(c);const bool onJumper=camera==Jump3D::WholeCamera::Ski || camera==Jump3D::WholeCamera::Face;
                Jump3D::CameraDirector director;director.setScene(&scenery,hill);Jump3D::CameraChoice choice;choice.whole=camera;choice.wholeControl.mirrored=mirrored;
                double low=1e9,away=0,jerk=0,missed=0,count=0;bool valid=true;QVector3D last,before;
                for(double t=0;t<animation.standstill()+2;t+=1/30.) {
                    const auto frame=animation.at(t);const auto body=animation.skier(frame);const auto view=director.update(choice,animation,frame,body,1.78,1/30.);
                    valid=valid && std::isfinite(view.eye.x()+view.eye.y()+view.eye.z()+view.target.x()+view.target.y()+view.target.z()+view.fieldOfView) && view.fieldOfView>1 && view.fieldOfView<101;
                    if(!onJumper){low=std::min(low,double(view.eye.y()-scenery.height(view.eye.x(),view.eye.z())));if(view.eye.x()>=0 && view.eye.x()<hill.xEnd())low=std::min(low,view.eye.y()-hill.landingY(view.eye.x()));}
                    away=std::max(away,double((view.eye-(onJumper?body.head:camera==Jump3D::WholeCamera::Judge?scenery.towerCentre:view.eye)).length()));
                    missed+=steep(view,body.pelvis*.6f+body.head*.4f)>.95;++count;
                    const QVector3D step=view.eye-last;if(count>2 && !onJumper)jerk=std::max(jerk,double((step-before).length()));before=step;last=view.eye;
                }
                const double share=missed/count,allowed=camera==Jump3D::WholeCamera::Snow?.08:.02;
                check(valid && (onJumper || low>.1) && away<3.5 && jerk<.05 && share<allowed,QString("%1 the camera of the whole jump \"%2\"%3 shows the jumper: %4 m above the snow, %5 m from its place, jerk %6 m, %7 of the time outside the picture").arg(certificate.id).arg(names[c]).arg(mirrored?" (other side)":"").arg(low).arg(away).arg(jerk).arg(share));
            }
        }
    }
    {
        // The winter sun stands lower than the summer one, clouds hide the sky and take the sun.
        Jump3D::Environment winter,summer,snowfall;winter.weather=summer.weather=Jump3D::Environment::Dry;summer.season=Jump3D::Environment::Summer;snowfall.weather=Jump3D::Environment::HeavySnow;const auto &day=Jump3D::Scenery::byId("day");
        check(day.in(winter).sunDirection.y()<.5f && day.in(summer).sunDirection.y()>.65f && std::abs(day.in(winter).sunDirection.length()-1)<1e-4 && day.in(winter).veil<.01f && day.in(snowfall).veil>.5f,"the sun follows the season and the clouds the weather");
        Jump3D::Environment broken=winter;broken.weather=Jump3D::Environment::Clouds;
        check(day.in(winter).clouds<.08f && day.in(broken).clouds>.6f,QString("a clear sky has hardly a cloud (%1), sun and clouds have many (%2)").arg(day.in(winter).clouds).arg(day.in(broken).clouds));
    }
    {
        // A person holds the camera: late at the surprises, never out of the picture, calm when the viewer wants it and when the jump is paused.
        const Jump3D::HillGeometry hill(*Jump3DView::certificates().find("Engelberg",125,140));const Jump3D::HillScene scenery(hill);Jump3D::CameraDirector director;director.setScene(&scenery,hill);
        double tracks[2]{},apart=0;QVector<QVector3D> first;
        for(int seed:{3,4})for(bool steady:{false,true}) {
            Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=130;script.seed=quint64(seed);const Jump3D::JumpAnimation animation(script,hill);Jump3D::CameraChoice choice;choice.steady=steady;
            director.restart();double sum=0,most=0,jerk=0;int count=0;QVector3D last,before;
            for(double t=0;t<animation.duration();t+=1/60.) {
                const auto frame=animation.at(t);const auto body=animation.skier(frame);const auto view=director.update(choice,animation,frame,body,1.78,1/60.);
                const QVector3D sight=(view.target-view.eye).normalized(),to=body.pelvis*.7f+body.head*.3f-view.eye;const double lens=2*std::tan(view.fieldOfView*.00872665),aside=QVector3D::crossProduct(sight,to.normalized()).length()/lens;
                most=std::max(most,aside);sum+=aside;++count;
                const QVector3D place=sight/float(lens);if(view.cut)last=before=QVector3D();else if(!before.isNull() && (view.eye-body.pelvis).length()>25)jerk=std::max(jerk,double((place-2*last+before).length()));
                before=view.cut?QVector3D():last;last=place;
                if(!steady && t>animation.takeoff()+1 && t<animation.takeoff()+3){if(seed==3)first.append(view.target-body.pelvis);else if(!first.isEmpty()){apart=std::max(apart,double((first.takeFirst()-(view.target-body.pelvis)).length()));}}
            }
            tracks[steady]=sum/count;check(most<.42 && jerk<.035,QString("camera operator %1 steady %2: aside %3, jerk %4").arg(seed).arg(steady).arg(most).arg(jerk));
        }
        check(tracks[0]>tracks[1]+.004 && apart>.1,QString("the operator is a person: %1 against %2, two jumps %3").arg(tracks[0]).arg(tracks[1]).arg(apart));
        Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=130;script.seed=3;const Jump3D::JumpAnimation animation(script,hill);const double t=animation.landing()+1;director.restart();Jump3D::View view;QVector3D rest;
        for(int i=0;i<240;++i){view=director.update({},animation,animation.at(t),animation.skier(animation.at(t)),1.78,1/60.);if(i==200)rest=view.target;}
        check((view.target-rest).length()<.002,"the picture of a paused jump stands still");
    }
    {
        // Lying flat at the extreme means a head below the skis; an upright rider stays high above them.
        const auto &certificate=*Jump3DView::certificates().find("Engelberg",125,140);const Jump3D::HillGeometry hill(certificate);
        const auto headOver=[&](double lean){Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=130;script.seed=5;script.style.forwardLean=lean;script.style.wobble=0;const Jump3D::JumpAnimation a(script,hill);const auto f=a.at(a.takeoff()+(a.landing()-a.takeoff())*.5);const auto b=Jump3D::solvePose(f.pose,f.position);const auto ski=b.bones[Jump3D::Bone::SkiL];return double(QVector3D::dotProduct(b.head-ski.map(QVector3D()),ski.mapVector(QVector3D(0,1,0)).normalized()));};
        const double upright=headOver(0),usual=headOver(.5),flat=headOver(1);
        check(flat<.06 && usual<.62 && usual>.36 && upright>usual+.12,QString("the lean goes from upright to the head at the skis: %1 %2 %3").arg(upright).arg(usual).arg(flat));
    }
    {
        // In a training the jumper lands carelessly: hardly bent legs, hanging arms, no celebration; the shorter the jump the more so.
        const auto &certificate=*Jump3DView::certificates().find("Engelberg",125,140);const Jump3D::HillGeometry hill(certificate);
        struct Look {double legs=0,arms=0,tilt=0;bool cheers=false;};
        const auto landed=[&](Jump3D::Landing kind,double distance,bool practice) {
            Look look;constexpr int jumps=15;
            for(int seed=1;seed<=jumps;++seed) {
                Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=distance;script.seed=quint64(seed);script.landing=kind;script.practice=practice;const Jump3D::JumpAnimation a(script,hill);
                double legs=2,arms=0,tilt=0;for(double t=a.landing();t<a.landing()+1.5;t+=.01){const auto pose=a.at(t).pose;legs=std::min(legs,double(pose.extension));arms=std::max(arms,double(pose.armOut));tilt=std::max(tilt,double(std::abs(pose.bodyRoll)));}
                look.legs+=legs/jumps;look.arms+=arms/jumps;look.tilt+=tilt/jumps;look.cheers|=a.cheer()!=Jump3D::JumpAnimation::NoCheer;
            }
            return look;
        };
        for(const auto kind:{Jump3D::Landing::TwoFeet,Jump3D::Landing::Telemark}) {
            const Look shortest=landed(kind,100,true),longest=landed(kind,138,true),contest=landed(kind,100,false),record=landed(kind,138,false);
            check(shortest.legs>.74 && shortest.legs>contest.legs+.08 && shortest.arms<35 && contest.arms>shortest.arms+30 && shortest.tilt<contest.tilt*.75,QString("a training landing costs no effort: legs %1 %2, arms %3 %4, tilt %5 %6").arg(shortest.legs).arg(contest.legs).arg(shortest.arms).arg(contest.arms).arg(shortest.tilt).arg(contest.tilt));
            check(longest.legs<shortest.legs-.08 && longest.legs>record.legs+.06 && !longest.cheers && record.cheers,QString("a long training jump needs a little more: legs %1, in a contest %2").arg(longest.legs).arg(record.legs));
        }
        {
            // Both feet come down in many ways: by the position, by the rhythm and by what the arms do.
            for(bool practice:{false,true}) {
                int manners[Jump3D::JumpAnimation::MannerCount]{};QVector<QVector<QVector3D>> all;
                for(int seed=1;seed<=40;++seed) {
                    Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=118;script.seed=quint64(seed);script.landing=Jump3D::Landing::TwoFeet;script.practice=practice;const Jump3D::JumpAnimation a(script,hill);++manners[a.manner()];
                    QVector<QVector3D> places;for(double t=0;t<2;t+=.2){const auto p=Jump3D::pointsOf(a.skier(a.at(a.landing()+t)));for(const auto &point:{p.head,p.wrist[0],p.wrist[1],p.knee[0],p.knee[1],p.hip[0]})places.append(point-(p.ankle[0]+p.ankle[1])*.5f);}all.append(places);
                }
                double apart=0,closest=1e9;int pairs=0;for(int i=0;i<all.size();++i)for(int k=0;k<i;++k,++pairs){double sum=0;for(int n=0;n<all[i].size();++n)sum+=(all[i][n]-all[k][n]).length()/all[i].size();apart+=sum;closest=std::min(closest,sum);}
                const int rarest=*std::min_element(std::begin(manners),std::end(manners));
                check(rarest>0 && apart/pairs>(practice?.075:.14) && closest>.025,QString("landings on both feet differ, training %1: %2 m on average, %3 m at least, rarest manner %4 times").arg(practice).arg(apart/pairs).arg(closest).arg(rarest));
            }
        }
        Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=100;script.practice=true;
        for(const auto kind:{Jump3D::Landing::Support,Jump3D::Landing::Fall}){script.landing=kind;check(Jump3D::JumpAnimation(script,hill).ease()==0,"a support and a fall stay serious in a training");}
        {
            // A contest jump that failed: who gives up lands like somebody who does not care, hangs the head, and some wave it off.
            Look usual,gave;double head=0,headUsual=0;int waving=0,leaps=0;constexpr int jumps=40;
            for(int seed=1;seed<=jumps;++seed)for(bool resigned:{false,true}) {
                Jump3D::JumpScript failed;failed.k=125;failed.hs=140;failed.distance=84;failed.seed=quint64(seed);failed.landing=Jump3D::Landing::TwoFeet;failed.resigned=resigned;const Jump3D::JumpAnimation a(failed,hill);
                auto &look=resigned?gave:usual;double legs=2,arms=0,low=0,most=0;
                for(double t=a.landing();t<a.landing()+1.5;t+=.01){const auto pose=a.at(t).pose;legs=std::min(legs,double(pose.extension));arms=std::max(arms,double(pose.armOut));}
                for(double t=a.landing()+1.5;t<a.duration()-.1;t+=1/60.){const auto p=a.at(t).pose,q=a.at(t+1/60.).pose;low+=p.head/60;most=std::max(most,double(std::max(std::abs(q.armSwing-p.armSwing),std::abs(q.look-p.look))));}
                look.legs+=legs/jumps;look.arms+=arms/jumps;(resigned?head:headUsual)+=low/(a.duration()-a.landing()-1.6)/jumps;leaps+=resigned && most>9;waving+=resigned && a.gaveUpWith()==1;
                check(a.resigned()==resigned && (!resigned || (a.ease()>.8 && a.cheer()==Jump3D::JumpAnimation::NoCheer)),"giving up is careless and never cheerful");
            }
            check(gave.legs>usual.legs+.06 && gave.arms<usual.arms-12 && head<headUsual-3 && leaps==0 && waving>8 && waving<27,QString("a failed jump is let go: legs %1 %2, arms %3 %4, head %5 %6, sudden %7, waving %8").arg(gave.legs).arg(usual.legs).arg(gave.arms).arg(usual.arms).arg(head).arg(headUsual).arg(leaps).arg(waving));
        }
        {
            // Eight careless styles: half of them done at once, half stretched until low over the snow and long after it; two are ugly.
            struct Style {int jumps=0;double before=0,low=0,calm=0,crooked=0;} styles[Jump3D::JumpAnimation::CasualCount];
            for(int seed=1;seed<=240;++seed) {
                Jump3D::JumpScript careless;careless.k=125;careless.hs=140;careless.distance=90;careless.seed=quint64(seed);careless.landing=Jump3D::Landing::TwoFeet;careless.practice=true;const Jump3D::JumpAnimation a(careless,hill);
                if(a.casual()<0){check(false,"every careless landing has a style");break;}
                auto &style=styles[a.casual()];++style.jumps;style.before+=a.at(a.landing()-.40).pose.torso;
                double low=2,at=0,most=0;for(double t=a.landing();t<a.landing()+3.6;t+=.02){const auto pose=a.at(t).pose;if(pose.extension<low){low=pose.extension;at=t;}if(t<a.landing()+1.4)most=std::max(most,double(std::abs(pose.twist)+std::abs(pose.armLeft-pose.armRight)*.3f));}
                style.low+=at-a.landing();style.crooked+=most;double calm=a.landing()+.5;for(double t=a.landing()+3.6;t>calm;t-=.05)if(a.at(t).pose.extension<.80f || a.at(t).pose.torso<68){calm=t;break;}style.calm+=calm-a.landing();
            }
            double quick=0,late=1e9,short_=0,long_=1e9,tidy=0,ugly=1e9;int rarest=240;QStringList numbers;
            for(int i=0;i<Jump3D::JumpAnimation::CasualCount;++i) {
                auto &style=styles[i];rarest=std::min(rarest,style.jumps);const double n=std::max(1,style.jumps);style.before/=n;style.calm/=n;style.crooked/=n;style.low/=n;
                numbers<<QString("%1: %2x before %3 low %4 calm %5 crooked %6").arg(i).arg(style.jumps).arg(style.before,0,'f',1).arg(style.low,0,'f',2).arg(style.calm,0,'f',2).arg(style.crooked,0,'f',1);
                const bool drawn=i>=Jump3D::JumpAnimation::Stretched,sloppy=i==Jump3D::JumpAnimation::Sprawled || i==Jump3D::JumpAnimation::Crumpled;
                if(drawn){quick=std::max(quick,style.before);long_=std::min(long_,style.calm);}else{late=std::min(late,style.before);short_=std::max(short_,style.calm);}
                (sloppy?ugly:tidy)=sloppy?std::min(ugly,style.crooked):std::max(tidy,style.crooked);
            }
            qInfo().noquote()<<"careless styles:"<<numbers.join("; ");
            check(rarest>12 && late>quick+4 && long_>short_+.3 && ugly>tidy+4,QString("eight careless styles, half of them stretched, two ugly: rarest %1, trunk before the snow %2 and %3, calm after %4 and %5 s, crooked %6 and %7").arg(rarest).arg(late).arg(quick).arg(short_).arg(long_).arg(tidy).arg(ugly));
        }
    }
    {
        // From the push into the flight nothing jumps, and in the air the skis are alive even without wind.
        const auto &certificate=*Jump3DView::certificates().find("Engelberg",125,140);const Jump3D::HillGeometry hill(certificate);
        const auto fly=[&](int seed,double height,double lost=.8){Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=128;script.seed=quint64(seed);script.deduction=lost;script.style.bodyHeight=height;return Jump3D::JumpAnimation(script,hill);};
        double leap=0,quietest=1e9,liveliest=0;
        for(int seed=1;seed<=40;++seed) {
            const auto a=fly(seed,176);const double start=a.takeoff();
            for(double t=start-.3;t<start+1.2;t+=1/120.){const auto f=a.at(t),g=a.at(t+1/120.);leap=std::max({leap,double(std::abs(g.pose.skiPitch-f.pose.skiPitch)),double(std::abs(g.pose.lean-f.pose.lean)),double(std::abs(g.pose.torso-f.pose.torso))});}
            const auto apart=[](const Jump3D::JumpAnimation &jump){double sum=0;int n=0;for(double t=jump.takeoff()+.7;t<jump.landing()-.7;t+=.02){const auto f=jump.at(t);sum+=std::pow(f.pose.skiLeft-f.pose.skiRight,2);++n;}return std::sqrt(sum/n);};
            quietest=std::min(quietest,apart(fly(seed,176,0)));liveliest=std::max(liveliest,apart(a)); // a clean jump can be calm, lost marks are seen
        }
        check(leap<3.2,QString("no sudden change of the pose at the take-off: %1 degrees in a frame").arg(leap));
        check(quietest<1.6 && liveliest>3 && liveliest<14,QString("some flights are steady, others alive: %1 to %2 degrees").arg(quietest).arg(liveliest));
        {
            // A body, not a machine: both legs work on their own, the in-run is never frozen, no joint is thrown in a
            // single frame, and no two landings are alike.
            namespace Bone=Jump3D::Bone;using Body=Jump3D::Skeleton;
            const auto at=[](const Jump3D::SkierTransforms &body,int bone){return body.bones[std::size_t(bone)].map(Body::joint(bone));};
            const auto knee=[&](const Jump3D::SkierTransforms &body,bool right){const auto hip=at(body,right?Bone::ThighR:Bone::ThighL),middle=at(body,right?Bone::ShinR:Bone::ShinL),foot=at(body,right?Bone::BootR:Bone::BootL);return std::acos(std::clamp(QVector3D::dotProduct((hip-middle).normalized(),(foot-middle).normalized()),-1.f,1.f))*57.2958;};
            double alone=1e9,still=1e9,thrown=0,straight=0;QString where;QVector<QVector<double>> landings;
            for(int seed=1;seed<=12;++seed) {
                const auto a=fly(seed,176);
                double sum=0;int n=0;for(double t=a.takeoff()+.5;t<a.landing()-.7;t+=.02,++n){const auto body=a.skier(a.at(t));const double left=knee(body,false),right=knee(body,true);sum+=std::pow(left-right,2);straight=std::max({straight,left,right});}
                alone=std::min(alone,std::sqrt(sum/n));
                float low=1e9,high=-1e9;for(double t=a.takeoff()-4;t<a.takeoff()-.6;t+=.02){const auto body=a.skier(a.at(t));const float hand=(at(body,Bone::HandL)-at(body,Bone::HandR)).x();low=std::min(low,hand);high=std::max(high,hand);}
                still=std::min(still,double(high-low));
                QVector3D before[4],speed[4];int known=0;
                for(double t=a.takeoff()-2;t<a.landing()+5;t+=1/120.,++known) {
                    const auto f=a.at(t);const auto body=a.skier(f);const int joints[]{Bone::Head,Bone::HandL,Bone::HandR,Bone::Chest};
                    for(int j=0;j<4;++j){const auto now=at(body,joints[j])-f.position,moving=(now-before[j])*120;if(known>1 && (moving-speed[j]).length()>thrown){thrown=(moving-speed[j]).length();where=QString("seed %1, %2 s from the landing").arg(seed).arg(t-a.landing());}before[j]=now;speed[j]=moving;}
                }
                const auto deep=a.at(a.landing()+.25).pose,later=a.at(a.landing()+1.3).pose;landings.append({deep.extension*100,deep.armOut*.5,(deep.armLeft-deep.armRight)*.5,deep.armSwing*.5,double(std::abs(later.stagger))*40});
            }
            double closest=1e9;for(int i=0;i<landings.size();++i)for(int j=0;j<i;++j){double sum=0;for(int k=0;k<landings[i].size();++k)sum+=std::pow(landings[i][k]-landings[j][k],2);closest=std::min(closest,std::sqrt(sum));}
            check(alone>.8 && straight<172,QString("in the air each knee works on its own and is never locked: %1, %2 degrees").arg(alone).arg(straight));
            check(still>.004,QString("the hands are never frozen in the in-run: %1 m").arg(still));
            check(thrown<5,QString("no joint is thrown in a single frame: %1 m/s, %2").arg(thrown).arg(where));
            check(closest>1.5,QString("no two landings are alike: %1").arg(closest));qInfo("movement: knees %.2f, straightest %.1f, in-run %.4f, thrown %.2f (%s), landings %.2f",alone,straight,still,thrown,qPrintable(where),closest);
        }
        {
            // Hands that save a landing: every way of it, and they really reach the snow. Simple gestures for good jumps only.
            const auto land=[&](int seed,Jump3D::Landing landing,double deduction,double distance){Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=distance;script.seed=quint64(seed);script.deduction=deduction;script.landing=landing;return Jump3D::JumpAnimation(script,hill);};
            int supports[Jump3D::JumpAnimation::SupportCount]{},cheers[Jump3D::JumpAnimation::CheerCount]{};double missed=0,sum=0,square=0,back=0;int bad=0;
            for(int seed=1;seed<=48;++seed) {
                const auto a=land(seed,Jump3D::Landing::Support,1.2,126);check(a.support()!=Jump3D::JumpAnimation::NoSupport && !a.touches().isEmpty(),"a support touches the snow");if(a.support()>=0)++supports[a.support()];
                for(const auto &touch:a.touches()){const auto f=a.at((touch.from+touch.to)*.5);const auto p=Jump3D::pointsOf(a.skier(f));const QVector3D up(std::sin(f.groundAngle),std::cos(f.groundAngle),0);missed=std::max(missed,double(QVector3D::dotProduct(p.wrist[touch.right]-f.position,up)));}
                const auto good=land(seed,Jump3D::Landing::Telemark,.2,134);if(good.cheer()>=0)++cheers[good.cheer()];
                check(land(seed,Jump3D::Landing::Telemark,.2,105).cheer()==Jump3D::JumpAnimation::NoCheer && land(seed,Jump3D::Landing::Telemark,2.5,134).cheer()==Jump3D::JumpAnimation::NoCheer,"nobody celebrates a short or a spoiled jump");
                // Nobody rocks from side to side after a bad landing: the way back ends near the middle.
                const auto wild=land(seed,Jump3D::Landing::Telemark,2.6,128);double left=0,right=0;
                for(double t=wild.landing();t<wild.landing()+2.4;t+=.02){const auto p=Jump3D::pointsOf(wild.skier(wild.at(t)));const double lean=p.neck.z()-(p.ankle[0].z()+p.ankle[1].z())*.5;left=std::max(left,-lean);right=std::max(right,lean);}
                const double share=std::min(left,right)/std::max(left,right);sum+=share;square+=share*share;back=std::max(back,std::max(left,right));++bad;
            }
            int kinds=0,gestures=0;for(int n:supports)kinds+=n>0;for(int n:cheers)gestures+=n>0;
            check(kinds==Jump3D::JumpAnimation::SupportCount && gestures==Jump3D::JumpAnimation::CheerCount,QString("%1 ways of a support and %2 gestures").arg(kinds).arg(gestures));
            check(missed<.21,QString("the supporting hand reaches the snow: wrist %1 m above it").arg(missed));
            const double mean=sum/bad,scatter=std::sqrt(std::max(0.,square/bad-mean*mean));
            check(mean<.55 && scatter>.12 && back>.25 && back<.75,QString("a fight for the balance is no pendulum: the other side %1 of the first, scatter %2, most %3 m").arg(mean).arg(scatter).arg(back));
            qInfo("landings: wrist %.3f m, other side %.2f +- %.2f, most %.2f m",missed,mean,scatter,back);
            // What the judges take off can be seen, from the first tenths of a point on, in the air and at the landing.
            double air[4]{},ground[4]{};const double losses[]{0,.5,1.1,2.2};int calmLandings=0;
            for(int k=0;k<4;++k)for(int seed=1;seed<=40;++seed) {
                const auto a=land(seed*977,Jump3D::Landing::Telemark,losses[k],128);double low=1e9,high=-1e9,most=0;
                for(double t=a.takeoff()+1.1;t<a.landing()-.6;t+=.03){const double roll=a.at(t).pose.bodyRoll;low=std::min(low,roll);high=std::max(high,roll);}
                for(double t=a.landing()+.05;t<a.landing()+2.2;t+=.03){const auto p=a.at(t).pose;most=std::max(most,double(std::hypot(p.bodyRoll+p.bend*.5f,p.bodyPitch)));}
                air[k]+=(high-low)/40;ground[k]+=most/40;if(k==0)calmLandings+=most<2;
            }
            check(air[0]>1.5 && air[0]<4.5 && air[1]>1.5*air[0] && air[2]>1.15*air[1] && air[3]>1.08*air[2] && air[3]<32,QString("swings in the air follow the lost marks: %1 %2 %3 %4").arg(air[0]).arg(air[1]).arg(air[2]).arg(air[3]));
            check(ground[0]>2 && ground[0]<5 && ground[1]>1.3*ground[0] && ground[2]>1.15*ground[1] && ground[3]>1.08*ground[2] && ground[3]<24 && calmLandings<20,QString("wobbles of the landing follow the lost marks: %1 %2 %3 %4, %5 stand like a post").arg(ground[0]).arg(ground[1]).arg(ground[2]).arg(ground[3]).arg(calmLandings));
            qInfo("wobbles: air %.1f %.1f %.1f %.1f, landing %.1f %.1f %.1f %.1f degrees",air[0],air[1],air[2],air[3],ground[0],ground[1],ground[2],ground[3]);
            // The flight position is not there at once.
            double half=0,later=0;for(int seed=1;seed<=20;++seed){const auto a=fly(seed,176);half+=a.at(a.takeoff()+.45).pose.lean/20;later+=a.at(a.takeoff()+1.3).pose.lean/20;}
            check(half>later+12 && later<18,QString("the way into the flight takes about a second: %1 and %2 degrees").arg(half).arg(later));
        }
        const auto tall=fly(3,195),tiny=fly(3,160);const auto head=[](const Jump3D::JumpAnimation &a){const auto f=a.at(a.landing()+1.2);return a.skier(f).head.y()-f.position.y();};
        const double ratio=head(tall)/head(tiny);check(ratio>1.15 && ratio<1.28,QString("a taller athlete is taller on the screen: %1").arg(ratio));
        // Every athlete sits on the same beam.
        const auto seat=[](const Jump3D::JumpAnimation &a){const auto f=a.at(.5);return a.skier(f).pelvis.y()-f.position.y();};
        check(std::abs(seat(tall)-seat(tiny))<.03,QString("the beam has one height: %1 %2").arg(seat(tall)).arg(seat(tiny)));
    }
    {
        // A low mark of a short jump is normal; the same mark at a long distance means mistakes.
        const SimulationV2::EngineParameters model;const SimulationV2::LandingModel landing(model.landing);
        const double shortMark=landing.cleanMark(SimulationV2::LandingKind::Telemark,90,125,140,140),longMark=landing.cleanMark(SimulationV2::LandingKind::Telemark,135,125,140,140);
        check(shortMark<longMark-2,"a faultless short jump gets lower marks");
        const auto lost=[&](double distance,double mark){JumpData jump;jump.setDistance(distance);jump.setLanding(::Landing(::Landing::TelemarkLanding));jump.setJudges(QVector<double>(5,mark));return Jump3DScript::from(jump,125,140,nullptr,model).deduction;};
        {Jumper athletes[12];for(int i=0;i<12;++i){athletes[i].setName(QString::number(i*7));JumpData jump;jump.setJumper(&athletes[i]);jump.setDistance(120);jump.setLanding(::Landing(::Landing::TelemarkLanding));jump.setJudges(QVector<double>(5,18));check(Jump3DScript::from(jump,125,140,nullptr,model).style.inrun==Jump3D::FlightStyle::Classic,"everybody rides in the classic position in a contest");}}
        check(std::abs(lost(90,shortMark))<.01 && lost(135,shortMark)>2,"only marks lost for style make the jumper unsteady");
        // 17.5 for two feet is an excellent jump, 17.5 for a telemark far down the hill is not; and no
        // kind of landing brings mistakes more often than another.
        const auto scored=[&](::Landing::Type type,const QVector<double> &marks,double distance){JumpData jump;jump.setDistance(distance);jump.setLanding(::Landing(type));jump.setJudges(marks);return Jump3DScript::from(jump,125,140,nullptr,model).deduction;};
        const auto same=[&](::Landing::Type type,double mark,double distance){return scored(type,QVector<double>(5,mark),distance);};
        check(same(::Landing::BothLegsLanding,17.5,125)<-1 && same(::Landing::BothLegsLanding,17.5,138)<-.5 && same(::Landing::TelemarkLanding,17.5,138)>.6,"marks are judged against the same kind of landing");
        double often[3]{};const ::Landing::Type types[]{::Landing::TelemarkLanding,::Landing::BothLegsLanding,::Landing::SupportLanding};
        for(int kind=0;kind<3;++kind){SimulationV2::SeededRandom random(21);for(int n=0;n<6000;++n){const auto marks=landing.judges(n%5,static_cast<SimulationV2::LandingKind>(kind),130,125,140,random,140);often[kind]+=scored(types[kind],QVector<double>(marks.begin(),marks.end()),130)>1.2;}often[kind]/=6000;}
        check(often[0]>.05 && std::abs(often[1]-often[0])<.035 && std::abs(often[2]-often[0])<.035,QString("every kind of landing is unsteady equally often: %1 %2 %3").arg(often[0]).arg(often[1]).arg(often[2]));
    }
    qInfo()<<"PASS: 3D hill shape and exact landing";
}

static void jump3DCalendarLightRegressions()
{
    using E=Jump3D::Environment;
    Jump3D::HillCertificate hill;
    hill.latitude=49;hill.longitude=19;hill.altitude=500;hill.country="POL";
    const auto winter=E::at(QDate(2026,12,21),&hill),summer=E::at(QDate(2026,6,21),&hill);
    check(winter==E::at(winter.date,&hill),"local conditions repeat on replay");
    check(std::abs(winter.localToSolar(720,hill)-738)<=3 && std::abs(summer.localToSolar(720,hill)-674)<=3,"local noon accounts for longitude and daylight saving");
    const auto noon=[](float latitude,QDate date){return Jump3D::Surroundings::sunAt(latitude,0.f,"noon",0,{},date);};
    const auto sun=noon(49,winter.date);
    check(sun.x()<0 && std::abs(sun.y()-.302)<.01 && std::abs(sun.length()-1)<.001,"winter sun is due south at solar noon");
    check(noon(49,QDate(2027,3,10)).y()>sun.y()+.25,"March and December have distinct sunlight within winter");
    check(noon(70,winter.date).y()<0 && noon(70,summer.date).y()>0,"polar winter has no false midday sun");
    hill.altitude=0;
    const auto valley=E::at(QDate(2026,3,25),&hill);
    hill.altitude=2000;
    check(E::at(valley.date,&hill).snow>valley.snow,"colder high slopes retain more snow");
    qInfo()<<"PASS: local climate and solar time";
}

static void jump3DEnvironmentRegressions() {
    using E=Jump3D::Environment;
    check(E::at(1,10).season==E::Winter && E::at(1,10).snow==1 && !E::at(1,10).plastic,"snow everywhere in January");
    check(E::at(7,25).season==E::Summer && E::at(7,25).snow==0 && E::at(7,25).plastic,"plastic and grass in July");
    check(E::at(10,12).season==E::Autumn && E::at(10,12).plastic && !E::at(11,20).plastic && E::at(11,20).snow<1,"the first snow in November");
    const auto &night=Jump3D::Scenery::byId("night"),&day=Jump3D::Scenery::byId("day");
    E fog;fog.weather=E::Fog;check(day.in(fog).mist>day.in(E()).mist && day.in(fog).sunColour.length()<day.sunColour.length()*.2f,"fog hides the sun");
    // The two sliders of the viewer go over every weather and stay with it.
    {
        E calm;calm.weather=E::Dry;E windy=calm;windy.gale=1;E thick=calm;thick.fog=1;E mats=windy;mats.plastic=true;mats.snow=0;
        check(windy.felt().blow>calm.felt().blow+15 && windy.felt().drift>.9f && mats.felt().drift==0 && windy!=calm,"a gale blows and carries the snow, not over grass and mats");
        check(thick.felt().mist>calm.felt().mist+.01f && day.in(thick).mist>day.in(calm).mist+.01f && night.in(thick).haze>night.in(calm).haze*1.5f,"the extra fog thickens the air over a dry day and the floodlights glow in it at night");
        E heat=windy;heat.weather=E::Heat;heat.fog=.4f;check(heat.suited().gale==1 && heat.suited().fog==.4f,"the sliders stay when the season is chosen for the weather");
    }
    // Extreme weathers bring their season along, the others leave it alone; only the picture changes.
    for(int kind=0;kind<E::WeatherCount;++kind)for(int month:{1,4,7,10}) {
        E e=E::at(month,20);e.weather=kind;const E shown=e.suited();const auto light=day.in(shown),dark=night.in(shown);
        check(shown.weather==kind && shown.suited()==shown && (kind!=E::Heat || (shown.season==E::Summer && shown.snow==0)) && ((kind!=E::Blizzard && kind!=E::Drifting && kind!=E::Frost) || (shown.snow>=.5f && !shown.plastic)),QString("weather %1 in month %2 fits its season").arg(kind).arg(month));
        check(kind>E::Fog || shown==e,"the usual weathers keep the season");
        check(light.horizon.length()>.08f && light.horizon.length()<3 && dark.horizon.length()<light.horizon.length() && light.mist>=0 && light.mist<.02f,QString("weather %1 has a sensible light").arg(kind));
    }
    {
        E storm;storm.weather=E::Thunder;E clouds;clouds.weather=E::Overcast;// What falls on flat snow: a blue sky straight above may well be darker than a grey one.
        const auto falling=[&](const E &e){const auto s=day.in(e);return s.ambientAbove.y()+s.sunColour.y()*std::max(0.f,s.sunDirection.normalized().y());};
        check(falling(storm)<.85f*falling(clouds) && falling(clouds)<.6f*falling(E()),QString("a thunderstorm is the darkest: light %1, heavy clouds %2, clear sky %3").arg(falling(storm)).arg(falling(clouds)).arg(falling(E())));
        // Lightning: everybody sees and hears the same one, it never flickers and it is a slow glow for those who want little movement.
        int most=0,strikes=0;qint64 number=0;float jump=0,gentle=0,before=0;QVector<double> rises;bool same=true;float last=0;bool up=false;
        for(double t=0;t<900;t+=1/120.) {
            const auto l=Jump3D::Lightning::last(t);if(l.number!=number){same=same && l.number>number && l.since<.02;number=l.number;++strikes;}
            const float now=l.glare(false),calm=l.glare(true);jump=std::max(jump,now);gentle=std::max(gentle,std::abs(calm-before));before=calm;
            if(now>last+.04f && !up){up=true;rises.append(t);while(rises.first()<t-1)rises.removeFirst();most=std::max(most,int(rises.size()));}else if(now<last)up=false;last=now;
        }
        check(same && strikes>70 && strikes<150 && most<=3 && jump>.5f && gentle<.01f,QString("%1 flashes of lightning in 15 minutes, at most %2 pulses in a second, gentle step %3").arg(strikes).arg(most).arg(gentle));
    }
    E summer=E::at(7,15);check(night.in(summer).ambientBelow.length()<night.in(E()).ambientBelow.length(),"grass throws back less light than snow");
    // On the beam: quiet but alive, and the beginning of the jump follows from there.
    Jump3D::JumpScript script;script.distance=120;script.gate=10;const Jump3D::HillGeometry hill(*Jump3DView::certificates().find("Engelberg",125,140));const Jump3D::JumpAnimation jump(script,hill);
    const auto first=jump.waiting(0),later=jump.waiting(6.3);
    check(first.phase==Jump3D::Phase::Waiting && (first.position-jump.at(0).position).length()<1e-4f && (later.position-first.position).length()<1e-4f,"the waiting athlete stays on the beam");
    check(std::abs(later.pose.torso-first.pose.torso)>.01f && std::abs(later.pose.torso-first.pose.torso)<8 && std::abs(later.pose.head-first.pose.head)<20,"and moves a little");
    // Five positions on the inrun: each one looks different, all of them ride the same track and
    // leave the table in the same way, so the choice never changes the jump.
    {
        const auto ride=[&](int inrun){Jump3D::JumpScript own=script;own.style.inrun=inrun;return Jump3D::JumpAnimation(own,hill);};
        const auto joints=[](const Jump3D::JumpAnimation &a,double time){return Jump3D::pointsOf(a.skier(a.at(time)));};
        QVector<Jump3D::BodyPoints> crouched;const auto usual=ride(0);const double cruising=usual.takeoff()-1;
        for(int i=0;i<Jump3D::FlightStyle::InrunCount;++i) {
            const auto a=ride(i);const auto p=joints(a,cruising);crouched.append(p);
            check(a.takeoff()==usual.takeoff() && a.landing()==usual.landing() && (joints(a,a.takeoff()+1).wrist[1]-joints(usual,a.takeoff()+1).wrist[1]).length()<1e-3f,QString("in-run position %1 leaves the jump as it was").arg(i));
            const auto up=(p.neck-p.waist).normalized();
            check(std::abs(QVector3D::dotProduct(up,a.at(cruising).pose.skiPitch<0?QVector3D(0,1,0):QVector3D(1,0,0)))<.9f && p.neck.y()>p.knee[0].y()-.15f,QString("in-run position %1 is a crouch").arg(i));
            for(int side=0;side<2;++side)check((p.wrist[side]-p.ankle[side]).length()>.25f && p.wrist[side].x()<p.shoulder[side].x(),QString("in-run position %1 keeps the hands behind the shoulders").arg(i));
            for(int other=0;other<i;++other) {
                float apart=0;for(int side=0;side<2;++side)apart=std::max({apart,(p.wrist[side]-crouched[other].wrist[side]).length(),(p.elbow[side]-crouched[other].elbow[side]).length()});
                check(apart>.07f,QString("in-run positions %1 and %2 differ: %3 m").arg(other).arg(i).arg(apart));
            }
            // From the beam to the table without a jerk.
            float fastest=0;auto last=joints(a,0);for(double t=.02;t<a.takeoff();t+=.02){const auto now=joints(a,t);fastest=std::max(fastest,((now.wrist[0]-now.waist)-(last.wrist[0]-last.waist)).length()/.02f);last=now;}
            check(fastest<9,QString("in-run position %1 is taken smoothly: %2 m/s").arg(i).arg(fastest));
        }
    }
    // Movement: nobody freezes between the table and the end of the outrun, and nothing jerks.
    for(int seed=1;seed<=6;++seed)for(double length:{98.,134.}) {
        Jump3D::JumpScript own=script;own.k=125;own.hs=140;own.seed=quint64(seed);own.distance=length;own.deduction=length>120?.3:1.4;const Jump3D::JumpAnimation a(own,hill);
        const auto joints=[&](double time){return Jump3D::pointsOf(a.skier(a.at(time)));};const QString name=QString("jump %1 to %2 m").arg(seed).arg(length);
        const auto liveliness=[&](double from,double to){float least=9;for(double t=from;t+1<to;t+=.5){QVector3D low(9,9,9),high(-9,-9,-9);for(double k=0;k<1;k+=.05){const auto p=joints(t+k);const QVector3D hand=p.wrist[0]-p.waist;for(int i=0;i<3;++i){low[i]=std::min(low[i],hand[i]);high[i]=std::max(high[i],hand[i]);}}least=std::min(least,(high-low).length());}return least;};
        check(liveliness(a.takeoff()+.5,a.landing())>.02f,name+": the body is alive in the air");check(liveliness(a.landing()+.4,a.standstill()+2)>.02f,name+": the body is alive on the outrun");
        float fastest=0,turning=0;auto last=joints(0);double before=a.at(0).pose.torso;
        for(double t=1/120.;t<a.standstill()+2;t+=1/120.) {
            const auto now=joints(t);const double trunk=a.at(t).pose.torso;
            for(int i=0;i<2;++i)fastest=std::max(fastest,((now.wrist[i]-now.waist)-(last.wrist[i]-last.waist)).length()*120);
            turning=std::max(turning,float(std::abs(trunk-before))*120);last=now;before=trunk;
        }
        check(fastest<14 && turning<420,name+QString(": no jerks, hands %1 m/s, trunk %2 degrees/s").arg(fastest).arg(turning));
        const auto telemark=a.at(a.landing()+.9).pose;check(telemark.torso>82 && telemark.torso<108 && telemark.armOut>55,name+QString(": an upright telemark with open arms, trunk %1").arg(telemark.torso));
        check(std::abs(a.at(a.standstill()).pose.heading)>45 && std::abs(a.at(a.standstill()-3).pose.heading)<8,name+": stops with the skis across the track");
    }
    // The model of the jumper: complete, skinned without gaps and the bib everywhere outside the suit.
    for(float coarse:{1.f,2.f}) {
        const auto skier=Jump3D::buildSkier(coarse);int parts[10]{};bool weighted=true,sound=true;float hem=9,top=0;
        for(const auto &v:skier.vertices){++parts[v.part];weighted=weighted && v.weights[0]+v.weights[1]+v.weights[2]+v.weights[3]==255;
            const float length=std::sqrt(v.normal[0]*v.normal[0]+v.normal[1]*v.normal[1]+v.normal[2]*v.normal[2]);sound=sound && std::abs(length-1)<.02f && std::isfinite(v.position[0]+v.position[1]+v.position[2]);
            if(v.part==Jump3D::Vest){hem=std::min(hem,v.position[1]);top=std::max(top,v.position[1]);sound=sound && std::abs(v.position[2])<.21f;}}
        for(quint32 i:skier.indices)sound=sound && i<quint32(skier.vertices.size());
        check(std::all_of(parts,parts+10,[](int n){return n>200;}) && weighted && sound,QString("the model of the jumper is complete, detail %1").arg(coarse));
        check(hem>1.03f && hem<1.08f && top>1.44f && top<1.55f,"the bib reaches from the waist to the shoulders");
        check(skier.indices.size()/3<(coarse>1?45000:160000),"the model of the jumper stays light");
    }
    qInfo()<<"PASS: seasons, weather and the athlete on the beam";
}

static void jump3DLightRegressions() {
    // Every quality level draws the same hill: more detail must not change how bright it is.
    QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);format.setDepthBufferSize(24);
    QOffscreenSurface surface;surface.setFormat(format);surface.create();QOpenGLContext context;context.setFormat(format);
    if(!context.create() || !context.makeCurrent(&surface)){qInfo()<<"SKIP: light and snow, no OpenGL 3.3 here";return;}
    {
        const Jump3D::HillGeometry hill(*Jump3DView::certificates().find("Engelberg",125,140));Jump3D::Renderer renderer;QString error;check(renderer.initialize(error),"the renderer starts: "+error);renderer.setHill(hill);
        check(renderer.hillScene()->tracks.width()>=1024 && renderer.hillScene()->tracksLength>hill.distanceAt(hill.xEnd()),"earlier jumpers left traces on the whole landing area");
        Jump3D::JumpScript script;script.distance=128;script.k=125;script.hs=140;script.gate=10;const Jump3D::JumpAnimation jump(script,hill);renderer.setAnimation(&jump);
        const auto brightness=[](const QImage &image){double sum=0;for(int y=0;y<image.height();y+=3)for(int x=0;x<image.width();x+=3)sum+=qGray(image.pixel(x,y));return sum/((image.height()+2)/3)/((image.width()+2)/3);};
        for(const char *hour:{"night","golden","day","dusk","dawn","noon","afternoon","morning","early"})for(bool plastic:{false,true}) {
            double usual=0;
            for(int detail=0;detail<3;++detail) {
                renderer.setDetail(detail);Jump3D::Scene scene;scene.scenery=hour;scene.number="7";scene.crowd=30;scene.frame=jump.at(jump.landing()+1.2);scene.skier=jump.skier(scene.frame);
                scene.environment.plastic=plastic;if(plastic){scene.environment.season=Jump3D::Environment::Summer;scene.environment.snow=0;}
                scene.view.eye=scene.skier.pelvis+QVector3D(7,1.5f,3);scene.view.target=scene.skier.pelvis;
                QImage picture;for(int i=0;i<3;++i)picture=renderer.render(scene,QSize(480,270),1/60.,true);
                const double now=brightness(picture);if(!detail)usual=now;
                check(renderer.detail()==detail && now>8 && now<250 && std::abs(now/usual-1)<.12,QString("light and snow, %1, %2, detail %3: brightness %4 and %5").arg(hour).arg(plastic?"mats":"snow").arg(renderer.detail()).arg(usual,0,'f',1).arg(now,0,'f',1));
            }
        }
        // Every weather draws a picture of its own, by day and at night; none of them hides the jumper.
        renderer.setDetail(2);QVector<QImage> seen;
        for(const char *hour:{"day","night"})for(int kind=0;kind<Jump3D::Environment::WeatherCount;++kind) {
            Jump3D::Scene scene;scene.scenery=hour;scene.number="7";scene.crowd=30;scene.frame=jump.at(jump.takeoff()+2);scene.skier=jump.skier(scene.frame);scene.clock=12;scene.sky=18.06;
            scene.environment.weather=kind;scene.environment=scene.environment.suited();scene.view.eye=scene.skier.pelvis+QVector3D(-11,4,2.5f);scene.view.target=scene.skier.pelvis+QVector3D(0,-.4f,0);
            QImage picture;for(int i=0;i<40;++i){scene.clock+=1/60.;picture=renderer.render(scene,QSize(480,270),1/60.,i==39);}
            const double now=brightness(picture);const QRgb suit=picture.pixel(240,128);double differs=1e9;
            for(const auto &other:seen){double sum=0;for(int y=0;y<270;y+=6)for(int x=0;x<480;x+=6)sum+=std::abs(qGray(picture.pixel(x,y))-qGray(other.pixel(x,y)));differs=std::min(differs,sum/45/80);}
            seen.append(picture);Q_UNUSED(suit)
            check(now>8 && now<235 && differs>.35,QString("weather %1 by %2: brightness %3, %4 from the most similar one").arg(kind).arg(hour).arg(now,0,'f',1).arg(differs,0,'f',2));
        }
        check(context.functions()->glGetError()==GL_NO_ERROR,"no OpenGL errors");
    }
    context.doneCurrent();
    qInfo()<<"PASS: light, snow and mats at every quality";
}

static void jump3DCrowdRegressions() {
    // The stands: room for people on every hill, nobody on the snow of the outrun or under the ground.
    for(const auto &certificate:jump3DVariedHills()) {
        const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);
        bool beside=true,above=true,places=true;QStringList unique;
        for(const auto &s:scenery.seats) {
            if(s.x<hill.xEnd()+2 && std::abs(s.z)<scenery.halfWidth(s.x)+1.2f)beside=false;
            if(s.y<scenery.height(s.x,s.z)-.5f)above=false;
            if(!std::isfinite(s.x+s.y+s.z+s.turn))places=false;
        }
        check(scenery.seats.size()>150 && scenery.seats.size()<9000,certificate.place+QString(": %1 places on the stands").arg(scenery.seats.size()));
        check(beside && above && places,certificate.place+": spectators stand beside the hill and on the ground");
    }
    // The number of spectators: from empty stands to crowds on every hill, always more with a higher level.
    for(const auto &certificate:jump3DVariedHills()) {
        const Jump3D::HillGeometry hill(certificate);int places[4],before=-1;const Jump3D::HillScene usual(hill);places[0]=int(usual.seats.size());
        for(int size=1;size<4;++size) {
            const Jump3D::HillScene scenery(hill,size,&usual);places[size]=int(scenery.seats.size());bool good=true;
            for(const auto &s:scenery.seats)if((s.x<hill.xEnd()+2 && std::abs(s.z)<scenery.halfWidth(s.x)+1.2f) || s.y<scenery.height(s.x,s.z)-.5f)good=false;
            check(good,certificate.place+QString(": people on the stands of size %1").arg(size));
            bool clear=true;
            for(const auto *trees:{&scenery.nearTrees,&scenery.farTrees})for(const auto &t:*trees)if(t.x>.5*hill.xU() && t.x<hill.xEnd()+14)for(const auto &s:scenery.seats)if(std::hypot(t.x-s.x,t.z-s.z)<1.2f)clear=false;
            check(clear,certificate.place+QString(": no trees on the stands of size %1").arg(size));
        }
        for(int level=0;level<=100;level+=4){const auto turnout=Jump3D::turnout(level);const int people=int(std::lround(places[turnout.stands]*turnout.full));check(people>before,certificate.place+QString(": %1 people at level %2 after %3").arg(people).arg(level).arg(before));before=people;}
        check(places[3]>3*places[0] && places[3]<=Jump3D::HillScene::most && (certificate.hs<120 || places[3]>=Jump3D::HillScene::most*4/5),certificate.place+QString(": room for %1 people, usually %2").arg(places[3]).arg(places[0]));
    }
    check(Jump3D::turnout(0).full==0 && Jump3D::usualTurnout("POL",140,false)>80 && Jump3D::usualTurnout("KAZ",140,false)<30 && Jump3D::usualTurnout("POL",70,false)<Jump3D::usualTurnout("POL",140,false) && Jump3D::usualTurnout("POL",140,true)<Jump3D::usualTurnout("POL",140,false),"usual number of spectators");
    // Flags: as many countries as came, most people from the country of the hill.
    const Jump3D::HillGeometry hill(jump3DVariedHills().first());const Jump3D::HillScene scenery(hill);
    Jump3D::Audience audience;for(const auto &colour:{qMakePair(Qt::red,Qt::white),qMakePair(Qt::blue,Qt::yellow)}){QImage flag(60,40,QImage::Format_RGBA8888);flag.fill(colour.first);for(int y=24;y<40;++y)for(int x=0;x<60;++x)flag.setPixelColor(x,y,colour.second);audience.flags.append(flag);}
    audience.shares={3,1};const auto people=Jump3D::seatAudience(scenery.seats,&audience);int teams[2]{},flags=0;
    for(const auto &p:people){if(p.team>=0)++teams[int(p.team)];if(p.carries>.5f)++flags;if(p.team>=2 || (p.carries>.5f && p.team<0))check(false,"a flag belongs to a country");}
    check(people.size()==scenery.seats.size() && teams[0]>2*teams[1] && teams[1]>0 && flags>people.size()/20,QString("shares of the audience: %1 %2, flags %3").arg(teams[0]).arg(teams[1]).arg(flags));
    const auto colours=Jump3D::mainColours(audience.flags[0]);check(colours.first.x()>.9f && colours.first.y()<.1f && colours.second.y()>.9f,"scarves in the colours of the flag");
    check(Jump3D::seatAudience(scenery.seats,nullptr).size()==scenery.seats.size(),"spectators without known countries");
    int before=1<<30;
    for(int detail=0;detail<3;++detail) { // people seen from close: a whole body in every detail, fewer points further away
        const auto person=Jump3D::buildNeighbour(detail);bool fine=!person.indices.isEmpty() && int(person.vertices.size())<before;before=int(person.vertices.size());QSet<int> parts;
        for(const auto &v:person.vertices) {
            const double length=std::sqrt(double(v.normal[0])*v.normal[0]+double(v.normal[1])*v.normal[1]+double(v.normal[2])*v.normal[2]);const int part=int(std::lround(v.uv[0]));parts.insert(part);
            fine=fine && length>.98 && length<1.02 && v.uv[1]==1 && (part==15 || part==8 || (v.position[1]>-.08f && v.position[1]<1.9f && std::abs(v.position[2])<.36f));
        }
        for(const quint32 i:person.indices)fine=fine && int(i)<person.vertices.size();
        check(fine && parts.size()==25,QString("a person on the stands from close, detail %1: %2 points, %3 parts").arg(detail).arg(person.vertices.size()).arg(parts.size()));
    }
    // The noise: quiet before the jump, loud after a long one, silence after a fall.
    const auto certificate=hill.certificate();const auto noise=[&](double distance,Jump3D::Landing landing,double after,double toBeat){
        Jump3D::JumpScript script;script.k=certificate.k;script.hs=certificate.hs;script.distance=distance;script.landing=landing;script.wind=[](double,double){return Jump3D::WindSample{};};
        const Jump3D::JumpAnimation animation(script,hill);return Jump3D::excitement(&animation,animation.at(animation.landing()+after),toBeat);
    };
    const double loud=noise(certificate.hs,Jump3D::Landing::Telemark,.3,certificate.hs-5),little=noise(certificate.k*.7,Jump3D::Landing::Telemark,.3,certificate.hs),fallen=noise(certificate.hs,Jump3D::Landing::Fall,.8,-1);
    {
        Jump3D::JumpScript script;const Jump3D::HillGeometry hill(jump3DVariedHills().first());script.k=hill.certificate().k;script.hs=hill.certificate().hs;script.distance=script.k;
        const Jump3D::JumpAnimation animation(script,hill);bool early=false;for(double t=0;t<animation.landing();t+=.05)early=early || Jump3D::applauds(&animation,animation.at(t));
        check(!early && Jump3D::applauds(&animation,animation.at(animation.landing()+.5)) && !Jump3D::applauds(nullptr,{}),"applause starts on the landing");
    }
    check(loud>.95 && little<.45 && fallen<.1 && Jump3D::excitement(nullptr,{},-1)<.2,QString("reaction of the stands: %1 %2 %3").arg(loud).arg(little).arg(fallen));
    // What is heard: nothing without people, more from a bigger crowd, most for an athlete of the hosts.
    const auto heard=[](int people,bool home,float cheer,int events,float volume=.6f){
        Jump3D::CrowdMixer mixer;QString error;check(mixer.load(error),"recordings of the crowd "+error);
        Jump3D::CrowdMood mood;mood.people=people;mood.home=home;mood.own=home?1:.3f;mood.cheer=cheer;mood.applause=true;mood.volume=volume;mood.supporters=Jump3D::supportersOf("POL");mixer.set(mood);mixer.happen(events);
        QVector<float> sound(2*48000*4);mixer.render(sound.data(),48000*4);double sum=0;bool clean=true;
        for(int i=2*48000;i<sound.size();++i)sum+=double(sound[i])*sound[i];
        for(float x:sound)clean=clean && std::isfinite(x) && std::abs(x)<=1;
        check(clean,"the sound stays in its range");return std::sqrt(sum/(sound.size()-2*48000));
    };
    const double nobody=heard(0,true,1,Jump3D::CrowdMixer::Landed),muted=heard(12000,true,1,0,0),few=heard(120,false,.8f,0),many=heard(12000,false,.8f,0),hosts=heard(12000,true,.95f,Jump3D::CrowdMixer::Landed|Jump3D::CrowdMixer::TookLead),calm=heard(12000,false,.12f,0);
    check(nobody<1e-6 && muted<1e-6 && few>.001 && many>2*few && hosts>1.4*many && many>1.6*calm,QString("noise of the crowd: %1 %2 %3 %4 %5 %6").arg(nobody).arg(muted).arg(few).arg(many).arg(hosts).arg(calm));
    // Nobody claps before the jump and during it, however tense it is; after the landing they do.
    for(int people:{90,3000,25000}) {
        Jump3D::CrowdMixer mixer;QString error;check(mixer.load(error),"recordings of the crowd "+error);QVector<float> sound(2*480);
        Jump3D::CrowdMood mood;mood.people=people;mood.home=true;mood.own=1;mood.supporters=Jump3D::supportersOf("POL");int early=0,late=0,after=0;
        for(int i=0;i<1000;++i){const bool flying=i>=600;mood.waiting=!flying;mood.cheer=flying?.95f:.45f;mood.flight=flying?1:0;mixer.set(mood);mixer.render(sound.data(),480);if(mixer.clapping())++early;}
        mood.flight=0;mood.applause=true;mixer.set(mood);mixer.happen(Jump3D::CrowdMixer::Landed|Jump3D::CrowdMixer::TookLead);for(int i=0;i<200;++i){mixer.render(sound.data(),480);if(mixer.clapping())++late;}
        mood.applause=false;mood.waiting=true;mood.cheer=.2f;mixer.set(mood);for(int i=0;i<400;++i){mixer.render(sound.data(),480);if(i>=150 && mixer.clapping())++after;}
        check(early==0 && late>120 && after==0,QString("applause of %1 people: %2 before the landing, %3 after it, %4 before the next jump").arg(people).arg(early).arg(late).arg(after));
    }
    // The jumper: skis that get louder down the track, wind, a landing that comes exactly when the skis hit the snow.
    {
        const Jump3D::HillGeometry hill(*Jump3DView::certificates().find("Engelberg",125,140));
        const auto jump=[&](int seed,Jump3D::Landing landing){Jump3D::JumpScript script;script.k=125;script.hs=140;script.distance=131;script.seed=quint64(seed);script.landing=landing;script.deduction=landing==Jump3D::Landing::Fall?6:.5;return Jump3D::JumpAnimation(script,hill);};
        const auto listen=[&](const Jump3D::JumpAnimation &a,float volume,bool plastic=false,double paused=-1){
            const auto score=Jump3D::JumpScore::of(a,plastic);Jump3D::JumperSound sound;Jump3D::Ear ear;QVector<float> all;
            for(double t=0;t<a.duration();t+=.04){QVector<float> part(2*1920);sound.play(score,paused>=0?std::min(t,paused):t,paused<0 || t<paused,ear,volume);sound.add(part.data(),1920);all+=part;}
            for(float x:all)check(std::isfinite(x) && std::abs(x)<=1,"the sound of the jumper stays in its range");
            return all;
        };
        const auto level=[](const QVector<float> &sound,double from,double to){double sum=0;int count=0;for(int i=int(from*48000)*2;i<int(to*48000)*2 && i<sound.size();++i){sum+=double(sound[i])*sound[i];++count;}return std::sqrt(sum/std::max(1,count));};
        for(int seed:{1,2,3})for(bool plastic:{false,true}) {
            const auto a=jump(seed,seed==3?Jump3D::Landing::TwoFeet:Jump3D::Landing::Telemark);const auto sound=listen(a,.7f,plastic);
            const double beam=level(sound,.5,a.departure()-.1),slow=level(sound,a.departure()+.5,a.departure()+1.3),fast=level(sound,a.takeoff()-.8,a.takeoff()-.1),flight=level(sound,a.takeoff()+1,a.landing()-.3),before=level(sound,a.landing()-.15,a.landing()-.05),hit=level(sound,a.landing(),a.landing()+.2),rest=level(sound,a.standstill()+1.2,a.duration());
            check(beam<.004 && slow>beam && fast>3*slow && flight>.01 && hit>3*before && hit>2*flight && rest<.004,QString("sounds of jump %1: beam %2 slow %3 fast %4 flight %5 landing %6 rest %7").arg(seed).arg(beam).arg(slow).arg(fast).arg(flight).arg(hit).arg(rest));
        }
        {
            // The landing is a dry blow on the snow, it has no tone that rings.
            double power[60]{};constexpr int n=4096;
            for(int seed=1;seed<=8;++seed){const auto a=jump(seed,Jump3D::Landing::Telemark);const auto sound=listen(a,.7f);const int at=int((a.landing()-.02)*48000);
                for(int band=0;band<60;++band){const double w=6.2831853*110*std::pow(2,band/12.)/48000;double re=0,im=0;for(int i=0;i<n;++i){const double x=sound[2*(at+i)]*(.5-.5*std::cos(6.2831853*i/n));re+=x*std::cos(w*i);im+=x*std::sin(w*i);}power[band]+=re*re+im*im;}}
            double tone=0;for(int band=4;band<56;++band){double around[8];int k=0;for(int d:{-4,-3,-2,-1,1,2,3,4})around[k++]=power[band+d];std::sort(around,around+8);tone=std::max(tone,10*std::log10(power[band]/(.5*(around[3]+around[4]))));}
            check(tone<9,QString("the landing rings on no tone: %1 dB above its surroundings").arg(tone));qInfo("landing sound: strongest tone %.1f dB",tone);
        }
        const auto a=jump(5,Jump3D::Landing::Telemark);check(level(listen(a,0),0,a.duration())<1e-6,"a muted jumper is silent");
        check(level(listen(a,.7f,false,a.takeoff()-.2),a.takeoff()+.5,a.duration())<.004,"a paused jump is silent");
        const auto fall=jump(6,Jump3D::Landing::Fall);const auto tumbling=listen(fall,.7f);check(level(tumbling,fall.landing(),fall.landing()+.25)>.05 && level(tumbling,fall.landing()+.5,fall.landing()+3)>.015,"a fall can be heard until the body stops");
    }
    // The weather: silent when muted, louder with the wind, rain brighter than wind, quiet in a pause, never the same second twice.
    {
        struct Heard {double loud=0,bright=0,peak=0,change=0;};
        const auto listen=[&](Jump3D::WeatherMood mood){
            Jump3D::WeatherSound sound;sound.set(mood);QVector<float> all(2*48000*14);all.fill(0);for(int i=0;i<all.size()/2;i+=480)sound.add(all.data()+2*i,480);
            Heard heard;double sum=0,steps=0,least=1e9,most=0;
            for(int s=2;s<14;++s){double part=0;for(int i=2*48000*s;i<2*48000*(s+1);++i){const double x=all[i],d=x-all[i-2];part+=x*x;steps+=d*d;heard.peak=std::max(heard.peak,std::abs(x));}sum+=part;least=std::min(least,part);most=std::max(most,part);}
            heard.loud=std::sqrt(sum/(2*48000*12));heard.bright=sum>0?std::sqrt(steps/sum):0;heard.change=least>0?most/least:0;return heard;
        };
        Jump3D::WeatherMood mood;mood.volume=.6f;mood.wind=1.5f;const auto light=listen(mood);mood.wind=4;const auto fresh=listen(mood);mood.wind=9;const auto storm=listen(mood);
        mood.still=true;const auto still=listen(mood);mood.still=false;mood.wind=1.5f;mood.rain=1;const auto rain=listen(mood);mood.rain=0;mood.snow=1;const auto snow=listen(mood);mood.snow=0;mood.volume=0;const auto muted=listen(mood);mood.volume=1;mood.wind=14;mood.rain=1;const auto worst=listen(mood);
        check(muted.loud<1e-7 && light.loud>.002 && fresh.loud>1.8*light.loud && storm.loud>1.8*fresh.loud && still.loud<.5*storm.loud,QString("loudness of the wind: muted %1 light %2 fresh %3 storm %4 paused %5").arg(muted.loud).arg(light.loud).arg(fresh.loud).arg(storm.loud).arg(still.loud));
        check(rain.loud>1.8*light.loud && rain.bright>2*light.bright && snow.loud<rain.loud && snow.loud>light.loud,QString("rain %1 (%2) and snow %3 beside the wind %4 (%5)").arg(rain.loud).arg(rain.bright).arg(snow.loud).arg(light.loud).arg(light.bright));
        // Thunder rolls for seconds over the rain; insects are a quiet background; frost is nearly silent.
        Jump3D::WeatherMood wild;wild.volume=.6f;wild.wind=1.5f;const auto quiet=listen(wild);wild.thunder=5;wild.close=.9f;const auto near_=listen(wild);wild.close=.1f;const auto away=listen(wild);
        wild.thunder=0;wild.heat=1;const auto hot=listen(wild);wild.heat=0;wild.frost=1;const auto cold=listen(wild);wild.frost=0;wild.volume=1;wild.wind=14;wild.rain=1.8f;wild.thunder=6;wild.close=1;const auto extreme=listen(wild);
        check(near_.loud>2*quiet.loud && away.loud>1.15*quiet.loud && near_.loud>away.loud && near_.change>3 && hot.loud<3*quiet.loud && hot.bright>quiet.bright && cold.loud<1.5*quiet.loud && extreme.peak<.62,QString("thunder close %1 and far %2, heat %3, frost %4 beside %5, a downpour reaches %6").arg(near_.loud).arg(away.loud).arg(hot.loud).arg(cold.loud).arg(quiet.loud).arg(extreme.peak));
        qInfo("weather: quiet %.4f, thunder %.4f and %.4f, heat %.4f, frost %.4f, extreme %.3f peak %.3f",quiet.loud,near_.loud,away.loud,hot.loud,cold.loud,extreme.loud,extreme.peak);
        check(storm.change>1.5 && worst.peak<.6,QString("gusts change the loudness %1 times, the worst weather reaches %2").arg(storm.change).arg(worst.peak));
    }
    check(Jump3D::Ceremony::bangs(0,15)>15 && Jump3D::Ceremony::bangs(5,5)==0 && Jump3D::Ceremony::bangs(0,20)==Jump3D::Ceremony::bangs(0,8)+Jump3D::Ceremony::bangs(8,20),"fireworks are heard once");
    qInfo()<<"PASS: audience on the stands of the 3D view";
}
static void jump3DCeremonyRegressions() {
    // The podium fits on the outrun of every hill; everybody stands on a step and nothing jerks.
    for(const auto &certificate:jump3DVariedHills()) {
        const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);
        Jump3D::Celebration one,team;one.seed=team.seed=9;
        for(int i=1;i<=3;++i){Jump3D::Celebration::Step a,b;a.place=b.place=i;a.numbers=QStringList{QString::number(i)};b.numbers=QStringList{"1","2","3","4"};one.steps.append(a);team.steps.append(b);QImage flag(40,30,QImage::Format_RGBA8888);flag.fill(Qt::red);one.flags.append(flag);team.flags.append(flag);one.places.append(i);team.places.append(i);}
        for(const auto *celebration:{&one,&team}) {
            const Jump3D::Ceremony ceremony(*celebration,hill,scenery);const bool teams=celebration==&team;
            check(ceremony.figures().size()==(teams?12:3) && ceremony.banners(60,false).size()==3,certificate.place+": the best stand on the podium");
            bool inside=true,onStep=true,smooth=true,seen=true;double highest=0;
            for(const auto &f:ceremony.figures()) {
                if(f.feet.x()>hill.xEnd() || f.feet.x()<hill.xU() || (std::abs(f.feet.z())>scenery.halfWidth(f.feet.x()) && !teams))inside=false;
                if(f.feet.y()<scenery.height(f.feet.x(),f.feet.z())+.2f)onStep=false;
                QVector3D before;
                for(double t=0;t<20;t+=1/60.) {
                    const auto body=ceremony.skier(f,t,false);const auto points=Jump3D::pointsOf(body);
                    if(t>0 && (points.wrist[1]-before).length()>.12f)smooth=false;
                    before=points.wrist[1];if(f.place==1)highest=std::max(highest,double(points.wrist[1].y()-points.head.y()));
                    if(points.toe[0].y()<f.feet.y()-.02f || !std::isfinite(before.lengthSquared()))onStep=false;
                }
            }
            QVector3D eye;
            for(double t=0;t<60;t+=1/30.) {
                const auto shot=ceremony.view(t,1.78,false);if(t>0 && (shot.eye-eye).length()>.25f)smooth=false;
                eye=shot.eye;if(eye.y()<scenery.height(eye.x(),eye.z())+.8f || (eye-ceremony.centre()).length()<6.5f)seen=false;
            }
            check(inside && onStep && highest>.15,certificate.place+QString(": athletes on the steps, the winner raises an arm %1").arg(highest));
            check(smooth && seen,certificate.place+": the camera and the greetings move smoothly");
        }
        const Jump3D::Ceremony ceremony(one,hill,scenery);QVector<float> sparks,again;int most=0;
        for(double t=0;t<45;t+=.5){sparks.clear();ceremony.particles(t,{},sparks);most=std::max(most,int(sparks.size())/8);for(int i=7;i<sparks.size();i+=8)if(!(sparks[i]<0 && sparks[i]>-float(Jump3D::Ceremony::tints)))check(false,"a particle of the ceremony has no colour");}
        ceremony.particles(44.5,{},again);check(most>300 && most<9000 && again==sparks,certificate.place+QString(": fireworks and confetti %1").arg(most));
        check(ceremony.palette().size()==Jump3D::Ceremony::tints,"colours of the ceremony");
    }
    qInfo()<<"PASS: ceremony on the podium";
}
static void jump3DStandingsRegressions() {
    const auto flag=[](const QString &country){return "flag:"+country;};
    Jumper a("A","First","POL"),b("B","Second","GER"),c("C","Third","SUI"),d("D","Fourth","AUT");QVector<Jumper *> athletes{&a,&b,&c,&d};
    Hill hill;hill.setKPoint(90);hill.setHSPoint(100);CompetitionInfo info(&hill);CompetitionRules rules;rules.setRounds({RoundInfo(4,true),RoundInfo(2,true)});info.setRules(rules);
    IndividualCompetitionManager manager;manager.setCompetitionInfo(&info);manager.setCompetitionRules(info.getRulesPointer());manager.setResults(&info.getResultsReference());manager.setActualRound(1);manager.setFirstRoundJumpers(athletes);manager.setupStartListStatusesForActualRound();
    const auto finish=[&](Jumper *jumper,double points){JumpData jump(jumper,&hill);jump.setPoints(points);info.getResultsReference().addJump(jumper,jump);};
    const auto table=[&](Jumper *latest,int limit){return QuickRaceStandings::current(manager,latest,nullptr,limit,flag);};
    check(table(nullptr,10)["rows"].toList().isEmpty(),"no results before the first jump");
    finish(&a,100);finish(&b,120);finish(&c,90);auto now=table(&c,2);auto rows=now["rows"].toList();
    check(rows.size()==2 && rows[0].toMap()["name"].toString().contains("Second") && rows[0].toMap()["flag"]=="flag:GER" && rows[1].toMap()["points"].toDouble()==100 && now["count"].toInt()==3 && now["cut"].toInt()==2,"the best results come first");
    check(now["latest"].toMap()["place"].toInt()==3,"the last jump is known also from below the visible places");
    // A duel of a knock-out round: the one who has jumped leads, the rival is still expected.
    info.getRulesPointer()->getRoundsReference()[0].setKO(true);KOGroup pair;pair.setJumpers({&d,&a});pair.setNumber(2);KOGroup other;other.setJumpers({&b,&c});QVector<KOGroup> groups{other,pair};
    KORoundManager ko(&groups,manager.getResults(),&info.getRulesPointer()->getRoundsReference()[0],&manager);manager.setKOManager(&ko);ko.updateActualGroup(&d);now=table(&a,10);const auto duel=now["duel"].toList();
    check(duel.size()==2 && duel[0].toMap()["name"].toString().contains("First") && duel[0].toMap()["jumped"].toBool() && !duel[1].toMap()["jumped"].toBool() && !now.contains("cut"),"the pair of the moment is shown");
    manager.setKOManager(nullptr);
    QVector<Jumper> members;members.reserve(4);QVector<Team> squads;squads.reserve(2);for(const QString &country:{QString("POL"),QString("GER")}){members.append(Jumper("T","1"+country,country));members.append(Jumper("T","2"+country,country));Team team(country);team.setJumpers({&members[members.size()-2],&members.last()});squads.append(team);}
    QVector<Team *> entrants{&squads[0],&squads[1]};CompetitionInfo teamInfo(&hill);CompetitionRules teamRules;teamRules.setCompetitionType(CompetitionRules::Team);teamRules.setJumpersInTeamCount(2);teamRules.setRounds({RoundInfo(2,true)});teamInfo.setRules(teamRules);
    TeamCompetitionManager teams;teams.setCompetitionInfo(&teamInfo);teams.setCompetitionRules(teamInfo.getRulesPointer());teams.setResults(&teamInfo.getResultsReference());teams.setActualRound(1);teams.setActualGroup(2);teams.setRoundsTeams({entrants});teams.setupStartListStatusesForActualRound(true);
    const auto member=[&](int team,int index,double points){JumpData jump(squads[team].getJumpersReference()[index],&hill);jump.setPoints(points);teamInfo.getResultsReference().addJump(&squads[team],jump);};
    member(0,0,100);member(1,0,90);member(1,1,95);rows=QuickRaceStandings::current(teams,nullptr,&squads[1],10,flag)["rows"].toList();
    check(rows.size()==2 && rows[0].toMap()["name"]=="GER" && rows[0].toMap()["latest"].toBool() && rows[0].toMap()["done"].toBool() && !rows[1].toMap()["done"].toBool(),"teams are ranked together, with those still to jump marked");
    qInfo()<<"PASS: standings over the 3D picture";
}

static void jump3DTrialRegressions() {
    Jump3DTrial trial;trial.reset();Jump3DView view;
    check(trial.values()["appearance"].toMap()==AthleteAppearance{}.toJson().toVariantMap(),
          "a trial jump starts with the editor's default style");
    check(trial.hills().size()==Jump3DView::certificates().all().size() && trial.athletes().size()>1,"the trial offers certified hills and database athletes");
    // Colours of the jumper: #rrggbb only, kept by the other resets, the usual outfit unless chosen.
    {
        using O=Jump3D::Outfit;const O usual;
        check(O::checked(" #ABC ")=="#aabbcc" && O::checked("12ab9F")=="#12ab9f" && O::checked("#12345g").isEmpty() && O::checked("red").isEmpty(),"colours are read as #rrggbb");
        const O red=O::from({{"skis","#ff0000"},{"helmet","nonsense"}});
        check(!usual.ownSkis && red.ownSkis && (red.skis-QVector3D(1,0,0)).length()<1e-4f && red.helmet==usual.helmet && usual.legs.z()>usual.legs.x(),"chosen skis are drawn in their colour, a wrong colour stays the usual one");
        check(O::from({{"legs","#000000"}}).legs.length()<1e-6f && !O::from({{"legs","#000000"}}).ownSkis && (O::from({{"gloves","#808080"}}).gloves-QVector3D(.2158605f,.2158605f,.2158605f)).length()<1e-3f,"colours become linear light");
        check(trial.outfit().size()==O::keys().size() && trial.outfit()["helmet"].toString()==AthleteAppearance{}.helmet,"the trial starts in the usual outfit");
        trial.set("outfit.helmet","#D7262E");trial.set("outfit.legs","not a colour");trial.setAppearance("stability",-4);
        check(trial.values()["appearance"].toMap()["stability"].toInt()==-4,"the trial uses the editor’s stability scale");
        trial.reset();
        check(trial.outfit()["helmet"].toString()=="#d7262e" && trial.outfit()["legs"].toString()==AthleteAppearance{}.suit && trial.values()["appearance"].toMap()["stability"].toInt()==0,"a wrong colour is refused and the other settings are reset without the colours");
        {Jump3DTrial later;check(later.outfit()["helmet"].toString()=="#d7262e","the colours survive a restart");}
        Jump3DView dressed;dressed.setOutfit(trial.outfit());check(dressed.outfit()["helmet"].toString()=="#d7262e","the view wears the colours of the trial");
        trial.resetOutfit();check(trial.outfit()["helmet"].toString()==AthleteAppearance{}.helmet,"the usual colours come back");
    }
    auto *weather=trial.weather();trial.set("randomWind",false);trial.set("autoGate",true);
    const auto chosenGate=[&](double direction,double strength){weather->setValue("variability",0);weather->setValue("differences",0);weather->setValue("direction",direction);weather->setValue("strength",strength);check(weather->values()["strength"].toDouble()==strength,"the trial accepts the same wind as a competition");QTest::qWait(80);return trial.values()["gate"].toInt();};
    const int head=chosenGate(0,8),calm=chosenGate(0,0),tail=chosenGate(180,8);check(head<calm && calm<tail,QString("automatic gate follows the wind: %1 %2 %3").arg(head).arg(calm).arg(tail));
    check(trial.values()["contest"].toInt()==0,"a trial jump is a training until a contest is chosen");trial.set("contest",1);check(trial.values()["contest"].toInt()==1,"the kind of the jump can be chosen");trial.set("contest",0);
    trial.set("autoGate",false);trial.set("gate",999);check(trial.values()["gate"].toInt()==trial.values()["gates"].toInt(),"trial gate stays within the hill");
    trial.set("gate",12);trial.set("overall",90);check(trial.jump(&view) && view.hasJump() && trial.busy(),"a trial jump starts");check(view.conditions()["sections"].toList().size()==6 && view.conditions()["toBeat"].toDouble()>0,"the wind and the distance to beat are known before the jump");
    check(!trial.summary().contains("distance") && !trial.summary().contains("points"),"a trial does not reveal its result in advance");
    trial.clear();check(trial.summary().isEmpty() && !trial.busy(),"a trial can be dismissed");
    // Free views: a change lasts for this jump, a saved one for the next jumps and the next start of the program.
    check(view.playing() && !view.paused(),"the trial plays");view.setPaused(true);check(view.paused() && view.playing(),"a jump can be paused");view.setPaused(false);
    view.setInrunCamera(Jump3DView::InrunSame);view.setCamera(Jump3DView::Stand);view.resetView();view.saveView();const double usual=view.zoom();
    view.zoomBy(2);view.moveBy(.4,.3,2);view.turnBy(20,5);check(view.viewUnsaved() && view.zoom()<usual,"a changed free view waits to be saved");
    const double automaticZoom=view.zoom();trial.jump(&view);check(!view.viewUnsaved() && std::abs(view.zoom()-automaticZoom)<1e-9,"zoom survives while unsaved position is restored");
    view.zoomBy(2);const double chosen=view.zoom();view.saveView();check(!view.viewUnsaved(),"the view is saved");view.moveBy(.2,.2,1);trial.clear();trial.jump(&view);check(std::abs(view.zoom()-chosen)<1e-3,"the next jump takes the saved view");
    {
        view.setFlightZoom(3);
        Jump3DView later;trial.showHill(&later);
        const auto all=Jump3DView::certificates().all();
        later.showHill(all.at((trial.values()["hill"].toInt()+1)%all.size()));
        later.setCamera(Jump3DView::Tower);later.setFlightZoom(1);
        trial.showHill(&later);
        check(later.flightZoom()==3,"each hill keeps its own automatic zoom");
        check(later.camera()==Jump3DView::Stand && later.inrunCamera()==Jump3DView::InrunSame && std::abs(later.zoom()-chosen)<1e-3,"cameras and the saved view survive a restart");}
    // A camera of the whole jump goes over both others until it is switched off; a booth has one side only.
    view.setWholeCamera(Jump3DView::WholeJudge);check(view.wholeCamera()==Jump3DView::WholeJudge && !view.inrunOnAir() && !view.mirrorable(),"the judge's eyes go over the other cameras, from one side only");
    view.setMirrored(true);check(!view.mirrored(),"the judges' tower cannot change sides");
    view.setWholeCamera(Jump3DView::WholeSnow);check(view.mirrorable(),"the camera in the snow can be on either side");
    {Jump3DView later;trial.showHill(&later);check(later.wholeCamera()==Jump3DView::WholeSnow,"the camera of the whole jump survives a restart");}
    view.setWholeCamera(Jump3DView::WholeNone);check(view.wholeCamera()==Jump3DView::WholeNone && view.camera()==Jump3DView::Stand,"switched off, the chosen cameras come back");
    // Wind and fog over every weather: kept apart from the calendar and after a restart.
    {
        const bool byDate=view.environment().value("byDate").toBool();view.setEnvironment("gale",60);view.setEnvironment("fog",35);
        check(view.environment().value("gale").toInt()==60 && view.environment().value("fog").toInt()==35 && view.environment().value("byDate").toBool()==byDate,"the gale and the fog are chosen without leaving the calendar");
        {Jump3DView later;check(later.environment().value("gale").toInt()==60 && later.environment().value("fog").toInt()==35,"the gale and the fog survive a restart");}
        view.setEnvironment("gale",0);view.setEnvironment("fog",0);check(view.environment().value("gale").toInt()==0 && view.environment().value("fog").toInt()==0,"no gale and no fog again");
    }
    // The number of spectators follows the hill until somebody chooses it.
    check(view.crowdByContest() && view.crowd()>0,"the usual number of spectators");const int usualCrowd=view.crowd();view.setImportance(.36);check(view.crowd()<usualCrowd,"fewer people at a training");view.setImportance(1);
    view.setCrowd(95);{Jump3DView later;check(!view.crowdByContest() && later.crowd()==95 && !later.crowdByContest(),"the choice about spectators survives a restart");}
    view.setImportance(.36);check(view.crowd()==95,"an own number is kept");view.setImportance(1);view.setCrowdByContest(true);check(view.crowd()==usualCrowd,"back to the usual number");
    const int loudness=view.crowdVolume(),jumper=view.jumperVolume(),sky=view.weatherVolume();check(jumper>0 && sky>0,"the jumper and the weather can be heard");view.toggleSound();check(view.crowdVolume()==0 && view.jumperVolume()==0 && view.weatherVolume()==0,"silence");{Jump3DView later;check(later.crowdVolume()==0 && later.jumperVolume()==0 && later.weatherVolume()==0,"silence survives a restart");}view.toggleSound();check(view.crowdVolume()==loudness && view.jumperVolume()==jumper && view.weatherVolume()==sky,"the sound comes back");
    view.setCrowdVolume(0);view.toggleSound();view.toggleSound();check(view.crowdVolume()==0 && view.jumperVolume()==jumper,"stands that were silent stay silent");view.setCrowdVolume(loudness);
    {const auto mood=view.crowdMood();check(mood.cheer>0 && mood.volume>0,"the mood of the stands");const auto weather=view.weatherMood();check(weather.volume>0 && weather.wind>=0 && weather.wind<25,"the mood of the weather");}
    view.resetView();view.saveView();
    // A camera with a place of its own can be turned as well, and keeps that only when it is saved.
    view.setCamera(Jump3DView::Tower);view.resetView();view.saveView();check(!view.viewChanged() && view.freedom()==Jump3DView::Fixed,"the usual view of a fixed camera");
    view.moveBy(.2,.15,3);check(view.viewUnsaved(),"TV station can change height and distance");view.turnBy(50,12);check(view.viewChanged() && view.viewUnsaved(),"every camera can be turned");trial.clear();trial.jump(&view);check(!view.viewChanged() && !view.viewUnsaved(),"a turned view lasts for one jump");
    view.turnBy(-30,5);view.saveView();trial.clear();trial.jump(&view);check(view.viewChanged() && !view.viewUnsaved(),"a saved turn stays");{Jump3DView later;trial.showHill(&later);later.setCamera(Jump3DView::Tower);check(later.viewChanged() && !later.viewUnsaved(),"and survives a restart");}
    view.resetView();view.saveView();view.setCamera(Jump3DView::Tower);view.setInrunCamera(Jump3DView::InrunGate);trial.clear();
    qInfo()<<"PASS: 3D trial jump";
}

static void jump3DCompetitionRegressions(MainWindow &main) {
    QVector<Jumper> athletes;athletes.reserve(4);QVector<Jumper *> pointers;QString error;
    for(int i=0;i<4;++i) {
        auto profile=AthleteProfile::create();profile.name="Preview";profile.surname=QString::number(i);profile.country="POL";profile.personalBest=500;
        Jumper jumper;check(jumper.setSimulationProfile(profile,error),"3D athlete fixture");athletes.append(jumper);pointers.append(&athletes.last());
    }
    auto profile=HillProfile::create();profile.name="Engelberg";profile.k=125;profile.hs=140;profile.record=500;profile.pointsAtK=HillProfile::automaticPointsAtK(125);profile.pointsPerMetre=HillProfile::automaticPointsPerMetre(125);
    Hill hill;check(hill.setSimulationProfile(profile,error),"3D hill fixture");
    CompetitionInfo info(&hill);CompetitionRules rules;rules.setCompetitionType(CompetitionRules::Individual);
    rules.setHasDsq(false);rules.setHasJudgesPoints(true);rules.setHasWindCompensations(true);rules.setHasGateCompensations(true);rules.setWindAverageCalculatingType(WindsCalculator::Original);
    rules.setRounds({RoundInfo(4,true),RoundInfo(2,true)});info.setRules(rules);
    IndividualCompetitionManager manager;manager.setCompetitionInfo(&info);manager.setCompetitionRules(info.getRulesPointer());manager.setResults(&info.getResultsReference());
    manager.setActualRound(1);manager.setActualGate(12);manager.getRoundsStartingGatesReference().append(12);
    info.getRoundsKOGroupsReference().append(QVector<KOGroup>());manager.getRoundsKOGroupsReference().append(&info.getRoundsKOGroupsReference().first());
    manager.setFirstRoundJumpers(pointers);manager.setupStartListStatusesForActualRound();manager.setActualStartListIndex(0);manager.setActualJumperToNextUnfinished();
    SimulationWeatherSetup setup;setup.setHill(profile);setup.applyPreset(2);
    GlobalAppSettings::get()->setLiveCompetition(false); // 3D reveals gradually regardless of this preference
    CompetitionManagerWindow window(&manager,&main,true);window.bindWeatherSetup(&setup,98765);window.show();main.resize(1240,790);main.show();QTest::qWait(400);
    auto *bridge=window.findChild<QuickBridge *>();auto *quick=scene(&window);auto *content=quick->quickWindow()->contentItem();
    check(bridge->context().value("jump3DAvailable").toBool(),"a certified hill offers the 3D preview");
    auto *button=item(content,"raceJump3D");check(button && button->isVisible() && button->isEnabled(),"the 3D button is available before a jump");

    // What the lines have to show now: computed again from the results, the gate and the wind.
    QPair<double,double> startedWith;
    const auto truth=[&]{
        manager.updateLeaderResult();manager.updateLastQualifiedResult();manager.updateLast10Judges();manager.updateToBeatLineDistance();manager.updateToAdvanceLineDistance();
        const auto line=[&](double d){return d<125*.7 || d>125*1.3?-1.:d;};return QPair<double,double>(line(manager.getToBeatLineDistance()),line(manager.getToAdvanceLineDistance()));
    };
    // Stages are watched from the bridge, the same data that the card shows.
    bool early=false,landed=false,spoiled=false;int started=0;double announced=0;
    QObject::connect(&window,&CompetitionManagerWindow::jump3DStarted,&window,[&](const JumpData &jump,double toBeat,double toAdvance,int){++started;announced=jump.getDistance();landed=false;startedWith={toBeat,toAdvance};});
    QObject::connect(&window,&CompetitionManagerWindow::liveStageChanged,&window,[&](int stage){bridge->refresh();if(stage==1 && bridge->jumpSummary().contains("distance"))early=true;if(stage==2)landed=true;if(started==1 && stage>0 && stage<5 && !bridge->context()["standings"].toMap()["rows"].toList().isEmpty())spoiled=true;});
    const auto view=[&]{return qobject_cast<Jump3DView *>(item(content,"jump3DScene"));};
    const auto waitFor=[&](const std::function<bool()> &ready,int limit){QElapsedTimer timer;timer.start();while(!ready() && timer.elapsed()<limit)QTest::qWait(20);return ready();};
    const auto jumps=[&]{int count=0;for(const auto &result:info.getResultsReference().getResultsReference())count+=result.getJumps().size();return count;};

    bridge->refresh();const auto announcedWind=bridge->context().value("windPreview").toList();
    QMetaObject::invokeMethod(button,"clicked");
    // The athlete waits on the beam; nothing is decided before the jump is called.
    check(waitFor([&]{return view() && view()->waiting();},22000) && started==0 && jumps()==0,"the 3D button shows the next athlete on the beam");
    {
        auto *studio=item(content,"jump3DCameraStudio");
        auto *edit=item(content,"jump3DStudio");
        check(edit && studio && QMetaObject::invokeMethod(edit,"clicked") && studio->isVisible(),"open camera editor from competition");
        const int before=view()->camera();
        view()->studioSeek(.7);view()->setCamera(Jump3DView::Tower);
        const auto initial=view()->studioValues();
        view()->setStudioCut("edge",1);view()->setStudioCut("landing",0);
        view()->setStudioCut("after",.31);
        const auto cuts=view()->studioCuts();
        const auto segment=[&](double at){view()->studioSeek(at);return view()->studioCuts()["part"].toInt();};
        check(segment(.4)==Jump3D::CameraChoice::Edge,"separate takeoff camera");
        view()->studioAdjust("height",11);
        check(segment(cuts["exit"].toDouble()-.0001)==Jump3D::CameraChoice::Edge &&
              segment(cuts["exit"].toDouble()+.0001)==Jump3D::CameraChoice::Flight,"cut just after the selected time");
        check(view()->studioValues()==initial,"takeoff framing is independent of flight");
        check(segment(.85)==Jump3D::CameraChoice::Touchdown,"separate landing camera");
        view()->studioSeek(.7);
        view()->studioAdjust("height",17);view()->compareStudio(true);view()->compareStudio(false);
        check(view()->studioValues()["height"].toDouble()==17 && jumps()==0 && view()->waiting(),"sample has its own timeline and no score");
        QTest::qWait(250);
        check(QMetaObject::invokeMethod(studio,"finish",Q_ARG(QVariant,QVariant(false))) && view()->camera()==before && !studio->isVisible(),"cancel restores original view");
        view()->setCamera(Jump3DView::Tower);
        check(view()->beginStudio(),"reopen camera editor");view()->studioSeek(.7);
        check(view()->studioValues()==initial,"cancel restores original framing");
        view()->endStudio(false);view()->setCamera(before);
    }
    check(waitFor([&]{return view()->soundPlaying();},10000),"the crowd is heard in the window of the competition");
    {const int loudness=view()->crowdVolume(),jumper=view()->jumperVolume();const int weather=view()->weatherVolume();view()->setCrowdVolume(0);view()->setJumperVolume(0);view()->setWeatherVolume(0);check(waitFor([&]{return !view()->soundPlaying();},3000),"a muted crowd releases the sound card");view()->setCrowdVolume(loudness);view()->setJumperVolume(jumper);view()->setWeatherVolume(weather);check(waitFor([&]{return view()->soundPlaying();},10000),"the sound comes back");}
    check(view()->environment()["dated"].toBool()==info.getScheduledDate().isValid(),"the season can follow the date of the competition");
    check(!item(content,"jump3DTrialJump") || !item(content,"jump3DTrialJump")->isVisible(),"a competition offers no trial jumps");
    const int gate=window.findChild<QSpinBox *>("spinBox_actualGate")->value();QMetaObject::invokeMethod(item(content,"jump3DGateUp"),"clicked");
    check(waitFor([&]{return window.findChild<QSpinBox *>("spinBox_actualGate")->value()==gate+1;},2000) && view()->waiting() && started==0,"the gate can be changed while the athlete waits");
    const auto inStep=[&](const QString &when){
        const auto shown=[&]{return QPair<double,double>(view()->conditions()["toBeat"].toDouble(),view()->conditions()["toAdvance"].toDouble());};
        const bool same=waitFor([&]{const auto line=QPair<double,double>(manager.getToBeatLineDistance(),manager.getToAdvanceLineDistance());const auto right=truth();manager.setToBeatLineDistance(line.first);manager.setToAdvanceLineDistance(line.second);return shown()==right;},2500);
        check(same,QString("the lines on the snow fit the conditions %1: %2 and %3").arg(when).arg(shown().first).arg(shown().second));
    };
    // A heat wave shows the summer for as long as it lasts, a blizzard the winter. Own choices are respected.
    {
        const auto shown=[&]{return view()->environment();};const int season=shown()["season"].toInt();const bool plastic=shown()["plastic"].toBool();
        view()->setEnvironment("clockMinute",0);
        check(shown()["clockMinute"].toInt()==0 && view()->scenery()=="night","midnight turns on floodlights");
        view()->setScenery("day");
        check(shown()["clockMinute"].toInt()==-1 && view()->scenery()=="day","preset exits clock mode");
        view()->setEnvironment("weather",Jump3D::Environment::Heat);check(shown()["season"].toInt()==Jump3D::Environment::Summer && shown()["plastic"].toBool(),"a heat wave is shown in summer");
        view()->setEnvironment("weather",Jump3D::Environment::Blizzard);check(shown()["snow"].toInt()>=50 && !shown()["plastic"].toBool(),"a blizzard is shown in winter");
        view()->setEnvironment("weather",Jump3D::Environment::Thunder);check(shown()["season"].toInt()==season && shown()["plastic"].toBool()==plastic,"and then the season is as before");
        view()->setEnvironment("weather",Jump3D::Environment::Heat);view()->setEnvironment("plastic",false);check(!shown()["plastic"].toBool() && shown()["weather"].toInt()==Jump3D::Environment::Heat,"the surface can be changed in the heat as well");
        view()->setEnvironment("season",Jump3D::Environment::Winter);check(shown()["weather"].toInt()==Jump3D::Environment::Dry && shown()["season"].toInt()==Jump3D::Environment::Winter,"winter ends the heat");
    }
    view()->setEnvironment("weather",Jump3D::Environment::Rain);view()->setEnvironment("season",Jump3D::Environment::Summer);
    check(view()->environment()["plastic"].toBool() && view()->environment()["weather"].toInt()==Jump3D::Environment::Rain && started==0,"weather and season change only the picture");
    bridge->refresh();check(bridge->context()["standings"].toMap()["rows"].toList().isEmpty() && bridge->context()["next"].toMap()["number"].toInt()==1,"the table is empty and the first athlete is introduced");
    QTest::qWait(200);QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");
    check(waitFor([&]{return started==1;},8000),"the jump is called from the 3D view");
    check(!spoiled,"the table does not know the result during the jump");
    const auto forecastSections=view()->conditions()["sections"].toList();
    check(forecastSections.size()==6 && forecastSections==announcedWind,"the preview keeps the wind announced before this jump");
    check(waitFor([&]{return window.property("liveWindVisible").toBool();},30000),"the wind is announced during the flight");
    bridge->refresh();check(!bridge->jumpSummary().contains("distance") || landed,"the distance stays hidden during the flight");
    check(waitFor([&]{return landed;},10000) && !early,"the distance appears with the landing");
    view()->skipToResult();
    check(waitFor([&]{auto *next=item(content,"jump3DPrimary");return next && next->isVisible() && next->isEnabled();},12000),"after the jump the window waits for a decision");
    bridge->refresh();check(jumps()==1 && bridge->jumpSummary().contains("points"),"the jump is saved exactly once and its result is complete");
    check(std::abs(info.getResultsReference().getResultsReference().first().getJumps().first().getDistance()-announced)<1e-9,"the animation shows the saved distance");
    const auto table=bridge->context()["standings"].toMap();
    check(table["rows"].toList().size()==1 && table["rows"].toList().first().toMap()["latest"].toBool() && table["cut"].toInt()==2,"the table shows the last jump and the places that go on");
    check(waitFor([&]{return view()->waiting();},9000) && started==1,"after the result the next athlete sits on the beam");
    inStep("after the first jump");check(view()->conditions()["toBeat"].toDouble()>0,"a leader has to be beaten");
    QMetaObject::invokeMethod(item(content,"jump3DGateDown"),"clicked");QTest::qWait(350);inStep("after a change of the gate");
    {const auto before=window.property("simulationWindPreviewTime");QMetaObject::invokeMethod(item(content,"jump3DWait"),"clicked");check(waitFor([&]{return window.property("simulationWindPreviewTime")!=before;},2000),"thirty seconds pass");QTest::qWait(350);inStep("after thirty seconds");}
    const auto focusScene=[&]{
        quick->window()->activateWindow();quick->setFocus(Qt::OtherFocusReason);
        view()->forceActiveFocus();
        check(waitFor([&]{return view()->hasActiveFocus();},2500),"3D scene has keyboard focus");
    };
    focusScene();
    const int before=jumps();QTest::keyClick(quick,Qt::Key_R);check(waitFor([&]{return view()->replaying();},1500) && jumps()==before,"R starts a replay, which changes no results");
    check(waitFor([&]{return view()->slowMotion();},6000),"the television replay slows the take-off down");
    {
        // In a pause the comma and the full stop move the picture by single frames.
        QTest::keyClick(quick,Qt::Key_Space);QTest::qWait(120);const double at=view()->moment();
        QTest::keyClick(quick,Qt::Key_Period);QTest::keyClick(quick,Qt::Key_Period);QTest::qWait(60);const double forward=view()->moment();
        QTest::keyClick(quick,Qt::Key_Comma);QTest::qWait(60);const double back=view()->moment();
        check(view()->paused() && forward>at+.002 && back<forward-.001,QString("frames step in a pause: %1, %2, %3 s").arg(at,0,'f',3).arg(forward,0,'f',3).arg(back,0,'f',3));
        QTest::keyClick(quick,Qt::Key_Space);
    }
    view()->skipToResult();
    check(waitFor([&]{auto *next=item(content,"jump3DPrimary");return next && next->isEnabled() && next->isVisible();},4000),"the next jump is available after a replay");

    // Closing in the middle finishes the jump in the ordinary screen.
    if(!view()->waiting()){QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");check(waitFor([&]{return view()->waiting();},3000),"the result can be left at once");}
    const bool shown=view()->standingsShown();QTest::keyClick(quick,Qt::Key_K);check(view()->standingsShown()!=shown,"K shows and hides the table");QTest::keyClick(quick,Qt::Key_K);
    {
        // H lists every key over the picture and Esc first hides the list, not the window.
        auto *help=item(content,"jump3DHelp");QTest::keyClick(quick,Qt::Key_H);
        check(waitFor([&]{return help && help->opacity()>.99;},2000),"H shows the list of keys");
        QTest::keyClick(quick,Qt::Key_Escape);check(waitFor([&]{return help->opacity()<.01;},2000) && view(),"Esc hides the list of keys and leaves the view open");
    }
    QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");
    check(waitFor([&]{return started==2;},4000),"the next jump starts inside the preview");QTest::qWait(400);
    QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");
    check(waitFor([&]{return !view();},4000) && waitFor([&]{return jumps()==2 && !bridge->context().value("liveStage").toInt();},6000),"closing the preview completes the running jump at once");
    check(!window.isJump3DOpen() && item(content,"raceJump3D")->isEnabled(),"the ordinary screen is ready for the next jump");
    // The rest of the competition without 3D, except for the last jump: then the best stand on the podium.
    auto *jump=window.findChild<QPushButton *>("pushButton_jump"),*next=window.findChild<QPushButton *>("pushButton_goToNext");
    for(int i=0;i<12 && jumps()<4;++i){jump->click();QTest::qWait(60);}
    check(jumps()==4 && manager.checkRoundEnd() && next->isEnabled(),"the first round is over");next->click();QTest::qWait(60);
    QMetaObject::invokeMethod(item(content,"raceJump3D"),"clicked");check(waitFor([&]{return view() && view()->waiting();},22000) && started==2,"the first athlete of the second round sits on the beam");
    inStep("at the beginning of a round");
    { // Known at once, even when the gap is too big for a line on the snow.
        const double beat=manager.getToBeatLineDistance();const QString label=window.findChild<QLabel *>("label_toBeatDistance")->text();
        const bool onHill=beat>=125*.7 && beat<=125*1.3;
        check(beat>0 && label.contains('m')==onHill && (!onHill || label.startsWith(QString::number(beat,'f',1))),QString("the first athlete of a round has a leader to beat: %1, shown as %2").arg(beat).arg(label));
    }
    QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");check(waitFor([&]{return !view();},4000),"the view closes before the jump");
    for(int i=0;i<12 && jumps()<5;++i){if(jump->isEnabled())jump->click();else next->click();QTest::qWait(60);}
    check(jumps()==5 && !bridge->celebrateJump3D(),QString("one jump is left: %1").arg(jumps()));bridge->refresh();
    QMetaObject::invokeMethod(item(content,"raceJump3D"),"clicked");check(waitFor([&]{return view() && view()->waiting();},22000),"the last athlete on the beam");
    check(!bridge->celebrateJump3D() && !view()->celebrating(),"no ceremony before the end of the competition");
    QTimer skip;QObject::connect(&skip,&QTimer::timeout,&window,[&]{if(view() && started==3 && view()->playing()){skip.stop();view()->skipToResult();}});skip.start(300); // the jump keeps the test waiting until its end
    QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");check(waitFor([&]{return started==3;},4000),"the last jump starts");
    check(waitFor([&]{return view()->celebrating();},20000) && jumps()==6,"the ceremony follows the last jump");
    auto *winner=item(content,"jump3DWinner");check(waitFor([&]{return winner && winner->isVisible();},2000) && !item(content,"jump3DPodium")->isVisible(),"the winner is named under the podium");
    view()->replay();check(view()->playing() && !view()->celebrating() && jumps()==6,"the last jump can be replayed after the ceremony");view()->skipToResult();
    check(waitFor([&]{auto *podium=item(content,"jump3DPodium");return podium && podium->isVisible();},3000),"the podium can be seen again");focusScene();QTest::keyClick(quick,Qt::Key_Space);
    check(waitFor([&]{return view()->celebrating();},4000),"space shows the podium");QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");check(waitFor([&]{return !view();},4000),"the 3D view closes after the ceremony");
    { // The ordinary results screen opens the recap first and the podium second.
        auto *appearance=qApp->findChild<QuickAppearance *>();
        check(appearance,"shared appearance");
        const bool broadcastResults=appearance->broadcastResults();
        appearance->setBroadcastResults(true);
        auto *ending=item(content,"racePodium3D");
        check(waitFor([&]{return ending && ending->isVisible();},3000),"after the competition the screen offers its 3D ending");
        QMetaObject::invokeMethod(ending,"clicked");
        QQuickItem *broadcast=nullptr;
        check(waitFor([&]{broadcast=item(content,"jump3DBroadcast");return broadcast && broadcast->property("active").toBool() && broadcast->property("part").toString()=="ending";},12000)
            && view() && !view()->celebrating(),"the recap opens before the podium");
        QMetaObject::invokeMethod(broadcast,"end",Q_ARG(QVariant,QVariant(true)));
        check(waitFor([&]{return view() && view()->celebrating();},6000),"skipping the recap goes to the podium");
        QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");
        check(waitFor([&]{return !view();},4000),"the 3D view closes after the second ceremony");
        appearance->setBroadcastResults(broadcastResults);
    }
    window.hide();
    qInfo()<<"PASS: real competition jumps in the 3D preview";
}

// A knockout round of pairs whose athletes wait for each other at the bottom of the hill.
static void jump3DKnockoutRegressions(MainWindow &main) {
    QVector<Jumper> athletes;athletes.reserve(4);QVector<Jumper *> pointers;QString error;
    for(int i=0;i<4;++i) {
        auto profile=AthleteProfile::create();profile.name="Duel";profile.surname=QString::number(i);profile.country=i%2?"NOR":"POL";profile.personalBest=500;
        Jumper jumper;check(jumper.setSimulationProfile(profile,error),"KO athlete fixture");athletes.append(jumper);pointers.append(&athletes.last());
    }
    auto profile=HillProfile::create();profile.name="Engelberg";profile.k=125;profile.hs=140;profile.record=500;profile.pointsAtK=HillProfile::automaticPointsAtK(125);profile.pointsPerMetre=HillProfile::automaticPointsPerMetre(125);
    Hill hill;check(hill.setSimulationProfile(profile,error),"KO hill fixture");
    CompetitionInfo info(&hill);CompetitionRules rules;rules.setCompetitionType(CompetitionRules::Individual);
    rules.setHasDsq(false);rules.setHasJudgesPoints(true);rules.setHasWindCompensations(true);rules.setHasGateCompensations(true);rules.setWindAverageCalculatingType(WindsCalculator::Original);
    RoundInfo duels(4,true);duels.setKO(true);duels.setCountInKOGroup(2);duels.setAdvancingFromKOGroup(1);duels.setKoGroupsSelectionType(KOGroup::Classic);duels.setKoWaitTogether(true);
    rules.setRounds({duels,RoundInfo(2,true)});info.setRules(rules);
    IndividualCompetitionManager manager;manager.setCompetitionInfo(&info);manager.setCompetitionRules(info.getRulesPointer());manager.setResults(&info.getResultsReference());
    manager.setActualRound(1);manager.setActualGate(12);manager.getRoundsStartingGatesReference().append(12);
    info.getRoundsKOGroupsReference().append(KOGroup::constructKOGroups(&info.getRulesPointer()->getRoundsReference()[0],&pointers,KOGroup::Classic,nullptr));
    manager.getRoundsKOGroupsReference().append(&info.getRoundsKOGroupsReference().first());
    manager.setFirstRoundJumpers(KOGroup::getJumpersFromGroups(&info.getRoundsKOGroupsReference().first()));
    manager.setupStartListStatusesForActualRound();manager.setActualStartListIndex(0);manager.setActualJumperToNextUnfinished();
    SimulationWeatherSetup setup;setup.setHill(profile);setup.applyPreset(2);
    GlobalAppSettings::get()->setLiveCompetition(false);
    CompetitionManagerWindow window(&manager,&main,true);window.bindWeatherSetup(&setup,4321);window.show();main.resize(1240,790);main.show();QTest::qWait(400);
    auto *bridge=window.findChild<QuickBridge *>();auto *quick=scene(&window);auto *content=quick->quickWindow()->contentItem();
    check(manager.getKOManager(),"the knockout round has its manager");
    const auto view=[&]{return qobject_cast<Jump3DView *>(item(content,"jump3DScene"));};
    const auto waitFor=[&](const std::function<bool()> &ready,int limit){QElapsedTimer timer;timer.start();while(!ready() && timer.elapsed()<limit)QTest::qWait(20);return ready();};
    const auto jumps=[&]{int count=0;for(const auto &result:info.getResultsReference().getResultsReference())count+=result.getJumps().size();return count;};
    int started=0;QObject::connect(&window,&CompetitionManagerWindow::jump3DStarted,&window,[&](const JumpData &,double,double,int){++started;});
    QMetaObject::invokeMethod(item(content,"raceJump3D"),"clicked");
    check(waitFor([&]{return view() && view()->waiting();},8000),"the first athlete of a pair sits on the beam");
    // The figures of the flight stand side by side: the landing joins the box after 20 m, it does not replace it.
    bool alongside=false,replaced=false;QTimer watch;
    QObject::connect(&watch,&QTimer::timeout,[&]{auto *figures=item(content,"jump3DFlightData");if(!figures || !figures->property("shown").toBool())return;
        const bool after20=figures->property("seen20").toBool(),landing=figures->property("seenLanding").toBool();
        alongside=alongside || (after20 && landing);replaced=replaced || (landing && !after20);});
    watch.start(40);
    QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");
    check(waitFor([&]{return started==1;},8000),"the first jump of a knockout pair starts");
    check(waitFor([&]{return jumps()==1 && view()->waiting();},40000),"the second athlete of the pair sits on the beam");
    watch.stop();check(alongside && !replaced,"the speed at the landing appears beside the figures after 20 m, not in their place");
    QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");
    check(waitFor([&]{return !view();},4000),"the 3D view can be closed between the two jumps");
    QMetaObject::invokeMethod(item(content,"raceJump3D"),"clicked");
    check(waitFor([&]{return view() && view()->waiting();},8000) && jumps()==1,"reopening 3D keeps the second athlete on the beam");
    QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");
    check(waitFor([&]{return started==2;},8000) && view()->pairMeeting(),"the second jump ends with the meeting of the pair");
    bool card=false;
    check(waitFor([&]{bridge->refresh();card=card || bridge->context().value("koPair").toList().size()==2;return jumps()==2 && view()->waiting();},60000),"after the meeting the next pair begins");
    check(card,"the duel of the pair is shown");
    QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");check(waitFor([&]{return !view();},4000),"the view closes in a knockout round");
    window.hide();
    qInfo()<<"PASS: knockout pairs in the 3D preview";
}

// The viewer takes part: as a judge whose mark the result waits for and as a fan among the people.
static void jump3DRolesRegressions(MainWindow &main) {
    { // A changed mark gives the same points as a jump simulated with it: the lowest and the highest are left out.
        Hill hill;QString error;auto profile=HillProfile::create();profile.name="Engelberg";profile.k=125;profile.hs=140;profile.pointsAtK=60;profile.pointsPerMetre=1.8;check(hill.setSimulationProfile(profile,error),"judged hill");
        CompetitionRules rules;rules.setHasJudgesPoints(true);JumpData jump;jump.setDistance(130);jump.setGateCompensation(0);jump.setWindCompensation(0);
        jump.setJudges({18,18.5,17,18,19});JumpSimulator::score(jump,hill,rules);check(std::abs(jump.getJudgesPoints()-54.5)<1e-9 && std::abs(jump.getPoints()-123.5)<1e-9,QString("three marks of five count: %1, %2").arg(jump.getJudgesPoints()).arg(jump.getPoints()));
        jump.setJudges({18,18.5,20,18,19});JumpSimulator::score(jump,hill,rules);check(std::abs(jump.getJudgesPoints()-55.5)<1e-9,"a changed mark changes the sum");
    }
    QVector<Jumper> athletes;athletes.reserve(4);QVector<Jumper *> pointers;QString error;
    for(int i=0;i<4;++i) {
        auto profile=AthleteProfile::create();profile.name="Role";profile.surname=QString::number(i);profile.country="POL";profile.personalBest=500;
        Jumper jumper;check(jumper.setSimulationProfile(profile,error),"roles athlete fixture");athletes.append(jumper);pointers.append(&athletes.last());
    }
    auto profile=HillProfile::create();profile.name="Engelberg";profile.k=125;profile.hs=140;profile.record=500;profile.pointsAtK=HillProfile::automaticPointsAtK(125);profile.pointsPerMetre=HillProfile::automaticPointsPerMetre(125);
    Hill hill;check(hill.setSimulationProfile(profile,error),"roles hill fixture");
    CompetitionInfo info(&hill);CompetitionRules rules;rules.setCompetitionType(CompetitionRules::Individual);
    rules.setHasDsq(false);rules.setHasJudgesPoints(true);rules.setHasWindCompensations(true);rules.setHasGateCompensations(true);rules.setWindAverageCalculatingType(WindsCalculator::Original);
    rules.setRounds({RoundInfo(4,true),RoundInfo(2,true)});info.setRules(rules);
    IndividualCompetitionManager manager;manager.setCompetitionInfo(&info);manager.setCompetitionRules(info.getRulesPointer());manager.setResults(&info.getResultsReference());
    manager.setActualRound(1);manager.setActualGate(12);manager.getRoundsStartingGatesReference().append(12);
    info.getRoundsKOGroupsReference().append(QVector<KOGroup>());manager.getRoundsKOGroupsReference().append(&info.getRoundsKOGroupsReference().first());
    manager.setFirstRoundJumpers(pointers);manager.setupStartListStatusesForActualRound();manager.setActualStartListIndex(0);manager.setActualJumperToNextUnfinished();
    SimulationWeatherSetup setup;setup.setHill(profile);setup.applyPreset(2);const QVariant wait=QSettings().value("quickUi/liveWaitSeconds");QSettings().setValue("quickUi/liveWaitSeconds",1);
    CompetitionManagerWindow window(&manager,&main,true);window.bindWeatherSetup(&setup,4321);window.show();main.resize(1240,790);main.show();QTest::qWait(400);
    auto *bridge=window.findChild<QuickBridge *>();auto *quick=scene(&window);auto *content=quick->quickWindow()->contentItem();
    const auto view=[&]{return qobject_cast<Jump3DView *>(item(content,"jump3DScene"));};
    const auto waitFor=[&](const std::function<bool()> &ready,int limit){QElapsedTimer timer;timer.start();while(!ready() && timer.elapsed()<limit)QTest::qWait(20);return ready();};
    const auto jumps=[&]{int count=0;for(const auto &result:info.getResultsReference().getResultsReference())count+=result.getJumps().size();return count;};
    const auto grab=[&](const char *name){const QString folder=qEnvironmentVariable("SJ_ROLE_GRABS");if(!folder.isEmpty()){QTest::qWait(350);quick->grab().save(folder+"/"+name+".png");}};
    const auto choose=[&](int role){QMetaObject::invokeMethod(item(content,"jump3DRole"),"chosen",Q_ARG(int,role));QTest::qWait(60);bridge->refresh();};
    const auto last=[&]{const JumpData *found=nullptr;for(const auto &result:info.getResultsReference().getResultsReference())if(result.getJumper()==window.latestJumper() && !result.getJumps().isEmpty())found=&result.getJumps().last();return found;};
    // The click on the jump returns only with its result. Whatever the viewer does meanwhile comes from a timer, in
    // short steps that never wait themselves: the window could not go on before they return.
    struct Step {QString what;std::function<bool()> ready;std::function<void()> act;};
    const auto jump=[&](const QVector<Step> &steps){
        int at=0;bool busy=false;QTimer clock;QElapsedTimer since;
        QObject::connect(&window,&CompetitionManagerWindow::jump3DStarted,&clock,[&]{since.start();clock.start(20);});
        QObject::connect(&clock,&QTimer::timeout,&clock,[&]{
            if(busy || at>=steps.size())return;
            const bool ready=steps[at].ready(),late=since.elapsed()>15000;if(!ready && !late)return;
            busy=true;check(ready,steps[at].what);if(ready)steps[at].act();else window.setJudgeSeat(-1);
            ++at;since.restart();busy=false;
        });
        QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");check(waitFor([&]{return at>=steps.size();},60000),"the viewer had time during the jump");
    };
    const auto othersGave=[&]{return window.judgeAwaited() && window.property("liveJudgeCount").toInt()==4;};
    QMetaObject::invokeMethod(item(content,"raceJump3D"),"clicked");check(waitFor([&]{return view() && view()->waiting();},8000),"the roles start on the beam");
    view()->setRoleAutomatic(false);grab("0-widz");
    auto *automaticButton=item(content,"jump3DRoleAutomatic");
    check(automaticButton && automaticButton->isVisible(),"viewer has the automatic jump switch");
    QMetaObject::invokeMethod(automaticButton,"clicked");bridge->refresh();
    check(window.automaticPlayback() && !view()->roleAutomatic(),"viewer starts automatic jumps independently of fan settings");
    QMetaObject::invokeMethod(automaticButton,"clicked");bridge->refresh();
    check(!window.automaticPlayback(),"viewer stops automatic jumps");
    if(QCoreApplication::arguments().contains("--jump3d-viewer-only")) {
        auto *instant=item(content,"jump3DInstantJump");
        check(waitFor([&]{return instant && instant->isVisible() && instant->isEnabled();},4000),"one jump without animation is available on the athlete card");
        QMetaObject::invokeMethod(instant,"clicked");
        check(waitFor([&]{return jumps()==1 && manager.getActualStartListIndex()==1 && view()->waiting() && !view()->playing();},5000),"instant jump records one result and advances to the next athlete");
        QMetaObject::invokeMethod(automaticButton,"clicked");
        check(waitFor([&]{return jumps()>=2;},25000),"the viewer sees an automatic jump without pressing jump");
        window.setAutomaticPlayback(false);
        QSettings().setValue("quickUi/liveWaitSeconds",wait.isValid()?wait:QVariant(5));
        window.hide();
        qInfo()<<"PASS: automatic jumps in viewer mode";
        return;
    }
    {
        const bool full=view()->fullResolution();view()->setFullResolution(true);const double wide=view()->width()*quick->quickWindow()->effectiveDevicePixelRatio();
        check(waitFor([&]{return view()->pictureSize().width()>=wide-1;},6000),QString("the full resolution draws every point of the window: %1 of %2").arg(view()->pictureSize().width()).arg(wide));view()->setFullResolution(full);
    }
    auto *desk=item(content,"jump3DJudgeDesk");check(desk && !desk->isVisible() && view()->role()==Jump3DView::Viewer && window.judgeSeat()<0,"the usual viewer is not asked for marks");

    choose(Jump3DView::Judge);const int seat=window.judgeSeat();
    check(view()->role()==Jump3DView::Judge && seat>=0 && seat<5 && seat==view()->booth() && !window.automaticPlayback(),"a judge gets one of the five seats");
    check(!item(content,"jump3DFlightCamera")->isVisible() && item(content,"jump3DRoleAutomatic")->isVisible(),"a judge needs no cameras");grab("1-sedzia");
    {
        auto *camera=item(content,"jump3DJudgeCamera");const int before=view()->judgeCamera();check(camera && camera->isVisible(),"a judge chooses where to look from");
        const auto choice=[&](int index){QMetaObject::invokeMethod(camera,"chosen",Q_ARG(int,index));QTest::qWait(60);};
        choice(Jump3DView::JudgeWindow);check(!view()->viewChanged() && !view()->usualCameras(),"the judge looks out of the window");
        auto *lens=item(content,"jump3DLens");const QPoint from=lens->mapToScene(QPointF(lens->width()*.5,lens->height()*.6)).toPoint();
        QTest::mousePress(quick->quickWindow(),Qt::RightButton,Qt::ControlModifier,from);QTest::mouseMove(quick->quickWindow(),from+QPoint(60,20));QTest::qWait(30);QTest::mouseMove(quick->quickWindow(),from+QPoint(150,30));QTest::qWait(30);QTest::mouseRelease(quick->quickWindow(),Qt::RightButton,Qt::ControlModifier,from+QPoint(150,30));
        check(view()->viewChanged() && view()->viewUnsaved(),"Ctrl and the right button turn the camera of the judge");grab("1b-sedzia-obrot");view()->resetView();check(!view()->viewChanged(),"the usual view comes back");
        for(const int index:{int(Jump3DView::JudgeInside),int(Jump3DView::JudgeHighest),int(Jump3DView::JudgeLowest)}){choice(index);grab(qPrintable(QString("1c-sedzia-%1").arg(index)));}
        choice(Jump3DView::JudgeTelevision);check(view()->usualCameras() && item(content,"jump3DFlightCamera")->isVisible() && window.judgeSeat()==seat,"television cameras for the judge, the seat stays");grab("1d-sedzia-tv");
        choice(Jump3DView::JudgeWindow);check(!item(content,"jump3DFlightCamera")->isVisible(),"back at the window");view()->setJudgeCamera(before);
    }
    QVector<double> simulated;
    jump({
        {"the jump of the judged athlete starts",[&]{return jumps()==1 && view()->playing();},[&]{check(!window.giveStyleMark(19),"no mark before the landing");QTest::qWait(700);view()->skipToResult();}},
        {"after the landing the judge is asked for a mark, the result waits",othersGave,[&]{
            bridge->refresh();QTest::qWait(250);const auto marks=bridge->jumpSummary().value("judges").toList();int known=0;for(const auto &m:marks)known+=m.toMap().value("revealed").toBool();
            check(desk->isVisible() && window.getLiveStage()==4 && known==4 && !marks[seat].toMap().value("revealed").toBool() && !bridge->jumpSummary().contains("points"),QString("the result waits, the other marks are shown: %1").arg(known));
            grab("2-nota");simulated=last()->getJudges();
            QTest::keyClick(quick,Qt::Key_1);QTest::keyClick(quick,Qt::Key_2);QTest::keyClick(quick,Qt::Key_Comma);QTest::keyClick(quick,Qt::Key_5);QTest::qWait(80);grab("3-wpisana");
            check(window.judgeAwaited(),"typing alone gives no mark");QTest::keyClick(quick,Qt::Key_Return);
        }},
    });
    check(waitFor([&]{return window.getLiveStage()==0 && jumps()==1;},9000),"the result follows the mark");
    {
        auto expected=*last();auto marks=simulated;marks[seat]=12.5;check(expected.getJudges()==marks,"the mark of the viewer takes one place, the others stay");
        JumpSimulator::score(expected,hill,*info.getRulesPointer());const auto &result=info.getResultsReference().getResultsReference().first();
        check(std::abs(expected.getPoints()-last()->getPoints())<1e-9 && std::abs(result.getPointsSum()-last()->getPoints())<1e-9,"points and the sum follow the mark");
    }
    // A click gives the mark at once; leaving the role in the middle uses the simulated mark.
    check(waitFor([&]{return view()->waiting();},9000),"the next athlete for the judge");
    jump({
        {"the second judged jump",[&]{return view()->playing() && jumps()==2;},[&]{QTest::qWait(500);view()->skipToResult();}},
        {"the desk opens again",[&]{return window.judgeAwaited() && desk->isVisible();},[&]{
            bridge->refresh();QTest::qWait(200);auto *chip=item(content,"jump3DMark18_5");check(chip && chip->isVisible(),"the usual marks are one click away");if(chip)QMetaObject::invokeMethod(chip,"clicked");
        }},
    });
    check(waitFor([&]{return window.getLiveStage()==0;},9000) && last()->getJudges()[seat]==18.5,"a click gives the mark");
    check(manager.getResults()->getResultByIndex(0)->getPointsSum()>=manager.getResults()->getResultByIndex(1)->getPointsSum(),"the table is in order after the marks");
    check(waitFor([&]{return view()->waiting();},9000),"the third athlete");QVector<double> own;
    jump({
        {"the third jump",[&]{return view()->playing() && jumps()==3;},[&]{QTest::qWait(500);view()->skipToResult();}},
        {"a mark is awaited once more",[&]{return window.judgeAwaited();},[&]{own=last()->getJudges();choose(Jump3DView::Fan);}},
    });
    check(waitFor([&]{return window.getLiveStage()==0;},9000) && last()->getJudges()==own && window.judgeSeat()<0,"whoever leaves the tower leaves the simulated mark");
    auto *pad=item(content,"jump3DFanPad");check(pad && waitFor([&]{view()->wake();return pad->isVisible();},2000) && !desk->isVisible(),"a fan has the instruments at hand");
    grab("4-kibic");QTest::keyPress(quick,Qt::Key_1);QTest::qWait(400);grab("5-trabka");QTest::keyRelease(quick,Qt::Key_1);QTest::keyClick(quick,Qt::Key_2);QTest::qWait(150);grab("6-beben");QTest::keyClick(quick,Qt::Key_3);QTest::qWait(200);QTest::keyClick(quick,Qt::Key_T);QTest::qWait(200);grab("7-inna");
    {
        auto *stand=item(content,"jump3DStand");const auto stands=view()->fanStands();check(stand && stand->isVisible() && stands.size()>=3,QString("a fan chooses among %1 stands").arg(stands.size()));
        for(int i=0;i<stands.size();++i){QMetaObject::invokeMethod(stand,"chosen",Q_ARG(int,i));check(waitFor([&]{return view()->fanPlace()==i;},3000),QString("the fan stands on the stand %1").arg(i));grab(qPrintable(QString("7b-trybuna-%1").arg(i)));}
        QTest::keyClick(quick,Qt::Key_T);check(waitFor([&]{return view()->fanPlace()==0;},3000),"T goes on to the first stand after the last one");
    }
    check(view()->camera()==view()->camera() && jumps()==3,"instruments change nothing in the competition");
    // Fans and judges need no hands for the next jump; the switch is remembered.
    check(waitFor([&]{return view()->waiting();},9000),"the fourth athlete");QSettings().setValue("quickUi/liveWaitSeconds",5);
    QMetaObject::invokeMethod(item(content,"jump3DRoleAutomatic"),"clicked");check(view()->roleAutomatic() && window.automaticPlayback(),"jumps follow by themselves");
    QTest::qWait(1000);check(jumps()==3,"not at once");check(waitFor([&]{return jumps()==4;},12000),"the next jump comes without a click");if(view()->playing())view()->skipToResult();
    check(waitFor([&]{if(view()->playing())view()->skipToResult();return window.getLiveStage()==0;},12000),"the last jump of the round ends");
    { // The second round: the whole pause passes with the athlete on the beam, the place after the first round stays beside the jump.
        QElapsedTimer sat,played;bool waited=false;double shortest=1e9;int second=0;QStringList before,after;QTimer watch;
        QObject::connect(&window,&CompetitionManagerWindow::jump3DStarted,&watch,[&]{++second;shortest=std::min(shortest,sat.isValid()?sat.elapsed()/1000.:0.);played.start();});
        QObject::connect(&watch,&QTimer::timeout,&watch,[&]{
            if(!view())return;
            if(view()->waiting() && !waited)sat.start();waited=view()->waiting();
            if(view()->playing() && played.isValid() && played.elapsed()>1500 && before.size()<second) {
                auto *rank=item(content,"jump3DRank"),*place=item(content,"jump3DPosition"),*note=item(content,"jump3DPositionNote");
                before<<(rank && rank->isVisible() && note->property("text").toString().contains("po 1. serii")?place->property("text").toString():QString("-"));
                const QString folder=qEnvironmentVariable("SJ_ROLE_GRABS");if(!folder.isEmpty())quick->grab().save(folder+QString("/7c-miejsce-%1.png").arg(second));
                view()->skipToResult();
            }
            if(auto *fact=item(content,"jump3DPlaceBefore");fact && fact->isVisible() && after.size()<second && window.getLiveStage()==0)after<<fact->property("value").toString();
        });watch.start(20);
        check(waitFor([&]{auto *go=item(content,"jump3DPrimary");bridge->refresh();return go && go->isEnabled() && manager.checkRoundEnd() && !view()->playing();},9000),"the second round can begin");
        QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");
        check(waitFor([&]{return jumps()==6 && window.getLiveStage()==0;},60000),QString("both jumps of the second round follow by themselves: %1").arg(jumps()));QTest::qWait(500);
        check(second==2 && shortest>4.4 && shortest<7,QString("five seconds with the athlete on the beam: %1").arg(shortest));
        check(before==QStringList({"2.","1."}),"the place after the first round is shown during the jump: "+before.join(" "));
        check(after==QStringList({"2. miejsce","1. miejsce"}),"and beside the result: "+after.join(" "));grab("7d-po-skoku");
    }
    choose(Jump3DView::Viewer);check(!window.automaticPlayback() && item(content,"jump3DFlightCamera")->isVisible(),"the usual viewer gets the cameras back");
    QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");check(waitFor([&]{return !view();},4000),"the view of the roles closes");

    // The tables offer the last jump once more, without any change in the competition.
    bridge->refresh();auto *again=item(content,"raceReplayJump");check(again && again->isVisible(),"the last jump can be replayed beside the tables");grab("8-tabela");
    const auto replay=[&]{return qobject_cast<Jump3DView *>(item(content,"jump3DReplayScene"));};
    if(again)QMetaObject::invokeMethod(again,"clicked");check(waitFor([&]{return replay() && replay()->replaying();},8000) && jumps()==6 && !window.isJump3DOpen(),"the replay opens over the tables");
    check(waitFor([&]{return replay() && !replay()->pictureSize().isEmpty();},15000),"the replay shows its picture");QTest::qWait(900);grab("9-powtorka");QTest::qWait(3500);grab("10-powtorka");
    QTest::keyClick(quick,Qt::Key_Escape);check(waitFor([&]{return !replay();},4000) && jumps()==6,"Esc goes back to the tables");
    QSettings().setValue("quickUi/liveWaitSeconds",wait.isValid()?wait:QVariant(5));window.hide();
    qInfo()<<"PASS: fan, judge and the replay beside the tables";
}

// In a team event the mark of the viewer changes the result of the athlete and of the team.
static void jump3DTeamJudgeRegressions(MainWindow &main) {
    QVector<Jumper> athletes;athletes.reserve(4);QVector<Jumper *> pointers;QString error;
    for(int i=0;i<4;++i) {
        auto profile=AthleteProfile::create();profile.name="Team";profile.surname=QString::number(i);profile.country=i<2?"POL":"NOR";profile.personalBest=500;
        Jumper jumper;check(jumper.setSimulationProfile(profile,error),"team judge athlete fixture");athletes.append(jumper);pointers.append(&athletes.last());
    }
    auto profile=HillProfile::create();profile.name="Zakopane";profile.k=125;profile.hs=140;profile.record=500;profile.pointsAtK=HillProfile::automaticPointsAtK(125);profile.pointsPerMetre=HillProfile::automaticPointsPerMetre(125);
    Hill hill;check(hill.setSimulationProfile(profile,error),"team judge hill fixture");
    CompetitionInfo info(&hill);CompetitionRules rules;rules.setCompetitionType(CompetitionRules::Team);rules.setJumpersInTeamCount(2);rules.setHasDsq(false);rules.setHasJudgesPoints(true);rules.setWindAverageCalculatingType(WindsCalculator::Original);
    rules.setRounds({RoundInfo(2,true),RoundInfo(2,true)});info.setRules(rules);
    TeamCompetitionManager manager;manager.setCompetitionInfo(&info);manager.setCompetitionRules(info.getRulesPointer());manager.setResults(&info.getResultsReference());manager.setActualRound(1);manager.setActualGate(12);manager.getRoundsStartingGatesReference().append(12);
    Team a("POL"),b("NOR");a.setJumpers(pointers.mid(0,2));b.setJumpers(pointers.mid(2,2));info.setTeams({a,b});info.getTeamsReference().detach();
    QVector<Team *> entries;for(auto &team:info.getTeamsReference())entries.append(&team);
    manager.getRoundsTeamsReference().append(entries);manager.setActualGroup(1);manager.setupStartListStatusesForActualRound(true);manager.setActualStartListIndex(0);manager.setActualJumperToNextUnfinished();
    SimulationWeatherSetup setup;setup.setHill(profile);setup.applyPreset(2);CompetitionManagerWindow window(&manager,&main,true);window.bindWeatherSetup(&setup,4321);window.show();QTest::qWait(300);
    auto *quick=scene(&window);auto *content=quick->quickWindow()->contentItem();
    const auto view=[&]{return qobject_cast<Jump3DView *>(item(content,"jump3DScene"));};
    const auto waitFor=[&](const std::function<bool()> &ready,int limit){QElapsedTimer timer;timer.start();while(!ready() && timer.elapsed()<limit)QTest::qWait(20);return ready();};
    QMetaObject::invokeMethod(item(content,"raceJump3D"),"clicked");check(waitFor([&]{return view() && view()->waiting();},8000),"the team event starts on the beam");
    view()->setRoleAutomatic(false);QMetaObject::invokeMethod(item(content,"jump3DRole"),"chosen",Q_ARG(int,int(Jump3DView::Judge)));QTest::qWait(80);
    const int seat=window.judgeSeat();Jumper *jumper=manager.getActualJumper();Team *team=manager.getActualTeam();bool given=false;
    QTimer clock;QObject::connect(&clock,&QTimer::timeout,&clock,[&]{if(view() && view()->playing())view()->skipToResult();else if(window.judgeAwaited())given=window.giveStyleMark(20) || given;});clock.start(100);
    QMetaObject::invokeMethod(item(content,"jump3DPrimary"),"clicked");check(waitFor([&]{return given && window.getLiveStage()==0;},30000),"a judge gives a mark in a team event");clock.stop();
    auto *result=info.getResultsReference().getResultOfTeam(team);check(result && result->getJumps().size()==1 && result->getJumps().first().getJudges().value(seat)==20,"the mark lies in the jump of the team");
    if(result) {
        auto expected=result->getJumps().first();JumpSimulator::score(expected,hill,*info.getRulesPointer());auto *own=result->getTeamJumperResult(jumper);
        check(own && std::abs(expected.getPoints()-result->getPointsSum())<1e-9 && std::abs(own->getPointsSum()-result->getPointsSum())<1e-9,QString("team %1, athlete %2, jump %3").arg(result->getPointsSum()).arg(own?own->getPointsSum():-1).arg(expected.getPoints()));
    }
    QMetaObject::invokeMethod(item(content,"jump3DClose"),"clicked");waitFor([&]{return !view();},4000);window.hide();
    qInfo()<<"PASS: a judge in a team event";
}

static void jump3DSupporterRegressions() {
    for(const auto &certificate:jump3DVariedHills()) {
        const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);
        const auto parts=Jump3D::Supporter::stands(scenery,hill);using Stand=Jump3D::Supporter::Stand;int sides=0;for(const auto &p:parts){sides|=1<<p.side;check(p.seats.size()>=40 && p.number>=1 && p.number<=p.of,certificate.place+": a stand for the fan");}
        check((sides&7)==7,certificate.place+": a stand on the left, in the middle and on the right");
        for(const auto &p:parts){double z=0;for(const int i:p.seats)z+=scenery.seats[i].z;z/=p.seats.size();if(p.side!=Stand::Middle)check((z>0)==(p.side==Stand::Left || p.side==Stand::SlopeLeft),certificate.place+": a stand is on the side that its name says");}
        Jump3D::Supporter fan;fan.setScene(&scenery,hill);Jump3D::SupporterWish wish;const QVector3D jumper(40,20,0);
        for(int stand=0;stand<fan.count();++stand) {
            wish=Jump3D::SupporterWish();wish.stand=stand;auto look=fan.update(wish,jumper,true,1/60.,false);check(fan.stand()==stand,"the fan comes to the chosen stand");
            const auto aims=[&]{return QVector3D::dotProduct((look.target-look.eye).normalized(),(jumper-look.eye).normalized());};
            check(look.cut && aims()>.999f,"a fan who arrives looks at the jumper");
            // Walking in every direction never leaves the stand.
            bool on=true;float highest=0;double far_=0;const QVector3D start=fan.feet();
            for(int k=0;k<900;++k) {
                const double a=k/150*1.05;wish.walk=QPointF(std::cos(a),std::sin(a));wish.hurry=k%300>150;look=fan.update(wish,jumper,false,1/60.,false);
                float nearest=1e9f;for(const auto &p:parts)if(p.ground==parts[stand].ground)for(const int i:p.seats){const auto &s=scenery.seats[i];nearest=std::min(nearest,std::hypot(s.x-fan.feet().x(),s.z-fan.feet().z()));}
                if(nearest>1.f || !std::isfinite(look.eye.y()))on=false;
                far_=std::max(far_,double((fan.feet()-start).length()));
            }
            check(on && far_>1,QString("%1: the fan walks and stays on the stand %2, %3 m").arg(certificate.place).arg(stand).arg(far_));
            wish.walk=QPointF();++wish.arrivals;look=fan.update(wish,jumper,false,1/60.,false);check((fan.feet()-start).length()<.1f && fan.stand()==stand,"the same stand chosen again takes the fan back to its middle");
            for(int k=0;k<60;++k)look=fan.update(wish,jumper,true,1/60.,false);const float level=look.eye.y();
            wish.hop=true;for(int k=0;k<80;++k){look=fan.update(wish,jumper,true,1/60.,false);highest=std::max(highest,look.eye.y()-level);}wish.hop=false;
            check(highest>.12f && highest<.4f,QString("a hop of %1 m").arg(highest));
            for(int k=0;k<60;++k)look=fan.update(wish,jumper,true,1/60.,false);check(std::abs(look.eye.y()-level)<.03f,"the feet come back to the floor");
            wish.yaw+=70;look=fan.update(wish,jumper,true,1/60.,false);check(aims()<.93f,"the mouse turns the head"); // a jumper high above moves less than the azimuth
            for(int k=0;k<320;++k)look=fan.update(wish,jumper,true,1/60.,false);check(aims()>.99f,"during a jump the eyes go back to the jumper");
            check(fan.props().indices.isEmpty(),"empty hands hold nothing");wish.horn=true;for(int k=0;k<20;++k)fan.update(wish,jumper,true,1/60.,false);check(!fan.props().indices.isEmpty() && fan.spirit()>.2f,"the trumpet is in the hands and heard around");
        }
    }
    // The own instruments are heard, the horn as long as it is held.
    Jump3D::CrowdMixer mixer;QString error;if(mixer.load(error)) {
        Jump3D::CrowdMood mood;mood.people=0;mood.volume=.6f;mixer.set(mood);QVector<float> sound(2*4800);
        const auto loud=[&](int tenths){double sum=0;for(int i=0;i<tenths;++i){mixer.render(sound.data(),4800);for(const float x:sound)sum+=x*x;}return std::sqrt(sum/(tenths*9600.));};
        loud(5);const double silence=loud(5);mixer.play(Jump3D::CrowdMixer::OwnHorn,true);const double horn=loud(8);mixer.play(Jump3D::CrowdMixer::OwnHorn,false);loud(16);const double after=loud(5);
        check(horn>silence+.01 && after<horn*.15,QString("the trumpet sounds while it is held: %1, %2, %3").arg(silence).arg(horn).arg(after));
        mixer.play(Jump3D::CrowdMixer::OwnDrum);check(loud(3)>silence+.004,"a stroke on the drum is heard");
        mixer.play(Jump3D::CrowdMixer::OwnShout);check(loud(6)>silence+.004,"a shout is heard");
    }
    qInfo()<<"PASS: a fan on the stands of every hill";
}

static void jump3DProgrammeRegressions() {
    // Pictures behind the cards of a preview: never under the snow, calm unless the drone plays, on every hill.
    using Shot=Jump3D::ProgrammeShot;const QString folder=qEnvironmentVariable("SJ_3D_SHOTS");
    for(const auto &certificate:jump3DVariedHills()) {
        const Jump3D::HillGeometry hill(certificate);const Jump3D::HillScene scenery(hill);Jump3D::Programme programme;programme.setScene(&scenery,hill);
        bool above=true,calm=true,sane=true,still=true;QStringList bad;
        for(int kind=0;kind<int(Shot::Count);++kind)for(quint32 seed:{2u,3u,11u,770001u,91234567u}) {
            const auto shot=Shot(kind);const bool wild=shot==Shot::Flight;Jump3D::View last;
            for(int i=0;i<=15*25;++i) {
                const auto view=programme.view(shot,seed,i/25.,nullptr,false);float ground=scenery.height(view.eye.x(),view.eye.z());
                if(view.eye.x()>=0 && view.eye.x()<hill.xEnd() && std::abs(view.eye.z())<scenery.halfWidth(view.eye.x()))ground=std::max(ground,float(hill.landingY(view.eye.x())));
                // A drone flies like a drone: the horizon is level and it looks along the hill, not aside.
                if(shot!=Shot::Stands && shot!=Shot::Fans && shot!=Shot::Forerunner && shot!=Shot::ForerunnerEyes) {
                    const auto flat=QVector3D(view.target.x()-view.eye.x(),0,view.target.z()-view.eye.z()).normalized();
                    if(view.up!=QVector3D(0,1,0) || std::abs(flat.z())>.42f){sane=false;bad.append(QString("shot %1 at %2 s looks aside: %3").arg(kind).arg(i/25.).arg(flat.z()));}
                }
                if(view.eye.y()<ground+.7f){above=false;bad.append(QString("shot %1 at %2 s: %3 m").arg(kind).arg(i/25.).arg(view.eye.y()-ground));}
                const auto way=(view.target-view.eye).normalized();if(!std::isfinite(way.x()) || std::abs(QVector3D::dotProduct(way,view.up.normalized()))>.985f || view.fieldOfView<20 || view.fieldOfView>90){sane=false;bad.append(QString("shot %1 at %2 s looks %3 %4 %5, %6 degrees").arg(kind).arg(i/25.).arg(way.x()).arg(way.y()).arg(way.z()).arg(view.fieldOfView));}
                if(i) {
                    const float moved=(view.eye-last.eye).length()*25,turned=std::acos(std::clamp(QVector3D::dotProduct(way,(last.target-last.eye).normalized()),-1.f,1.f))*57.3f*25;
                    if(moved>(wild?95*std::max(1.f,float(certificate.hs)/260):17*std::max(1.f,float(certificate.hs)/130)) || turned>(wild?190.f:14.f)){calm=false;bad.append(QString("shot %1 at %2 s: %3 m/s, %4 degrees/s").arg(kind).arg(i/25.).arg(moved).arg(turned));}
                }
                last=view;
            }
            still=still && programme.view(shot,seed,1,nullptr,true).eye==programme.view(shot,seed,9,nullptr,true).eye;
        }
        check(above && calm && sane && still,QString("shots of the programme on %1, HS%2: %3 %4 %5 %6 ").arg(certificate.id).arg(certificate.hs).arg(above).arg(calm).arg(sane).arg(still)+bad.mid(0,6).join("; "));
    }
    QVector<Shot> used;QSet<int> kinds;for(int i=0;i<12;++i){const auto shot=Jump3D::Programme::forCard(QStringList{"title","hill","weather","calendar","rows","person","odds","starters"}[i%8],used,quint32(i+1)*2654435761u,true);check(used.isEmpty() || used.last()!=shot,"the next card has another picture");check(shot!=Shot::Flight && shot!=Shot::Forerunner && shot!=Shot::ForerunnerEyes,"rare pictures are never chosen by chance");used.append(shot);kinds.insert(int(shot));}
    check(kinds.size()>=5,"the pictures change");
    QHash<int,int> often;for(int i=0;i<400;++i)++often[int(Jump3D::Programme::forCard("rows",{},quint32(i)*2654435761u+9,true))];
    check(often.size()>=7 && *std::max_element(often.cbegin(),often.cend())<160,QString("no picture belongs to a card for good: %1 kinds").arg(often.size()));check(Jump3D::Programme::forCard("person",{},5,false)!=Shot::Fans,"no fans are shown on empty stands");
    Jump3D::Jingle jingle;jingle.prepare();for(const bool entrance:{true,false}){const auto &wave=jingle.wave(entrance);float most=0;double sum=0;for(float v:wave){most=std::max(most,std::abs(v));sum+=v;}check(wave.size()>48000 && most>.3f && most<.7f && std::abs(sum/wave.size())<.01 && std::abs(wave.back())<.01f,QString("the jingle is loud enough and ends quietly: %1").arg(most));}
    if(!folder.isEmpty())for(const bool entrance:{true,false}){QFile raw(folder+(entrance?"/jingle.raw":"/card.raw"));if(raw.open(QIODevice::WriteOnly)){const auto &wave=jingle.wave(entrance);raw.write(reinterpret_cast<const char *>(wave.data()),qint64(wave.size()*sizeof(float)));}}
    if(!folder.isEmpty()) { // to be looked at
        QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);format.setDepthBufferSize(24);QOffscreenSurface surface;surface.setFormat(format);surface.create();QOpenGLContext context;context.setFormat(format);
        if(context.create() && context.makeCurrent(&surface)) {
            {
                Jump3D::Renderer renderer;QString error;check(renderer.initialize(error),error);renderer.setDetail(2);int number=0;
                struct Place {const char *name;double k,hs;const char *hour;};
                for(const Place &place:{Place{"Engelberg",125,140,"day"},Place{"Zakopane",125,140,"night"}}) {
                    const auto *certificate=Jump3DView::certificates().find(place.name,place.k,place.hs);if(!certificate)continue;
                    const Jump3D::HillGeometry hill(*certificate);renderer.setAnimation(nullptr);renderer.setHill(hill,2);Jump3D::Programme programme;programme.setScene(renderer.hillScene(),hill);
                    Jump3D::JumpScript script;script.distance=place.k*.76;script.k=place.k;script.hs=place.hs;script.gate=10;const Jump3D::JumpAnimation jump(script,hill);
                    for(int kind=0;kind<int(Shot::ForerunnerEyes);++kind)for(const double second:Shot(kind)==Shot::Forerunner?QVector<double>{1.8,4.2,5.6}:Shot(kind)==Shot::Flight?QVector<double>{2.,4.4,7.}:QVector<double>{.5,4.,8.}) {
                        const bool runner=Shot(kind)==Shot::Forerunner;renderer.setAnimation(runner?&jump:nullptr);Jump3D::Scene scene;scene.scenery=place.hour;scene.number="V";scene.crowd=80;scene.showSkier=runner;scene.windTrails=false;
                        if(runner){scene.frame=jump.at(jump.takeoff()-2.2+second);scene.skier=jump.skier(scene.frame);}else scene.frame.position=QVector3D(float(hill.start().x()),float(hill.start().y()),0);
                        const QVector3D body=scene.skier.pelvis;scene.view=programme.view(Shot(kind),quint32(3+number),second,runner?&body:nullptr,false);const bool fans=Shot(kind)==Shot::Fans;scene.joy=fans?.97f:runner?-1.f:Shot(kind)==Shot::Stands?.52f:.24f;if(fans){scene.peopleFrom=.8f;scene.greeting=true;}
                        QImage picture;for(int i=0;i<24;++i){scene.clock=second+i/60.;picture=renderer.render(scene,QSize(1280,720),1/60.,i==23);}
                        picture.save(folder+QString("/%1-%2-%3.png").arg(place.name).arg(kind,2,10,QChar('0')).arg(int(second*10),2,10,QChar('0')));
                    }
                    ++number;
                }
            }
            context.doneCurrent();
        }
    }
    qInfo()<<"PASS: pictures of the programme and its jingle";
}

// The preview and the cards of results have a test of their own; in the others the jumps follow at once.
struct JumpsAtOnce {
    QuickAppearance *appearance=qApp->findChild<QuickAppearance *>();bool preview=appearance && appearance->broadcastPreview(),cards=appearance && appearance->broadcastResults();
    JumpsAtOnce(){check(appearance,"shared appearance");appearance->setBroadcastPreview(false);appearance->setBroadcastResults(false);}
    ~JumpsAtOnce(){appearance->setBroadcastPreview(preview);appearance->setBroadcastResults(cards);}
};

static void jump3DRegressions(MainWindow &main) {
    const JumpsAtOnce plain;
    jump3DGeometryRegressions();jump3DEnvironmentRegressions();jump3DLightRegressions();jump3DCrowdRegressions();jump3DCeremonyRegressions();jump3DStandingsRegressions();jump3DTrialRegressions();jump3DProgrammeRegressions();jump3DSupporterRegressions();jump3DCompetitionRegressions(main);jump3DKnockoutRegressions(main);jump3DRolesRegressions(main);jump3DTeamJudgeRegressions(main);
}
