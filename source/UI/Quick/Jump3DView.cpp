#include "Jump3DView.h"
#include <QDir>
#include <QFileInfo>
#include <QOpenGLContext>
#include <QQuickWindow>
#include <QSGSimpleTextureNode>
#include <QSettings>
#include <algorithm>
#include <cmath>
#include "../../global/UserDataPaths.h"

namespace {
qint64 clockMilliseconds() {static QElapsedTimer clock=[]{QElapsedTimer t;t.start();return t;}();return clock.elapsed();}
// How long the idle jumper waits at the beam before a jump begins to play.
constexpr double leadIn=.4;
// Limits of a camera changed by the viewer.
constexpr double lowestView=-20,highestView=85;
double boundedZoom(double zoom) {return std::isfinite(zoom) && zoom>0?std::clamp(zoom,.3,3.):1;}
}

// Owns the OpenGL context and draws whenever the previous picture has been taken by Qt Quick.
class Jump3DThread final : public QThread {
public:
    Jump3DThread(Jump3DView *view,QOffscreenSurface *surface):m_view(view),m_surface(surface) {}
    void set(const Jump3DPlayback &playback) {QMutexLocker lock(&m_mutex);m_playback=playback;m_wake.wakeAll();}
    QImage take() {QMutexLocker lock(&m_mutex);QImage image;image.swap(m_image);m_taken=true;m_wake.wakeAll();return image;}
    void finish() {{QMutexLocker lock(&m_mutex);m_stop=true;m_wake.wakeAll();}wait();}
private:
    void fail(const QString &error)
    {
        QMetaObject::invokeMethod(m_view,[view=m_view,error]{view->m_error=error;emit view->stateChanged();},Qt::QueuedConnection);
    }
    void run() override
    {
        QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);format.setDepthBufferSize(24);
        QOpenGLContext context;context.setFormat(format);
        if(!context.create() || !context.makeCurrent(m_surface)){fail("OpenGL");return;}
        {
            Jump3D::Renderer renderer;QString error;
            if(!renderer.initialize(error)) {qWarning().noquote()<<"3D preview:"<<error;fail("OpenGL");context.doneCurrent();return;}
            loop(renderer);
        }
        context.doneCurrent();
    }
    void loop(Jump3D::Renderer &renderer)
    {
        Jump3D::CameraDirector director;std::shared_ptr<const Jump3D::HillGeometry> hill;std::shared_ptr<const Jump3D::JumpAnimation> animation;
        int revision=-1;qint64 previous=clockMilliseconds(),adjusted=previous;float scale=1;
        for(;;) {
            Jump3DPlayback p;
            {
                QMutexLocker lock(&m_mutex);
                while(!m_stop && (!m_taken || !m_playback.hill || m_playback.size.isEmpty()))m_wake.wait(&m_mutex);
                if(m_stop)return;
                p=m_playback;m_taken=false;
            }
            if(p.hill!=hill){hill=p.hill;renderer.setHill(*hill);director.setScene(renderer.hillScene(),*hill);revision=-1;previous=clockMilliseconds();}
            if(p.animation!=animation || p.revision!=revision){animation=p.animation;revision=p.revision;renderer.setAnimation(animation.get());director.restart();}
            // Never faster than 60 pictures a second, half of that once the jumper stands.
            const bool calm=!p.running || (animation && p.from+(clockMilliseconds()-p.started)/1000.>animation->duration());
            const qint64 pace=calm?32:15;
            if(const qint64 spent=clockMilliseconds()-previous;spent<pace)QThread::msleep(quint32(pace-spent));
            const qint64 moment=clockMilliseconds();const double seconds=std::clamp((moment-previous)/1000.,0.,.1);previous=moment;
            Jump3D::Scene scene;scene.scenery=p.scenery;scene.windTrails=p.windTrails && p.running;scene.reducedMotion=p.reducedMotion;scene.number=p.number;scene.toBeat=p.toBeat;scene.toAdvance=p.toAdvance;
            const double time=p.from+(moment-p.started)/1000.;
            if(animation)scene.frame=animation->at(p.running?std::max(0.,time):0);
            else scene.frame.position=QVector3D(float(hill->start().x()),float(hill->start().y()),0);
            scene.skier=animation?animation->skier(scene.frame):Jump3D::solvePose(scene.frame.pose,scene.frame.position);
            const double aspect=double(p.size.width())/p.size.height();
            scene.view=p.running && animation?director.update(p.camera,*animation,scene.frame,scene.skier,aspect,seconds,p.control):director.overview(p.reducedMotion?0:moment/1000.,p.control.zoom);
            if(!p.running)scene.frame.time=moment/1000.; // flags and snow keep moving
            renderer.setQuality(scale);renderer.setSamples(p.quality==Jump3DView::Highest?8:4);renderer.setMotionBlur(p.motionBlur?.5f:0);
            const QImage image=renderer.render(scene,p.size,seconds);
            const double pixels=double(p.size.width())*p.size.height();
            // The first two levels keep the picture fluid on slower graphics cards: fewer pixels
            // instead of fewer frames. The higher ones always draw every pixel.
            if(p.quality>=Jump3DView::High)scale=p.quality==Jump3DView::High?1:float(std::clamp(std::sqrt(9.6e6/pixels),1.,1.5));
            else {
                const double budget=p.quality==Jump3DView::Smooth?13:30;
                const float ceiling=p.quality==Jump3DView::Smooth?float(std::min(1.,std::sqrt(2.1e6/pixels))):1,floor=ceiling*(p.quality==Jump3DView::Smooth?.55f:.72f);
                float wanted=std::clamp(scale,floor,ceiling);
                if(moment-adjusted>700 && renderer.gpuMilliseconds()>0) {
                    const double load=renderer.gpuMilliseconds();
                    if(load>budget)wanted=std::max(floor,wanted*float(std::sqrt(budget*.88/load)));else if(load<budget*.65)wanted=std::min(ceiling,wanted*1.12f);
                    if(std::abs(wanted-scale)<.04f && wanted!=ceiling)wanted=scale;
                    adjusted=moment;
                }
                scale=std::clamp(wanted,floor,ceiling);
            }
            {
                QMutexLocker lock(&m_mutex);
                if(image.isNull()){m_taken=true;continue;}
                m_image=image;
            }
            QMetaObject::invokeMethod(m_view,[view=m_view,rendered=renderer.renderSize()]{view->frameArrived(rendered);},Qt::QueuedConnection);
        }
    }
    Jump3DView *m_view;
    QOffscreenSurface *m_surface;
    QMutex m_mutex;
    QWaitCondition m_wake;
    Jump3DPlayback m_playback;
    QImage m_image;
    bool m_stop=false,m_taken=true;
};

const Jump3D::CertificateLibrary &Jump3DView::certificates()
{
    // Further hills: one certificate file each, without changing the program.
    static const Jump3D::CertificateLibrary library(QDir(UserDataPaths::packs()).absoluteFilePath("HillCertificates"));
    return library;
}

Jump3DView::Jump3DView(QQuickItem *parent):QQuickItem(parent)
{
    setFlag(ItemHasContents);
    const QSettings settings;
    m_playback.scenery=Jump3D::Scenery::byId(settings.value("quickUi/jump3d/scenery","night").toString()).id;
    m_playback.camera=Jump3D::CameraKind(qBound(0,settings.value("quickUi/jump3d/camera",0).toInt(),CameraCount-1));
    for(int i=0;i<CameraCount;++i) {
        const auto stored=settings.value(QString("quickUi/jump3d/view%1").arg(i)).toStringList();auto &control=m_controls[i];if(stored.size()!=4)continue;
        control.zoom=boundedZoom(stored[0].toDouble());control.mirrored=i!=FirstPerson && stored[1].toInt()==1;
        if(i==Free){control.azimuth=std::remainder(stored[2].toDouble(),360.);control.elevation=qBound(lowestView,stored[3].toDouble(),highestView);}
    }
    m_playback.control=m_controls[int(m_playback.camera)];
    m_playback.quality=qBound(0,settings.value("quickUi/jump3d/quality",int(Clear)).toInt(),3);
    m_playback.motionBlur=settings.value("quickUi/jump3d/motionBlur",false).toBool();
    m_playback.windTrails=settings.value("quickUi/jump3d/windTrails",true).toBool();
    m_conditionsShown=settings.value("quickUi/jump3d/conditions",true).toBool();
    m_timer.setInterval(33);connect(&m_timer,&QTimer::timeout,this,&Jump3DView::tick);
}

Jump3DView::~Jump3DView() {stopThread();}

void Jump3DView::ensureThread()
{
    if(m_thread || !m_error.isEmpty() || !window() || !m_playback.hill)return;
    if(!QOpenGLContext::supportsThreadedOpenGL()){m_error="OpenGL";emit stateChanged();return;}
    QSurfaceFormat format;format.setVersion(3,3);format.setProfile(QSurfaceFormat::CoreProfile);format.setDepthBufferSize(24);
    m_surface=std::make_unique<QOffscreenSurface>();m_surface->setFormat(format);m_surface->create();
    if(!m_surface->isValid()){m_error="OpenGL";emit stateChanged();return;}
    m_thread=new Jump3DThread(this,m_surface.get());m_thread->setObjectName("Jump3D");m_thread->set(m_playback);m_thread->start();
}

void Jump3DView::stopThread()
{
    if(!m_thread)return;
    m_thread->finish();delete m_thread;m_thread=nullptr;m_surface.reset();
}

void Jump3DView::publish() {ensureThread();if(m_thread)m_thread->set(m_playback);}

double Jump3DView::now() const {return m_playback.from+(clockMilliseconds()-m_playback.started)/1000.;}

void Jump3DView::play(const Jump3D::JumpScript &script,const Jump3D::HillCertificate &hill,const QString &number,double toBeat,double toAdvance,const QVariantList &windSections,double windForecast)
{
    m_windSections=windSections;m_windForecast=windForecast;
    if(!m_playback.hill || m_playback.hill->certificate().id!=hill.id)
        m_playback.hill=std::make_shared<Jump3D::HillGeometry>(hill);
    m_playback.number=number;m_playback.toBeat=toBeat;m_playback.toAdvance=toAdvance;m_replay=false;m_called=true;
    if(script.distance<=0) {
        m_playback.animation.reset();m_playback.running=false;m_finished=true;m_cue=Stopped;m_phase=int(Jump3D::Phase::Waiting);++m_playback.revision;
        m_timer.stop();publish();emit stateChanged();emit telemetryChanged();return;
    }
    auto prepared=script;prepared.distance=std::clamp(script.distance,8.,double(hill.hs)*1.28);
    m_playback.animation=std::make_shared<Jump3D::JumpAnimation>(prepared,*m_playback.hill);
    startPlayback(std::max(0.,m_playback.animation->departure()-leadIn-1.2));
}

void Jump3DView::showHill(const Jump3D::HillCertificate &hill)
{
    m_windSections.clear();m_playback.toBeat=m_playback.toAdvance=-1;
    m_playback.hill=std::make_shared<Jump3D::HillGeometry>(hill);m_playback.animation.reset();m_playback.running=false;m_finished=false;m_called=false;++m_playback.revision;
    m_timer.stop();publish();emit stateChanged();
}

void Jump3DView::replay() {if(m_playback.animation){m_replay=true;startPlayback(std::max(0.,m_playback.animation->departure()-leadIn));}}

void Jump3DView::skipToResult()
{
    if(!m_playback.animation || !playing())return;
    m_playback.from=m_playback.animation->standstill()+.9;m_playback.started=clockMilliseconds();++m_playback.revision;publish();tick();
}

void Jump3DView::startPlayback(double from)
{
    m_playback.from=from;m_playback.started=clockMilliseconds();m_playback.running=true;++m_playback.revision;
    m_finished=false;m_cue=0;m_timer.start();publish();tick();emit stateChanged();
}

void Jump3DView::tick()
{
    if(!m_playback.animation || !m_playback.running)return;
    // Loading the hill takes a moment: the first jump starts when its picture appears.
    // Without OpenGL the time still passes, so that the competition can go on.
    if(!m_ready && m_error.isEmpty())return;
    const auto &a=*m_playback.animation;const double t=now();
    m_frame=a.at(std::max(0.,t));m_phase=int(m_frame.phase);emit telemetryChanged();
    const double moments[]{a.takeoff()+(a.landing()-a.takeoff())*.5,a.landing()+.15,a.standstill()+.9};
    while(m_cue<3 && t>=moments[m_cue]) {
        ++m_cue;if(m_cue==Stopped){m_finished=true;emit stateChanged();}
        emit cueReached(m_cue,m_replay);
    }
    if(t>a.duration()+2)m_timer.stop();
}

void Jump3DView::setCamera(int camera)
{
    camera=qBound(0,camera,CameraCount-1);if(camera==int(m_playback.camera))return;
    m_playback.camera=Jump3D::CameraKind(camera);m_playback.control=m_controls[camera];QSettings().setValue("quickUi/jump3d/camera",camera);publish();emit settingsChanged();
}
void Jump3DView::controlChanged()
{
    const int camera=int(m_playback.camera);const auto &c=m_playback.control;m_controls[camera]=c;
    QSettings().setValue(QString("quickUi/jump3d/view%1").arg(camera),QStringList{QString::number(c.zoom,'f',3),QString::number(int(c.mirrored)),QString::number(c.azimuth,'f',1),QString::number(c.elevation,'f',1)});
    publish();emit settingsChanged();
}
void Jump3DView::zoomBy(double steps) {m_playback.control.zoom=boundedZoom(m_playback.control.zoom*std::pow(2.,-steps*.2));controlChanged();}
void Jump3DView::turnBy(double across,double up)
{
    if(m_playback.camera!=Jump3D::CameraKind::Free)return;
    auto &c=m_playback.control;c.azimuth=std::remainder(c.azimuth+(c.mirrored?-across:across),360.);c.elevation=qBound(lowestView,c.elevation+up,highestView);controlChanged();
}
void Jump3DView::setMirrored(bool mirrored)
{
    if(mirrored==m_playback.control.mirrored || m_playback.camera==Jump3D::CameraKind::FirstPerson)return;
    m_playback.control.mirrored=mirrored;controlChanged();
}
void Jump3DView::resetView() {m_playback.control={};controlChanged();}
bool Jump3DView::viewChanged() const
{
    const Jump3D::CameraControl usual,&c=m_playback.control;
    return std::abs(c.zoom-usual.zoom)>.01 || c.mirrored!=usual.mirrored || std::abs(c.azimuth-usual.azimuth)>.5 || std::abs(c.elevation-usual.elevation)>.5;
}
void Jump3DView::setScenery(const QString &scenery)
{
    const QString id=Jump3D::Scenery::byId(scenery).id;if(id==m_playback.scenery)return;
    m_playback.scenery=id;QSettings().setValue("quickUi/jump3d/scenery",id);publish();emit settingsChanged();
}
void Jump3DView::setWindTrails(bool shown)
{
    if(shown==m_playback.windTrails)return;
    m_playback.windTrails=shown;QSettings().setValue("quickUi/jump3d/windTrails",shown);publish();emit settingsChanged();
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
void Jump3DView::setReducedMotion(bool reduced) {if(reduced!=m_playback.reducedMotion){m_playback.reducedMotion=reduced;publish();emit settingsChanged();}}

void Jump3DView::frameArrived(QSize rendered)
{
    if(!m_ready){m_ready=true;emit stateChanged();
        if(m_playback.running){m_playback.started=clockMilliseconds();publish();}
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
}

void Jump3DView::itemChange(ItemChange change,const ItemChangeData &value)
{
    QQuickItem::itemChange(change,value);
    if(change==ItemSceneChange){if(value.window)resizePicture();else stopThread();}
}

QSGNode *Jump3DView::updatePaintNode(QSGNode *old,UpdatePaintNodeData *)
{
    auto *node=static_cast<QSGSimpleTextureNode *>(old);
    const QImage image=m_thread?m_thread->take():QImage();
    if(!image.isNull()) {
        auto *texture=window()->createTextureFromImage(image,QQuickWindow::TextureIsOpaque);
        if(texture) {
            if(!node){node=new QSGSimpleTextureNode;node->setOwnsTexture(true);node->setFiltering(QSGTexture::Linear);}
            node->setTexture(texture); // the previous one is released by the node
        }
    }
    if(node && node->texture())node->setRect(boundingRect());
    return node && node->texture()?node:nullptr;
}
