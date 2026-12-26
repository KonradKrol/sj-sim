#include "Jump3DView.h"
#include "../../global/UserDataPaths.h"
#include "Jump3DScript.h"
#include "Jump3DSound.h"
#include "../../jump3d/Ceremony.h"
#include "../../jump3d/Surroundings.h"
#include <QCursor>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QDir>
#include <QDateTime>
#include <QStandardPaths>
#include <QFileInfo>
#include <QOpenGLContext>
#include <QQuickRenderControl>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSGSimpleTextureNode>
#include <QScreen>
#if QT_VERSION >= QT_VERSION_CHECK(6,0,0)
#include <QSGTexture>
#endif
#include <QGuiApplication>
#include <QRandomGenerator>
#include <QSettings>
#include <QCoreApplication>
#include <algorithm>
#include <atomic>
#include <cmath>
#include "../../global/CountryCodes.h"
#include "../../global/CountryFlagsManager.h"
#include "../../global/UserDataPaths.h"
#include "../../global/AppPaths.h"
#include <QJsonArray>
#include <QJsonDocument>

namespace {
double clockExact() {static QElapsedTimer clock=[]{QElapsedTimer t;t.start();return t;}();return clock.nsecsElapsed()/1e6;}
qint64 clockMilliseconds() {return qint64(clockExact());}
// How long the idle jumper waits at the beam before a jump begins to play.
constexpr double leadIn=.4;
// Limits of a camera changed by the viewer.
constexpr double lowestView=-20,highestView=85;
bool same(const Jump3D::CameraControl &a,const Jump3D::CameraControl &b)
{
    return std::abs(a.zoom-b.zoom)<=.01 && a.mirrored==b.mirrored && std::abs(a.azimuth-b.azimuth)<=.5 && std::abs(a.elevation-b.elevation)<=.5 && std::abs(a.along-b.along)<=.003 && std::abs(a.rise-b.rise)<=.05 && std::abs(a.aside-b.aside)<=.05
        && std::abs(a.turn-b.turn)<=.01 && std::abs(a.tilt-b.tilt)<=.01 && std::abs(a.right-b.right)<=.02 && std::abs(a.up-b.up)<=.02 && std::abs(a.around-b.around)<=.5 && std::abs(a.over-b.over)<=.5;
}
// Forerunners wear plain suits: grey, with a red helmet that is seen from far away.
Jump3D::Outfit forerunnerOutfit()
{
    static const Jump3D::Outfit plain=[]{QVariantMap colours;const auto keys=Jump3D::Outfit::keys();for(const auto &key:keys)colours[key]=key=="helmet" || key=="gloves"?"#c8201e":key=="skis"?"#d8d8dc":key=="legs" || key=="legsBack"?"#33383f":key=="sleeves" || key=="sleevesBack"?"#8d949c":"#202327";return Jump3D::Outfit::from(colours);}();
    return plain;
}
double boundedZoom(double zoom) {return std::isfinite(zoom) && zoom>0?std::clamp(zoom,.3,3.):1;}
}

// Owns the OpenGL context and draws whenever the previous picture has been taken by Qt Quick.
class Jump3DThread final : public QThread {
public:
    // The context may share its pictures with the one that draws the window; then nothing is copied.
    Jump3DThread(Jump3DView *view,QOffscreenSurface *surface,std::unique_ptr<QOpenGLContext> context,bool shared):m_view(view),m_surface(surface),m_context(std::move(context)),m_shared(shared) {m_context->moveToThread(this);}
    void set(const Jump3DPlayback &playback) {QMutexLocker lock(&m_mutex);m_playback=playback;m_changed=true;m_wake.wakeAll();}
    Jump3D::Picture take()
    {
        QMutexLocker lock(&m_mutex);Jump3D::Picture picture;std::swap(picture,m_picture);m_taken=true;
        if(picture.slot>=0)m_shown=picture.slot;
        m_wake.wakeAll();return picture;
    }
    void finish() {{QMutexLocker lock(&m_mutex);m_stop=true;m_wake.wakeAll();}wait();}
private:
    void fail(const QString &error)
    {
        QMetaObject::invokeMethod(m_view,[view=m_view,error]{view->m_error=error;emit view->stateChanged();},Qt::QueuedConnection);
    }
    void run() override
    {
        auto &context=*m_context;
        if(!context.makeCurrent(m_surface)){fail("OpenGL");m_context.reset();return;}
        {
            Jump3D::Renderer renderer;QString error;
            if(!renderer.initialize(error)) {qWarning().noquote()<<"3D preview:"<<error;fail("OpenGL");context.doneCurrent();m_context.reset();return;}
            loop(renderer);
        }
        context.doneCurrent();m_context.reset();
    }
    void loop(Jump3D::Renderer &renderer)
    {
        Jump3D::Outfit recordedOutfit;
        Jump3D::CameraDirector director;std::shared_ptr<const Jump3D::HillGeometry> hill;std::shared_ptr<const Jump3D::JumpAnimation> animation;
        Jump3D::Supporter supporter;int standing=-1;Jump3D::Programme programme;int programmeRevision=-1;
        int flyRevision=-1;Jump3D::View lastView;QVector3D flyEye,flyVelocity;double flyYaw=0,flyPitch=0; // the free camera
        bool lastFan=false,full=false;int revision=-1,stands=0,shot=-1;qint64 previous=clockMilliseconds(),adjusted=previous;static std::atomic<float> usual[4]{{.75f},{.75f},{.75f},{.75f}};static std::atomic<float> share[4]{{1.f},{1.f},{1.f},{1.f}};int level=-1;float scale=.75f,whole=1;double previewStart=-1;float lastOpening=1,initialOpening=1;
        double steady=clockExact(),clock=0;Jump3D::Pose held;double released=-10;bool sat=false;
        for(;;) {
            Jump3DPlayback p;
            {
                QMutexLocker lock(&m_mutex);
                while(!m_stop && (!m_taken || !m_playback.hill || m_playback.size.isEmpty() ||
                    (m_playback.stylePortrait && m_playback.reducedMotion && !m_changed)))m_wake.wait(&m_mutex);
                if(m_stop)return;
                p=m_playback;m_taken=false;m_changed=false;p.cameras.steady=p.reducedMotion;
                if(p.programme.on) {
                    // The forerunner takes the place of the athlete; everything of the competition waits.
                    const auto &show=p.programme;
                    p.animation=show.forerunner;p.running=bool(p.animation);p.waiting=p.paused=p.flying=false;p.from=show.from;p.started=show.started;p.revision=-2-show.revision;
                    p.plan.reset();p.meeting.reset();p.celebration.reset();p.role=Jump3DView::Viewer;p.toBeat=p.toAdvance=-1;p.windTrails=false;p.outfit=forerunnerOutfit();p.number="V";
                    if(show.shot==Jump3D::ProgrammeShot::ForerunnerEyes){p.cameras=Jump3D::CameraChoice();p.cameras.flight=Jump3D::CameraKind::FirstPerson;p.cameras.inrun=Jump3D::InrunCamera::Same;p.cameras.steady=p.reducedMotion;}
                }
                if(p.role==Jump3DView::Judge && p.judgeCamera!=Jump3DView::JudgeTelevision) {
                    p.cameras.whole=Jump3D::WholeCamera::Judge;p.cameras.wholeControl=p.judgeControl;p.cameras.judging=p.judgeCamera!=Jump3DView::JudgeInside;
                    p.cameras.booth=p.judgeCamera==Jump3DView::JudgeHighest?-2:p.judgeCamera==Jump3DView::JudgeLowest?2:p.booth-2;
                }
            }
            if(const int wanted=Jump3D::turnout(p.crowd).stands;p.hill!=hill || wanted!=stands){renderer.setCelebration(nullptr);hill=p.hill;stands=wanted;renderer.setHill(*hill,stands);director.setScene(renderer.hillScene(),*hill);programme.setScene(renderer.hillScene(),*hill);supporter.setScene(renderer.hillScene(),*hill);standing=-1;revision=-1;previous=clockMilliseconds();}
            if(p.animation!=animation || p.revision!=revision) {
                animation=p.animation;revision=p.revision;renderer.setAnimation(animation.get());director.restart();shot=-1;
                if(animation && !animation->script().outfit.isEmpty())recordedOutfit=Jump3D::Outfit::from(animation->script().outfit);
                renderer.setCelebration(p.celebration.get());
            }
            // As fast as the screen, slower while another program is being used.
            const double interval=1000./std::clamp(p.refreshRate,30.,240.);
            const qint64 pace=p.away?50:std::max<qint64>(1,qint64(interval)-2);
            if(const qint64 spent=clockMilliseconds()-previous;spent<pace)QThread::msleep(quint32(pace-spent));
            const qint64 moment=clockMilliseconds();previous=moment;
            // The motion advances by whole refreshes of the screen: a picture that took a little
            // longer to draw does not make the jumper jerk.
            const double before=steady,exact=clockExact();
            steady+=interval*std::max(1.,std::round((exact-steady)/interval));
            if(std::abs(steady-exact)>2.5*interval || p.away)steady=exact;
            const double seconds=std::clamp((steady-before)/1000.,0.,.1);
            Jump3D::Scene scene;scene.scenery=p.scenery;scene.environment=p.environment;scene.windTrails=p.windTrails && p.running && !p.waiting;scene.reducedMotion=p.reducedMotion;
            scene.broadcastLens=p.role==Jump3DView::Viewer || (p.role==Jump3DView::Judge && p.judgeCamera==Jump3DView::JudgeTelevision);
            scene.crowd=p.crowd;scene.audience=p.audience;scene.favourite=p.favourite;scene.number=p.number;scene.outfit=animation && !animation->script().outfit.isEmpty()?recordedOutfit:p.outfit;scene.toBeat=p.toBeat;scene.toAdvance=p.toAdvance;
            const double time=p.second(steady);
            // A replay in slow motion slows down everything in the picture, the operator too.
            const double wall=p.position(steady),rate=p.plan && p.running && !p.paused?double(p.plan->rate(wall)):1,played=seconds*rate;
            if(!p.paused)clock+=played;
            scene.clock=clock;scene.sky=p.paused?-1:steady/1000;
            if(animation && p.waiting){scene.frame=animation->waiting(p.reducedMotion?0:time);held=scene.frame.pose;sat=true;}
            else if(animation) {
                scene.frame=animation->at(p.running?std::max(0.,time):0);
                // Out of the last movement on the beam straight into the jump.
                if(sat){released=steady;sat=false;}
                if(const double f=(steady-released)/600;f<1)scene.frame.pose=Jump3D::mix(held,scene.frame.pose,float(f*f*(3-2*f)));
            }
            else scene.frame.position=QVector3D(float(hill->start().x()),float(hill->start().y()),0);
            const bool meeting=p.meeting && animation && p.running && !p.waiting && p.meeting->canGreet();
            scene.showSkier=bool(animation) || p.stylePortrait;
            if(meeting)scene.frame=p.meeting->second(scene.frame);
            scene.skier=animation?animation->skier(scene.frame):Jump3D::solvePose(scene.frame.pose,scene.frame.position);
            if(p.meeting && animation && p.running) {
                const double at=p.waiting?-std::max(0.,time):std::max(0.,time);
                scene.partner.shown=true;scene.partner.number=p.partnerNumber;
                scene.partner.outfit=Jump3D::Outfit::from(p.meeting->firstOutfit());
                scene.partner.skier=p.meeting->first(at,scene.skier.head);
                if(meeting)p.meeting->touch(scene.partner.skier,scene.skier,at);
            }
            const double aspect=double(p.size.width())/p.size.height();
            const int shotNow=p.plan && animation && p.running && !p.waiting?p.plan->shotAt(wall):-1;
            if(shotNow>=0){scene.view=director.replay(p.plan->shot(shotNow),shotNow!=shot && p.plan->shot(shotNow).cut,*animation,scene.frame,scene.skier,aspect,p.paused?0:played,p.reducedMotion);shot=shotNow;}
            else{shot=-1;scene.view=p.waiting && animation?director.portrait(p.cameras,*animation,scene.frame,scene.skier,aspect,seconds,p.reducedMotion?0:time):p.running && animation?director.update(p.cameras,*animation,scene.frame,scene.skier,aspect,seconds):director.overview(p.reducedMotion?0:steady/1000.,p.cameras.flightControl);}
            if(p.programme.on && !p.stylePortrait) {
                const auto &show=p.programme;const bool cut=show.revision!=programmeRevision;programmeRevision=show.revision;
                const bool eyes=show.shot==Jump3D::ProgrammeShot::ForerunnerEyes && animation && time<animation->standstill();
                if(!eyes) {
                    const QVector3D body=scene.skier.pelvis;const auto shot=show.shot==Jump3D::ProgrammeShot::ForerunnerEyes?Jump3D::ProgrammeShot::Approach:show.shot;
                    scene.view=programme.view(shot,show.seed,(steady-double(show.started))/1000,animation?&body:nullptr,p.reducedMotion);
                    const bool fans=shot==Jump3D::ProgrammeShot::Fans && programme.crowded();scene.joy=fans?.97f:animation?-1.f:shot==Jump3D::ProgrammeShot::Stands?.52f:.24f;
                    if(fans){scene.peopleFrom=.8f;scene.greeting=true;}
                }
                scene.view.cut=scene.view.cut || cut;
            } else programmeRevision=-1;
            if(p.stylePortrait) {
                scene.stylePortrait=true;
                const auto &style=p.portraitStyle;
                auto pose=Jump3D::flightPose(style);
                const double at=p.reducedMotion?0:steady/1000.;
                const double motion=p.reducedMotion?0:.65+1.6*style.wobble;
                const float side=float(style.asymmetry*(.66+.22*std::sin(at*1.15)+.12*std::sin(at*2.08)));
                float opened=1.f;
                if(!p.reducedMotion && p.portraitEntryStart>=0){
                    const double elapsed=std::max(0.,(steady-p.portraitEntryStart)*.001);
                    if(previewStart!=p.portraitEntryStart){
                        previewStart=p.portraitEntryStart;
                        initialOpening=lastOpening;
                    }
                    // Return from the visible pose, even while dragging across several levels.
                    const float back=float(std::min(1.,elapsed/.26));
                    const float t=float(std::clamp(style.entryTime(elapsed-.26)/.78,0.,1.));
                    opened=initialOpening*(1-back*back*(3-2*back))+t*t*(3-2*t);
                    pose.lean+=15*(1-opened);
                    pose.torso+=20*(1-opened);
                    pose.vHalf*=.25f+.75f*opened;
                }
                lastOpening=opened;
                style.openSkis(pose,opened*float(1+.10*std::sin(at*1.35)));
                Jump3D::bendFlightPose(pose,side);
                pose.bodyRoll=float(2.5*side+2.25*motion*std::sin(at*1.35));
                pose.heading=float(1.7*side+motion*.65*std::sin(at*.9));
                pose.lean+=float(motion*1.2*std::sin(at*1.73+.8));
                pose.torso+=float(motion*1.5*std::sin(at*1.32));
                pose.skiPitch=float(4*(style.flightHeight-.5)+motion*1.25*std::sin(at*1.8));
                pose.skiLeft+=float(motion*1.65*std::sin(at*2.12));
                pose.skiRight+=float(motion*1.65*std::sin(at*1.83+.8));
                if(!p.reducedMotion)pose.armSwing+=opened*style.armMotion(at,0,0);
                pose.armLeft=float(motion*4*std::sin(at*1.9));
                pose.armRight=float(motion*4*std::sin(at*1.7+.7));
                const QVector3D feet(32.f,58.f+float(2*(style.flightHeight-.5)),0);
                scene.frame.position=feet;scene.frame.phase=Jump3D::Phase::Flight;
                scene.skier=Jump3D::solvePose(pose,feet,float(style.bodyHeight/Jump3D::FlightStyle::usualHeight));
                const double azimuth=p.portraitAzimuth*.01745329252,elevation=p.portraitElevation*.01745329252;
                const double distance=std::max(3.55,4.66/aspect)/p.portraitZoom;
                scene.view.target=feet+QVector3D(.30f,.24f,0);
                scene.view.eye=scene.view.target+QVector3D(float(distance*std::cos(elevation)*std::cos(azimuth)),
                    float(distance*std::sin(elevation)),float(distance*std::cos(elevation)*std::sin(azimuth)));
                scene.view.fieldOfView=39;
            }
            if(meeting && !scene.view.firstPerson && time>p.meeting->arrives()-1.5) {
                // The operator turns a little so that both athletes of the pair are seen.
                const double f=std::clamp((time-(p.meeting->arrives()-1.5))/1.5,0.,1.);const QVector3D both=(scene.partner.skier.pelvis+scene.skier.pelvis)*.5f;
                scene.view.target+=(both-scene.view.target)*float(.6*f*f*(3-2*f));
            }
            if(const auto *ceremony=p.celebration?renderer.ceremony():nullptr) {
                scene.ceremony=std::max(0.,time);scene.windTrails=false;scene.toBeat=scene.toAdvance=-1;
                scene.frame=Jump3D::Frame();scene.frame.phase=Jump3D::Phase::Finished;scene.frame.position=ceremony->centre();
                scene.skier=ceremony->skier(ceremony->figures().first(),scene.ceremony,p.reducedMotion);
                const auto shot=ceremony->view(scene.ceremony,aspect,p.reducedMotion);
                scene.view=Jump3D::View();scene.view.eye=shot.eye;scene.view.target=shot.target;scene.view.fieldOfView=shot.fieldOfView;
            }
            if(p.role==Jump3DView::Fan && shotNow<0 && !p.celebration && !p.stylePortrait) {
                // With the eyes of a fan; a replay is watched on the big screen, with its own cameras.
                const bool jumping=animation && p.running && !p.waiting && (scene.frame.phase==Jump3D::Phase::Inrun || scene.frame.phase==Jump3D::Phase::Flight || scene.frame.phase==Jump3D::Phase::Landed);
                auto wish=p.fan;wish.zoom=p.roleZoom;wish.walk=QPointF(p.flyMove.x(),p.flyMove.z());wish.hurry=p.flyFast;
                const QVector3D seen=animation?scene.skier.pelvis*.6f+scene.skier.head*.4f:QVector3D(0,float(hill->landingY(0)),0);
                const bool wasFan=lastFan;lastFan=true;scene.view=supporter.update(wish,seen,jumping,p.paused?0:seconds,p.reducedMotion);scene.view.cut=scene.view.cut || !wasFan;
                scene.held=&supporter.props();scene.heldBefore=supporter.carried();scene.peopleFrom=.80f;scene.fanSpirit=supporter.spirit();
                if(supporter.stand()!=standing) {
                    standing=supporter.stand();QVariantList list;for(const auto &s:supporter.all())list.append(QVariantMap{{"side",s.side},{"number",s.number},{"of",s.of}});
                    QMetaObject::invokeMethod(m_view,[view=m_view,list,standing]{view->fanArrived(list,standing);},Qt::QueuedConnection);
                }
            } else lastFan=false;
            if(p.flying && !p.stylePortrait) {
                // The free camera starts where the picture was and then goes its own way, also during a pause.
                if(p.flyRevision!=flyRevision) {
                    flyRevision=p.flyRevision;flyEye=lastView.eye;flyVelocity=QVector3D();const QVector3D d=(lastView.target-lastView.eye).normalized();
                    flyYaw=std::atan2(double(d.z()),double(d.x()))*57.2957795;flyPitch=std::asin(std::clamp(double(d.y()),-1.,1.))*57.2957795;
                }
                flyYaw+=p.flyTurn.x()*75*seconds;flyPitch=std::clamp(flyPitch+p.flyTurn.y()*55*seconds,-85-p.flyPitch,85-p.flyPitch);
                const double yaw=(flyYaw+p.flyYaw)/57.2957795,pitch=std::clamp(flyPitch+p.flyPitch,-85.,85.)/57.2957795;
                const QVector3D ahead(float(std::cos(pitch)*std::cos(yaw)),float(std::sin(pitch)),float(std::cos(pitch)*std::sin(yaw)));
                const QVector3D level(float(std::cos(yaw)),0,float(std::sin(yaw))),right(float(-std::sin(yaw)),0,float(std::cos(yaw)));
                // As in games: ahead is where the camera looks, aside stays level, up is up. It sets off and stops
                // smoothly, in about a tenth of a second.
                Q_UNUSED(level);
                QVector3D wish=right*p.flyMove.x()+QVector3D(0,1,0)*p.flyMove.y()+ahead*p.flyMove.z();
                if(wish.lengthSquared()>1)wish.normalize();
                wish*=float(p.flyFast?36:11);
                flyVelocity+=(wish-flyVelocity)*float(1-std::exp(-seconds/.11));
                flyEye+=flyVelocity*float(seconds);
                // Never under the snow or the inrun.
                float ground=renderer.hillScene()?renderer.hillScene()->height(flyEye.x(),flyEye.z()):-1000;
                if(flyEye.x()>=0 && flyEye.x()<hill->xEnd())ground=std::max(ground,float(hill->landingY(flyEye.x())));
                if(flyEye.x()<0 && flyEye.x()>hill->start().x() && std::abs(flyEye.z())<3)ground=std::max(ground,float(hill->inrun(hill->inrunLeftAt(flyEye.x())).y()));
                flyEye.setY(std::clamp(flyEye.y(),ground+.35f,ground+400.f));
                scene.view=Jump3D::View();scene.view.eye=flyEye;scene.view.target=flyEye+ahead;scene.view.fieldOfView=float(p.flyFieldOfView);
            } else lastView=scene.view;
            const Jump3D::Ear ear=director.ear(scene.view,scene.skier,p.paused?0:seconds);
            // Every level keeps the picture fluid: a slower card sees fewer points at once and needs a few
            // more pictures to show all of them. The jumper always has every point of the picture.
            struct Level {double busy,longest;float least,most;};
            static constexpr Level levels[]{{.78,13,.50f,.9f},{.86,14,.54f,1},{.95,15,.54f,1},{1.05,16,.49f,1.68f}};
            const double pixels=double(p.size.width())*p.size.height();const Level &wish=levels[std::clamp(p.quality,0,3)];
            if(level!=p.quality || full!=p.fullResolution) {
                level=p.quality;full=p.fullResolution;adjusted=previous;
                scale=full?1.f:float(usual[std::clamp(level,0,3)]);whole=full?1.f:float(share[std::clamp(level,0,3)]);
            }
            renderer.setQuality(scale,whole*(p.quality==Jump3DView::Smooth && !full?float(std::min(1.,std::sqrt(1.5e6/pixels))):1));renderer.setDetail(p.quality==Jump3DView::Highest?2:p.quality==Jump3DView::High?1:0);renderer.setMotionBlur(p.motionBlur?.5f:0);
            int shown=-1,waiting=-1;{QMutexLocker lock(&m_mutex);shown=m_shown;waiting=m_picture.slot;}
            Jump3D::Picture picture;
            if(m_shared)picture=renderer.renderShared(scene,p.size,played,shown,waiting);else picture.image=renderer.render(scene,p.size,played);
            if(moment-adjusted>700 && renderer.gpuMilliseconds()>0) {
                // Small windows on fast cards get more points than they show, for even smoother edges.
                // At the full resolution the picture never has fewer points than the window, even if it comes later.
                const float least=full?1.f:wish.least,ceiling=std::max(least,p.quality==Jump3DView::Highest?float(std::clamp(std::sqrt(12e6/pixels),1.,double(wish.most))):wish.most);
                const double budget=std::clamp(interval*wish.busy,11.,wish.longest),load=renderer.gpuMilliseconds();float wanted=std::clamp(scale,least,ceiling);
                if(load>budget)wanted=std::max(least,wanted*float(std::pow(budget*.90/load,.8)));else if(load<budget*.70)wanted=std::min(ceiling,wanted*1.10f);
                if(std::abs(wanted-scale)>=.03f || wanted==ceiling || (full && wanted==least))scale=wanted;
                adjusted=moment;
                if(!full) {
                    // When even the fewest points are too many for a card, the whole picture gets smaller, down to three fifths.
                    if(scale<=least+.001f && load>std::max(budget,19.) && whole>.6f)whole=std::max(.6f,whole*.87f);
                    else if(whole<1 && load<budget*.68){whole=std::min(1.f,whole/.87f);if(whole>.98f)whole=1;}
                    share[std::clamp(p.quality,0,3)]=whole;usual[std::clamp(p.quality,0,3)]=scale; // the next window starts from here
                }
            }
            {
                QMutexLocker lock(&m_mutex);
                if(picture.isNull()){m_taken=true;m_changed=true;continue;}
                m_picture=picture;
            }
            QMetaObject::invokeMethod(m_view,[view=m_view,rendered=renderer.renderSize(),people=renderer.spectators(),ear]{view->frameArrived(rendered,people,ear);},Qt::QueuedConnection);
        }
    }
    Jump3DView *m_view;
    QOffscreenSurface *m_surface;
    QMutex m_mutex;
    QWaitCondition m_wake;
    Jump3DPlayback m_playback;
    std::unique_ptr<QOpenGLContext> m_context;
    Jump3D::Picture m_picture;
    int m_shown=-1; // texture that the window draws
    bool m_stop=false,m_taken=true,m_shared=false,m_changed=true;
};

const Jump3D::CertificateLibrary &Jump3DView::certificates()
{
    // Further hills: one certificate file each, without changing the program.
    static const Jump3D::CertificateLibrary library=[] {
        Jump3D::CertificateLibrary result(QDir(UserDataPaths::packs()).absoluteFilePath("HillCertificates"));
        // Trial jumps select a certificate directly, without passing a hill profile.
        QString defaults=AppPaths::resources()+QStringLiteral("/Defaults");
        if(auto *app=QCoreApplication::instance();app && !app->property("sjSimDefaultsRoot").toString().isEmpty())defaults=app->property("sjSimDefaultsRoot").toString();
        for(const auto &entry:QDir(defaults+QStringLiteral("/Packs/Hills")).entryInfoList({QStringLiteral("*.json")},QDir::Files)) {
            QFile file(entry.absoluteFilePath());
            if(!file.open(QIODevice::ReadOnly) || file.size()>(64<<20))continue;
            for(const auto &value:QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("profiles")).toArray()) {
                const auto profile=value.toObject();
                result.locate(profile.value(QStringLiteral("name")).toString(),profile.value(QStringLiteral("k")).toDouble(),profile.value(QStringLiteral("hs")).toDouble(),profile.value(QStringLiteral("location")).toObject());
            }
        }
        return result;
    }();
    return library;
}

Jump3DView::Jump3DView(QQuickItem *parent):QQuickItem(parent)
{
    setFlag(ItemHasContents);
    const QSettings settings;
    m_clockMinute=qBound(-1,settings.value("quickUi/jump3d/clockMinute",-1).toInt(),1439);
    m_playback.scenery=Jump3D::Scenery::byId(settings.value("quickUi/jump3d/scenery","night").toString()).id;
    loadCameras({});
    m_playback.quality=qBound(0,settings.value("quickUi/jump3d/quality",int(Clear)).toInt(),3);
    m_playback.fullResolution=settings.value("quickUi/jump3d/fullResolution",false).toBool();
    m_playback.motionBlur=settings.value("quickUi/jump3d/motionBlur",true).toBool();
    m_replayStyle=qBound(0,settings.value("quickUi/jump3d/replayStyle",int(ReplayClassic)).toInt(),ReplayStyleCount-1);
    m_autoReplay=settings.value("quickUi/jump3d/autoReplay",false).toBool();m_playback.judgeCamera=qBound(0,settings.value("quickUi/jump3d/judgeCamera",0).toInt(),JudgeCameraCount-1);m_roleAutomatic=settings.value("quickUi/jump3d/roleAutomatic",true).toBool();
    m_playback.fan.followJumper=settings.value("quickUi/jump3d/fanFollow",true).toBool();
    m_byDate=settings.value("quickUi/jump3d/environmentByDate",true).toBool();
    m_gale=float(qBound(0,settings.value("quickUi/jump3d/gale",0).toInt(),100))/100;m_fog=float(qBound(0,settings.value("quickUi/jump3d/fog",0).toInt(),100))/100;
    if(const auto stored=settings.value("quickUi/jump3d/environment").toStringList();stored.size()==4) {
        auto &e=m_chosenEnvironment;e.season=qBound(0,stored[0].toInt(),3);e.weather=qBound(0,stored[1].toInt(),int(Jump3D::Environment::WeatherCount)-1);e.snow=float(qBound(0,stored[2].toInt(),100)/100.);e.plastic=stored[3].toInt()==1;
    }
    applyPreparedLook();m_playback.environment=m_chosenEnvironment;m_playback.environment.gale=m_gale;m_playback.environment.fog=m_fog;
    m_playback.windTrails=settings.value("quickUi/jump3d/windTrails",true).toBool();
    m_crowdByContest=settings.value("quickUi/jump3d/crowdByContest",true).toBool();m_chosenCrowd=qBound(0,settings.value("quickUi/jump3d/crowdSize",60).toInt(),100);
    m_crowdVolume=qBound(0,settings.value("quickUi/jump3d/crowdVolume",60).toInt(),100);if(m_crowdVolume>0)m_volumeBefore=m_crowdVolume;
    m_jumperVolume=qBound(0,settings.value("quickUi/jump3d/jumperVolume",70).toInt(),100);if(m_jumperVolume>0)m_jumperBefore=m_jumperVolume;
    m_weatherVolume=qBound(0,settings.value("quickUi/jump3d/weatherVolume",60).toInt(),100);if(m_weatherVolume>0)m_weatherBefore=m_weatherVolume;
    m_playback.crowd=m_chosenCrowd;
    m_conditionsShown=settings.value("quickUi/jump3d/conditions",true).toBool();
    m_flightGraphics=settings.value("quickUi/jump3d/flightGraphics",true).toBool();
    m_standingsShown=settings.value("quickUi/jump3d/standings",true).toBool();
    connect(qGuiApp,&QGuiApplication::applicationStateChanged,this,&Jump3DView::followScreen);
    m_timer.setInterval(33);connect(&m_timer,&QTimer::timeout,this,&Jump3DView::tick);
    m_shotTimer.setSingleShot(true);connect(&m_shotTimer,&QTimer::timeout,this,[this]{chooseShot();});
    m_soundTimer.setInterval(40);connect(&m_soundTimer,&QTimer::timeout,this,&Jump3DView::updateSound);m_soundTimer.start();
}

Jump3DView::~Jump3DView() {m_soundTimer.stop();m_sound.reset();stopThread();}

void Jump3DView::ensureThread()
{
    if(m_thread || !m_error.isEmpty() || !window() || !m_playback.hill)return;
    if(!QOpenGLContext::supportsThreadedOpenGL()){m_error="OpenGL";emit stateChanged();return;}
    QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);format.setDepthBufferSize(24);
    m_surface=std::make_unique<QOffscreenSurface>();m_surface->setFormat(format);m_surface->create();
    if(!m_surface->isValid()){m_error="OpenGL";emit stateChanged();return;}
    auto context=std::make_unique<QOpenGLContext>();context->setFormat(format);
    // Only a window that is itself drawn with OpenGL can take the pictures without copying them.
    auto *drawing=window()->rendererInterface();const auto api=drawing?drawing->graphicsApi():QSGRendererInterface::Unknown;
    auto *screen=api==QSGRendererInterface::OpenGL || api==QSGRendererInterface::OpenGLRhi?static_cast<QOpenGLContext *>(drawing->getResource(window(),QSGRendererInterface::OpenGLContextResource)):nullptr;
    if(screen && !qEnvironmentVariableIsSet("SJ_3D_COPY"))context->setShareContext(screen);
    if(!context->create()){m_error="OpenGL";emit stateChanged();return;}
    const bool shared=screen && QOpenGLContext::areSharing(context.get(),screen);
    m_thread=new Jump3DThread(this,m_surface.get(),std::move(context),shared);m_thread->setObjectName("Jump3D");m_thread->set(m_playback);m_thread->start();
}

void Jump3DView::stopThread()
{
    if(!m_thread)return;
    m_thread->finish();delete m_thread;m_thread=nullptr;m_surface.reset();
}

void Jump3DView::publish()
{
    if(m_crowdHill!=m_playback.hill){m_crowdHill=m_playback.hill;applyCrowd();} // another hill, another number of people
    ensureThread();
    if(!m_thread)return;
    if(!m_sample){m_thread->set(m_playback);return;}
    auto preview=m_playback;
    preview.animation=m_sample;preview.from=m_sampleTime;preview.paused=preview.running=true;
    preview.waiting=preview.flying=false;preview.plan.reset();preview.meeting.reset();
    preview.toBeat=preview.toAdvance=-1;preview.windTrails=false;
    if(m_compare)preview.cameras=m_originalCameras;
    preview.revision+=1000000;
    m_thread->set(preview);
}

void Jump3DView::followScreen()
{
    const auto *screen=window()?window()->screen():nullptr;
    const double rate=screen && screen->refreshRate()>1?screen->refreshRate():60;const bool away=QGuiApplication::applicationState()!=Qt::ApplicationActive && QGuiApplication::platformName()!="offscreen";
    if(std::abs(rate-m_playback.refreshRate)<.5 && away==m_playback.away)return;
    m_playback.refreshRate=rate;m_playback.away=away;publish();
}

double Jump3DView::now() const {return m_playback.second(clockMilliseconds());}

QStringList Jump3DView::savedColours() const
{
    return QSettings().value("quickUi/athlete/savedColours").toStringList();
}

QStringList Jump3DView::recentColours() const
{
    return QSettings().value("quickUi/athlete/recentColours").toStringList();
}

void Jump3DView::rememberColour(const QString &raw,bool saved)
{
    const auto colour=Jump3D::Outfit::checked(raw);
    if(colour.isEmpty())return;
    auto values=saved?savedColours():recentColours();
    values.removeAll(colour);
    values.prepend(colour);
    while(values.size()>10)values.removeLast();
    QSettings().setValue(saved?"quickUi/athlete/savedColours":"quickUi/athlete/recentColours",values);
    emit paletteChanged();
}

void Jump3DView::removeSavedColour(const QString &colour)
{
    auto values=savedColours();
    if(values.removeAll(colour)){
        QSettings().setValue("quickUi/athlete/savedColours",values);
        emit paletteChanged();
    }
}

void Jump3DView::previewStyle(const QVariantMap &values)
{
    AthleteAppearance appearance;
    if(!AthleteAppearance::fromJson(QJsonObject::fromVariantMap(values),appearance))return;
    if(!m_playback.stylePortrait){
        const auto *background=certificates().find("Zakopane",125,140);
        if(!background){m_error="OpenGL";emit stateChanged();return;}
        m_playback.stylePortrait=true;
        m_playback.hill=std::make_shared<Jump3D::HillGeometry>(*background);
        m_playback.scenery="day";
        m_playback.crowd=0;
        m_playback.quality=Smooth;m_playback.fullResolution=false;
        m_playback.motionBlur=false;
        m_playback.environment.weather=Jump3D::Environment::Dry;
        m_soundTimer.stop();
    }
    const auto style=Jump3DScript::flightStyle(appearance);
    if(m_playback.portraitStyle.entrySpeed!=style.entrySpeed)
        m_playback.portraitEntryStart=clockExact();
    m_playback.portraitStyle=style;
    m_playback.outfit=Jump3D::Outfit::from(Jump3DScript::outfit(appearance));
    publish();
}

void Jump3DView::orbitStyle(double across,double up,double wheel)
{
    m_playback.portraitAzimuth=std::remainder(m_playback.portraitAzimuth+across,360.);
    m_playback.portraitElevation=qBound(-25.,m_playback.portraitElevation+up,75.);
    m_playback.portraitZoom=qBound(.65,m_playback.portraitZoom*std::pow(1.12,wheel),1.6);
    publish();
}

void Jump3DView::resetStyleView()
{
    m_playback.portraitAzimuth=Jump3DPlayback::defaultAzimuth;
    m_playback.portraitElevation=Jump3DPlayback::defaultElevation;
    m_playback.portraitZoom=1;
    publish();
}

void Jump3DView::play(const Jump3D::JumpScript &script,const Jump3D::HillCertificate &hill,const QString &number,double toBeat,double toAdvance,const QVariantList &windSections,double windForecast,const std::optional<PairPartner> &partner)
{
    m_windSections=windSections;m_windForecast=windForecast;restoreSavedViews();
    if(!m_playback.hill || !m_playback.hill->certificate().sameViewAs(hill)){loadCameras(hill.id);m_playback.hill=std::make_shared<Jump3D::HillGeometry>(hill);updateClock();emit settingsChanged();} // the panel names where its surroundings come from
    const bool sat=m_playback.waiting;m_playback.waiting=false;m_playback.plan.reset();
    m_playback.number=number;m_playback.toBeat=toBeat;m_playback.toAdvance=toAdvance;m_replay=false;m_called=true;m_jump={};
    m_playback.celebration.reset();
    if(script.distance<=0) {
        m_playback.meeting.reset();m_jump={};m_playback.animation.reset();m_playback.running=false;m_finished=true;m_cue=Stopped;m_phase=int(Jump3D::Phase::Waiting);++m_playback.revision;
        m_timer.stop();syncSegment();publish();emit stateChanged();emit telemetryChanged();return;
    }
    auto prepared=script;prepared.distance=std::clamp(script.distance,8.,double(hill.hs)*1.28);
    m_playback.animation=std::make_shared<Jump3D::JumpAnimation>(prepared,*m_playback.hill);
    preparePair(partner);
    m_jump={m_playback.animation,number,toBeat,toAdvance,windSections,windForecast,m_playback.meeting,m_playback.partnerNumber};
    startPlayback(std::max(0.,m_playback.animation->departure()-(sat?1.05:leadIn+1.2)));
}

void Jump3DView::preparePair(const std::optional<PairPartner> &partner)
{
    m_playback.meeting.reset();
    m_playback.partnerNumber.clear();
    if(!partner || partner->script.distance<=0 || partner->script.landing==Jump3D::Landing::Fall)return;
    const auto first=std::make_shared<Jump3D::JumpAnimation>(partner->script,*m_playback.hill);
    m_playback.meeting=std::make_shared<Jump3D::PairMeeting>(first,*m_playback.animation,*m_playback.hill);
    m_playback.partnerNumber=partner->number;
}

void Jump3DView::await(const Jump3D::JumpScript &script,const Jump3D::HillCertificate &hill,const QString &number,double toBeat,double toAdvance,const QVariantList &windSections,double windForecast,const std::optional<PairPartner> &partner)
{
    if(playing())return;
    m_playback.celebration.reset();m_playback.plan.reset();m_playback.meeting.reset();
    const bool another=!m_playback.waiting || number!=m_playback.number;if(another)restoreSavedViews();
    if(!m_playback.hill || !m_playback.hill->certificate().sameViewAs(hill)){loadCameras(hill.id);m_playback.hill=std::make_shared<Jump3D::HillGeometry>(hill);updateClock();emit settingsChanged();} // the panel names where its surroundings come from
    m_windSections=windSections;m_windForecast=windForecast;
    m_playback.number=number;m_playback.toBeat=toBeat;m_playback.toAdvance=toAdvance;
    // The same athlete on the same beam goes on sitting when only the wind or the lines have changed.
    const auto *now=m_playback.animation.get();
    if(another || !now || now->script().gate!=script.gate){m_playback.from=0;m_playback.started=clockMilliseconds();}
    auto prepared=script;prepared.distance=std::clamp(script.distance,8.,double(hill.hs)*1.28);
    m_playback.animation=std::make_shared<Jump3D::JumpAnimation>(prepared,*m_playback.hill);
    preparePair(partner);
    ++m_playback.revision;
    m_playback.waiting=m_playback.running=m_called=true;m_playback.paused=false;m_finished=true;m_replay=false;m_cue=Stopped;
    m_phase=int(Jump3D::Phase::Waiting);syncSegment();
    m_timer.start();publish();emit stateChanged();emit telemetryChanged();emit settingsChanged();
}

void Jump3DView::showHill(const Jump3D::HillCertificate &hill)
{
    m_windSections.clear();m_playback.toBeat=m_playback.toAdvance=-1;m_playback.celebration.reset();m_playback.plan.reset();m_playback.meeting.reset();
    if(!m_playback.hill || !m_playback.hill->certificate().sameViewAs(hill)){loadCameras(hill.id);m_playback.hill=std::make_shared<Jump3D::HillGeometry>(hill);updateClock();emit settingsChanged();} // the panel names where its surroundings come from
    m_playback.animation.reset();m_jump={};m_playback.running=m_playback.waiting=false;m_finished=false;m_called=false;++m_playback.revision;
    m_timer.stop();syncSegment();publish();emit stateChanged();
}

void Jump3DView::celebrate(const QVector<Winner> &winners)
{
    if(winners.isEmpty() || !m_playback.hill || playing())return;
    auto celebration=std::make_shared<Jump3D::Celebration>();celebration->seed=QRandomGenerator::global()->generate()|1u;
    for(const auto &w:winners) {
        if(celebration->steps.isEmpty() || celebration->steps.last().place!=w.place) {
            if(celebration->steps.size()==3)break;
            Jump3D::Celebration::Step step;step.place=w.place;celebration->steps.append(step);
        }
        auto &step=celebration->steps.last();if(step.numbers.size()+w.numbers.size()>6)continue;
        step.numbers+=w.numbers;
        for(auto it=w.outfits.cbegin();it!=w.outfits.cend();++it)celebration->outfits.insert(it.key(),it.value());
        QImage flag=CountryFlagsManager::getFlagPixmap(w.country.toLower()).toImage();if(flag.isNull()){flag=QImage(8,6,QImage::Format_RGBA8888);flag.fill(Qt::white);}
        celebration->flags.append(flag);celebration->places.append(w.place);
    }
    setFavourite(winners.first().country);m_playback.plan.reset();m_playback.meeting.reset();
    m_playback.celebration=celebration;m_playback.animation.reset();m_playback.running=m_playback.waiting=m_playback.paused=false;m_playback.from=0;m_playback.started=clockMilliseconds();
    m_replay=false;m_finished=true;m_cue=Stopped;m_phase=int(Jump3D::Phase::Finished);++m_playback.revision;
    m_timer.start();publish();emit stateChanged();emit telemetryChanged();
}

namespace {
// Once in so many previews, each time at another place of the row, so that nobody can count it out.
bool due(int number,int every,quint32 salt)
{
    const quint32 block=quint32(number/every);quint32 h=(block*2654435761u)^(salt*40503u+977u);h^=h>>15;h*=2246822519u;h^=h>>13;return int(h%quint32(every))==number%every;
}
}

QVariantList Jump3DView::programme(const QString &part,const QVariantList &cards)
{
    // Between the cards of a longer preview now and then comes a picture without any text.
    using S=Jump3D::ProgrammeShot;
    {const QSettings settings;m_background=part!="ending" && m_importance>.5 && !m_playback.reducedMotion && settings.value("quickUi/broadcast/shots",2).toInt()>0 && !settings.value("quickUi/broadcast/shotsOff").toStringList().contains("forerunner");}
    if(part!="before" || m_importance<=.5 || m_playback.reducedMotion || cards.size()<6)return cards;
    QVector<S> views;
    if(const auto ordered=qApp->property("jump3DShots");ordered.isValid())for(const auto &shot:ordered.toList())views.append(S(shot.toInt())); // tests do not wait for chance
    else {
        QSettings settings;const int number=settings.value("quickUi/broadcast/previews",int(QRandomGenerator::global()->bounded(1000))).toInt();settings.setValue("quickUi/broadcast/previews",(number+1)%1000000);
        // The viewer chooses how often: never, seldom, usually or often, and which of them.
        const int often=qBound(0,settings.value("quickUi/broadcast/shots",2).toInt(),3);const auto off=settings.value("quickUi/broadcast/shotsOff").toStringList();
        const auto now=[&](const char *name,int every,quint32 salt){return often>0 && !off.contains(QLatin1String(name)) && due(number,often==1?every*2:often==3?std::max(1,every/2):every,salt);};
        if(m_playback.crowd>0 && now("fans",2,5))views.append(S::Fans);
        if(now("forerunner",10,1))views.append(S::Forerunner);
        if(now("tricks",12,3))views.append(S::Flight);
        else if(now("eyes",18,2))views.append(S::ForerunnerEyes);
    }
    // A preview stays short: at most one picture without a card, and not always in the same place.
    const bool many=QSettings().value("quickUi/broadcast/shots",2).toInt()>=3;while(views.size()>(many?2:1))views.removeAt(QRandomGenerator::global()->bounded(int(views.size())));
    auto list=cards;int at=2+QRandomGenerator::global()->bounded(std::max(1,int(list.size())-4));
    for(const auto shot:std::as_const(views)) {
        const bool jump=shot==S::Forerunner || shot==S::ForerunnerEyes;
        list.insert(std::min(at,int(list.size())-1),QVariantMap{{"kind","view"},{"shot",int(shot)},{"seconds",shot==S::Fans?5.5:shot==S::Flight?12.:shot==S::Forerunner?9.:11.},{"title",jump?tr("Przedskoczek"):QString()}});at+=3;
    }
    return list;
}

void Jump3DView::present(const QString &card,int ordered)
{
    auto &show=m_playback.programme;const bool first=!show.on;
    if(first){show.on=true;m_usedShots.clear();m_shotTimer.stop();}
    m_shotCard=card;
    // A picture that has just begun, or a forerunner still in the air, is not cut short by the next card.
    if(ordered<0 && !first && m_shotTimer.isActive() && ((show.forerunner && m_shotWhole) || clockMilliseconds()-show.started<4500))return;
    chooseShot(ordered);
}

void Jump3DView::chooseShot(int ordered)
{
    using S=Jump3D::ProgrammeShot;auto &show=m_playback.programme;if(!show.on)return;
    const quint32 seed=QRandomGenerator::global()->generate();const S shot=ordered>=0 && ordered<int(S::Count)?S(ordered):Jump3D::Programme::forCard(m_shotCard,m_usedShots,seed,m_playback.crowd>0,m_playback.scenery=="night" || m_playback.scenery=="dusk");
    show.shot=shot;show.seed=seed;show.started=clockMilliseconds();++show.revision;show.forerunner.reset();show.from=0;double lasts=Jump3D::Programme::usual+3.5;
    // Forerunners test the hill all the time: quite often one jumps somewhere in the picture, and nobody speaks of it.
    const bool background=ordered<0 && m_background && !m_usedShots.isEmpty() && shot!=S::Stands && shot!=S::Fans && QRandomGenerator::global()->bounded(100)<55;m_shotWhole=background;
    if((shot==S::Forerunner || shot==S::ForerunnerEyes || background) && m_playback.hill) {
        // Forerunners land early: from 70 to 80 percent of the way to the K point.
        const auto &c=m_playback.hill->certificate();Jump3D::JumpScript script;auto *random=QRandomGenerator::global();
        script.k=c.k;script.hs=c.hs;script.distance=std::round(2*script.k*(.70+.10*random->generateDouble()))/2;script.deduction=1.2+random->generateDouble();script.seed=random->generate();
        if(const auto &a=m_playback.animation){script.gate=a->script().gate;script.wind=a->script().wind;script.secondsPerK=a->script().secondsPerK;}
        show.forerunner=std::make_shared<Jump3D::JumpAnimation>(script,*m_playback.hill);const auto &a=*show.forerunner;
        show.from=std::max(0.,shot==S::ForerunnerEyes?a.takeoff()-4.2:shot==S::Forerunner?a.takeoff()-2.2:a.takeoff()-2.5-5*random->generateDouble());
        lasts=(shot==S::ForerunnerEyes?a.standstill():a.landing()+4.2)-show.from;
    } else if(shot==S::Flight)lasts=Jump3D::Programme::wild;
    m_usedShots.append(shot);m_shotTimer.start(int(lasts*1000));publish();emit programmeChanged();
}

void Jump3DView::stopPresenting()
{
    if(!m_playback.programme.on)return;
    m_playback.programme.on=false;m_playback.programme.forerunner.reset();m_shotTimer.stop();++m_playback.revision;publish();emit programmeChanged();
}

void Jump3DView::jingle(bool entrance)
{
    // The first one is asked for before the sound has started: it waits for it.
    const int loudest=std::max({m_crowdVolume,m_jumperVolume,m_weatherVolume});if(loudest<=0)return;
    if(!m_sound || !m_sound->playing()){if(entrance || !m_jingleWaits)m_jingleWaits=entrance?1:2;return;}
    m_jingleWaits=0;++m_jingles;m_sound->jingle().play(entrance,float(loudest)/100);
}

void Jump3DView::replay()
{
    if(!m_jump.animation)return;
    m_playback.celebration.reset();
    m_playback.animation=m_jump.animation;m_playback.number=m_jump.number;m_playback.toBeat=m_jump.toBeat;m_playback.toAdvance=m_jump.toAdvance;
    m_windSections=m_jump.sections;m_windForecast=m_jump.forecast;m_playback.waiting=false;m_replay=true;m_playback.meeting=m_jump.meeting;m_playback.partnerNumber=m_jump.partnerNumber;
    // On television: the jump in a few shots, slowed down at the take-off and at the landing.
    if(m_replayStyle!=ReplayUsual){m_playback.plan=std::make_shared<Jump3D::ReplayPlan>(Jump3D::ReplayStyle(m_replayStyle),*m_playback.animation);startPlayback(0);return;}
    m_playback.plan.reset();startPlayback(std::max(0.,m_playback.animation->departure()-leadIn));
}

void Jump3DView::skipToResult()
{
    if(!m_playback.animation || !playing())return;
    m_playback.plan.reset();m_playback.paused=false;m_playback.from=m_playback.animation->standstill()+.9;m_playback.started=clockMilliseconds();++m_playback.revision;publish();tick();
}

void Jump3DView::startPlayback(double from)
{
    m_playback.paused=false;m_playback.from=from;m_playback.started=clockMilliseconds();m_playback.running=true;++m_playback.revision;
    m_finished=false;m_cue=0;m_timer.start();publish();tick();emit stateChanged();
}

void Jump3DView::stepBy(double seconds)
{
    if(!m_playback.paused || !m_playback.animation || !m_playback.running || m_playback.waiting)return;
    const double end=m_playback.plan?m_playback.plan->length():m_playback.animation->duration()+2;
    m_playback.from=std::clamp(m_playback.from+seconds,0.,end);publish();
    const auto &a=*m_playback.animation;m_frame=a.at(std::max(0.,now()));m_phase=int(m_frame.phase);emit telemetryChanged();
}

QVariantMap Jump3DView::flightData() const
{
    const auto &a=m_jump.animation;
    if(!a)return {};
    if(m_flightOf!=a.get()) {
        // As television measures them: speed and height over the snow where the jumper passes a distance.
        const double landed=a->at(a->landing()).distance;
        const auto passing=[&](double metres) {
            for(double t=a->takeoff();t<a->landing();t+=.01)if(const auto f=a->at(t);f.distance>=metres)
                return QVariantMap{{"speed",qRound(f.speed*36)/10.},{"height",qRound(f.height*10)/10.},{"distance",metres},{"second",t}};
            return QVariantMap();
        };
        m_flight.clear();
        if(landed>28)m_flight["after20"]=passing(20);
        if(a->script().k>=160 && landed>112)m_flight["after100"]=passing(100);
        // At the landing: the speed at the touch of the snow and the height a few metres before it.
        const auto touch=a->at(a->landing());auto before=passing(std::max(0.,landed-5));
        m_flight["landing"]=QVariantMap{{"speed",qRound(touch.speed*36)/10.},{"height",before.value("height",0)},{"second",a->landing()}};
        m_flightOf=a.get();
    }
    return m_flight;
}

QString Jump3DView::picturePath() const
{
    QString folder=QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);if(folder.isEmpty())folder=QDir::homePath();
    folder+="/Sj.Sim";QDir().mkpath(folder);
    return folder+"/"+QDateTime::currentDateTime().toString("'skok-3d-'yyyyMMdd-HHmmss'.png'");
}

void Jump3DView::setPaused(bool paused)
{
    if(paused==m_playback.paused || (paused && !playing()))return;
    m_playback.from=m_playback.position(clockMilliseconds());m_playback.started=clockMilliseconds();m_playback.paused=paused;publish();emit stateChanged();
}

void Jump3DView::wake() {m_pointerMoved.restart();if(m_pointerResting){m_pointerResting=false;emit pointerRestingChanged();}}

void Jump3DView::followPointer()
{
    const QPoint pointer=QCursor::pos();
    if(pointer!=m_pointer || !m_pointerMoved.isValid()){m_pointer=pointer;wake();return;}
    if(!m_pointerResting && m_pointerMoved.elapsed()>2200){m_pointerResting=true;emit pointerRestingChanged();}
}

void Jump3DView::tick()
{
    followPointer();
    if(m_sample)return;
    if(!m_playback.animation || !m_playback.running || m_playback.waiting)return;
    // Loading the hill takes a moment: the first jump starts when its picture appears.
    // Without OpenGL the time still passes, so that the competition can go on.
    if(!m_ready && m_error.isEmpty())return;
    const auto &a=*m_playback.animation;const double t=now();
    m_frame=a.at(std::max(0.,t));m_phase=int(m_frame.phase);emit telemetryChanged();
    if(const auto segment=m_playback.cameras.segment(a,t);segment!=m_segment){m_segment=segment;emit settingsChanged();}
    double moments[]{a.takeoff()+(a.landing()-a.takeoff())*.5,a.landing()+.15,a.standstill()+.9};
    if(const auto *plan=m_playback.plan.get()) {
        // A television replay ends with its last shot, before the jumper stops.
        const double position=m_playback.position(clockMilliseconds());
        moments[2]=t-1;if(position<plan->length())moments[2]=t+1;
        if(const bool slow=plan->rate(position)<.9 && position<plan->length();slow!=m_slowMotion){m_slowMotion=slow;emit telemetryChanged();}
    } else if(m_slowMotion){m_slowMotion=false;emit telemetryChanged();}
    while(m_cue<3 && t>=moments[m_cue]) {
        ++m_cue;if(m_cue==Stopped){m_finished=true;emit stateChanged();}
        emit cueReached(m_cue,m_replay);
    }
    if(t>a.duration()+2){m_timer.stop();wake();}
}

namespace {
QVariantMap cameraCuts(const Jump3D::CameraChoice &c)
{
    return {{"edge",c.takeoffShot},{"landing",c.landingShot},{"before",c.beforeTakeoff},
        {"after",c.afterTakeoff},{"touch",c.beforeLanding}};
}
void readCuts(Jump3D::CameraChoice &c,const QVariantMap &values)
{
    c.takeoffShot=qBound(-1,values.value("edge",-1).toInt(),2);
    c.landingShot=qBound(-1,values.value("landing",-1).toInt(),3);
    c.beforeTakeoff=qBound(.05,values.value("before",1.2).toDouble(),3.);
    c.afterTakeoff=qBound(.0,values.value("after",Jump3D::CameraChoice::handover).toDouble(),1.5);
    c.beforeLanding=qBound(.0,values.value("touch",.65).toDouble(),2.);
}
}

void Jump3DView::syncSegment()
{
    const auto &c=m_playback.cameras;
    if(m_sample)m_segment=c.segment(*m_sample,m_sampleTime);
    else if(m_playback.running && m_playback.animation)m_segment=c.segment(*m_playback.animation,m_playback.waiting?0:now());
    else m_segment=Jump3D::CameraChoice::Flight;
}

QVariantMap Jump3DView::studioCuts() const
{
    const auto &c=m_playback.cameras;
    auto values=cameraCuts(c);
    values["part"]=int(m_segment);
    if(m_sample){
        const auto &a=*m_sample;
        const double run=std::max(.01,a.takeoff()-a.departure()),flight=std::max(.01,a.landing()-a.takeoff());
        values["entry"]=.4-.4*(a.takeoff()-c.edgeCut(a))/run;
        values["exit"]=.4+.45*(c.flightCut(a)-a.takeoff())/flight;
        values["final"]=.85-.45*(a.landing()-c.landingCut(a))/flight;
        values["runSeconds"]=run;values["flightSeconds"]=flight;
    }
    return values;
}

void Jump3DView::setStudioCut(const QString &key,double value)
{
    if(!m_sample || !std::isfinite(value))return;
    auto &c=m_playback.cameras;
    auto values=cameraCuts(c);
    if(!values.contains(key))return;
    values[key]=value;
    readCuts(c,values);syncSegment();publish();emit settingsChanged();
}

// The editor sends a sample jump to the renderer only. No competition clock,
// result, replay or judge cue is derived from the preview.
bool Jump3DView::beginStudio()
{
    if(m_sample || !usualCameras() || !m_playback.hill || m_playback.celebration)return false;
    m_resumeStudio=playing() && !m_playback.paused;
    if(m_resumeStudio)setPaused(true);
    m_originalCameras=m_playback.cameras;
    std::copy_n(m_controls,viewCount,m_originalViews);
    const auto &hill=m_playback.hill->certificate();
    Jump3D::JumpScript sample;
    sample.k=hill.k;sample.hs=hill.hs;sample.distance=hill.k+.65*(hill.hs-hill.k);
    if(m_playback.animation) {
        const auto &current=m_playback.animation->script();
        sample.style=current.style;sample.outfit=current.outfit;sample.gate=current.gate;
    }
    m_sample=std::make_shared<Jump3D::JumpAnimation>(sample,*m_playback.hill);
    studioSeek(inrunOnAir()?.2:.63);emit settingsChanged();
    return true;
}

void Jump3DView::studioSeek(double fraction)
{
    if(!m_sample)return;
    const auto &a=*m_sample;
    double f=std::clamp(fraction,0.,1.);
    // The threshold and the landing are always at the same two marks on the slider.
    m_sampleTime=f<.4?a.departure()+f/.4*(a.takeoff()-a.departure()):
        f<.85?a.takeoff()+(f-.4)/.45*(a.landing()-a.takeoff()):
        a.landing()+(f-.85)/.15*(a.standstill()-a.landing());
    const auto before=m_segment;
    syncSegment();
    publish();
    if(before!=m_segment)emit settingsChanged();
}

void Jump3DView::compareStudio(bool original)
{
    if(!m_sample)return;
    m_compare=original;publish();
}

void Jump3DView::endStudio(bool save)
{
    if(!m_sample)return;
    m_sample.reset();m_compare=false;
    if(save) {
        const auto &c=m_playback.cameras;
        QSettings settings;
        settings.setValue(m_cameraPrefix+"cuts",cameraCuts(c));
        settings.setValue(m_cameraPrefix+"flightCamera",int(c.flight));
        settings.setValue(m_cameraPrefix+"inrunCamera",int(c.inrun));
        settings.setValue(m_cameraPrefix+"wholeCamera",int(c.whole));
        settings.setValue(m_cameraPrefix+"flightZoom",int(c.zoomStyle));
        for(int i=0;i<judgeSlot;++i)if(!same(m_saved[i],m_controls[i]))store(i);
    } else {
        m_playback.cameras=m_originalCameras;
        std::copy_n(m_originalViews,viewCount,m_controls);
    }
    syncSegment();
    applyControls();publish();emit settingsChanged();
    if(m_resumeStudio)setPaused(false);
}

QVariantMap Jump3DView::studioValues() const
{
    const auto &c=control();
    const bool travel=freedom()==Travels,turn=freedom()==Turns;
    return {{"hill",m_playback.hill?m_playback.hill->certificate().place:QString()},{"zoom",1/c.zoom},{"pan",travel?c.azimuth:turn?c.turn*90:c.around},
        {"angle",travel?c.elevation:turn?c.tilt*55:c.over},{"height",turn?c.rise:c.up},
        {"shift",turn?c.along:c.right},{"distance",c.aside}};
}

void Jump3DView::studioAdjust(const QString &key,double value)
{
    if(!m_sample || !std::isfinite(value))return;
    auto &c=m_controls[slot()];
    const bool travel=freedom()==Travels,turn=freedom()==Turns;
    if(key=="zoom")c.zoom=boundedZoom(1/std::max(.01,value));
    else if(key=="pan") {
        if(travel)c.azimuth=std::remainder(value,360.);
        else if(turn)c.turn=qBound(-1.4,value/90,1.4);
        else c.around=std::remainder(value,360.);
    } else if(key=="angle") {
        if(travel)c.elevation=qBound(lowestView,value,highestView);
        else if(turn)c.tilt=qBound(-.8,value/55,.8);
        else c.over=qBound(-60.,value,90.);
    } else if(key=="height") {
        if(turn)c.rise=qBound(.8,value,60.);
        else c.up=qBound(-12.,value,station()?60.:25.);
    } else if(key=="shift") {
        if(turn)c.along=qBound(-1.05,value,2.2);
        else c.right=qBound(-25.,value,25.);
    } else if(key=="distance")c.aside=qBound(turn?-25.:-100.,value,206.);
    else return;
    controlChanged();
}

// One portable set contains all viewing positions, indexed by stable settings
// keys. Read into a temporary copy so a damaged file cannot change the shot.
QString Jump3DView::studioFile(bool writing)
{
    if(!m_sample)return {};
    const auto &hill=m_playback.hill->certificate();
    const auto folder=UserDataPaths::path("Kamery");
    QDir().mkpath(folder);
    const QString filter=tr("Kamery Sj.Sim (*.sjsim-camera)");
    if(writing) {
        QString name=hill.place;
        name.replace(QRegularExpression("[^\\p{L}0-9 _-]"),"_");
        auto path=QFileDialog::getSaveFileName(nullptr,tr("Eksportuj zestaw kamer"),folder+"/"+name+" HS"+QString::number(hill.hs)+".sjsim-camera",filter);
        if(path.isEmpty())return {};
        if(!path.endsWith(".sjsim-camera",Qt::CaseInsensitive)) {
            path+=".sjsim-camera";
            if(QFileInfo::exists(path))return tr("Plik już istnieje. Wybierz inną nazwę.");
        }
        QJsonObject views;
        for(int i=0;i<judgeSlot;++i) {
            const auto &c=m_controls[i];
            views[savedViewKey(i)]=QJsonArray{c.zoom,int(c.mirrored),c.azimuth,c.elevation,c.along,c.rise,c.aside,c.turn,c.tilt,c.right,c.up,c.around,c.over};
        }
        const QJsonObject data{{"format","Sj.Sim cameras 1"},{"hill",hill.place},{"hs",hill.hs},{"flight",camera()},
            {"inrun",inrunCamera()},{"whole",wholeCamera()},{"zoom",flightZoom()},{"cuts",QJsonObject::fromVariantMap(cameraCuts(m_playback.cameras))},{"views",views}};
        const auto bytes=QJsonDocument(data).toJson(QJsonDocument::Compact);
        QSaveFile file(path);
        if(!file.open(QIODevice::WriteOnly) || file.write(bytes)!=bytes.size() || !file.commit())return tr("Nie udało się zapisać kamer.");
        return tr("Zapisano %1").arg(QFileInfo(path).fileName());
    }
    const auto path=QFileDialog::getOpenFileName(nullptr,tr("Wczytaj zestaw kamer"),folder,filter);
    if(path.isEmpty())return {};
    QFile file(path);
    const auto invalid=tr("Nieprawidłowy zestaw kamer. Zachowano obecne ustawienia.");
    if(!file.open(QIODevice::ReadOnly) || file.size()>131072)return invalid;
    const auto data=QJsonDocument::fromJson(file.read(131073)).object();
    const int flight=data["flight"].toInt(-1),inrun=data["inrun"].toInt(-1),whole=data["whole"].toInt(-1),zoom=data["zoom"].toInt(-1);
    if(data["format"]!="Sj.Sim cameras 1" || flight<0 || flight>=CameraCount || inrun<0 || inrun>=InrunCameraCount ||
       whole<0 || whole>=WholeCameraCount || zoom<0 || zoom>int(Jump3D::FlightZoom::PullBack))return invalid;
    const auto views=data["views"].toObject();
    Jump3D::CameraControl result[judgeSlot];
    for(int i=0;i<judgeSlot;++i) {
        const auto v=views[savedViewKey(i)].toArray();
        if(i>=edgeSlot && !views.contains(savedViewKey(i)) && !data.contains("cuts")){result[i]=usualControl(i);continue;}
        if(v.size()!=13)return invalid;
        double n[13];
        for(int j=0;j<13;++j) {
            if(!v[j].isDouble())return invalid;
            n[j]=v[j].toDouble();
            if(!std::isfinite(n[j]) || std::abs(n[j])>10000)return invalid;
        }
        auto &c=result[i];
        c.zoom=boundedZoom(n[0]);c.mirrored=n[1]==1 && i!=FirstPerson && !(i>=wholeSlot && i<edgeSlot && Jump3D::CameraChoice::oneSided(Jump3D::WholeCamera(i-wholeSlot+1)));
        c.azimuth=std::remainder(n[2],360.);c.elevation=qBound(lowestView,n[3],highestView);
        c.along=qBound(-1.05,n[4],2.2);c.rise=qBound(.8,n[5],60.);c.aside=qBound(-100.,n[6],206.);
        c.turn=qBound(-1.4,n[7],1.4);c.tilt=qBound(-.8,n[8],.8);c.right=qBound(-25.,n[9],25.);c.up=qBound(-12.,n[10],60.);
        c.around=std::remainder(n[11],360.);c.over=qBound(-60.,n[12],90.);
    }
    readCuts(m_playback.cameras,data["cuts"].toObject().toVariantMap());
    std::copy_n(result,judgeSlot,m_controls);
    auto &c=m_playback.cameras;
    c.flight=Jump3D::CameraKind(flight);c.inrun=Jump3D::InrunCamera(inrun);c.whole=Jump3D::WholeCamera(whole);c.zoomStyle=Jump3D::FlightZoom(zoom);
    applyControls();syncSegment();publish();emit settingsChanged();
    return tr("Wczytano %1. Zapisz, aby używać na tej skoczni.").arg(QFileInfo(path).fileName());
}

void Jump3DView::loadCameras(const QString &hillId)
{
    const QString base="quickUi/jump3d/";
    const QString prefix=hillId.isEmpty()?base:base+"hills/"+QString::fromLatin1(hillId.toUtf8().toHex())+"/";
    if(prefix==m_cameraPrefix)return;
    m_cameraPrefix=prefix;
    const QSettings settings;
    // Old global views remain the initial preset for any hill without its own saved view.
    const auto setting=[&](const QString &key,const QVariant &fallback) {
        return settings.value(prefix+key,settings.value(base+key,fallback));
    };
    readCuts(m_playback.cameras,setting("cuts",QVariantMap{}).toMap());
    m_playback.cameras.zoomStyle=Jump3D::FlightZoom(qBound(0,setting("flightZoom",0).toInt(),int(Jump3D::FlightZoom::PullBack)));
    m_playback.cameras.flight=Jump3D::CameraKind(qBound(0,setting("flightCamera",0).toInt(),CameraCount-1));
    const int inrun=setting("inrunCamera",0).toInt();
    m_playback.cameras.inrun=Jump3D::InrunCamera(inrun==7?int(InrunGate):qBound(0,inrun,InrunCameraCount-1));
    // The hill from below was once a camera of the inrun; it shows the whole jump now.
    m_playback.cameras.whole=Jump3D::WholeCamera(qBound(0,setting("wholeCamera",inrun==7?int(WholeBelow):int(WholeNone)).toInt(),WholeCameraCount-1));
    for(int i=0;i<viewCount;++i) {
        auto &control=m_controls[i]=usualControl(i);
        const auto stored=setting(savedViewKey(i),QVariant()).toStringList();
        if(stored.size()>=7) {
            QVector<double> n;bool valid=true;for(const auto &text:stored){bool ok=false;n.append(text.toDouble(&ok));valid=valid && ok && std::isfinite(n.last());}
            n.resize(13); // views saved before the positions could be moved and every camera turned are shorter
            if(valid) {
                control.zoom=boundedZoom(n[0]);control.mirrored=n[1]==1 && i!=FirstPerson && i!=judgeSlot && !(i>=wholeSlot && i<edgeSlot && Jump3D::CameraChoice::oneSided(Jump3D::WholeCamera(i-wholeSlot+1)));control.azimuth=std::remainder(n[2],360.);control.elevation=qBound(lowestView,n[3],highestView);
                control.along=qBound(-1.05,n[4],2.2);control.rise=qBound(.8,n[5],60.);control.aside=std::max(-100.,n[6]);
                control.turn=qBound(-1.4,n[7],1.4);control.tilt=qBound(-.8,n[8],.8);control.right=qBound(-25.,n[9],25.);control.up=qBound(-12.,n[10],60.);control.around=std::remainder(n[11],360.);control.over=qBound(-60.,n[12],90.);
            }
        }
        m_saved[i]=control;
    }
    applyControls();
}

void Jump3DView::setFlightZoom(int style)
{
    if(style==flightZoom() || style<0 || style>int(Jump3D::FlightZoom::PullBack))return;
    m_playback.cameras.zoomStyle=Jump3D::FlightZoom(style);
    if(!m_sample)QSettings().setValue(m_cameraPrefix+"flightZoom",style);
    publish();emit settingsChanged();
}

void Jump3DView::setCamera(int camera)
{
    camera=qBound(0,camera,CameraCount-1);if(camera==this->camera())return;
    m_playback.cameras.flight=Jump3D::CameraKind(camera);if(!m_sample)QSettings().setValue(m_cameraPrefix+"flightCamera",camera);applyControls();publish();emit settingsChanged();
}
void Jump3DView::setInrunCamera(int camera)
{
    camera=qBound(0,camera,InrunCameraCount-1);if(camera==inrunCamera())return;
    m_playback.cameras.inrun=Jump3D::InrunCamera(camera);if(!m_sample)QSettings().setValue(m_cameraPrefix+"inrunCamera",camera);
    syncSegment();
    applyControls();publish();emit settingsChanged();
}
void Jump3DView::setWholeCamera(int camera)
{
    camera=qBound(0,camera,WholeCameraCount-1);if(camera==wholeCamera())return;
    m_playback.cameras.whole=Jump3D::WholeCamera(camera);if(!m_sample)QSettings().setValue(m_cameraPrefix+"wholeCamera",camera);
    syncSegment();
    applyControls();publish();emit settingsChanged();
}
bool Jump3DView::mirrorable() const
{
    const int i=slot();
    return i!=FirstPerson && i!=judgeSlot && !(i>=wholeSlot && i<edgeSlot && Jump3D::CameraChoice::oneSided(Jump3D::WholeCamera(i-wholeSlot+1)));
}
Jump3D::CameraControl Jump3DView::usualControl(int slot)
{
    Jump3D::CameraControl control;
    if(slot==CameraCount+InrunFree){control.azimuth=38;control.elevation=12;control.zoom=.8;}
    else if(slot==CameraCount+InrunStand){control.along=-.30;control.rise=2.6;control.aside=3;}
    else if(slot==CameraCount+InrunHalf){control.along=-.22;control.azimuth=10;control.elevation=13;}
    else if(slot==Half){control.along=.78;control.azimuth=8;control.elevation=7;}
    return control;
}
int Jump3DView::freedom(int slot)
{
    for(int camera:{int(Free),int(Half),CameraCount+InrunFree,CameraCount+InrunHalf})if(slot==camera)return Travels;
    return slot==Stand || slot==CameraCount+InrunStand?Turns:Fixed;
}
QString Jump3DView::savedViewKey(int slot)
{
    if(slot==edgeSlot)return "savedViewTakeoff";
    if(slot==landingSlot)return "savedViewLanding";
    if(slot==judgeSlot)return "savedViewJudge";
    if(slot==SideCable)return "savedViewSideCable";
    if(slot==FromTable)return "savedViewFromTable";
    if(slot==Lillehammer)return "savedViewLillehammer";
    // The numbers under which views are stored never change, also when a camera is added.
    // The hill from below keeps the number it had as a camera of the inrun.
    const int number=slot<Half?slot:slot==Half?20:slot==Drone?22:slot==CameraCount+InrunHalf?21:slot>=wholeSlot?23+slot-wholeSlot:8+slot-CameraCount;
    return QString("savedView%1").arg(number);
}
void Jump3DView::applyControls()
{
    m_playback.cameras.flightControl=m_controls[camera()];m_playback.cameras.inrunControl=m_controls[CameraCount+inrunCamera()];
    m_playback.cameras.takeoffControl=m_controls[edgeSlot];
    m_playback.cameras.landingControl=m_controls[landingSlot];
    m_playback.judgeControl=m_controls[judgeSlot];
    if(wholeCamera()!=WholeNone)m_playback.cameras.wholeControl=m_controls[wholeSlot+wholeCamera()-1];
}
void Jump3DView::store(int slot)
{
    const auto &c=m_saved[slot]=m_controls[slot];const auto text=[](double value){return QString::number(value,'f',4);};
    QSettings().setValue(m_cameraPrefix+savedViewKey(slot),QStringList{text(c.zoom),QString::number(int(c.mirrored)),text(c.azimuth),text(c.elevation),text(c.along),text(c.rise),text(c.aside),text(c.turn),text(c.tilt),text(c.right),text(c.up),text(c.around),text(c.over)});
}
void Jump3DView::controlChanged()
{
    const int i=slot();
    if(!m_sample && m_saved[i].zoom!=m_controls[i].zoom) {
        const auto shown=m_controls[i];
        m_controls[i]=m_saved[i];m_controls[i].zoom=shown.zoom;
        store(i);m_controls[i]=shown;
    }
    applyControls();publish();emit settingsChanged();
}
bool Jump3DView::viewUnsaved() const {return !same(control(),m_saved[slot()]);}
void Jump3DView::saveView() {if(viewUnsaved()){store(slot());emit settingsChanged();}}
void Jump3DView::restoreSavedViews()
{
    for(int i=0;i<viewCount;++i)m_controls[i]=m_saved[i];
    applyControls();emit settingsChanged();
}
void Jump3DView::zoomBy(double steps)
{
    if(m_playback.role==Fan && !m_playback.flying && !replaying()){m_playback.roleZoom=qBound(.3,m_playback.roleZoom*std::pow(.9,steps),1.35);publish();return;}
    if(m_playback.flying){m_playback.flyFieldOfView=qBound(14.,m_playback.flyFieldOfView*std::pow(.9,steps),90.);publish();return;}
    auto &c=m_controls[slot()];c.zoom=boundedZoom(c.zoom*std::pow(2.,-steps*.2));controlChanged();
}
void Jump3DView::setRole(int role)
{
    role=qBound(int(Viewer),role,int(Judge));if(role==m_playback.role)return;
    setFlying(false);fanRest();m_playback.role=role;m_playback.roleZoom=1;m_playback.fan.stand=-1;++m_playback.fan.arrivals;publish();emit settingsChanged();
}
void Jump3DView::setBooth(int booth) {booth=qBound(0,booth,4);if(booth==m_playback.booth)return;m_playback.booth=booth;publish();emit settingsChanged();}
void Jump3DView::setJudgeCamera(int camera)
{
    camera=qBound(0,camera,JudgeCameraCount-1);if(camera==m_playback.judgeCamera)return;
    setFlying(false);m_playback.judgeCamera=camera;QSettings().setValue("quickUi/jump3d/judgeCamera",camera);publish();emit settingsChanged();
}
void Jump3DView::setRoleAutomatic(bool automatic)
{
    if(automatic==m_roleAutomatic)return;
    m_roleAutomatic=automatic;QSettings().setValue("quickUi/jump3d/roleAutomatic",automatic);emit settingsChanged();
}
void Jump3DView::fanLook(double right,double up) {if(m_playback.role!=Fan)return;m_playback.fan.yaw+=right;m_playback.fan.pitch+=up;publish();}
void Jump3DView::fanUse(int sound,bool on)
{
    if(m_playback.role!=Fan)on=false;
    using Mixer=Jump3D::CrowdMixer;auto &fan=m_playback.fan;
    if(sound==Horn) {
        if(fan.horn==on)return;
        fan.horn=on;if(m_sound)m_sound->mixer().play(Mixer::OwnHorn,on);
    } else if(on) {
        if(sound==Drum)++fan.beats;else if(m_lastShout.isValid() && m_lastShout.elapsed()<900)return;else {m_lastShout.start();++fan.shouts;}
        if(m_sound)m_sound->mixer().play(sound==Drum?Mixer::OwnDrum:Mixer::OwnShout);
    }
    publish();
}
void Jump3DView::setFanFollow(bool value)
{
    if(fanFollow()==value)return;
    m_playback.fan.followJumper=value;
    QSettings().setValue("quickUi/jump3d/fanFollow",value);
    publish();emit settingsChanged();
}
void Jump3DView::setSeated(bool value) {
    if(seated()==value)return;
    m_playback.fan.seated=value;publish();emit fanMoved();
}
void Jump3DView::fanHop(bool on) {if(on)setSeated(false);on=on && m_playback.role==Fan;if(on==m_playback.fan.hop)return;m_playback.fan.hop=on;publish();}
void Jump3DView::fanStand(int step) {if(const int count=int(m_fanStands.size()))fanGo(((m_fanPlace+step)%count+count)%count);}
void Jump3DView::fanGo(int stand)
{
    if(m_playback.role!=Fan || stand<0 || stand>=m_fanStands.size())return;
    m_playback.fan.stand=stand;++m_playback.fan.arrivals;publish();
}
void Jump3DView::fanArrived(const QVariantList &stands,int place) {m_fanStands=stands;m_fanPlace=place;emit fanMoved();}
void Jump3DView::fanRest() {fanUse(Horn,false);fanHop(false);flyStop();}
void Jump3DView::setFlying(bool flying)
{
    if(flying==m_playback.flying)return;
    m_playback.flying=flying;++m_playback.flyRevision;m_playback.flyYaw=m_playback.flyPitch=0;m_playback.flyFieldOfView=55;m_flyKeys.clear();flyStop();
    emit settingsChanged();
}
bool Jump3DView::flyKey(int key,bool pressed,bool fast)
{
    // Keys as in games: W, S, A, D or the arrows fly, Q and E (or Page Down and Page Up) go down and up.
    static const QSet<int> steering{Qt::Key_W,Qt::Key_S,Qt::Key_A,Qt::Key_D,Qt::Key_Q,Qt::Key_E,Qt::Key_Left,Qt::Key_Right,Qt::Key_Up,Qt::Key_Down,Qt::Key_PageUp,Qt::Key_PageDown};
    if((!m_playback.flying && m_playback.role!=Fan) || !steering.contains(key))return false;
    if(pressed)m_flyKeys.insert(key);else m_flyKeys.remove(key);
    const auto held=[this](int a,int b){return float(m_flyKeys.contains(a))-float(m_flyKeys.contains(b));};
    m_playback.flyMove=QVector3D(std::clamp(held(Qt::Key_D,Qt::Key_A)+held(Qt::Key_Right,Qt::Key_Left),-1.f,1.f),
                                 std::clamp(held(Qt::Key_E,Qt::Key_Q)+held(Qt::Key_PageUp,Qt::Key_PageDown),-1.f,1.f),
                                 std::clamp(held(Qt::Key_W,Qt::Key_S)+held(Qt::Key_Up,Qt::Key_Down),-1.f,1.f));
    m_playback.flyTurn=QPointF();m_playback.flyFast=fast;
    publish();wake();return true;
}
void Jump3DView::flyLook(double right,double up) {if(!m_playback.flying)return;m_playback.flyYaw+=right;m_playback.flyPitch+=up;publish();}
void Jump3DView::flyStop() {m_flyKeys.clear();m_playback.flyMove=QVector3D();m_playback.flyTurn=QPointF();m_playback.flyFast=false;publish();}
void Jump3DView::turnBy(double across,double up)
{
    auto &c=m_controls[slot()];const double side=c.mirrored?-1:1;
    if(freedom()==Travels){c.azimuth=std::remainder(c.azimuth+side*across,360.);c.elevation=qBound(lowestView,c.elevation+up,highestView);}
    else if(freedom()==Turns){c.turn=qBound(-1.4,c.turn+across/90*width()/std::max(1.,height()),1.4);c.tilt=qBound(-.8,c.tilt+up/55,.8);} // the jumper never leaves the picture
    else {c.around=std::remainder(c.around+across,360.);c.over=qBound(-60.,c.over+up,90.);} // a camera with a place of its own goes around the jumper
    controlChanged();
}
void Jump3DView::moveBy(double right,double up,double away)
{
    auto &c=m_controls[slot()];const double side=c.mirrored?-1:1;
    if(station()) {
        c.right=qBound(-25.,c.right+side*right*30.,25.);
        c.up=qBound(-12.,c.up+up*22.,60.);
        c.aside=qBound(-100.,c.aside+away,206.);
    }
    else if(freedom()==Travels){const double size=8.9*c.zoom;c.right=qBound(-25.,c.right+right*size,25.);c.up=qBound(-12.,c.up+up*size,25.);}
    else if(freedom()==Turns) {
        // One height of the picture is thirty metres of the hill, whatever its size.
        const double k=m_playback.hill?m_playback.hill->certificate().k:120,length=c.along<0 && m_playback.hill?std::max(40.,-m_playback.hill->start().x()):.9*k;
        c.along=qBound(-1.05,c.along+side*right*30/length,2.2);c.rise=qBound(.8,c.rise+up*22,60.);c.aside=std::max(-25.,c.aside+away);
    } else return;
    controlChanged();
}
void Jump3DView::setMirrored(bool mirrored)
{
    if(mirrored==control().mirrored || !mirrorable())return;
    m_controls[slot()].mirrored=mirrored;controlChanged();
}
void Jump3DView::resetView() {m_controls[slot()]=usualControl(slot());controlChanged();}
bool Jump3DView::viewChanged() const {return !same(control(),usualControl(slot()));}
void Jump3DView::updateClock()
{
    auto &e=m_playback.environment;
    e.solarMinute=-1;
    if(m_clockMinute<0 || !m_playback.hill)return;
    const auto &site=m_playback.hill->certificate();
    if(!e.date.isValid()){
        // An undated trial represents the middle of the chosen season.
        e.date=QDate(QDate::currentDate().year(),1+3*int(e.season),15);
        if(site.latitude.value_or(47)<0)e.date=e.date.addMonths(6);
    }
    e.solarMinute=e.localToSolar(m_clockMinute,site);
    const auto sun=Jump3D::Surroundings::sunAt(site.latitude.value_or(47),site.bearing,"noon",e.season,{},e.date,e.solarMinute);
    const float h=sun.y();
    const bool am=e.solarMinute<720;
    m_playback.scenery=h<-.10f?"night":h<=0?"dusk":h<.15f?(am?"dawn":"golden"):
        e.solarMinute<540?"morning":e.solarMinute<660?"day":e.solarMinute<780?"noon":
        e.solarMinute<930?"early":"afternoon";
}

void Jump3DView::setScenery(const QString &scenery)
{
    const QString id=Jump3D::Scenery::byId(scenery).id;if(id==m_playback.scenery && m_clockMinute<0)return;
    m_clockMinute=-1;
    QSettings().remove("quickUi/jump3d/clockMinute");
    m_playback.environment.solarMinute=-1;
    m_playback.environment.date=m_byDate?m_date:QDate();
    m_playback.scenery=id;QSettings().setValue("quickUi/jump3d/scenery",id);publish();emit settingsChanged();
}
QVariantMap Jump3DView::environment() const
{
    const auto &e=m_playback.environment;
    return {{"clockMinute",m_clockMinute},{"mapped",m_playback.hill && Jump3D::Surroundings::available(m_playback.hill->certificate().mapId())},
            {"scan",m_playback.hill?Jump3D::Surroundings::scanCredit(m_playback.hill->certificate().mapId()):QString()},
            {"photo",m_playback.hill?Jump3D::Surroundings::photoCredit(m_playback.hill->certificate().mapId()):QString()},{"season",e.season},{"weather",e.weather},{"snow",qRound(e.snow*100)},{"plastic",e.plastic},{"gale",qRound(e.gale*100)},{"fog",qRound(e.fog*100)},{"byDate",m_byDate && m_date.isValid()},{"dated",m_date.isValid()},{"date",m_date}};
}
void Jump3DView::setEnvironment(const QString &key,const QVariant &value)
{
    QSettings settings;
    if(key=="clockMinute"){
        m_clockMinute=qBound(0,value.toInt(),1439);
        settings.setValue("quickUi/jump3d/clockMinute",m_clockMinute);
        updateClock();publish();emit settingsChanged();return;
    }
    if(key=="gale" || key=="fog") { // over every weather, also the one of the calendar
        const float share=float(qBound(0,value.toInt(),100))/100;(key=="gale"?m_gale:m_fog)=share;settings.setValue("quickUi/jump3d/"+key,qRound(share*100));
        applyEnvironment();return;
    }
    if(key=="byDate") {
        m_byDate=value.toBool();settings.setValue("quickUi/jump3d/environmentByDate",m_byDate);
        if(!m_byDate)m_chosenEnvironment=m_playback.environment;
        else if(m_date.isValid())m_chosenEnvironment.weather=m_datedEnvironment.weather; // go on from what is on the screen
    } else if(key=="weather")m_chosenEnvironment.weather=qBound(0,value.toInt(),int(Jump3D::Environment::WeatherCount)-1);
    else {
        // An own choice of the surroundings ends following the calendar.
        if(m_byDate && m_date.isValid()){m_byDate=false;settings.setValue("quickUi/jump3d/environmentByDate",false);}
        m_chosenEnvironment=m_playback.environment; // go on from what is on the screen
        if(key=="season") {
            // Starts with what is usual in this part of the year; surface and snow can be changed afterwards.
            constexpr int months[]{1,3,7,10},days[]{15,25,15,15};const int season=qBound(0,value.toInt(),3),weather=m_chosenEnvironment.weather;
            m_chosenEnvironment=Jump3D::Environment::at(months[season],days[season]);m_chosenEnvironment.weather=weather;
            if((m_chosenEnvironment.plastic && Jump3D::Environment::needsSnow(weather)) || (weather==Jump3D::Environment::Heat && season!=Jump3D::Environment::Summer))m_chosenEnvironment.weather=Jump3D::Environment::Dry;
        }
        else if(key=="snow")m_chosenEnvironment.snow=float(qBound(0.,value.toDouble(),100.)/100);
        else if(key=="plastic")m_chosenEnvironment.plastic=value.toBool();
        else return;
    }
    const auto &e=m_chosenEnvironment;settings.setValue("quickUi/jump3d/environment",QStringList{QString::number(e.season),QString::number(e.weather),QString::number(qRound(e.snow*100)),QString::number(int(e.plastic))});
    applyEnvironment();
}
void Jump3DView::applyPreparedLook()
{
    // Chosen on the screen before this competition; the next one begins with its own usual weather again.
    const auto look=qApp->property("look3D");if(look.isValid())m_chosenEnvironment.weather=qBound(0,look.toInt(),int(Jump3D::Environment::WeatherCount)-1);
}
void Jump3DView::setDate(const QDate &date,const Jump3D::HillCertificate *site)
{
    const auto local=Jump3D::Environment::at(date,site);
    if(date==m_date && local==m_datedEnvironment)return;
    m_datedEnvironment=local;
    // Every competition starts with the usual weather of its day.
    m_date=date;if(m_byDate && date.isValid())m_chosenEnvironment.weather=local.weather;
    applyPreparedLook();
    applyEnvironment();
}
void Jump3DView::setOutfit(const QVariantMap &colours)
{
    if(colours==m_outfit)return;
    m_outfit=colours;m_playback.outfit=Jump3D::Outfit::from(colours);publish();emit outfitChanged();
}

void Jump3DView::applyEnvironment()
{
    auto wanted=m_chosenEnvironment;
    if(m_byDate && m_date.isValid()){wanted=m_datedEnvironment;wanted.weather=m_chosenEnvironment.weather;}
    if(!m_byDate)wanted.date={};
    wanted.solarMinute=-1;
    wanted.gale=m_gale;wanted.fog=m_fog;wanted=wanted.suited();
    const auto previous=m_playback.environment;
    m_playback.environment=wanted;
    updateClock();
    const bool changed=previous!=m_playback.environment;
    if(changed)publish();
    applyCrowd();emit settingsChanged();
}
void Jump3DView::setWindTrails(bool shown)
{
    if(shown==m_playback.windTrails)return;
    m_playback.windTrails=shown;QSettings().setValue("quickUi/jump3d/windTrails",shown);publish();emit settingsChanged();
}
void Jump3DView::setCrowd(int level)
{
    level=qBound(0,level,100);if(level==m_playback.crowd && !m_crowdByContest)return;
    QSettings settings;m_chosenCrowd=level;m_crowdByContest=false;settings.setValue("quickUi/jump3d/crowdSize",level);settings.setValue("quickUi/jump3d/crowdByContest",false);
    applyCrowd();emit settingsChanged();
}
void Jump3DView::setCrowdByContest(bool chosen)
{
    if(chosen==m_crowdByContest)return;
    QSettings settings;m_crowdByContest=chosen;settings.setValue("quickUi/jump3d/crowdByContest",chosen);
    if(!chosen){m_chosenCrowd=m_playback.crowd;settings.setValue("quickUi/jump3d/crowdSize",m_chosenCrowd);} // go on from what is on the screen
    applyCrowd();emit settingsChanged();
}
void Jump3DView::setImportance(double share) {m_importance=std::clamp(share,.1,1.);applyCrowd();}
void Jump3DView::applyCrowd()
{
    int level=m_chosenCrowd;
    if(m_crowdByContest) {
        const bool summer=m_playback.environment.plastic || m_playback.environment.season==Jump3D::Environment::Summer;
        level=int(std::lround(Jump3D::usualTurnout(m_host,m_playback.hill?m_playback.hill->certificate().hs:140,summer)*m_importance));
    }
    if(level==m_playback.crowd)return;
    m_playback.crowd=level;if(m_playback.hill)publish();
    emit settingsChanged();
}
void Jump3DView::setCrowdVolume(int volume)
{
    volume=qBound(0,volume,100);if(volume==m_crowdVolume)return;
    m_crowdVolume=volume;if(volume>0)m_volumeBefore=volume;
    QSettings().setValue("quickUi/jump3d/crowdVolume",volume);emit settingsChanged();
}
bool Jump3DView::soundPlaying() const {return m_sound && m_sound->playing();}
void Jump3DView::setJumperVolume(int volume)
{
    volume=qBound(0,volume,100);if(volume==m_jumperVolume)return;
    m_jumperVolume=volume;if(volume>0)m_jumperBefore=volume;
    QSettings().setValue("quickUi/jump3d/jumperVolume",volume);emit settingsChanged();
}
void Jump3DView::setWeatherVolume(int volume)
{
    volume=qBound(0,volume,100);if(volume==m_weatherVolume)return;
    m_weatherVolume=volume;if(volume>0)m_weatherBefore=volume;
    QSettings().setValue("quickUi/jump3d/weatherVolume",volume);emit settingsChanged();
}
void Jump3DView::toggleSound()
{
    // All come back as they were, also when one of them had been silent before.
    if(const int crowd=m_crowdVolume,jumper=m_jumperVolume,weather=m_weatherVolume;crowd>0 || jumper>0 || weather>0) {
        setCrowdVolume(0);setJumperVolume(0);setWeatherVolume(0);m_volumeBefore=crowd;m_jumperBefore=jumper;m_weatherBefore=weather;
    } else {setCrowdVolume(m_volumeBefore);setJumperVolume(m_jumperBefore);setWeatherVolume(m_weatherBefore);}
}
Jump3D::WeatherMood Jump3DView::weatherMood() const
{
    using E=Jump3D::Environment;Jump3D::WeatherMood mood;const auto &p=m_playback;const auto &e=p.environment;
    mood.volume=float(m_weatherVolume)/100;mood.still=p.paused;mood.summer=e.plastic || (e.snow<.2f && e.season!=E::Winter);
    const auto air=e.felt();mood.rain=air.wet?std::min(1.8f,air.fall/1.5f):0.f;mood.snow=E::needsSnow(e.weather) && air.frost<=0?std::min(1.3f,air.fall*.4f):0.f;
    mood.fog=std::max(e.weather==E::Fog?1.f:air.sea*.8f,e.fog);mood.heat=air.heat;mood.frost=air.frost;mood.night=p.scenery=="night" || p.scenery=="dusk";
    if(air.thunder>0 && !p.paused) { // the thunder follows the lightning of the picture
        const auto bolt=Jump3D::Lightning::last(clockExact()/1000);if(bolt.number>0 && bolt.since>=bolt.delay() && bolt.since<bolt.delay()+1.5){mood.thunder=bolt.number;mood.close=bolt.close;}
    }
    mood.wind=1.2f; // a quiet day, when nothing is known
    if(p.animation) { // the same wind that the jumper meets, along the whole hill
        const double k=p.animation->script().k,t=p.waiting?std::fmod(clockMilliseconds()/1000.,3600.):std::max(0.,now());double sum=0;
        for(double part:{.15,.5,.85}){const auto wind=p.animation->windAt(part*k,t);sum+=std::hypot(wind.head,wind.cross);}
        mood.wind=float(sum/3);
    }
    mood.wind+=air.blow;
    return mood;
}
Jump3D::CrowdMood Jump3DView::crowdMood() const
{
    Jump3D::CrowdMood mood;const auto &p=m_playback;
    mood.people=p.crowd>0?m_spectators:0;mood.volume=float(m_crowdVolume)/100;mood.quiet=p.paused;
    mood.amid=!p.celebration && (p.role==Fan || (p.role==Viewer && Jump3D::CameraChoice::amid(p.cameras.whole)))?1.f:0.f; // a camera among the people hears them up close
    if(p.audience && p.favourite>=0 && p.favourite<p.audience->shares.size()) {
        const auto &shares=p.audience->shares;mood.own=std::sqrt(shares[p.favourite]/std::max(.01f,*std::max_element(shares.cbegin(),shares.cend())));
        mood.home=!m_host.isEmpty() && m_favourite==m_host;mood.supporters=Jump3D::supportersOf(m_favourite);
    }
    if(p.programme.on) {
        const auto shot=p.programme.shot;mood.cheer=shot==Jump3D::ProgrammeShot::Fans?.58f:shot==Jump3D::ProgrammeShot::Stands?.34f:.22f;mood.own=0;
        if(const auto &a=p.programme.forerunner){const double t=p.programme.from+double(clockMilliseconds()-p.programme.started)/1000;mood.cheer=std::max(mood.cheer,float(Jump3D::excitement(a.get(),a->at(std::max(0.,t)),-1)));mood.applause=Jump3D::applauds(a.get(),a->at(std::max(0.,t)));}
        return mood;
    }
    if(p.celebration){mood.ceremony=mood.applause=true;mood.cheer=now()<9?.96f:.72f;return mood;}
    if(!p.animation || !p.running){mood.cheer=.14f;mood.own=0;return mood;}
    const double t=std::max(0.,now());const auto frame=p.waiting?Jump3D::Frame():p.animation->at(t);
    mood.cheer=p.waiting?.12f:float(Jump3D::excitement(p.animation.get(),frame,p.toBeat));
    mood.applause=!p.waiting && Jump3D::applauds(p.animation.get(),frame);
    mood.waiting=p.waiting || frame.phase==Jump3D::Phase::Waiting || frame.phase==Jump3D::Phase::Inrun;
    if(mood.waiting)mood.cheer+=(mood.home?.20f:.07f)*mood.own; // they call their athlete
    if(frame.phase==Jump3D::Phase::Flight) {
        const auto &s=p.animation->script();mood.flight=float(std::clamp((frame.distance-.35*s.k)/(s.hs-.35*s.k),0.,1.));mood.flight*=mood.flight;
    }
    return mood;
}
void Jump3DView::updateSound()
{
    // Inside a widget the scene has a window of its own that is never shown: ask the real one.
    const QWindow *shown=window()?QQuickRenderControl::renderWindowFor(window()):nullptr;if(!shown)shown=window();
    const bool heard=((m_crowdVolume>0 && m_playback.crowd>0) || m_jumperVolume>0 || m_weatherVolume>0) && m_ready && isVisible() && shown && shown->isVisible() && !(shown->windowStates()&Qt::WindowMinimized);
    if(!heard) {
        if(!m_sound)return;
        // Fades out before the sound card is released.
        if(!m_silent.isValid())m_silent.start();
        if(m_silent.elapsed()<450){auto mood=crowdMood();mood.volume=0;m_sound->mixer().set(mood);m_sound->jumper().play(m_score,now(),false,m_ear,0);auto weather=weatherMood();weather.volume=0;m_sound->weather().set(weather);return;}
        m_sound.reset();m_silent.invalidate();return;
    }
    m_silent.invalidate();
    if(!m_sound){m_sound=std::make_unique<Jump3DSound>();m_sound->open();}
    if(m_sound->failed()!=m_soundMissing){m_soundMissing=m_sound->failed();emit spectatorsChanged();}
    if(m_jingleWaits && m_sound->playing()){const bool entrance=m_jingleWaits==1;m_jingleWaits=0;if(m_playback.programme.on)jingle(entrance);}
    m_sound->mixer().set(crowdMood());m_sound->weather().set(weatherMood());
    const auto jump=m_playback.celebration || m_playback.programme.on?nullptr:m_playback.animation;
    if(jump!=m_scoreOf){m_scoreOf=jump;m_score=jump?Jump3D::JumpScore::of(*jump,m_playback.environment.plastic):nullptr;}
    m_sound->jumper().play(m_score,m_playback.waiting?0:now(),jump && m_playback.running && !m_playback.paused && !m_playback.waiting,m_ear,float(m_jumperVolume)/100);
    // Moments that are heard once. Going to the result or starting a replay skips them.
    const auto &p=m_playback;const double t=now();if(p.programme.on){m_heardRevision=-1;return;}
    if(p.revision!=m_heardRevision){m_heardRevision=p.revision;m_heard=t;return;}
    const double before=m_heard;m_heard=t;if(t<=before || p.paused || p.waiting)return;
    using Mixer=Jump3D::CrowdMixer;int events=0;
    if(p.celebration) {
        if(before<.6 && t>=.6)events|=Mixer::Landed|Mixer::TookLead;
        if(!p.reducedMotion && Jump3D::Ceremony::bangs(before,t)>0)events|=Mixer::Bang;
    } else if(p.animation && p.running) {
        const auto &s=p.animation->script();const double landing=p.animation->landing()+.12;
        if(before<landing && t>=landing)events|=s.landing==Jump3D::Landing::Fall?int(Mixer::Fell):Mixer::Landed|(p.toBeat>0 && s.distance>=p.toBeat?int(Mixer::TookLead):0);
    }
    if(events)m_sound->mixer().happen(events);
}
void Jump3DView::setAudience(const QStringList &athletes,const QString &home)
{
    QMap<QString,int> counts;for(const auto &code:athletes)if(!code.isEmpty())++counts[CountryCodes::toIso(code).toUpper()];
    const QString host=CountryCodes::toIso(home).toUpper();if(!host.isEmpty())counts[host]+=3+int(athletes.size())/4;
    QString key;for(auto i=counts.cbegin();i!=counts.cend();++i)key+=i.key()+QString::number(i.value())+' ';
    if(host!=m_host){m_host=host;applyCrowd();}
    if(key==m_audienceKey)return;
    m_audienceKey=key;m_nations.clear();
    auto order=counts.keys();std::stable_sort(order.begin(),order.end(),[&](const QString &a,const QString &b){return counts[a]>counts[b];});
    auto audience=std::make_shared<Jump3D::Audience>();
    for(const auto &code:std::as_const(order)) {
        if(audience->flags.size()==Jump3D::Audience::most)break;
        const QImage flag=CountryFlagsManager::getFlagPixmap(code.toLower()).toImage();if(flag.isNull())continue;
        m_nations.append(code);audience->flags.append(flag);audience->shares.append(std::sqrt(float(counts[code]))); // small teams bring people too
    }
    m_playback.audience=audience->flags.isEmpty()?nullptr:audience;publish();
}
void Jump3DView::setFavourite(const QString &country)
{
    m_favourite=CountryCodes::toIso(country).toUpper();
    const int favourite=int(m_nations.indexOf(m_favourite));if(favourite==m_playback.favourite)return;
    m_playback.favourite=favourite;publish();
}
void Jump3DView::setFullResolution(bool on)
{
    if(on==m_playback.fullResolution)return;
    m_playback.fullResolution=on;QSettings().setValue("quickUi/jump3d/fullResolution",on);publish();emit settingsChanged();
}

void Jump3DView::setQuality(int quality)
{
    quality=qBound(0,quality,3);if(quality==m_playback.quality)return;
    m_playback.quality=quality;QSettings().setValue("quickUi/jump3d/quality",quality);publish();emit settingsChanged();
}
QVariantMap Jump3DView::conditions() const
{
    return {{"sections",m_windSections},{"forecast",m_windForecast},{"toBeat",m_playback.toBeat},{"toAdvance",m_playback.toAdvance}};
}
void Jump3DView::setStandingsShown(bool shown)
{
    if(shown==m_standingsShown)return;
    m_standingsShown=shown;QSettings().setValue("quickUi/jump3d/standings",shown);emit settingsChanged();
}
void Jump3DView::setConditionsShown(bool shown)
{
    if(shown==m_conditionsShown)return;
    m_conditionsShown=shown;QSettings().setValue("quickUi/jump3d/conditions",shown);emit settingsChanged();
}
void Jump3DView::setMotionBlur(bool shown)
{
    if(shown==m_playback.motionBlur)return;
    m_playback.motionBlur=shown;QSettings().setValue("quickUi/jump3d/motionBlur",shown);publish();emit settingsChanged();
}
void Jump3DView::setFlightGraphics(bool shown)
{
    if(shown==m_flightGraphics)return;
    m_flightGraphics=shown;QSettings().setValue("quickUi/jump3d/flightGraphics",shown);emit settingsChanged();
}
void Jump3DView::setReplayStyle(int style)
{
    style=qBound(0,style,ReplayStyleCount-1);if(style==m_replayStyle)return;
    m_replayStyle=style;QSettings().setValue("quickUi/jump3d/replayStyle",style);emit settingsChanged();
}
void Jump3DView::setAutoReplay(bool automatic)
{
    if(automatic==m_autoReplay)return;
    m_autoReplay=automatic;QSettings().setValue("quickUi/jump3d/autoReplay",automatic);emit settingsChanged();
}
void Jump3DView::setReducedMotion(bool reduced) {if(reduced!=m_playback.reducedMotion){m_playback.reducedMotion=reduced;publish();emit settingsChanged();}}

void Jump3DView::frameArrived(QSize rendered,int spectators,const Jump3D::Ear &ear)
{
    m_ear=ear;
    if(spectators!=m_spectators){m_spectators=spectators;emit spectatorsChanged();}
    if(!m_ready){m_ready=true;emit stateChanged();
        if(m_playback.running && !m_playback.paused){m_playback.started=clockMilliseconds();publish();}
        if(m_playback.programme.on){m_playback.programme.started=clockMilliseconds();publish();}
    }
    ++m_counted;
    if(!m_second.isValid())m_second.start();
    if(m_second.elapsed()>1000){m_framesPerSecond=m_counted*1000./m_second.restart();m_counted=0;m_pictureSize=rendered;emit measured();}
    update();
}

#if QT_VERSION >= QT_VERSION_CHECK(6,0,0)
void Jump3DView::geometryChange(const QRectF &now,const QRectF &before) {QQuickItem::geometryChange(now,before);resizePicture();}
#else
void Jump3DView::geometryChanged(const QRectF &now,const QRectF &before) {QQuickItem::geometryChanged(now,before);resizePicture();}
#endif

void Jump3DView::resizePicture()
{
    const qreal ratio=window()?window()->effectiveDevicePixelRatio():1;
    QSizeF size=QSizeF(width(),height())*ratio;const double limit=3840.*2160;
    if(size.width()*size.height()>limit)size*=std::sqrt(limit/(size.width()*size.height()));
    const QSize wanted(qRound(size.width()),qRound(size.height())); // exactly the pixels of the screen
    if(wanted!=m_playback.size && wanted.width()>31 && wanted.height()>31){m_playback.size=wanted;publish();}
    followScreen();
}

void Jump3DView::itemChange(ItemChange change,const ItemChangeData &value)
{
    QQuickItem::itemChange(change,value);
    if(change==ItemSceneChange){if(value.window)resizePicture();else stopThread();}
}

QSGNode *Jump3DView::updatePaintNode(QSGNode *old,UpdatePaintNodeData *)
{
    auto *node=static_cast<QSGSimpleTextureNode *>(old);
    const Jump3D::Picture picture=m_thread?m_thread->take():Jump3D::Picture();
    if(!picture.isNull()) {
        QSGTexture *texture=nullptr;
        if(!picture.texture)texture=window()->createTextureFromImage(picture.image,QQuickWindow::TextureIsOpaque);
#if QT_VERSION >= QT_VERSION_CHECK(6,0,0)
        else texture=QNativeInterface::QSGOpenGLTexture::fromNative(picture.texture,window(),picture.size,QQuickWindow::TextureIsOpaque);
#else
        else {const uint id=picture.texture;texture=window()->createTextureFromNativeObject(QQuickWindow::NativeObjectTexture,&id,0,picture.size,QQuickWindow::TextureIsOpaque);}
#endif
        if(texture) {
            if(!node){node=new QSGSimpleTextureNode;node->setOwnsTexture(true);node->setFiltering(QSGTexture::Linear);}
            node->setTexture(texture); // the previous one is released by the node
        }
    }
    if(node && node->texture())node->setRect(boundingRect());
    return node && node->texture()?node:nullptr;
}
