#ifndef COMPETITIONMANAGERWINDOW_H
#define COMPETITIONMANAGERWINDOW_H

#include <QJsonObject>
#include <QDialog>
#include <QToolBar>
#include <QMenu>
#include <QTreeView>
#include "JumperCompetitionResultsWidget.h"
#include "StartList/StartListModel.h"
#include "Results/ResultsTableModel.h"
#include "Results/TeamResultsTreeModel.h"
#include "Results/KOGroupResultsTableModel.h"
#include "../../competitions/AbstractCompetitionManager.h"
#include "../../simulator/JumpManipulator.h"
#include "../../simulator/InrunSnowGenerator.h"
#include "../Seasons/Classifications/ClassificationResultsTableView.h"
#include "../../simulation-v2/Weather.h"
#include "../../simulation-v2/Scoring.h"
#include <memory>
#include <QPointer>
class SimulationWeatherSetup;
class QTimer;

namespace Ui {
class CompetitionManagerWindow;
}

class CompetitionManagerWindow : public QDialog
{
    Q_OBJECT

public:
    explicit CompetitionManagerWindow(AbstractCompetitionManager * manager = nullptr,  QWidget *parent = nullptr, bool singleCompetition = false);
    ~CompetitionManagerWindow();
    void reject() override;
    void setSimulationWeather(std::shared_ptr<const SimulationV2::WeatherField>,SimulationV2::Seed qualitySeed,double startSeconds=0);
    void bindWeatherSetup(SimulationWeatherSetup *,SimulationV2::Seed qualitySeed,double startSeconds=0);
    void advanceRoundWeather();
    void suggestCurrentGate(bool undo=false);
    void lowerCoachGateOne();
    int windRound=1;
    double currentPotential(Jumper *jumper) const;
    double getSimulationSeconds() const {return simulationSeconds;}
    // A competition put aside after a round and finished later. The owner of the window says whether it can keep one.
    void allowPuttingAside(bool resumed=false);
    bool canPutAside() const;
    void putAside();
    const QJsonObject &stateAside() const { return aside; } // empty: nothing to come back to
    // Stands again at the end of the saved round; a competition that was followed in 3D opens there again.
    void resume(const QJsonObject &saved,bool shown=true);

protected:
    void changeEvent(QEvent *event) override;

public:

    void showResultJump(const QModelIndex &index,int round=0);
    void editNextKoGroups();
    void skipCurrentJump();
    bool skipRequested=false;
    void updateToBeatDistanceLabel();
    void updateToAdvanceDistanceLabel();
    void updatePointsToTheLeaderLabel();
    void refreshNextAthlete(); // everything that depends on who jumps next and in which conditions
    void updateAvgWindLabel();
    void updateActualInrunSnow();
    void updateActualInrunSnowLevelLabel();

    void disableCompetitionManagementButtons();
    void enableCompetitionManagementButtons();

    void showMessageBoxForNextGroup();
    void setupGoToNextButtonForNextGroup();

    void showMessageBoxForNextRound();
    void setupGoToNextButtonForNextRound();

    void showMessageBoxForQualificationsEnd();
    void setupGoToNextButtonForQualificationsEnd();

    void showMessageBoxForCompetitionEnd();
    void setupGoToNextButtonForCompetitionEnd();

    void cancelCompetition();
    void cancelActualRound();
    void autoSimulateCompetition();
    void autoSimulateRound();
    void autoSimulateGroup(); // tylko druzynowe
    void autoSimulateJumps();

    void checkRecords(JumpData &jump, bool multipleRecords = false);
    void restoreAbandonedRecords();
    QHash<Jumper *,double> originalPersonalBests;
    bool asideAllowed=false,resumedCompetition=false;
    QJsonObject aside;
    QHash<Hill *,double> originalHillRecords;
    void checkRecordsByResults(CompetitionResults * results);

    QString getTextForFullResultsEmbed();

    void executeLiveCompetitionEffects();
    int getLiveStage() const { return liveStage; }
    bool automaticPlayback() const { return autoPlayback; }
    void setAutomaticPlayback(bool enabled);
    int automaticSeconds() const; // until the next automatic jump, 0 when none is coming
    void scheduleAutomaticJump();

    // 3D preview: the jump is computed and saved exactly as usual, only the coverage waits
    // for the moments of the animation instead of fixed times.
    void setJump3DOpen(bool open);
    void jumpIn3D() { if(jump3DOpen)on_pushButton_jump_clicked(); }
    bool isJump3DOpen() const { return jump3DOpen; }
    // Jumps that nobody watches: "jumps" (so many), to the end of the "group", the "round" or the "competition".
    // Without questions and messages; it stops at the end of a round, because the break follows there.
    void simulateIn3D(const QString &part,int count);
    void setJump3DCue(int cue);
    // What the 3D view has to know about the athlete who jumps next.
    struct Jump3DNext {Jumper *athlete=nullptr;int number=0,gate=1;double toBeat=-1,toAdvance=-1;};
    Jump3DNext jump3DNext();
    void publishLatestJump(const QImage &picture=QImage()); // to the Discord webhook, with a picture if there is one
    int startNumber(const Jumper *jumper) const; // of the first round, also when nobody has asked for it before
    // The viewer is one of the five judges (0..4, -1: nobody): the result waits for this mark.
    void setJudgeSeat(int seat);
    int judgeSeat() const { return judging; }
    bool judgeAwaited() const { return judgeWaits; }
    bool giveStyleMark(double mark); // 1..20 in halves
    // The last jump once more, also when it was not watched in 3D.
    struct ReplayedJump {std::shared_ptr<const JumpData> jump;double toBeat=-1,toAdvance=-1,forecast=0;int number=1;QVariantList wind;std::shared_ptr<const SimulationV2::WeatherField> field;};
    const ReplayedJump &lastReplay() const { return replayed; }
    const Jumper *latestJumper() const { return lastJumper; }
    const Team *latestTeam() const { return lastTeam; }
    std::shared_ptr<const SimulationV2::WeatherField> raceWeather() const { return simulationWeather; }
    double raceSeconds() const { return simulationSeconds; }
    SimulationV2::EngineParameters jump3DModel() const;
    std::shared_ptr<const SimulationV2::WeatherField> jump3DWeather() const { return jump3DField; }

    void checkForEasterEggs();

signals:
    void nextRoundButtonClicked();
    void liveStageChanged(int stage);
    void jump3DStarted(const JumpData &jump,double toBeat,double toAdvance,int number);
    void jump3DChanged();
    void judgeChanged();
    // Records are announced on the picture of the 3D view instead of in a separate window.
    void jump3DNotice(const QString &title,const QString &text);

private:
    Ui::CompetitionManagerWindow *ui;
    AbstractCompetitionManager * manager;
    short type;
    bool singleCompetition;
    StartListModel * startListModel;
    ResultsTableModel * resultsTableModel;

    KORoundManager * KOManager;
    KOGroupResultsTableModel * KOGroupsResultsModel;

    TeamResultsTreeModel * teamResultsTreeModel;
    QTreeView * teamResultsTreeView;

    JumpManipulator currentInputJumpManipulator;

    QVector<Wind> actualWinds;
    WindsGenerator windsGenerator;

    InrunSnowGenerator inrunSnowGenerator;
    double actualInrunSnow;
    bool jumpInProgress;
    int liveStage=0;
    bool autoPlayback=false;
    bool jump3DOpen=false,quietSimulation=false;
    int quietCount=1;
    int judging=-1;bool judgeWaits=false;double judgeMark=0;
    ReplayedJump replayed;
    CompetitionSingleResult *latestResult();
    void reviseStyleMark(int seat,double mark);
    void standingsAfterJump();
    int jump3DCue=0;
    QHash<const Jumper *,int> startNumbers; // of the first round, worn until the end
    int actualStartNumber();
    const Jumper *lastJumper=nullptr; // who made the last jump
    const Team *lastTeam=nullptr;
    double jump3DLine(double distance) const;
    std::shared_ptr<const SimulationV2::WeatherField> jump3DField;
    QTimer *automaticJumpTimer=nullptr;
    void setLiveStage(int stage);
    bool manipulationPending;
    bool personalBestNotificationsSuppressed;
    bool bulkSimulationInProgress = false;
    // Automatic gate: starting quality of each athlete during one bulk simulation. It does not
    // depend on wind or time, and athletes cannot be edited while a bulk simulation runs.
    QHash<Jumper *, double> gateQualityCache;

    JumpSimulator simulator;
    void setupSimulator();
    JumpData simulateCurrentJump(bool skip=false);
    void refreshWindSnapshot(bool includeManipulation=false);
    std::shared_ptr<const SimulationV2::WeatherField> simulationWeather;
    std::shared_ptr<const SimulationV2::WindMeasurement> simulationMeasurement;
    SimulationV2::Seed simulationQualitySeed=0;
    double simulationSeconds=0;
    QPointer<SimulationWeatherSetup> simulationWeatherSetup;
    QMetaObject::Connection weatherSetupConnection;
    void editSimulationWeather();
    void notifyTeamDisqualification(const JumpData &jump);
    void focusCurrentJumper();
    void updateManipulationIndicator(bool pending);
    void showPersonalBestNotification(const QString &title, const QString &message);
    void updateResponsiveLayout(int windowWidth);
    bool compactLayout = false;

    JumperCompetitionResultsWidget * jumperResultsWidget;

    QToolBar * toolBar;

    QList<QAction *> cancelActionsList;
    QMenu * cancelActionsMenu;
    QAction * action_cancelCompetition;
    QAction * action_cancelRound;

    QList<QAction *> autoSimulationActionsList;
    QMenu * autoSimulationActionsMenu;
    QAction * action_autoSimulateCompetition;
    QAction * action_autoSimulateRound;
    QAction * action_autoSimulateGroup;
    QAction * action_autoSimulateJumps;

    QVector<KOGroup> getManualKOGroupsFromDialogInputs();
    void setupVirtualClassificationComboBox();
    QVector<Classification *> virtualClassifications;
    ClassificationResultsTableView * virtualClassificationTableView;

public:
    AbstractCompetitionManager *getManager() const;
    short getType() const;
    void setType(short newType);
    JumpManipulator getCurrentInputJumpManipulator() const;
    void setCurrentInputJumpManipulator(const JumpManipulator &newCurrentInputJumpManipulator);
    int getCurrentCoachGate() const;
    void setCurrentCoachGate(int newCurrentCoachGate);
    QVector<Wind> & getActualWindsReference();
    QVector<Wind> getActualWinds() const;
    void setActualWinds(const QVector<Wind> &newActualWinds);
    InrunSnowGenerator getInrunSnowGenerator() const;
    void setInrunSnowGenerator(const InrunSnowGenerator &newInrunSnowGenerator);

    KOGroupResultsTableModel *getKOGroupsResultsModel() const;
    void setKOGroupsResultsModel(KOGroupResultsTableModel *newKOGroupsResultsModel);

    KORoundManager *getKOManager() const;
    void setKOManager(KORoundManager *newKOManager);

    bool getSingleCompetition() const;
    void setSingleCompetition(bool newSingleCompetition);

private slots:
    void on_pushButton_jump_clicked();
    void on_tableView_results_doubleClicked(const QModelIndex &index);
    void on_pushButton_generateNewWinds_clicked();
    void on_pushButton_windsGeneratorSettings_clicked();
    void on_pushButton_manipulateJump_clicked();
    void on_pushButton_coachGate_clicked();
    void on_pushButton_inrunSnowGeneratorSettings_clicked();
    void on_comboBox_virtualClassification_currentIndexChanged(int index);
    void on_checkBox_liveCompetition_stateChanged(int arg1);
protected:
    void closeEvent(QCloseEvent * event);
    void resizeEvent(QResizeEvent * event) override;
};

#endif // COMPETITIONMANAGERWINDOW_H
