#pragma once
#include "../../jump3d/Cameras.h"
#include <QElapsedTimer>
#include <QImage>
#include <QMutex>
#include <QOffscreenSurface>
#include <QQuickItem>
#include <QThread>
#include <QTimer>
#include <QVariantMap>
#include <QWaitCondition>
#include <memory>

// What the 3D view shows at the moment; shared with the drawing thread by value.
struct Jump3DPlayback {
    std::shared_ptr<const Jump3D::JumpAnimation> animation;
    std::shared_ptr<const Jump3D::HillGeometry> hill;
    qint64 started=0;                 // milliseconds of the common clock
    double from=0;                    // animation second at the start
    bool running=false;               // false: overview of the hill
    Jump3D::CameraKind camera=Jump3D::CameraKind::Broadcast;
    Jump3D::CameraControl control;    // of the chosen camera
    QString scenery="night",number="1";
    double toBeat=-1,toAdvance=-1;
    bool windTrails=true,reducedMotion=false,motionBlur=false;
    int quality=1;                    // Jump3DView::Quality
    QSize size;
    int revision=0;                   // changes with every new jump or replay
};

class Jump3DThread;

// Plays one finished jump in 3D. It knows nothing about the competition: it is given a
// script and reports the moments that the live coverage waits for.
class Jump3DView : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(bool ready READ ready NOTIFY stateChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(bool finished READ finished NOTIFY stateChanged)
    Q_PROPERTY(bool hasJump READ hasJump NOTIFY stateChanged)
    Q_PROPERTY(bool called READ called NOTIFY stateChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    Q_PROPERTY(int camera READ camera WRITE setCamera NOTIFY settingsChanged)
    Q_PROPERTY(double zoom READ zoom NOTIFY settingsChanged)
    Q_PROPERTY(bool mirrored READ mirrored WRITE setMirrored NOTIFY settingsChanged)
    Q_PROPERTY(bool viewChanged READ viewChanged NOTIFY settingsChanged)
    Q_PROPERTY(QString scenery READ scenery WRITE setScenery NOTIFY settingsChanged)
    Q_PROPERTY(bool windTrails READ windTrails WRITE setWindTrails NOTIFY settingsChanged)
    // Known before the jump: wind sections with the forecast, distances to lead and to advance.
    Q_PROPERTY(QVariantMap conditions READ conditions NOTIFY stateChanged)
    Q_PROPERTY(bool conditionsShown READ conditionsShown WRITE setConditionsShown NOTIFY settingsChanged)
    Q_PROPERTY(bool reducedMotion READ reducedMotion WRITE setReducedMotion NOTIFY settingsChanged)
    Q_PROPERTY(int quality READ quality WRITE setQuality NOTIFY settingsChanged)
    Q_PROPERTY(bool motionBlur READ motionBlur WRITE setMotionBlur NOTIFY settingsChanged)
    Q_PROPERTY(QSize pictureSize READ pictureSize NOTIFY measured)
    Q_PROPERTY(int phase READ phase NOTIFY telemetryChanged)
    Q_PROPERTY(double speed READ speed NOTIFY telemetryChanged)
    Q_PROPERTY(double height READ flightHeight NOTIFY telemetryChanged)
    Q_PROPERTY(double distance READ distance NOTIFY telemetryChanged)
    Q_PROPERTY(double headWind READ headWind NOTIFY telemetryChanged)
    Q_PROPERTY(double crossWind READ crossWind NOTIFY telemetryChanged)
    Q_PROPERTY(double framesPerSecond READ framesPerSecond NOTIFY measured)
public:
    enum Cue {MidFlight=1,Landed,Stopped};
    Q_ENUM(Cue)
    enum Quality {Smooth,Clear,High,Highest};
    Q_ENUM(Quality)
    enum Camera {Broadcast,Closeups,Chase,FirstPerson,Free,CameraCount};
    Q_ENUM(Camera)
    explicit Jump3DView(QQuickItem *parent=nullptr);
    ~Jump3DView() override;

    // A jump whose result is already known. Without distance (DNS, DSQ) only the hill is shown.
    void play(const Jump3D::JumpScript &script,const Jump3D::HillCertificate &hill,const QString &number,double toBeat,double toAdvance,const QVariantList &windSections={},double windForecast=0);
    void showHill(const Jump3D::HillCertificate &hill);
    Q_INVOKABLE void replay();
    Q_INVOKABLE void skipToResult(); // the jumper already stands on the outrun

    static const Jump3D::CertificateLibrary &certificates();

    bool ready() const {return m_ready;}
    bool playing() const {return m_playback.running && !m_finished;}
    bool finished() const {return m_finished;}
    bool hasJump() const {return bool(m_playback.animation);}
    bool called() const {return m_called;} // an athlete has been announced, also one that did not start
    QString error() const {return m_error;}
    int camera() const {return int(m_playback.camera);}
    void setCamera(int camera);
    // Every camera remembers its own distance and side; the free one also its direction.
    double zoom() const {return m_playback.control.zoom;}
    bool mirrored() const {return m_playback.control.mirrored;}
    void setMirrored(bool mirrored);
    bool viewChanged() const;
    Q_INVOKABLE void zoomBy(double steps); // positive: closer, one step of the mouse wheel
    Q_INVOKABLE void turnBy(double across,double up); // degrees, free camera only
    Q_INVOKABLE void resetView();
    QString scenery() const {return m_playback.scenery;}
    void setScenery(const QString &scenery);
    bool windTrails() const {return m_playback.windTrails;}
    void setWindTrails(bool shown);
    QVariantMap conditions() const;
    bool conditionsShown() const {return m_conditionsShown;}
    void setConditionsShown(bool shown);
    bool reducedMotion() const {return m_playback.reducedMotion;}
    void setReducedMotion(bool reduced);
    int quality() const {return m_playback.quality;}
    void setQuality(int quality);
    bool motionBlur() const {return m_playback.motionBlur;}
    void setMotionBlur(bool shown);
    QSize pictureSize() const {return m_pictureSize;}
    int phase() const {return m_phase;}
    double speed() const {return m_frame.speed*3.6;}
    double flightHeight() const {return m_frame.height;}
    double distance() const {return m_frame.distance;}
    double headWind() const {return m_frame.wind.head;}
    double crossWind() const {return m_frame.wind.cross;}
    double framesPerSecond() const {return m_framesPerSecond;}
signals:
    void stateChanged();
    void settingsChanged();
    void telemetryChanged();
    void measured();
    void cueReached(int cue,bool replay);
protected:
    QSGNode *updatePaintNode(QSGNode *node,UpdatePaintNodeData *) override;
#if QT_VERSION >= QT_VERSION_CHECK(6,0,0)
    void geometryChange(const QRectF &now,const QRectF &before) override;
#else
    void geometryChanged(const QRectF &now,const QRectF &before) override;
#endif
    void itemChange(ItemChange change,const ItemChangeData &value) override;
private:
    friend class Jump3DThread;
    void publish();
    void controlChanged();
    void ensureThread();
    void stopThread();
    void tick();
    void startPlayback(double from);
    void resizePicture();
    double now() const; // animation second
    void frameArrived(QSize rendered);
    Jump3DPlayback m_playback;
    Jump3D::CameraControl m_controls[CameraCount];
    Jump3DThread *m_thread=nullptr;
    std::unique_ptr<QOffscreenSurface> m_surface;
    QTimer m_timer;
    Jump3D::Frame m_frame;
    QString m_error;
    QVariantList m_windSections;
    double m_windForecast=0;
    bool m_conditionsShown=true;
    bool m_ready=false,m_finished=false,m_replay=false,m_called=false;
    int m_phase=0,m_cue=0,m_counted=0;
    double m_framesPerSecond=0;
    QSize m_pictureSize;
    QElapsedTimer m_second;
};
