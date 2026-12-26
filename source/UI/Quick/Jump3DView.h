#pragma once
#include "../../jump3d/Supporter.h"
#include "../../jump3d/Cameras.h"
#include "../../jump3d/Pair.h"
#include "../../jump3d/Programme.h"
#include "../../jump3d/CrowdSound.h"
#include "../../jump3d/WeatherSound.h"
#include "../../jump3d/JumperSound.h"
#include <QDate>
#include <QElapsedTimer>
#include <QImage>
#include <QHash>
#include <QMutex>
#include <QOffscreenSurface>
#include <QQuickItem>
#include <QSet>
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
    bool paused=false;                // the picture stands at the second "from"
    bool waiting=false;               // the athlete sits on the beam until the jump begins
    // Seconds of the jump, or with a plan of the replay, at a moment of the common clock.
    double position(double moment) const {return from+(paused?0:(moment-started)/1000.);}
    double second(double moment) const {return plan?plan->second(position(moment)):position(moment);}
    std::shared_ptr<const Jump3D::ReplayPlan> plan; // a television replay: its own shots and slow motion
    std::shared_ptr<const Jump3D::PairMeeting> meeting; QString partnerNumber; // the other athlete of a knockout pair waits at the bottom
    Jump3D::CameraChoice cameras;
    QString scenery="night",number="1";
    bool stylePortrait=false;
    Jump3D::FlightStyle portraitStyle;
    double portraitEntryStart=-1;
    static constexpr double defaultAzimuth=120,defaultElevation=45;
    double portraitAzimuth=defaultAzimuth,portraitElevation=defaultElevation,portraitZoom=1;
    Jump3D::Outfit outfit;            // of the jumper
    Jump3D::Environment environment;
    double toBeat=-1,toAdvance=-1;
    bool windTrails=true,reducedMotion=false,motionBlur=false;
    int crowd=60;                     // how many spectators came, see Jump3D::turnout()
    std::shared_ptr<const Jump3D::Audience> audience;int favourite=-1;
    std::shared_ptr<const Jump3D::Celebration> celebration; // the podium instead of a jump
    int quality=1;                    // Jump3DView::Quality
    bool fullResolution=false;        // every point of the window in every picture, however long it takes
    QSize size;
    double refreshRate=60;            // of the screen
    bool away=false;                  // another program is being used
    int revision=0;                   // changes with every new jump or replay
    // A camera of its own, flown with the keys and the mouse at any moment, independent of the jump.
    bool flying=false;int flyRevision=0; // a new revision starts where the picture is
    QVector3D flyMove;                // held directions: right, up, ahead, each -1..1
    QPointF flyTurn;                  // held turning: right, up, each -1..1
    double flyYaw=0,flyPitch=0;       // degrees turned with the mouse since the start
    double flyFieldOfView=55;bool flyFast=false;
    // The viewer takes part in the event: as a fan on the stands or as a judge in the tower.
    int role=0,booth=2;double roleZoom=1;Jump3D::SupporterWish fan;
    // The pictures behind the cards of a preview or of a break, in place of the jump.
    struct Programme {
        bool on=false;Jump3D::ProgrammeShot shot=Jump3D::ProgrammeShot::Approach;quint32 seed=1;int revision=0;qint64 started=0;
        std::shared_ptr<const Jump3D::JumpAnimation> forerunner;double from=0; // second of the forerunner's jump when the shot began
    } programme;
    int judgeCamera=0;Jump3D::CameraControl judgeControl; // what the judge looks through, turned with the mouse
};

class Jump3DThread;
class Jump3DSound;

// Plays one finished jump in 3D. It knows nothing about the competition: it is given a
// script and reports the moments that the live coverage waits for.
class Jump3DView : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QStringList savedColours READ savedColours NOTIFY paletteChanged)
    Q_PROPERTY(QStringList recentColours READ recentColours NOTIFY paletteChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY stateChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY stateChanged)
    Q_PROPERTY(bool finished READ finished NOTIFY stateChanged)
    Q_PROPERTY(bool hasJump READ hasJump NOTIFY stateChanged)
    Q_PROPERTY(bool called READ called NOTIFY stateChanged)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY stateChanged)
    // The next athlete of the competition sits on the beam; the last jump can still be replayed.
    Q_PROPERTY(bool waiting READ waiting NOTIFY stateChanged)
    Q_PROPERTY(bool replaying READ replaying NOTIFY stateChanged)
    // How a replay is shown: one of three television plans or the usual cameras. After every jump by itself, if wished.
    Q_PROPERTY(int replayStyle READ replayStyle WRITE setReplayStyle NOTIFY settingsChanged)
    Q_PROPERTY(bool autoReplay READ autoReplay WRITE setAutoReplay NOTIFY settingsChanged)
    Q_PROPERTY(bool slowMotion READ slowMotion NOTIFY telemetryChanged) // a replay runs slower than the jump did
    // The athletes of a knockout pair meet at the bottom after this jump.
    Q_PROPERTY(bool pairMeeting READ pairMeeting NOTIFY stateChanged)
    Q_PROPERTY(bool flying READ flying WRITE setFlying NOTIFY settingsChanged) // the free camera of the keys and the mouse
    // Who watches: the usual cameras, the eyes of a fan on the stands or of one of the five judges.
    Q_PROPERTY(int role READ role WRITE setRole NOTIFY settingsChanged)
    Q_PROPERTY(int booth READ booth WRITE setBooth NOTIFY settingsChanged)                 // 0..4, of the judge
    Q_PROPERTY(int judgeCamera READ judgeCamera WRITE setJudgeCamera NOTIFY settingsChanged) // one of JudgeCamera; the mark stays with the booth
    Q_PROPERTY(bool usualCameras READ usualCameras NOTIFY settingsChanged) // the cameras of television show the jump, not the eyes of a fan or a judge
    Q_PROPERTY(QVariantList fanStands READ fanStands NOTIFY fanMoved)      // {side, number, of}: the stands of this hill
    Q_PROPERTY(int fanPlace READ fanPlace NOTIFY fanMoved)                 // where the fan is, an index of fanStands
    Q_PROPERTY(bool roleAutomatic READ roleAutomatic WRITE setRoleAutomatic NOTIFY settingsChanged) // fans and judges need no hands for the next jump
    Q_PROPERTY(QVariantMap flightData READ flightData NOTIFY stateChanged) // speed and height after 20 m, after 100 m on large hills and at the landing
    Q_PROPERTY(bool flightGraphics READ flightGraphics WRITE setFlightGraphics NOTIFY settingsChanged) // television boxes with those figures
    // The best of a finished competition stand on the podium.
    Q_PROPERTY(bool celebrating READ celebrating NOTIFY stateChanged)
    // Cards of a television programme are shown over calm pictures of the hill; a forerunner jumps in them now and then.
    Q_PROPERTY(bool presenting READ presenting NOTIFY programmeChanged)
    Q_PROPERTY(bool forerunner READ forerunner NOTIFY programmeChanged)
    // The pointer has not moved for a moment, so the controls can leave the picture.
    Q_PROPERTY(bool pointerResting READ pointerResting NOTIFY pointerRestingChanged)
    Q_PROPERTY(QString error READ error NOTIFY stateChanged)
    // One camera for the inrun and one for the rest of the jump. Distance, side and direction
    // belong to the camera that is on the air at the moment.
    Q_PROPERTY(int flightZoom READ flightZoom WRITE setFlightZoom NOTIFY settingsChanged)
    Q_PROPERTY(int camera READ camera WRITE setCamera NOTIFY settingsChanged)
    Q_PROPERTY(int inrunCamera READ inrunCamera WRITE setInrunCamera NOTIFY settingsChanged)
    Q_PROPERTY(int wholeCamera READ wholeCamera WRITE setWholeCamera NOTIFY settingsChanged)
    Q_PROPERTY(bool mirrorable READ mirrorable NOTIFY settingsChanged)
    Q_PROPERTY(bool inrunOnAir READ inrunOnAir NOTIFY settingsChanged)
    Q_PROPERTY(int freedom READ freedom NOTIFY settingsChanged)
    Q_PROPERTY(bool station READ station NOTIFY settingsChanged)
    Q_PROPERTY(bool viewUnsaved READ viewUnsaved NOTIFY settingsChanged)
    Q_PROPERTY(double zoom READ zoom NOTIFY settingsChanged)
    Q_PROPERTY(bool mirrored READ mirrored WRITE setMirrored NOTIFY settingsChanged)
    Q_PROPERTY(bool viewChanged READ viewChanged NOTIFY settingsChanged)
    Q_PROPERTY(QString scenery READ scenery WRITE setScenery NOTIFY settingsChanged)
    // Season, weather, share of snow and kind of surface. Only the picture, never the result.
    Q_PROPERTY(QVariantMap environment READ environment NOTIFY settingsChanged)
    // Colours of the jumper as #rrggbb, see Jump3D::Outfit::keys(); empty: the usual outfit.
    Q_PROPERTY(QVariantMap outfit READ outfit WRITE setOutfit NOTIFY outfitChanged)
    Q_PROPERTY(bool windTrails READ windTrails WRITE setWindTrails NOTIFY settingsChanged)
    // Spectators: 0 empty stands, 60 usual stands full, 100 as many as the hill can hold. By the
    // contest: the number follows the country, the hill and the importance of the event.
    Q_PROPERTY(int crowd READ crowd WRITE setCrowd NOTIFY settingsChanged)
    Q_PROPERTY(bool crowdByContest READ crowdByContest WRITE setCrowdByContest NOTIFY settingsChanged)
    Q_PROPERTY(int spectators READ spectators NOTIFY spectatorsChanged)
    Q_PROPERTY(int crowdVolume READ crowdVolume WRITE setCrowdVolume NOTIFY settingsChanged)
    Q_PROPERTY(int jumperVolume READ jumperVolume WRITE setJumperVolume NOTIFY settingsChanged)
    Q_PROPERTY(int weatherVolume READ weatherVolume WRITE setWeatherVolume NOTIFY settingsChanged)
    Q_PROPERTY(bool soundMissing READ soundMissing NOTIFY spectatorsChanged)
    // Known before the jump: wind sections with the forecast, distances to lead and to advance.
    Q_PROPERTY(QVariantMap conditions READ conditions NOTIFY stateChanged)
    Q_PROPERTY(bool conditionsShown READ conditionsShown WRITE setConditionsShown NOTIFY settingsChanged)
    Q_PROPERTY(bool standingsShown READ standingsShown WRITE setStandingsShown NOTIFY settingsChanged)
    Q_PROPERTY(bool reducedMotion READ reducedMotion WRITE setReducedMotion NOTIFY settingsChanged)
    Q_PROPERTY(int quality READ quality WRITE setQuality NOTIFY settingsChanged)
    Q_PROPERTY(bool fullResolution READ fullResolution WRITE setFullResolution NOTIFY settingsChanged)
    Q_PROPERTY(bool motionBlur READ motionBlur WRITE setMotionBlur NOTIFY settingsChanged)
    Q_PROPERTY(QSize pictureSize READ pictureSize NOTIFY measured)
    Q_PROPERTY(int phase READ phase NOTIFY telemetryChanged)
    Q_PROPERTY(double speed READ speed NOTIFY telemetryChanged)
    Q_PROPERTY(double flightHeight READ flightHeight NOTIFY telemetryChanged)
    Q_PROPERTY(double distance READ distance NOTIFY telemetryChanged)
    Q_PROPERTY(double headWind READ headWind NOTIFY telemetryChanged)
    Q_PROPERTY(double crossWind READ crossWind NOTIFY telemetryChanged)
    Q_PROPERTY(double framesPerSecond READ framesPerSecond NOTIFY measured)
public:
    enum Cue {MidFlight=1,Landed,Stopped};
    Q_ENUM(Cue)
    enum Quality {Smooth,Clear,High,Highest};
    Q_ENUM(Quality)
    enum Camera {Tower,Slope,Front,SideCable,Chase,FirstPerson,Free,Stand,Half,Drone,Lillehammer,FromTable,CameraCount};
    Q_ENUM(Camera)
    enum Role {Viewer,Fan,Judge};
    enum JudgeCamera {JudgeWindow,JudgeInside,JudgeHighest,JudgeLowest,JudgeTelevision,JudgeCameraCount};
    enum StandSide {StandLeft,StandMiddle,StandRight,StandSlopeLeft,StandSlopeRight}; // as Jump3D::Supporter::Stand
    Q_ENUM(Role)
    enum FanSound {Horn,Drum,Shout};
    Q_ENUM(FanSound)
    enum InrunCamera {InrunGate,InrunTable,InrunRail,InrunFree,InrunStand,InrunSame,InrunHalf,InrunCameraCount};
    Q_ENUM(InrunCamera)
    // One camera for the whole jump, over both others until it is switched off.
    enum WholeCamera {WholeNone,WholeBelow,WholeJudge,WholeStandsLeft,WholeStandsMiddle,WholeStandsRight,WholeCoach,WholeCable,WholeSki,WholeFace,WholeNext,WholeSnow,WholeCameraCount};
    Q_ENUM(WholeCamera)
    enum Freedom {Fixed,Travels,Turns}; // what the camera on the air does by itself
    Q_ENUM(Freedom)
    explicit Jump3DView(QQuickItem *parent=nullptr);
    ~Jump3DView() override;

    // A jump whose result is already known. Without distance (DNS, DSQ) only the hill is shown.
    struct PairPartner { Jump3D::JumpScript script; QString number; };
    void play(const Jump3D::JumpScript &script,const Jump3D::HillCertificate &hill,const QString &number,double toBeat,double toAdvance,const QVariantList &windSections={},double windForecast=0,const std::optional<PairPartner> &partner=std::nullopt);
    void showHill(const Jump3D::HillCertificate &hill);
    // The athlete who jumps next, on the beam. Nothing happens until play().
    void await(const Jump3D::JumpScript &script,const Jump3D::HillCertificate &hill,const QString &number,double toBeat,double toAdvance,const QVariantList &windSections={},double windForecast=0,const std::optional<PairPartner> &partner=std::nullopt);
    // The ceremony on the hill that is shown now. It lasts until the next picture is chosen.
    struct Winner {int place=1;QStringList numbers;QString country;QHash<QString,QVariantMap> outfits;}; // an athlete or a team, from the best one
    void celebrate(const QVector<Winner> &winners);
    Q_INVOKABLE QVariantList programme(const QString &part,const QVariantList &cards); // the same cards, now and then with a picture between them
    Q_INVOKABLE void present(const QString &card,int shot=-1); // the picture for this card; shot: Jump3D::ProgrammeShot, negative: one that fits
    Q_INVOKABLE void stopPresenting();
    int jinglesPlayed() const {return m_jingles;}
    Q_INVOKABLE void jingle(bool entrance); // of the whole programme, or the short one of an important card
    bool presenting() const {return m_playback.programme.on;}
    bool forerunner() const {return m_playback.programme.on && m_playback.programme.forerunner;}
    int programmeShot() const {return int(m_playback.programme.shot);}
    QStringList savedColours() const;
    QStringList recentColours() const;
    Q_INVOKABLE void rememberColour(const QString &colour,bool saved);
    Q_INVOKABLE void removeSavedColour(const QString &colour);
    Q_INVOKABLE void previewStyle(const QVariantMap &appearance);
    Q_INVOKABLE void orbitStyle(double across,double up,double wheel=0);
    Q_INVOKABLE void resetStyleView();
    Q_INVOKABLE void replay();
    Q_INVOKABLE void skipToResult(); // the jumper already stands on the outrun
    Q_INVOKABLE void stepBy(double seconds); // while paused: a frame forwards or back
    double moment() const {return now();} // seconds of the jump on screen
    QVariantMap flightData() const;
    Q_INVOKABLE QString picturePath() const; // a new file for a saved picture, in the pictures folder

    static const Jump3D::CertificateLibrary &certificates();

    bool ready() const {return m_ready;}
    bool playing() const {return m_playback.running && !m_playback.waiting && !m_finished;}
    bool waiting() const {return m_playback.waiting;}
    bool replaying() const {return m_replay && playing();}
    enum ReplayStyle {ReplayClassic,ReplayDetails,ReplayOneTake,ReplayUsual,ReplayStyleCount};
    Q_ENUM(ReplayStyle)
    int replayStyle() const {return m_replayStyle;}
    void setReplayStyle(int style);
    bool autoReplay() const {return m_autoReplay;}
    void setAutoReplay(bool automatic);
    bool slowMotion() const {return m_slowMotion;}
    bool pairMeeting() const {return m_playback.meeting && m_playback.meeting->canGreet() && !m_playback.waiting && !m_playback.celebration;}
    bool celebrating() const {return bool(m_playback.celebration);}
    bool finished() const {return m_finished;}
    bool hasJump() const {return bool(m_jump.animation);}
    bool called() const {return m_called;} // an athlete has been announced, also one that did not start
    bool paused() const {return m_playback.paused;}
    void setPaused(bool paused);
    bool pointerResting() const {return m_pointerResting;}
    Q_INVOKABLE void wake(); // the viewer has just done something
    QString error() const {return m_error;}
    int camera() const {return int(m_playback.cameras.flight);}
    int flightZoom() const {return int(m_playback.cameras.zoomStyle);}
    void setFlightZoom(int style);
    void setCamera(int camera);
    int inrunCamera() const {return int(m_playback.cameras.inrun);}
    void setInrunCamera(int camera);
    int wholeCamera() const {return int(m_playback.cameras.whole);}
    void setWholeCamera(int camera);
    bool mirrorable() const; // the camera on the air can show the other side of the hill
    bool inrunOnAir() const {return m_segment==Jump3D::CameraChoice::Run;}
    int freedom() const {return freedom(slot());}
    bool station() const {
        const int i=slot();
        return i==edgeSlot || i==landingSlot || i==Tower || i==Slope || i==Front || i==Lillehammer || i==SideCable || i==FromTable
            || (i>=CameraCount && i<=CameraCount+InrunRail);
    }
    // Zoom is automatic. Position, side and angle require an explicit save.
    double zoom() const {return control().zoom;}
    bool mirrored() const {return control().mirrored;}
    bool viewUnsaved() const;
    Q_PROPERTY(QVariantMap studioCuts READ studioCuts NOTIFY settingsChanged)
    QVariantMap studioCuts() const;
    Q_INVOKABLE void setStudioCut(const QString &key,double value);
    Q_PROPERTY(QVariantMap studioValues READ studioValues NOTIFY settingsChanged)
    QVariantMap studioValues() const;
    Q_INVOKABLE bool beginStudio();
    Q_INVOKABLE void studioSeek(double fraction);
    Q_INVOKABLE void studioAdjust(const QString &key,double value);
    Q_INVOKABLE void compareStudio(bool original);
    Q_INVOKABLE void endStudio(bool save);
    Q_INVOKABLE QString studioFile(bool writing);
    Q_INVOKABLE void saveView();
    void setMirrored(bool mirrored);
    bool viewChanged() const;
    Q_INVOKABLE void zoomBy(double steps); // positive: closer, one step of the mouse wheel
    bool flying() const {return m_playback.flying;}
    void setFlying(bool flying);
    int role() const {return m_playback.role;}
    void setRole(int role);
    int booth() const {return m_playback.booth;}
    void setBooth(int booth);
    int judgeCamera() const {return m_playback.judgeCamera;}
    void setJudgeCamera(int camera);
    bool usualCameras() const {return m_playback.role==Viewer || (m_playback.role==Judge && m_playback.judgeCamera==JudgeTelevision);}
    QVariantList fanStands() const {return m_fanStands;}
    int fanPlace() const {return m_fanPlace;}
    bool roleAutomatic() const {return m_roleAutomatic;}
    void setRoleAutomatic(bool automatic);
    // The fan: walks with the keys of the free camera, looks around with the mouse, makes noise and hops.
    Q_INVOKABLE void fanLook(double right,double up);
    Q_INVOKABLE void fanUse(int sound,bool on=true);
    Q_PROPERTY(bool fanFollow READ fanFollow WRITE setFanFollow NOTIFY settingsChanged)
    bool fanFollow() const {return m_playback.fan.followJumper;}
    void setFanFollow(bool value);
    Q_PROPERTY(bool seated READ seated WRITE setSeated NOTIFY fanMoved)
    bool seated() const {return m_playback.fan.seated;}
    void setSeated(bool value);
    Q_INVOKABLE void fanHop(bool on);
    Q_INVOKABLE void fanStand(int step); // to the next one
    Q_INVOKABLE void fanGo(int stand);   // to one of fanStands
    Q_INVOKABLE void fanRest(); // lets go of everything that is held
    Q_INVOKABLE bool flyKey(int key,bool pressed,bool fast); // false: the key does not steer the free camera
    Q_INVOKABLE void flyLook(double right,double up);        // degrees
    Q_INVOKABLE void flyStop();                              // nothing is held any more
    // Turning: degrees around the jumper, or of the look from a standing camera and from the eyes
    // of the jumper. Moving, free cameras only: shares of the height of the picture, and metres away from the hill for a standing one.
    Q_INVOKABLE void turnBy(double across,double up);
    Q_INVOKABLE void moveBy(double right,double up,double away=0);
    Q_INVOKABLE void resetView();
    QString scenery() const {return m_playback.scenery;}
    void setScenery(const QString &scenery);
    QVariantMap environment() const;
    QVariantMap outfit() const {return m_outfit;}
    void setOutfit(const QVariantMap &colours);
    Q_INVOKABLE void setEnvironment(const QString &key,const QVariant &value);
    void setDate(const QDate &date,const Jump3D::HillCertificate *site=nullptr); // day of the competition, invalid outside of it
    bool windTrails() const {return m_playback.windTrails;}
    void setWindTrails(bool shown);
    int crowd() const {return m_playback.crowd;}
    void setCrowd(int level); // an own choice, for every contest
    bool crowdByContest() const {return m_crowdByContest;}
    void setCrowdByContest(bool chosen);
    void setImportance(double share); // 1 for a contest, less for qualifications and trainings
    int spectators() const {return m_spectators;} // on the stands in the picture
    int crowdVolume() const {return m_crowdVolume;} // 0..100
    int jumperVolume() const {return m_jumperVolume;} // 0..100: skis, wind and landing
    int weatherVolume() const {return m_weatherVolume;} // 0..100: wind, flags, rain and snow
    void setCrowdVolume(int volume);
    void setJumperVolume(int volume);
    void setWeatherVolume(int volume);
    Q_INVOKABLE void toggleSound(); // silence and back
    bool soundMissing() const {return m_soundMissing;}
    bool soundPlaying() const;
    Jump3D::CrowdMood crowdMood() const; // what the stands sound like now
    Jump3D::WeatherMood weatherMood() const; // and the weather
    // Who stands on the stands: codes of the countries of the athletes, with repetitions, and
    // the country of the hill, whose people are always the most numerous.
    void setAudience(const QStringList &athletes,const QString &home);
    void setFavourite(const QString &country); // of the athlete who is jumping
    QVariantMap conditions() const;
    bool conditionsShown() const {return m_conditionsShown;}
    bool flightGraphics() const {return m_flightGraphics;}
    void setFlightGraphics(bool shown);
    void setConditionsShown(bool shown);
    bool standingsShown() const {return m_standingsShown;} // the table of the competition
    void setStandingsShown(bool shown);
    bool reducedMotion() const {return m_playback.reducedMotion;}
    void setReducedMotion(bool reduced);
    int quality() const {return m_playback.quality;}
    void setQuality(int quality);
    bool fullResolution() const {return m_playback.fullResolution;}
    void setFullResolution(bool on);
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
    void paletteChanged();
    void stateChanged();
    void programmeChanged();
    void pointerRestingChanged();
    void settingsChanged();
    void outfitChanged();
    void telemetryChanged();
    void measured();
    void spectatorsChanged();
    void fanMoved();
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
    QSet<int> m_flyKeys;bool m_roleAutomatic=true;QElapsedTimer m_lastShout; // held keys of the free camera
    friend class Jump3DThread;
    void publish();
    // Place of the camera on the air in m_controls.
    int slot() const {
        if(m_playback.role==Judge && !usualCameras())return judgeSlot;
        if(wholeCamera()!=WholeNone)return wholeSlot+wholeCamera()-1;
        if(m_segment==Jump3D::CameraChoice::Edge)return edgeSlot;
        if(m_segment==Jump3D::CameraChoice::Touchdown)return landingSlot;
        return inrunOnAir()?CameraCount+inrunCamera():camera();
    }
    static Jump3D::CameraControl usualControl(int slot);
    static int freedom(int slot);
    std::shared_ptr<const Jump3D::JumpAnimation> m_sample;
    Jump3D::CameraChoice m_originalCameras;
    double m_sampleTime=0;
    bool m_compare=false,m_resumeStudio=false;
    QString m_cameraPrefix;
    void loadCameras(const QString &hillId);
    static QString savedViewKey(int slot);
    const Jump3D::CameraControl &control() const {return m_controls[slot()];}
    void controlChanged();
    void applyControls();
    void store(int slot);
    void restoreSavedViews();
    void ensureThread();
    void stopThread();
    void tick();
    void followPointer();
    void followScreen();
    void startPlayback(double from);
    void chooseShot(int ordered=-1);
    void resizePicture();
    double now() const; // animation second
    void fanArrived(const QVariantList &stands,int place);
    void frameArrived(QSize rendered,int spectators,const Jump3D::Ear &ear);
    void applyCrowd();
    void updateSound();
    Jump3DPlayback m_playback;
    static constexpr int wholeSlot=CameraCount+InrunCameraCount,edgeSlot=wholeSlot+WholeCameraCount-1,landingSlot=edgeSlot+1,judgeSlot=landingSlot+1,viewCount=judgeSlot+1;
    Jump3D::CameraControl m_originalViews[viewCount];
    Jump3D::CameraControl m_controls[viewCount],m_saved[viewCount]; // flight cameras first, then those of the inrun and of the whole jump, at last the eyes of the judge
    QVariantList m_fanStands;int m_fanPlace=0;
    QTimer m_shotTimer;QString m_shotCard;QVector<Jump3D::ProgrammeShot> m_usedShots;bool m_background=false,m_shotWhole=false;int m_jingleWaits=0,m_jingles=0; // of the programme
    Jump3D::CameraChoice::Segment m_segment=Jump3D::CameraChoice::Flight;
    void syncSegment();
    Jump3DThread *m_thread=nullptr;
    std::unique_ptr<QOffscreenSurface> m_surface;
    QTimer m_timer;
    Jump3D::Frame m_frame;
    void applyEnvironment();
    void applyPreparedLook(); // the weather chosen before the competition
    Jump3D::Environment m_chosenEnvironment,m_datedEnvironment;
    int m_clockMinute=-1;
    void updateClock();
    QDate m_date;
    bool m_byDate=true;
    QVariantMap m_outfit;
    float m_gale=0,m_fog=0; // chosen over every weather, 0..1
    QStringList m_nations; // in the order of the flags of the audience
    QString m_audienceKey,m_host,m_favourite; // ISO codes
    mutable const Jump3D::JumpAnimation *m_flightOf=nullptr;mutable QVariantMap m_flight;
    bool m_crowdByContest=true,m_soundMissing=false;
    int m_chosenCrowd=60,m_spectators=0,m_crowdVolume=60,m_volumeBefore=60,m_jumperVolume=70,m_jumperBefore=70,m_weatherVolume=60,m_weatherBefore=60;
    Jump3D::Ear m_ear;std::shared_ptr<const Jump3D::JumpScore> m_score;std::shared_ptr<const Jump3D::JumpAnimation> m_scoreOf; // what is heard of this jump
    double m_importance=1;
    std::shared_ptr<const Jump3D::HillGeometry> m_crowdHill; // for which the usual number was chosen
    std::unique_ptr<Jump3DSound> m_sound;
    QTimer m_soundTimer;
    int m_heardRevision=-1;double m_heard=0;QElapsedTimer m_silent; // up to which second the events were played
    QString m_error;
    QVariantList m_windSections;
    double m_windForecast=0;
    // The last jump that was really made, kept for the replay while the next athlete waits.
    struct Jump {std::shared_ptr<const Jump3D::JumpAnimation> animation;QString number;double toBeat=-1,toAdvance=-1;QVariantList sections;double forecast=0;std::shared_ptr<const Jump3D::PairMeeting> meeting;QString partnerNumber;} m_jump;
    void preparePair(const std::optional<PairPartner> &partner);
    bool m_conditionsShown=true,m_standingsShown=true,m_flightGraphics=true;
    bool m_ready=false,m_finished=false,m_replay=false,m_called=false;
    int m_replayStyle=ReplayClassic;bool m_autoReplay=false,m_slowMotion=false;
    int m_phase=0,m_cue=0,m_counted=0;
    double m_framesPerSecond=0;
    QSize m_pictureSize;
    QElapsedTimer m_second,m_pointerMoved;
    QPoint m_pointer;
    bool m_pointerResting=false;
};
