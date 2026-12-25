#ifndef SIMULATIONSAVEMANAGERWINDOW_H
#define SIMULATIONSAVEMANAGERWINDOW_H

#include <QMainWindow>
#include <QVariant>
#include <optional>
#include <QSet>
#include "../DatabaseEditor/DatabaseItemsListView.h"
#include "../EditorWidgets/JumperEditorWidget.h"
#include "../EditorWidgets/HillEditorWidget.h"
#include "../EditorWidgets/CompetitionRulesEditorWidget.h"
#include "../EditorWidgets/ClassificationEditorWidget.h"
#include "CalendarEditor/CalendarEditorWidget.h"
#include "Classifications/ClassificationResultsTableView.h"
#include "ItemModels/CompetitionsArchiveListModel.h"
#include "ItemModels/ClassificationsArchiveListModel.h"
#include "../../seasons/SimulationSave.h"

class QLabel;
class QProgressDialog;
class SimulationProfileDraft;
class QTimer;
class QuickRoster;

namespace Ui {
class SimulationSaveManagerWindow;
}

class SimulationSaveManagerWindow : public QDialog
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap chronology READ chronology NOTIFY chronologyChanged)
    Q_PROPERTY(bool rosterBoardOpen READ rosterBoardOpen WRITE setRosterBoardOpen NOTIFY rosterBoardOpenChanged)
    Q_PROPERTY(QVariantMap rosterBoard READ rosterBoard NOTIFY rosterBoardChanged)
    Q_PROPERTY(bool rosterBoardDirty READ rosterBoardDirty NOTIFY rosterBoardChanged)
    Q_PROPERTY(QVariantList rosterEntries READ rosterEntries NOTIFY rosterChoicesChanged)
    Q_PROPERTY(QString editingRosterId READ editingRosterId NOTIFY rosterChoicesChanged)
    Q_PROPERTY(QString editingRosterName READ editingRosterName NOTIFY rosterChoicesChanged)
    Q_PROPERTY(QObject *rosterEditor READ rosterEditor CONSTANT)
    Q_PROPERTY(bool canRestoreRoster READ canRestoreRoster NOTIFY rosterChoicesChanged)
    Q_PROPERTY(bool autosaveEnabled READ autosaveEnabled WRITE setAutosaveEnabled NOTIFY autosaveEnabledChanged)
    Q_PROPERTY(bool formHidden READ formHidden WRITE setFormHidden NOTIFY formHiddenChanged)
    Q_PROPERTY(bool autoFormNoticeVisible READ autoFormNoticeVisible NOTIFY autoFormNoticeChanged)
    Q_PROPERTY(QVariantList rosterChoices READ rosterChoices NOTIFY rosterChoicesChanged)
    Q_PROPERTY(QString rosterNotice READ rosterNotice NOTIFY rosterChoicesChanged)
    Q_PROPERTY(QString activeRosterId READ activeRosterId NOTIFY rosterChoicesChanged)

public:
    explicit SimulationSaveManagerWindow(SimulationSave * save, QWidget *parent = nullptr);
    ~SimulationSaveManagerWindow();
    void reject() override;

    void showJumperAndHillsEditingHelp();
    Q_INVOKABLE void manageSeasonProfile(bool hill,const QString &action,const QString &id);
    Q_INVOKABLE void selectSeasonProfile(const QString &id,bool hill);
    QString selectedSeasonProfileId(bool hill) const;
    Q_INVOKABLE QVariantMap seasonLibraryState(bool hill) const;
    Q_INVOKABLE void rememberSeasonLibraryState(bool hill,const QVariantMap &state);
    void fillNextCompetitionInformations();
    QVariantMap chronology() const;
    Q_INVOKABLE void goToChronologyBlocker();
    Q_INVOKABLE void cancelNextEvent();
    bool cancelSeasonEvents(const QStringList &ids);
    void focusCalendarTab(bool create=false,bool addCompetition=false);
    bool autoFormNoticeVisible() const;
    Q_INVOKABLE void dismissAutoFormNotice(bool disable=false);
    bool autosaveEnabled() const;
    Q_INVOKABLE void setAutosaveEnabled(bool enabled);
    bool formHidden() const;
    Q_INVOKABLE void setFormHidden(bool hidden);
    void markSeasonChanged();
    bool hasUnsavedSeasonChanges() const { return seasonRevision != savedSeasonRevision; }
    bool saveSeasonChanges();
    QVariantList rosterChoices() const;
    QVariantList rosterEntries() const;
    bool rosterBoardOpen() const { return boardIsOpen; }
    Q_INVOKABLE void setRosterBoardOpen(bool open);
    QVariantMap rosterBoard() const;
    bool rosterBoardDirty() const { return boardDraft != boardBaseline; }
    Q_INVOKABLE void beginRosterBoard();
    Q_INVOKABLE bool editRosterBoard(const QString &athleteId, const QString &destination, const QStringList &selected, bool exclusive);
    Q_INVOKABLE bool applyRosterBoard();
    Q_INVOKABLE void discardRosterBoard();
    QString editingRosterId() const { return editedRosterId; }
    QString editingRosterName() const;
    QObject *rosterEditor() const;
    bool canRestoreRoster() const { return removedRoster.has_value(); }
    Q_INVOKABLE QString createRoster();
    Q_INVOKABLE bool selectRoster(const QString &id);
    Q_INVOKABLE bool renameRoster(const QString &id,const QString &name);
    Q_INVOKABLE bool removeRoster(const QString &id);
    Q_INVOKABLE bool restoreRoster();
    Q_INVOKABLE void openRosterWorkspace(const QString &id=QString());
    void setRosterMembers(const QString &id,const QVector<Jumper *> &members);
    void setRosterCountryLimits(const QString &id,const QMap<QString,int> &limits);
    void publishRosters();
    QString activeRosterId() const;
    QString rosterNotice() const { return rosterNoticeText; }
    Q_INVOKABLE bool selectActiveRoster(const QString &id);

    void setupClassificationsComboBox();
    SeasonCalendar *overviewStandingsCalendar() const;
    void connectComboBox();
    void disconnectComboBox();

    void setupNextSeasonConfigButton();
    void updateCompetitionConfigButton();
    void configNextSeason();
    bool checkSeasonEnd() const;

    void showClassificationApperanceWindowAfterListClick(const QModelIndex & index, Classification *classification);

    void updateArchive();
    void syncArchiveCalendars();

    int pendingSeasonEventsCount() const;
    // Plays up to count pending events of the current season (every training, trial round,
    // qualification and main competition counts as one). Returns the number played or cancelled.
    int simulateSeasonEvents(int count, QProgressDialog *progress=nullptr);
private:
    void finishSeasonEventsBatch();
    void fixAllSingleResultsJumps();
public:

signals:
    void seasonProfileSelectionChanged();
    void chronologyChanged();
    void actualCalendarChanged();
    void editingCalendarChanged();
    void calendarRequested(bool create,bool addCompetition);
    void rosterWorkspaceRequested(int nativeIndex);
    void autosaveEnabledChanged();
    void formHiddenChanged();
    void autoFormNoticeChanged();
    void rosterChoicesChanged();
    void rosterBoardChanged();
    void rosterBoardOpenChanged();

private:
    bool nextSeasonTransitionRunning=false;
    bool quickSimulation=false;
    // Set while several events are simulated in a row: per-event UI refreshes and saving are
    // deferred to one pass after the batch.
    bool batchSimulation=false;
    bool boardIsOpen=false;
    QVariantMap boardDraft, boardBaseline;
    QuickRoster *seasonRosterEditor=nullptr;
    QString editedRosterId;
    bool rosterPublishPending=false;
    std::optional<SaveJumpersList> removedRoster;
    int removedRosterIndex=0;
    bool removedRosterWasActive=false;
    QSet<QString> removedRosterCalendars;
    QString rosterNoticeText;
    QString lastActiveRosterId;
    Ui::SimulationSaveManagerWindow *ui;

    SimulationSave * simulationSave;
    QTimer *autosaveTimer=nullptr;
    quint64 seasonRevision=0, savedSeasonRevision=0;
    bool loadingProfileDraft=false;
    QVariantMap athleteLibraryState,hillLibraryState;
    int profileLibraryPage=-1;
    SeasonCalendar *editingCalendar=nullptr;

    DatabaseItemsListView * jumpersListView;
    JumperEditorWidget * jumperEditor;

    DatabaseItemsListView * hillsListView;
    HillEditorWidget * hillEditor;
    SimulationProfileDraft *athleteDraft=nullptr;
    SimulationProfileDraft *hillDraft=nullptr;
    QWidget *athleteProfileEditor=nullptr;
    QWidget *hillProfileEditor=nullptr;
    Jumper *editedAthlete=nullptr;
    Hill *editedHill=nullptr;
    void refreshProfileDrafts();

    DatabaseItemsListView * rulesListView;
    CompetitionRulesEditorWidget * rulesEditor;

    QVector<Hill *> selectableHills;
    CalendarEditorTableModel * calendarTableModel;
    CalendarEditorWidget * calendarEditor;
    QLabel * calendarEmptyStateLabel;
    DatabaseItemsListView * calendarsListView;
    QVector<Classification *> emptyClassifications;

    DatabaseItemsListView * classificationsListView;
    int classificationsListViewActualElement;
    ClassificationEditorWidget * classificationEditor;

    ClassificationResultsTableView * classificationResultsTableView=nullptr;

    CompetitionsArchiveListModel * competitionsArchiveModel=nullptr;
    ClassificationsArchiveListModel * classificationsArchiveModel=nullptr;
    ClassificationResultsTableView * archiveClassificationResults=nullptr;
    QVector<CompetitionInfo *> emptyArchiveCompetitions;
    QVector<Classification *> emptyArchiveClassifications;

    DatabaseItemsListView * jumpersListsListView;

    void whenClassificationsComboBoxIndexChanged(int index);
    void saveSimulationSettings();
    void connectCalendarEditorSignals();
    void highlightActualCalendar();
    void updateResponsiveLayout(int windowWidth);
    bool compactLayout = false;
    bool headerActionsWrapped = false;

public:
    SimulationSave *getSimulationSave() const;
    SeasonCalendar *getEditingCalendar() const { return editingCalendar; }
    void setEditingCalendar(SeasonCalendar *calendar);
    void activateEditingCalendar();
    void refreshCalendarState();
    DatabaseItemsListView *getCalendarsListView() const;
    void setCalendarsListView(DatabaseItemsListView *newCalendarsListView);

private slots:
    void on_pushButton_competitionConfig_clicked();
    void on_pushButton_saveToFile_clicked();
    void on_pushButton_repairDatabase_clicked();
    void on_comboBox_archiveSeason_currentIndexChanged(int index);
    void on_listView_competitionsArchive_doubleClicked(const QModelIndex &index);
    void on_listView_classificationsArchive_doubleClicked(const QModelIndex &index);
    void on_pushButton_jumperStats_clicked();
    void on_pushButton_clicked();
    void on_pushButton_formGenerator_clicked();
    void on_checkBox_showForm_stateChanged(int arg1);
    void on_checkBox_compactSaveFile_stateChanged(int arg1);
    void on_lineEdit_calendarName_editingFinished();
    void on_comboBox_archiveCalendar_currentIndexChanged(int index);
    void on_pushButton_saveAsCopy_clicked();
    void on_checkBox_showInstability_stateChanged(int arg1);

protected:
    void resizeEvent(QResizeEvent *event) override;
};

#endif // SIMULATIONSAVEMANAGERWINDOW_H
