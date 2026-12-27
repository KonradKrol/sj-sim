#ifdef SJ_QUICK_UI
#include "../Quick/Jump3DScript.h"
#include "../Quick/QuickBroadcast.h"
#endif
#include <functional>
#include "../../simulation-v2/JumperPotential.h"
#include "../../competitions/PausedCompetition.h"
#include "../../playground/PlaygroundModel.h"
#include "../../balance/BalanceRuntime.h"
#include "../../balance/BalanceRuntime.h"
#include "../Seasons/SimulationSaveManagerWindow.h"
#include "../../playground/PlaygroundModel.h"
#include <QObject>
#include <QEvent>
#include <cmath>
#include <QTimer>
#include <QSettings>
#include <QRandomGenerator>
#include <algorithm>
#include "CompetitionManagerWindow.h"
#include "../../simulation-v2/FieldWindMeasurement.h"
#include "../../simulation-v2/WeatherSetup.h"
#include "../EditorWidgets/WeatherSetupEditor.h"
#include <QDialogButtonBox>
#include <stdexcept>
#include "../ResultsShowing/ResultsHistoryWidget.h"
#include <QScopedValueRollback>
#include <QSignalBlocker>
#ifdef SJ_COMPETITION_QUICK
#include "Quick/CompetitionLiveBridge.h"
#endif
#include "ui_CompetitionManagerWindow.h"
#include "../../competitions/CompetitionManagers/IndividualCompetitionManager.h"
#include "../../competitions/CompetitionManagers/TeamCompetitionManager.h"
#include "../../global/CountryFlagsManager.h"
#include "../../global/MyRandom.h"
#include "../../global/GlobalDatabase.h"
#include "../../global/GlobalSimulationSettings.h"
#include "../../global/GlobalAppSettings.h"
#include "../../utilities/functions.h"
#include "../EditorWidgets/WindsGeneratorSettingsEditorWidget.h"
#include "../EditorWidgets/InrunSnowGeneratorSettingsEditorWidget.h"
#include "../EditorWidgets/KOSystem/KOGroupsListView.h"
#include "../JumpManipulation/JumpManipulatorConfigWindow.h"
#include "../ResponsiveWindowUtils.h"
#include <QInputDialog>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QCloseEvent>
#include <QScreen>
#include <QStringListModel>
#include <string>
#include <QPropertyAnimation>
#include <QGraphicsItem>
#include <QResizeEvent>
#include "ui_JumperCompetitionResultsWidget.h"
#include "ui_JumpDataDetailedInfoWindow.h"
#include "../ResultsShowing/JumpDataDetailedInfoWindow.h"
#include "../ResultsImage/ResultsImage.h"
#include <QtConcurrent/QtConcurrentMap>
#include "../../global/DiscordWebhook.h"

extern const QString appVersion;

namespace {
void applyAutomaticGate(CompetitionManagerWindow *window)
{
    if(!window->property("forceAutomaticGate").toBool() && !QSettings().value("quickUi/raceAutomaticGate",false).toBool())return;
    window->setProperty("applyingAutomaticGate",true);
    try{window->suggestCurrentGate(false);window->setProperty("automaticGateError",QVariant());}
    catch(const std::exception &e){window->setProperty("automaticGateError",QString::fromUtf8(e.what()));}
    window->setProperty("applyingAutomaticGate",false);
}
// Rebind after result mutations; team member buffers may have been replaced.
void refreshAutomaticJumpPreview(JumperCompetitionResultsWidget *preview,CompetitionResults *results,Jumper *jumper)
{
    if(!jumper)return;
    auto *result=results->getResultOfIndividualJumper(jumper);
    if(!result)for(auto &teamResult:results->getResultsReference()){
        result=teamResult.getTeamJumperResult(jumper);
        if(result)break;
    }
    if(!result)return;
    preview->setJumperResult(result);
    preview->fillWidget();
    preview->show();
}
}


namespace {
QPixmap scaledIfPresent(const QPixmap &image,const QSize &size) {
    return image.isNull()?QPixmap():image.scaled(size);
}
}

CompetitionManagerWindow::CompetitionManagerWindow(AbstractCompetitionManager *manager, QWidget *parent, bool singleCompetition) :
    QDialog(parent),
    ui(new Ui::CompetitionManagerWindow),
    manager(manager),
    singleCompetition(singleCompetition),
    startListModel(nullptr),
    resultsTableModel(nullptr),
    KOManager(nullptr),
    KOGroupsResultsModel(nullptr),
    teamResultsTreeModel(nullptr),
    teamResultsTreeView(nullptr),
    actualInrunSnow(0.0),
    jumpInProgress(false),
    manipulationPending(false),
    personalBestNotificationsSuppressed(false)
{
    ui->setupUi(this);
    if(auto *seasonWindow=qobject_cast<SimulationSaveManagerWindow *>(parent)){
        auto *save=seasonWindow->getSimulationSave();const auto date=manager->getCompetitionInfo()->getScheduledDate();
        if(save && save->getActualSeason()->getDatesEnabled() && date.isValid())
            setProperty("dayFormSeed",QVariant::fromValue<qulonglong>(SimulationV2::deriveSeed(save->formEngine().seed,quint64(date.toJulianDay()))));
    }else if(parent && parent->property("dayFormSeed").isValid())setProperty("dayFormSeed",parent->property("dayFormSeed"));

    // Reached from the "Opcje konkursu" menu of the Quick race screen.
    auto *exportImage=new QPushButton(tr("Zapisz wyniki jako obraz…"),ui->pushButton_sendResultsWebhook->parentWidget());
    exportImage->setObjectName("pushButton_exportResultsImage");exportImage->hide();
    connect(exportImage,&QPushButton::clicked,this,[this]{if(this->manager)ResultsImage::exportCompetition(this,this->manager->getCompetitionInfo());});
    auto *publish=new QPushButton(tr("Opublikuj wyniki na Discordzie…"),ui->pushButton_sendResultsWebhook->parentWidget());
    publish->setObjectName("pushButton_publishResultsDiscord");publish->hide();
    // Offered only when a Discord webhook is set in the settings.
    publish->setEnabled(DiscordWebhook::isValidUrl(GlobalAppSettings::get()->getDiscordWebhookUrl()));
    connect(publish,&QPushButton::clicked,this,[this]{if(this->manager)ResultsImage::publishCompetition(this,this->manager->getCompetitionInfo());});
    auto *publishJump=new QPushButton(tr("Opublikuj ostatni skok na Discordzie…"),ui->pushButton_sendResultsWebhook->parentWidget());
    publishJump->setObjectName("pushButton_publishJumpDiscord");publishJump->hide();
    publishJump->setEnabled(DiscordWebhook::isValidUrl(GlobalAppSettings::get()->getDiscordWebhookUrl()));
    connect(publishJump,&QPushButton::clicked,this,[this]{publishLatestJump();});

    auto *configureDiscord=new QPushButton(tr("Ustaw webhook…"),publish->parentWidget());
    configureDiscord->setObjectName("pushButton_configureDiscord");
    configureDiscord->hide();
    connect(configureDiscord,&QPushButton::clicked,this,[this,publish,publishJump]{
        auto *settings=GlobalAppSettings::get();
        const auto previous=settings->getDiscordWebhookUrl();
        bool accepted=false;
        const auto url=QInputDialog::getText(this,tr("Discord"),
            tr("Adres webhooka dla całej gry. Wyczyść pole, aby go usunąć."),
            QLineEdit::Password,previous,&accepted).trimmed();
        if(!accepted || url==previous)return;
        if(!url.isEmpty() && !DiscordWebhook::isValidUrl(url)){
            QMessageBox::warning(this,tr("Discord"),tr("Nieprawidłowy adres webhooka. Zachowano poprzednie ustawienie."));
            return;
        }
        settings->setDiscordWebhookUrl(url);
        settings->writeToJson();
        setProperty("liveDiscordUrl",QString());
        publish->setEnabled(!url.isEmpty());
        publishJump->setEnabled(!url.isEmpty());
    });

    auto *later=new QPushButton(tr("Zapisz i wróć później"),ui->pushButton_sendResultsWebhook->parentWidget());
    later->setObjectName("pushButton_putAside");later->hide();
    connect(later,&QPushButton::clicked,this,&CompetitionManagerWindow::putAside);

    auto *automaticGate=new QCheckBox(tr("Auto-belka"),this);
    automaticGate->setObjectName("checkBox_automaticRaceGate");automaticGate->hide();
    automaticGate->setChecked(QSettings().value("quickUi/raceAutomaticGate",false).toBool());
    connect(automaticGate,&QCheckBox::toggled,this,[](bool enabled){QSettings().setValue("quickUi/raceAutomaticGate",enabled);});
    automaticJumpTimer=new QTimer(this);
    automaticJumpTimer->setSingleShot(true);
    connect(automaticJumpTimer,&QTimer::timeout,this,[this]{
        if(!autoPlayback || !isVisible())return;
        if(jumpInProgress || bulkSimulationInProgress || property("liveConfigurationOpen").toBool() || property("resultHistoryPaused").toBool() || (QApplication::activeModalWidget() && QApplication::activeModalWidget()!=this)) {
            automaticJumpTimer->start(250);return;
        }
        if(!ui->pushButton_jump->isEnabled()){setAutomaticPlayback(false);return;}
        on_pushButton_jump_clicked();
    });
    if(manager && manager->getCompetitionInfo()) {
        auto *info=manager->getCompetitionInfo();
        if(info->getResultsReference().getResultsReference().isEmpty())
            info->simulationModelRevision=SimulationV2::modelRevision;
        if(!info->simulationBalance) {
            const auto *hill=info->getHill();
            info->simulationBalance=BalanceRuntime::gameCapture(hill?hill->getKPoint():0);
        }
        simulator.setSimulationBalanceProfile(*info->simulationBalance);
    }
    if(manager && manager->getCompetitionInfo() && manager->getCompetitionInfo()->getHill() && manager->getCompetitionInfo()->getHill()->getSimulationProfile())
        ui->spinBox_actualGate->setRange(0,200);

    // The current KO group belongs to the start-list context, never to the
    // main competition results. Enforce that relationship at runtime as well
    // as in the .ui file so regenerated UI code cannot place it elsewhere.
    ui->gridLayout_competitionControls->removeWidget(ui->tableView_KOGroupResults);
    ui->verticalLayout_startListAndJumpInfo->removeWidget(ui->tableView_KOGroupResults);
    ui->verticalLayout_startListAndJumpInfo->insertWidget(0, ui->tableView_KOGroupResults, 3);
    ui->verticalLayout_startListAndJumpInfo->setStretch(1, 5);
    ui->verticalLayout_startListAndJumpInfo->setStretch(2, 7);

    setWindowFlags(Qt::Window);
    setMinimumSize(640, 480);
    ui->splitter_main->setStretchFactor(0, 1);
    ui->splitter_main->setStretchFactor(1, 6);
    ui->splitter_main->setStretchFactor(2, 2);
    ui->splitter_main->setSizes({170, 900, 270});
    ui->verticalLayout_competitionControlsScroll->setAlignment(Qt::AlignTop);
    ui->gridLayout_competitionControls->setAlignment(Qt::AlignTop);
    ui->scrollArea_competitionControls->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    ui->scrollArea_competitionControls->setMinimumHeight(210);
    ui->scrollArea_competitionControls->setMaximumHeight(280);
    ui->verticalLayout_tableAndFewOthers->setStretch(0, 0);
    ui->verticalLayout_tableAndFewOthers->setStretch(1, 1);
    ui->listView_startList->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableView_results->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableView_results->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableView_KOGroupResults->setSelectionMode(QAbstractItemView::SingleSelection);
    ui->tableView_KOGroupResults->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableView_results->setToolTip(tr("Kliknij dwukrotnie dowolne miejsce w wierszu, aby zobaczyć szczegóły wyniku"));
    ui->pushButton_jump->setToolTip(tr("Oddaj skok aktualnego zawodnika (spacja, gdy przycisk ma fokus)"));
    ui->pushButton_generateNewWinds->setToolTip(tr("Wylosuj nowe warunki wiatrowe dla następnego skoku"));
    ui->pushButton_windsGeneratorSettings->setToolTip(tr("Edytuj sposób generowania wiatru dla kolejnych skoków"));
    ui->pushButton_inrunSnowGeneratorSettings->setToolTip(tr("Edytuj poziom śniegu na rozbiegu dla kolejnych skoków"));
    ui->pushButton_coachGate->setToolTip(tr("Ustaw obniżenie belki wyłącznie dla następnego zawodnika"));
    ui->toolButton_cancelActions->setToolTip(tr("Odwołanie konkursu lub serii wymaga potwierdzenia"));
    ui->toolButton_autoSimulationActions->setToolTip(tr("Automatycznie rozegraj wybraną część konkursu"));
    updateManipulationIndicator(false);
    ui->checkBox_liveCompetition->setChecked(GlobalAppSettings::get()->getLiveCompetition());

    if(manager != nullptr){
        type = manager->getType();
        ui->spinBox_actualGate->setValue(manager->getActualGate());
    }

    ui->pushButton_goToNext->hide();

    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(manager);teams && !teams->getRoundsTeamsReference().isEmpty()){
        for(auto *team:teams->getRoundsTeamsReference().first())if(team)
            for(auto *j:team->getJumpersReference())if(j)startNumbers[j]=startNumber(j);
    }
    startListModel = new StartListModel(this->manager, this);
    startListModel->setType(getType());
    qDebug()<<"hau ahu piesek";
    qDebug()<<this->manager->getStartListStatusesReference().count();
    startListModel->setStartListStatuses(&this->manager->getStartListStatusesReference());
    if(dynamic_cast<IndividualCompetitionManager *>(manager) != nullptr){
        if(dynamic_cast<IndividualCompetitionManager *>(manager)->getRoundsKOGroupsReference()[manager->getActualRound() - 1]->count() > 0){
            startListModel->setKOGroups(dynamic_cast<IndividualCompetitionManager *>(manager)->getRoundsKOGroupsReference()[manager->getActualRound() - 1]);

            KOManager = new KORoundManager(startListModel->getKOGroups(), manager->getResults(), &manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound() - 1], dynamic_cast<IndividualCompetitionManager *>(manager));
            KOManager->updateJumpersSortedByResults();
            if(manager->effectiveRoundsCount() > manager->getActualRound())
                KOManager->setLuckyLosersCount(manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()].getCount() - (KOManager->getGroups()->count() * KOManager->getRoundInfo()->getAdvancingFromKOGroup()));
            else
                KOManager->setLuckyLosersCount(0);
            dynamic_cast<IndividualCompetitionManager *>(manager)->setKOManager(KOManager);
            KOManager->updateActualGroup(manager->getActualJumper());
            KOManager->setIndManager(dynamic_cast<IndividualCompetitionManager *>(manager));
            KOGroupsResultsModel = new KOGroupResultsTableModel(KOManager, &dynamic_cast<IndividualCompetitionManager *>(manager)->getRoundsKOGroupsReference()[manager->getActualRound() - 1]->first(), this);
            ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
            ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
        }
        else
        {
            ui->tableView_KOGroupResults->hide();
        }
    }
    else
    {
        ui->tableView_KOGroupResults->hide();
    }


    ui->label_nameAndSurname->setText(this->manager->getActualJumper()->getNameAndSurname());
    ui->label_flag->setPixmap(scaledIfPresent(CountryFlagsManager::getFlagPixmap(this->manager->getActualJumper()->getCountryCode().toLower()),ui->label_flag->size()));
    ui->label_nextJumperIMG->setPixmap(scaledIfPresent(this->manager->getActualJumper()->getImagePixmap(),ui->label_nextJumperIMG->size()));

    ui->label_personalBest->setText(QString::number(manager->getActualJumper()->getPersonalBest(), 'f', 1));

    if(this->manager->getCompetitionInfo()->getHill()->getHillType() == Hill::Flying){
        ui->label_personalBest->show();
        ui->label_personalBestContent->show();
    }
    else
    {
        ui->label_personalBest->hide();
        ui->label_personalBestContent->hide();
    }
    ui->label_record->setText(tr("Rekord: ") + QString::number(manager->getCompetitionInfo()->getHill()->getRecord(), 'f', 1));

    ui->label_lastRoundPosition->hide();
    connect(this->manager, &AbstractCompetitionManager::actualJumperChanged, this, [this](){
        if(bulkSimulationInProgress)return;
        if(this->manager->getActualStartListIndex() < this->manager->getStartListStatusesReference().count()){
            ui->label_nameAndSurname->setText(this->manager->getActualJumper()->getNameAndSurname());
            ui->label_flag->setPixmap(scaledIfPresent(CountryFlagsManager::getFlagPixmap(this->manager->getActualJumper()->getCountryCode().toLower()),ui->label_flag->size()));
            ui->label_nextJumperIMG->setPixmap(scaledIfPresent(this->manager->getActualJumper()->getImagePixmap(),ui->label_nextJumperIMG->size()));
            ui->label_personalBest->setText(QString::number(this->manager->getActualJumper()->getPersonalBest(), 'f', 1));

            if(type == CompetitionRules::Individual && this->manager->getActualRound() > 1){
                int positionInLastRound = this->manager->getResults()->getHashWithJumpersPositions(&static_cast<IndividualCompetitionManager*>(this->manager)->getActualRoundJumpersReference(), this->manager->getActualRound() - 1).value(this->manager->getActualJumper());
                ui->label_lastRoundPosition->setText(QString::number(positionInLastRound));
                ui->label_lastRoundPosition->show();
                ui->label_lastRoundPositionContent->show();
                ui->label_lastRoundPositionContent->setText(QString(QObject::tr(" po %1 serii")).arg(this->manager->getActualRound() - 1));
            }
            else
            {
                ui->label_lastRoundPositionContent->hide();
                ui->label_lastRoundPosition->hide();
            }

        }
        focusCurrentJumper();
    });

    if(singleCompetition == false){
        virtualClassificationTableView = new ClassificationResultsTableView(false, nullptr, this);
        virtualClassificationTableView->setMinimumHeight(150);
        virtualClassificationTableView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        setupVirtualClassificationComboBox();
        ui->verticalLayout_virtualClassificationListView->addWidget(virtualClassificationTableView);
        emit ui->comboBox_virtualClassification->currentIndexChanged(ui->comboBox_virtualClassification->currentIndex());
    }
    else
    {
        ui->comboBox_virtualClassification->hide();
    }

    ui->listView_startList->setModel(startListModel);
    focusCurrentJumper();
    ui->pushButton_jump->setFocus();

    if(type == CompetitionRules::Team){
        teamResultsTreeModel = new TeamResultsTreeModel(dynamic_cast<TeamCompetitionManager *>(manager), this);
        teamResultsTreeModel->setupTreeItems();
        teamResultsTreeView = new QTreeView(ui->panel_competition);
        teamResultsTreeView->setModel(teamResultsTreeModel);
        teamResultsTreeView->setSelectionBehavior(QAbstractItemView::SelectRows);
        teamResultsTreeView->setSelectionMode(QAbstractItemView::SingleSelection);
        teamResultsTreeView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ResponsiveWindowUtils::configureTreeColumns(teamResultsTreeView);
        ui->tableView_results->hide();
        ui->verticalLayout_tableAndFewOthers->insertWidget(1, teamResultsTreeView, 2);
        ui->verticalLayout_tableAndFewOthers->setStretch(1, 1);
        ui->verticalLayout_tableAndFewOthers->setStretch(2, 0);

        connect(teamResultsTreeView,&QTreeView::clicked,this,[this](const QModelIndex &index){showResultJump(index);});
        connect(teamResultsTreeView,&QTreeView::doubleClicked,this,[this](const QModelIndex &index){showResultJump(index);});

    }
    else{
        resultsTableModel = new ResultsTableModel(getType(), manager->getResults(), manager, this);
        resultsTableModel->setStartListStatuses(&manager->getStartListStatusesReference());
        ui->tableView_results->setModel(resultsTableModel);
        ResponsiveWindowUtils::configureTableColumns(ui->tableView_results);
    }


    jumperResultsWidget = new JumperCompetitionResultsWidget(this);
    ui->verticalLayout_tableAndFewOthers->insertWidget(0,new ResultsHistoryWidget(manager->getCompetitionInfo(),true,this));
    connect(ui->tableView_results,&QTableView::clicked,this,&CompetitionManagerWindow::on_tableView_results_doubleClicked);
    const auto showKoResult=[this](const QModelIndex &index) {
        if(!index.isValid() || getLiveStage()>0)return;
        auto *model=qobject_cast<KOGroupResultsTableModel *>(ui->tableView_KOGroupResults->model());
        if(!model || index.model()!=model || !model->getGroup())return;
        auto jumpers=model->getGroup()->getJumpers();model->getKOManager()->getResults()->sortJumpersByResults(jumpers);
        if(index.row()<0 || index.row()>=jumpers.size())return;
        auto *result=model->getKOManager()->getResults()->getResultOfIndividualJumper(jumpers[index.row()]);
        if(!result || result->getJumpsReference().isEmpty())return;
        jumperResultsWidget->setJumperResult(result);jumperResultsWidget->fillWidget();jumperResultsWidget->show();
    };
    connect(ui->tableView_KOGroupResults,&QTableView::clicked,this,showKoResult);
    connect(ui->tableView_KOGroupResults,&QTableView::doubleClicked,this,showKoResult);
    jumperResultsWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    ui->verticalLayout_jumperResult->addWidget(jumperResultsWidget);

    ui->label_toBeatDistance->setText("0m");
    ui->label_toAdvancementDistance->setText("-");
    windsGenerator.setGenerationSettings(manager->getWindGenerationSettingsReference());
    refreshWindSnapshot();
    updateAvgWindLabel();
    updateActualInrunSnowLevelLabel();

    ui->label_pointsBehindLeader->hide();
    ui->label_pointsBehindLeaderContent->hide();
    ui->label_lastRoundPosition->hide();
    ui->label_lastRoundPositionContent->hide();
    ui->label_pointsBehindLeader->setText("");

    Hill * hill = manager->getCompetitionInfo()->getHill();

    ui->label_hillNameAndHSPoint->setText(hill->getName() + " HS" + QString::number(hill->getHSPoint()));
    ui->label_hillFlag->setPixmap(scaledIfPresent(CountryFlagsManager::getFlagPixmap(hill->getCountryCode().toLower()),ui->label_hillFlag->size()));

    jumperResultsWidget->hide();

    connect(ui->spinBox_actualGate, qOverload<int>(&QSpinBox::valueChanged), this, [this, manager](int gate){
        if(!property("applyingGateSuggestion").toBool()){setProperty("gateUndoAvailable",false);setProperty("gateSuggestionDelta",QVariant());}
        manager->setCoachGateForNextJumper(false);
        manager->setActualCoachGate(0);
        const int perRound = type == CompetitionRules::Team ? qMax(1,manager->getCompetitionRules()->getJumpersInTeamCount()) : 1;
        const int previousJumps = qMax(0,manager->getActualRound()-1) * perRound;
        const auto &standings = manager->getResults()->getResultsReference();
        const bool roundStarted = std::any_of(standings.cbegin(),standings.cend(),[previousJumps](const CompetitionSingleResult &result){
            return result.getJumps().size() > previousJumps;
        });
        if(!roundStarted) {
            auto &gates = manager->getRoundsStartingGatesReference();
            const int roundIndex = manager->getActualRound()-1;
            if(roundIndex >= 0 && roundIndex < gates.size())gates[roundIndex] = gate;
        }
        manager->setActualGate(gate);
        manager->updateLast10Judges();
        updateToAdvanceDistanceLabel();
        updateToBeatDistanceLabel();
    });

    action_cancelCompetition = new QAction(tr("Odwołaj konkurs"), this);
    action_cancelRound = new QAction(tr("Odwołaj aktualną rundę"), this);
    cancelActionsList = {action_cancelCompetition, action_cancelRound};
    cancelActionsMenu = new QMenu(this);
    cancelActionsMenu->setStyleSheet("QMenu{background-color: rgb(230, 230, 230); color: rgb(70, 70, 70);}");
    cancelActionsMenu->addActions(cancelActionsList);
    ui->toolButton_cancelActions->setMenu(cancelActionsMenu);

    action_autoSimulateCompetition = new QAction(tr("Auto-symulacja konkursu"), this);
    action_autoSimulateRound = new QAction(tr("Auto-symulacja serii"), this);
    action_autoSimulateJumps = new QAction(tr("Auto-symulacja skoków"), this);
    action_autoSimulateCompetition->setToolTip(tr("Rozegraj automatycznie cały pozostały konkurs"));
    action_autoSimulateRound->setToolTip(tr("Rozegraj automatycznie pozostałą część aktualnej serii"));
    action_autoSimulateJumps->setToolTip(tr("Wybierz ograniczoną liczbę kolejnych skoków"));
    autoSimulationActionsList = {action_autoSimulateCompetition, action_autoSimulateRound, action_autoSimulateJumps};
    if(getType() == CompetitionRules::Team){
        action_autoSimulateGroup = new QAction(tr("Auto-symulacja grupy"), this);
        autoSimulationActionsList.insert(autoSimulationActionsList.count() - 2, action_autoSimulateGroup); // jako przedostatnie
    }
    autoSimulationActionsMenu = new QMenu();
    autoSimulationActionsMenu->setStyleSheet("QMenu{background-color: rgb(230, 230, 230); color: rgb(70, 70, 70);}");
    autoSimulationActionsMenu->addActions(autoSimulationActionsList);
    ui->toolButton_autoSimulationActions->setMenu(autoSimulationActionsMenu);

    connect(action_cancelCompetition, &QAction::triggered, this, &CompetitionManagerWindow::cancelCompetition);
    connect(action_cancelRound, &QAction::triggered, this, &CompetitionManagerWindow::cancelActualRound);
    connect(action_autoSimulateCompetition, &QAction::triggered, this, &CompetitionManagerWindow::autoSimulateCompetition);
    connect(action_autoSimulateRound, &QAction::triggered, this, &CompetitionManagerWindow::autoSimulateRound);
    if(getType() == CompetitionRules::Team)
        connect(action_autoSimulateGroup, &QAction::triggered, this, &CompetitionManagerWindow::autoSimulateGroup);
    connect(action_autoSimulateJumps, &QAction::triggered, this, &CompetitionManagerWindow::autoSimulateJumps);

    updateToBeatDistanceLabel();
    updateToAdvanceDistanceLabel();
    updateResponsiveLayout(width());
    ResponsiveWindowUtils::manageWindowGeometry(this, "CompetitionManagerWindow");
    QTimer::singleShot(0,this,[this]{applyAutomaticGate(this);});
#ifdef SJ_COMPETITION_QUICK
    if (!qEnvironmentVariableIsSet("SJ_COMPETITION_WIDGETS") && !QCoreApplication::arguments().contains("--widgets-competition"))
        CompetitionLiveBridge::install(this);
#endif
}

void CompetitionManagerWindow::updateResponsiveLayout(int windowWidth)
{
    const bool useCompactLayout = windowWidth < 1320;
    if(useCompactLayout == compactLayout)
        return;

    compactLayout = useCompactLayout;
    ui->panel_context->setVisible(!compactLayout);
    ui->splitter_main->setOrientation(compactLayout ? Qt::Vertical : Qt::Horizontal);

    if(compactLayout)
        ui->splitter_main->setSizes({0, qMax(300, height() * 3 / 5), qMax(180, height() * 2 / 5)});
    else
        ui->splitter_main->setSizes({170, qMax(720, windowWidth - 450), 270});
}

void CompetitionManagerWindow::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    updateResponsiveLayout(event->size().width());
}

CompetitionManagerWindow::~CompetitionManagerWindow()
{
    delete ui;
    for(auto & virtualClassification : virtualClassifications)
    {
        delete virtualClassification;
    }
}

void CompetitionManagerWindow::focusCurrentJumper()
{
    if(manager == nullptr || startListModel == nullptr || manager->getActualJumper() == nullptr)
        return;

    startListModel->refresh();
    const int row = manager->getActualStartListIndex();
    if(row < 0 || row >= startListModel->rowCount())
        return;

    const QModelIndex currentIndex = startListModel->index(row, 0);
    ui->listView_startList->setCurrentIndex(currentIndex);
    ui->listView_startList->scrollTo(currentIndex, QAbstractItemView::PositionAtCenter);
    ui->pushButton_jump->setToolTip(
        tr("Oddaj skok zawodnika %1 (spacja, gdy przycisk ma fokus)")
            .arg(manager->getActualJumper()->getNameAndSurname()));
}

void CompetitionManagerWindow::updateManipulationIndicator(bool pending)
{
    manipulationPending = pending;
    setProperty("jumpManipulationPending",pending);
    ui->pushButton_manipulateJump->setText(pending ? tr("Manipulacja ustawiona") : tr("Manipuluj"));
    ui->pushButton_manipulateJump->setToolTip(
        pending
            ? tr("Zmiany są gotowe i zostaną użyte tylko przy następnym skoku. Kliknij, aby je edytować.")
            : tr("Ustaw jednorazowe parametry następnego skoku"));
}

void CompetitionManagerWindow::updateToBeatDistanceLabel()
{
    if(bulkSimulationInProgress)return;
    manager->updateToBeatLineDistance();
    ui->label_toBeatDistance->setText(manager->getToBeatLineDistance()<manager->getCompetitionInfo()->getHill()->getKPoint()*.7 || manager->getToBeatLineDistance()>manager->getCompetitionInfo()->getHill()->getKPoint()*1.3 ? QString::fromUtf8("—") : QString::number(manager->getToBeatLineDistance(), 'f', 1) + " m");
}

void CompetitionManagerWindow::updateToAdvanceDistanceLabel()
{
    if(bulkSimulationInProgress)return;
    manager->updateToAdvanceLineDistance();
    if(manager->getToAdvanceLineDistance()<manager->getCompetitionInfo()->getHill()->getKPoint()*.7 || manager->getToAdvanceLineDistance()>manager->getCompetitionInfo()->getHill()->getKPoint()*1.3)
        ui->label_toAdvancementDistance->setText("-");
    else ui->label_toAdvancementDistance->setText(QString::number(manager->getToAdvanceLineDistance(), 'f', 1) + " m");
}

void CompetitionManagerWindow::refreshNextAthlete()
{
    manager->updateLastQualifiedResult();
    manager->updateLeaderResult();
    manager->updateLast10Judges();
    updateToBeatDistanceLabel();
    updateToAdvanceDistanceLabel();
    updatePointsToTheLeaderLabel();
}

void CompetitionManagerWindow::updatePointsToTheLeaderLabel()
{
    manager->updateActualCompetitorPointsToTheLeader();
    if(manager->getActualCompetitorPointsToTheLeader() == (-1)){
        ui->label_pointsBehindLeader->hide();
        ui->label_pointsBehindLeaderContent->hide();
    }
    else{
        ui->label_pointsBehindLeader->show();
        ui->label_pointsBehindLeaderContent->show();
        ui->label_pointsBehindLeader->setText(" + " + QString::number(manager->getActualCompetitorPointsToTheLeader()) + QObject::tr("pkt"));
    }

}

void CompetitionManagerWindow::updateAvgWindLabel()
{
    const auto *rules=manager->getCompetitionRules();
    const bool legacy=rules->getWindMeasurementType()==CompetitionRules::LegacyWindMeasurement;
    const auto forecast=manager->property("predictedMeasuredWind");
    const double wind=!legacy && forecast.isValid()?forecast.toDouble():WindsCalculator::getAveragedWind(actualWinds,legacy?rules->getWindAverageCalculatingType():WindsCalculator::Original).getStrengthToAveragedWind();
    ui->label_actualAvgWind->setText(QString::number(wind) + " m/s");
    if(wind > 0)
        ui->label->setStyleSheet("color: rgb(68, 130, 26);");
    else if(wind < 0)
        ui->label->setStyleSheet("color: rgb(145, 35, 28);");
    else ui->label->setStyleSheet("color: rgb(50, 50, 50);");
}

void CompetitionManagerWindow::updateActualInrunSnow()
{
    if(simulationWeather){actualInrunSnow=simulationWeather->precipitation(simulationSeconds);return;}
    actualInrunSnow += MyRandom::normalDistributionRandom(0, inrunSnowGenerator.getInrunSnowDeviation() / 10);
    qDebug()<<"actt";
    if(actualInrunSnow < 0)
        actualInrunSnow = 0;
    else if(actualInrunSnow > 10)
        actualInrunSnow = 10;
}

void CompetitionManagerWindow::updateActualInrunSnowLevelLabel()
{
    if(actualInrunSnow == 0)
    {
        ui->label_snowLevel->setText(tr("Brak"));
        ui->label_snowLevel->setStyleSheet("color: rgb(145, 145, 145);");
    }
    else if(actualInrunSnow <= 1)
    {
        ui->label_snowLevel->setText(tr("Bardzo niski"));
        ui->label_snowLevel->setStyleSheet("color: rgb(109, 184, 101);");
    }
    else if(actualInrunSnow <= 2.15)
    {
        ui->label_snowLevel->setText(tr("Niski"));
        ui->label_snowLevel->setStyleSheet("color: rgb(135, 179, 114);");
    }
    else if(actualInrunSnow <= 3.3)
    {
        ui->label_snowLevel->setText(tr("Dosyć niski"));
        ui->label_snowLevel->setStyleSheet("color: rgb(147, 173, 120);");
    }
    else if(actualInrunSnow <= 4.6)
    {
        ui->label_snowLevel->setText(tr("Poniżej średniej"));
        ui->label_snowLevel->setStyleSheet("color: rgb(168, 184, 132);");
    }
    else if(actualInrunSnow <= 5.4)
    {
        ui->label_snowLevel->setText(tr("Średni"));
        ui->label_snowLevel->setStyleSheet("color: rgb(212, 209, 133);");
    }
    else if(actualInrunSnow <= 6.4)
    {
        ui->label_snowLevel->setText(tr("Powyżej średniej"));
        ui->label_snowLevel->setStyleSheet("color: rgb(232, 217, 142);");
    }
    else if(actualInrunSnow <= 7.2)
    {
        ui->label_snowLevel->setText(tr("Dość wysoki"));
        ui->label_snowLevel->setStyleSheet("color: rgb(227, 185, 129);");
    }
    else if(actualInrunSnow <= 8.1)
    {
        ui->label_snowLevel->setText(tr("Wysoki"));
        ui->label_snowLevel->setStyleSheet("color: rgb(222, 160, 115);");
    }
    else if(actualInrunSnow <= 9.2)
    {
        ui->label_snowLevel->setText(tr("Bardzo wysoki"));
        ui->label_snowLevel->setStyleSheet("color: rgb(209, 113, 98);");
    }
    else if(actualInrunSnow <= 10)
    {
        ui->label_snowLevel->setText(tr("Ekstremalny"));
        ui->label_snowLevel->setStyleSheet("color: rgb(173, 55, 55);");
    }
}

void CompetitionManagerWindow::disableCompetitionManagementButtons()
{
    ui->pushButton_coachGate->setDisabled(true);
    ui->pushButton_generateNewWinds->setDisabled(true);
    ui->pushButton_jump->setDisabled(true);
    ui->pushButton_manipulateJump->setDisabled(true);
    ui->pushButton_windsGeneratorSettings->setDisabled(true);
    ui->pushButton_inrunSnowGeneratorSettings->setDisabled(true);
    ui->spinBox_actualGate->setDisabled(true);
    ui->checkBox_liveCompetition->setDisabled(true);
    ui->toolButton_autoSimulationActions->setDisabled(true);
    ui->toolButton_cancelActions->setDisabled(true);
}

void CompetitionManagerWindow::enableCompetitionManagementButtons()
{
    ui->pushButton_coachGate->setEnabled(true);
    ui->pushButton_generateNewWinds->setEnabled(true);
    ui->pushButton_jump->setEnabled(true);
    ui->pushButton_manipulateJump->setEnabled(true);
    ui->pushButton_windsGeneratorSettings->setEnabled(!simulationWeather || bool(simulationWeatherSetup));
    ui->pushButton_inrunSnowGeneratorSettings->setEnabled(!simulationWeather || bool(simulationWeatherSetup));
    ui->spinBox_actualGate->setEnabled(true);
    ui->checkBox_liveCompetition->setEnabled(true);
    ui->toolButton_autoSimulationActions->setEnabled(true);
    ui->toolButton_cancelActions->setEnabled(true);
}

void CompetitionManagerWindow::showMessageBoxForNextGroup()
{
    if(!isVisible() || property("sjQuickInstalled").toBool())return;
    if(getType() == CompetitionRules::Team){
        QMessageBox * box = new QMessageBox(this);
        box->setStyleSheet("QMessageBox{color: black; background-color: white;}");
        box->setIcon(QMessageBox::Information);
        box->setWindowTitle(tr("Zakończenie ") + QString::number(dynamic_cast<TeamCompetitionManager *>(manager)->getActualGroup()) + tr(" grupy zawodników"));
        box->setText(tr("Aby przejść do następnej grupy zawodników, wciśnij przycisk na dole okna konkursu"));
        box->addButton("OK", QMessageBox::AcceptRole);
        box->setModal(true);
        box->show();
    }
}

void CompetitionManagerWindow::setupGoToNextButtonForNextGroup()
{
    ui->pushButton_goToNext->setProperty("captionKind","group");
    if(getType() == CompetitionRules::Team){
        TeamCompetitionManager * tmManager = dynamic_cast<TeamCompetitionManager *>(manager);
        ui->pushButton_goToNext->show();
        ui->pushButton_goToNext->setText(tr("Przejdź do ") + QString::number(tmManager->getActualGroup() + 1) + tr(" grupy"));
        ui->pushButton_goToNext->setFocus();
        disableCompetitionManagementButtons();

        QMetaObject::Connection * const connection = new QMetaObject::Connection;
        *connection = connect(ui->pushButton_goToNext, &QPushButton::clicked, this, [this, connection, tmManager](){
            if(property("resultHistoryPaused").toBool())return;
            tmManager->setupNextGroup();
            currentInputJumpManipulator = JumpManipulator();
            updateManipulationIndicator(false);
            if(jump3DOpen)applyAutomaticGate(this);
            refreshNextAthlete();
            enableCompetitionManagementButtons();
            ui->pushButton_goToNext->hide();
            focusCurrentJumper();
            ui->pushButton_jump->setFocus();

            QObject::disconnect(*connection);
            delete connection;
        });
    }
}

void CompetitionManagerWindow::showMessageBoxForNextRound()
{
    if(!isVisible() || property("sjQuickInstalled").toBool())return;
    QMessageBox * box = new QMessageBox(this);
    box->setStyleSheet("QMessageBox{color: black; background-color: white;}");
    box->setIcon(QMessageBox::Information);
    box->setWindowTitle(tr("Zakończenie ") + QString::number(manager->getActualRound()) + tr(" serii"));
    box->setText(tr("Aby przejść do następnej serii, wciśnij przycisk na dole okna konkursu"));
    box->addButton("OK", QMessageBox::AcceptRole);
    box->setModal(true);
    box->show();
}

JumpManipulator CompetitionManagerWindow::getCurrentInputJumpManipulator() const
{
    return currentInputJumpManipulator;
}

void CompetitionManagerWindow::setCurrentInputJumpManipulator(const JumpManipulator &newCurrentInputJumpManipulator)
{
    currentInputJumpManipulator = newCurrentInputJumpManipulator;
    updateManipulationIndicator(true);
}

short CompetitionManagerWindow::getType() const
{
    return type;
}

void CompetitionManagerWindow::setType(short newType)
{
    type = newType;
}

AbstractCompetitionManager *CompetitionManagerWindow::getManager() const
{
    return manager;
}

QVector<KOGroup> CompetitionManagerWindow::getManualKOGroupsFromDialogInputs()
{
    IndividualCompetitionManager * indManager = dynamic_cast<IndividualCompetitionManager *>(manager);
    QDialog dialog(this);
    dialog.setWindowTitle(tr("Dobór grup KO"));
    dialog.setObjectName("manualKoGroupsDialog");
    dialog.setSizeGripEnabled(true);

    QVBoxLayout mainLayout(&dialog);
    QComboBox selectionComboBox(&dialog);
    selectionComboBox.setObjectName("comboBox_groupsSelectionType");
    selectionComboBox.setModel(new QStringListModel({tr("Dobór grup"), tr("Klasyczne"), tr("Równomiernie (1, 11, 21…)"), tr("Losowe (Z podziałem na koszyki)"), tr("Losowe"),tr("Ręcznie"),tr("Na zakładkę (1, 20, 21…)"),tr("Losowo koszykami bez rodaków"),tr("Wyrównany potencjał grup")}, &selectionComboBox));

    QVector<Jumper *> jumpers = indManager->getFilteredJumpersForNextRound();
    QVector<KOGroup> groups = KOGroup::constructKOGroups(&manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()], &jumpers, KOGroup::Random, manager->getCompetitionInfo(), [this](Jumper *j){return currentPotential(j);});
    KOGroupsListView groupsListView(&dialog);
    groupsListView.setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    groupsListView.setKOGroups(&groups);
    groupsListView.setJumpersList(&jumpers);
    selectionComboBox.setCurrentIndex(KOGroup::Random+1);
    groupsListView.fillListLayout();
    mainLayout.addWidget(&selectionComboBox);
    mainLayout.addWidget(&groupsListView, 1);

    connect(&selectionComboBox, qOverload<int>(&QComboBox::activated), &dialog, [this, &selectionComboBox, &groupsListView, &jumpers, &groups](int index){
        if(index<1 || index>4)return;
        auto *round=&manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()];
        int method=index-1;
        if(method==KOGroup::Classic && round->getCountInKOGroup()!=2){method=KOGroup::ForLargerGroups;selectionComboBox.setCurrentIndex(method+1);}
        groups=KOGroup::constructKOGroups(round,&jumpers,method,manager->getCompetitionInfo(), [this](Jumper *j){return currentPotential(j);});
        groupsListView.fillListLayout();
    });

    QDialogButtonBox buttonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttonBox.button(QDialogButtonBox::Ok)->setObjectName("confirmKoGroups");
    buttonBox.button(QDialogButtonBox::Ok)->setText(tr("Rozpocznij serię"));
    buttonBox.button(QDialogButtonBox::Cancel)->setText(tr("Anuluj"));
    connect(&buttonBox, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(&buttonBox, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    mainLayout.addWidget(&buttonBox);

    dialog.setMinimumSize(360, 320);
    QScreen *screen = ResponsiveWindowUtils::screenForWidget(&dialog);
    const QRect availableGeometry = screen != nullptr
        ? screen->availableGeometry()
        : QRect(0, 0, 600, 720);
    const QSize availableSize(qMax(360, availableGeometry.width() - 48),
                              qMax(320, availableGeometry.height() - 48));
    dialog.resize(QSize(600, 720).boundedTo(availableSize));
    if(dialog.exec()!=QDialog::Accepted)return {};
    return groups;
}

void CompetitionManagerWindow::setupVirtualClassificationComboBox()
{
    ui->comboBox_virtualClassification->clear();
    ui->comboBox_virtualClassification->addItem(tr("Wybierz klasyfikację"));
    for(auto & cls : manager->getCompetitionInfo()->getClassificationsReference())
    {
        ui->comboBox_virtualClassification->addItem(cls->getName());
    }
}

void CompetitionManagerWindow::editNextKoGroups()
{
    if(!dynamic_cast<IndividualCompetitionManager *>(manager) || !manager->checkRoundEnd() || manager->checkCompetitionEnd()
        || manager->getActualRound()>=manager->effectiveRoundsCount() || !manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()].getKO())return;
    setProperty("manualKoRequested",true);
    ui->pushButton_goToNext->click();
    setProperty("manualKoRequested",false);
}

void CompetitionManagerWindow::setupGoToNextButtonForNextRound()
{
    ui->pushButton_goToNext->setProperty("captionKind","round");
    ui->pushButton_goToNext->show();
    ui->pushButton_goToNext->setText(tr("Przejdź do ") + QString::number(manager->getActualRound() + 1) + tr(" serii"));
    ui->pushButton_goToNext->setFocus();
    disableCompetitionManagementButtons();

    QMetaObject::Connection * const connection = new QMetaObject::Connection;
    *connection = connect(ui->pushButton_goToNext, &QPushButton::clicked, this, [this, connection](){
        if(property("resultHistoryPaused").toBool())return;
        Jumper *previewJumper=!jumperResultsWidget->isHidden() && jumperResultsWidget->getJumperResult() ? jumperResultsWidget->getJumperResult()->getJumper() : nullptr;
        const bool condition1=dynamic_cast<IndividualCompetitionManager *>(manager) && manager->effectiveRoundsCount()>manager->getActualRound();
        const bool condition2=condition1 && manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()].getKO()
            && (manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()].getKoGroupsSelectionType()==CompetitionRules::Manual || property("manualKoRequested").toBool());

        QVector<KOGroup> manualGroups;
        if(condition1 && condition2){manualGroups=getManualKOGroupsFromDialogInputs();if(manualGroups.isEmpty())return;}
        jumperResultsWidget->hide();
        if(condition1 && condition2)
            dynamic_cast<IndividualCompetitionManager *>(manager)->setupNextRound(manualGroups);
        else if(dynamic_cast<IndividualCompetitionManager *>(manager) != nullptr)
            dynamic_cast<IndividualCompetitionManager *>(manager)->setupNextRound();
        else
            manager->setupNextRound();
        advanceRoundWeather();

        IndividualCompetitionManager * indManager = dynamic_cast<IndividualCompetitionManager *>(manager);
        if(indManager != nullptr)
        {
            if(KOManager != nullptr)
            {
                delete KOManager;
                KOManager = nullptr;
                indManager->setKOManager(nullptr);
                delete KOGroupsResultsModel;
                ui->tableView_KOGroupResults->hide();
                startListModel->setKOGroups(nullptr);
            }
            if(indManager->getCompetitionRules()->getRoundsReference()[manager->getActualRound() - 1].getKO() == true)
            {
                KOManager = new KORoundManager(indManager->getRoundsKOGroupsReference()[manager->getActualRound() - 1], manager->getResults(), &indManager->getCompetitionRules()->getRoundsReference()[manager->getActualRound() - 1], dynamic_cast<IndividualCompetitionManager *>(manager));
                KOManager->updateJumpersSortedByResults();
                if(manager->effectiveRoundsCount() > manager->getActualRound())
                    KOManager->setLuckyLosersCount(manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()].getCount() - (KOManager->getGroups()->count() * KOManager->getRoundInfo()->getAdvancingFromKOGroup()));
                else
                    KOManager->setLuckyLosersCount(0);
                KOManager->updateActualGroup(manager->getActualJumper());
                KOManager->setIndManager(dynamic_cast<IndividualCompetitionManager *>(manager));
                indManager->setKOManager(KOManager);
                KOGroupsResultsModel = new KOGroupResultsTableModel(KOManager, &dynamic_cast<IndividualCompetitionManager *>(manager)->getRoundsKOGroupsReference()[manager->getActualRound() - 1]->first(), this);
                ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
                ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
                ui->tableView_KOGroupResults->show();
                startListModel->setKOGroups(KOManager->getGroups());
            }
        }

        if(getType() == CompetitionRules::Team)
            teamResultsTreeModel->setTeams(&dynamic_cast<TeamCompetitionManager *>(manager)->getRoundsTeamsReference()[0]);
        currentInputJumpManipulator = JumpManipulator();
        updateManipulationIndicator(false);
        refreshNextAthlete();
        enableCompetitionManagementButtons();
        ui->pushButton_goToNext->hide();
        focusCurrentJumper();
        ui->pushButton_jump->setFocus();

        refreshAutomaticJumpPreview(jumperResultsWidget,manager->getResults(),previewJumper);
        QObject::disconnect(*connection);
        delete connection;
    });
}

void CompetitionManagerWindow::showMessageBoxForQualificationsEnd()
{
    QMessageBox * box = new QMessageBox(this);
    box->setStyleSheet("QMessageBox{color: black; background-color: white;}");
    box->setIcon(QMessageBox::Information);
    box->setWindowTitle(tr("Zakończenie kwalifikacji"));
    box->setText(tr("Aby przejść do konkursu, wciśnij przycisk na dole okna konkursu"));
    box->addButton("OK", QMessageBox::AcceptRole);
    box->setModal(true);
    box->show();
    accept();
}

void CompetitionManagerWindow::setupGoToNextButtonForQualificationsEnd()
{
    ui->pushButton_goToNext->setProperty("captionKind","qualifications");
    ui->pushButton_goToNext->show();
    ui->pushButton_goToNext->setText(tr("Przejdź do konkursu"));
    ui->pushButton_goToNext->setFocus();
    disableCompetitionManagementButtons();

    switch(getType())
    {
    case CompetitionRules::Individual:{
        QMetaObject::Connection * const connection = new QMetaObject::Connection;
        *connection = connect(ui->pushButton_goToNext, &QPushButton::clicked, [this, connection](){
        if(property("resultHistoryPaused").toBool())return;
            accept();

            QObject::disconnect(*connection);
            delete connection;
        });
    }
    }
}

void CompetitionManagerWindow::showMessageBoxForCompetitionEnd()
{
    if(!isVisible() || property("sjQuickInstalled").toBool())return;
    QMessageBox * box = new QMessageBox(this);
    box->setStyleSheet("QMessageBox{color: black; background-color: white;}");
    box->setIcon(QMessageBox::Information);
    switch(manager->getCompetitionInfo()->getSerieType()){
    case CompetitionInfo::Competition:{
        box->setWindowTitle(tr("Zakończenie konkursu"));
        box->setText(tr("Aby zakończyć konkurs, wciśnij przycisk na dole okna konkursu"));
        break;
    }
    case CompetitionInfo::Qualifications:{
        box->setWindowTitle(tr("Zakończenie kwalifikacji"));
        box->setText(tr("Aby zakończyć kwalifikacje, wciśnij przycisk na dole okna konkursu"));
        break;
    }
    case CompetitionInfo::TrialRound:{
        box->setWindowTitle(tr("Zakończenie serii próbnej"));
        box->setText(tr("Aby zakończyć serię próbną, wciśnij przycisk na dole okna konkursu"));
        break;
    }
    case CompetitionInfo::Training:{
        box->setWindowTitle(tr("Zakończenie treningu"));
        box->setText(tr("Aby zakończyć trening, wciśnij przycisk na dole okna konkursu"));
        break;
    }
    }
    box->addButton("OK", QMessageBox::AcceptRole);
    box->setModal(true);
    box->show();
}

void CompetitionManagerWindow::setupGoToNextButtonForCompetitionEnd()
{
    ui->pushButton_goToNext->setProperty("captionKind","end");
    ui->pushButton_goToNext->show();
    switch(manager->getCompetitionInfo()->getSerieType()){
    case CompetitionInfo::Competition:
        ui->pushButton_goToNext->setText(tr("Zakończ konkurs"));
        break;
    case CompetitionInfo::Qualifications:
        ui->pushButton_goToNext->setText(tr("Zakończ kwalifikacje"));
        break;
    case CompetitionInfo::TrialRound:
        ui->pushButton_goToNext->setText(tr("Zakończ serię próbną"));
        break;
    case CompetitionInfo::Training:
        ui->pushButton_goToNext->setText(tr("Zakończ trening"));
        break;
    }

    ui->pushButton_goToNext->setFocus();

    disableCompetitionManagementButtons();

    QMetaObject::Connection * const connection = new QMetaObject::Connection;
    *connection = connect(ui->pushButton_goToNext, &QPushButton::clicked, [this, connection](){
        if(property("resultHistoryPaused").toBool())return;
        accept();

        QObject::disconnect(*connection);
        delete connection;
    });
}

void CompetitionManagerWindow::changeEvent(QEvent *event)
{
    QDialog::changeEvent(event);
    if(event->type()!=QEvent::LanguageChange || !ui || !manager)return;
    // These captions are assigned at runtime, so retranslateUi cannot refresh
    // them. Do not reset the form: it also contains current scores and flags.
    const auto kind=ui->pushButton_goToNext->property("captionKind").toString();
    if(kind=="end")switch(manager->getCompetitionInfo()->getSerieType()) {
    case CompetitionInfo::Competition:ui->pushButton_goToNext->setText(tr("Zakończ konkurs"));break;
    case CompetitionInfo::Qualifications:ui->pushButton_goToNext->setText(tr("Zakończ kwalifikacje"));break;
    case CompetitionInfo::TrialRound:ui->pushButton_goToNext->setText(tr("Zakończ serię próbną"));break;
    case CompetitionInfo::Training:ui->pushButton_goToNext->setText(tr("Zakończ trening"));break;
    }
    else if(kind=="qualifications")ui->pushButton_goToNext->setText(tr("Przejdź do konkursu"));
    else if(kind=="round")ui->pushButton_goToNext->setText(tr("Przejdź do ")+QString::number(manager->getActualRound()+1)+tr(" serii"));
    else if(kind=="group")if(auto *team=dynamic_cast<TeamCompetitionManager *>(manager))
        ui->pushButton_goToNext->setText(tr("Przejdź do ")+QString::number(team->getActualGroup()+1)+tr(" grupy"));
}


void CompetitionManagerWindow::autoSimulateRound()
{
    if(jumpInProgress || bulkSimulationInProgress)return;
    if(property("resultHistoryPaused").toBool())return;
    if(manager->checkCompetitionEnd())
        return;
    if(!quietSimulation && QMessageBox::question(this, tr("Automatyczna symulacja serii"),
                             tr("Rozegrać automatycznie wszystkie pozostałe skoki w aktualnej serii?"),
                             QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;

    setAutomaticPlayback(false);
    QScopedValueRollback<bool> bulk(bulkSimulationInProgress, true);gateQualityCache.clear();
    jumperResultsWidget->hide();
    Jumper *lastSimulatedJumper = nullptr;
    if(getType() == CompetitionRules::Individual)
        resultsTableModel->setLastJumper(nullptr);
    else
        teamResultsTreeModel->setLastTeam(nullptr);
    IndividualCompetitionManager * indManager = dynamic_cast<IndividualCompetitionManager *>(manager);
    TeamCompetitionManager * tmManager = dynamic_cast<TeamCompetitionManager *>(manager);
    while(manager->checkRoundEnd() != true && manager->checkCompetitionEnd() != true){
        JumpData jump = simulateCurrentJump();
        notifyTeamDisqualification(jump);
        lastSimulatedJumper = jump.getJumper();
        if(manipulationPending)
        {
            currentInputJumpManipulator = JumpManipulator();
            updateManipulationIndicator(false);
        }
        jump.setCompetition(manager->getCompetitionInfo());
        if(type == CompetitionRules::Individual){
            indManager->getResults()->addJump(indManager->getActualJumper(), jump);
        }
        else if(type == CompetitionRules::Team){
            tmManager->getResults()->addJump(tmManager->getActualTeam(), jump);
            teamResultsTreeModel->setLastTeam(tmManager->getActualTeam());
            tmManager->getResults()->getResultOfTeam(tmManager->getActualTeam())->updateTeamJumpersResults();
        }

        int status = StartListCompetitorStatus::Finished;
        if(jump.getDSQ())
            status = StartListCompetitorStatus::Dsq;
        else if(jump.getDNS())
            status = StartListCompetitorStatus::Dns;
        StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setJumpStatus(status);

        bool ok = false;
        if(jump.getLanding().getType() == Landing::Fall && jump.getDistance() >= 0.95 * jump.getHill()->getHSPoint() && manager->getCompetitionRules()->getHas95HSRule()){
            ok = true;
        }
        StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setQualifiedBy95HSRule(ok);
        manager->updateLastQualifiedResult();
        manager->updateLeaderResult();
        manager->updateLast10Judges();

        if(KOManager != nullptr)
        {
            KOManager->updateActualGroup(manager->getActualJumper());
            KOManager->updateJumpersSortedByResults();
            KOManager->updateStatuses();
        }
        manager->updateCompetitorsAdvanceStatuses();
        if(getType() == CompetitionRules::Team)
            teamResultsTreeModel->setTeams(&dynamic_cast<TeamCompetitionManager *>(manager)->getRoundsTeamsReference()[0]);

        refreshWindSnapshot();
        updateActualInrunSnow();
        if(manager->isAllJumpsAreFinished() == false)
            manager->setActualJumperToNextUnfinished();
        if(type == CompetitionRules::Team && (tmManager->getActualGroup() != tmManager->getCompetitionRules()->getJumpersInTeamCount())){
            if(tmManager->checkGroupEnd()){
                tmManager->setupNextGroup();
            }
        }

    }

    startListModel->refresh();
    bulkSimulationInProgress = false;
    emit manager->actualJumperChanged();
    if(getType() == CompetitionRules::Individual){
        ui->tableView_results->setModel(nullptr);
        ui->tableView_results->setModel(resultsTableModel);
        ResponsiveWindowUtils::configureTableColumns(ui->tableView_results);
        if(KOManager != nullptr)
        {
            KOManager->updateActualGroup(manager->getActualJumper());
            KOManager->updateJumpersSortedByResults();
            KOManager->updateStatuses();
            KOGroupsResultsModel->setGroup(KOManager->getActualGroup());
            manager->updateLastQualifiedResult();
            updateToAdvanceDistanceLabel();
            ui->tableView_KOGroupResults->setModel(nullptr);
            ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
            ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
        }
    }
    else if(getType() == CompetitionRules::Team){
        teamResultsTreeModel->setupTreeItems();
        teamResultsTreeView->setModel(nullptr);
        teamResultsTreeView->setModel(teamResultsTreeModel);
        ResponsiveWindowUtils::configureTreeColumns(teamResultsTreeView);
        teamResultsTreeView->expandToDepth(0);
    }

    manager->updateLast10Judges();
    updateToBeatDistanceLabel();
    updateToAdvanceDistanceLabel();
    updatePointsToTheLeaderLabel();
    updateAvgWindLabel();
    updateActualInrunSnowLevelLabel();

    manager->updateCompetitorsAdvanceStatuses();
    checkRecordsByResults(manager->getResults());
    emit ui->comboBox_virtualClassification->currentIndexChanged(ui->comboBox_virtualClassification->currentIndex());

    if(manager->checkCompetitionEnd() == true){
        setupGoToNextButtonForCompetitionEnd();
        showMessageBoxForCompetitionEnd();
    }
    else if(manager->checkRoundEnd() == true){
        setupGoToNextButtonForNextRound();
        showMessageBoxForNextRound();
    }
    refreshAutomaticJumpPreview(jumperResultsWidget,manager->getResults(),lastSimulatedJumper);
}

void CompetitionManagerWindow::autoSimulateCompetition()
{
    if(jumpInProgress || bulkSimulationInProgress)return;
    if(property("resultHistoryPaused").toBool())return;
    if(manager->checkCompetitionEnd())
        return;
    if(!quietSimulation && !property("quickSeasonSimulation").toBool() && QMessageBox::question(this, tr("Automatyczna symulacja konkursu"),
                             tr("Rozegrać automatycznie cały pozostały konkurs? Tej operacji nie można cofnąć."),
                             QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;

    setAutomaticPlayback(false);
    QScopedValueRollback<bool> quietRecords(personalBestNotificationsSuppressed,personalBestNotificationsSuppressed || property("quickSeasonSimulation").toBool());
    QScopedValueRollback<bool> bulk(bulkSimulationInProgress, true);gateQualityCache.clear();
    jumperResultsWidget->hide();
    Jumper *lastSimulatedJumper = nullptr;
    if(getType() == CompetitionRules::Individual)
        resultsTableModel->setLastJumper(nullptr);
    else
        teamResultsTreeModel->setLastTeam(nullptr);
    IndividualCompetitionManager * indManager = dynamic_cast<IndividualCompetitionManager *>(manager);
    TeamCompetitionManager * tmManager = dynamic_cast<TeamCompetitionManager *>(manager);
    if(manager->checkRoundEnd() && !manager->checkCompetitionEnd())ui->pushButton_goToNext->click(); // taken up again between two rounds
    while(manager->checkCompetitionEnd() != true){
        JumpData jump = simulateCurrentJump();
        notifyTeamDisqualification(jump);
        lastSimulatedJumper = jump.getJumper();
        if(manipulationPending)
        {
            currentInputJumpManipulator = JumpManipulator();
            updateManipulationIndicator(false);
        }
        jump.setCompetition(manager->getCompetitionInfo());
        if(type == CompetitionRules::Individual){
            indManager->getResults()->addJump(indManager->getActualJumper(), jump);
        }
        else if(type == CompetitionRules::Team){
            tmManager->getResults()->addJump(tmManager->getActualTeam(), jump);
            teamResultsTreeModel->setLastTeam(tmManager->getActualTeam());
            tmManager->getResults()->getResultOfTeam(tmManager->getActualTeam())->updateTeamJumpersResults();
        }

        int status = StartListCompetitorStatus::Finished;
        if(jump.getDSQ())
            status = StartListCompetitorStatus::Dsq;
        else if(jump.getDNS())
            status = StartListCompetitorStatus::Dns;
        StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setJumpStatus(status);

        bool ok = false;
        if(jump.getLanding().getType() == Landing::Fall && jump.getDistance() >= 0.95 * jump.getHill()->getHSPoint() && manager->getCompetitionRules()->getHas95HSRule()){
            ok = true;
        }
        StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setQualifiedBy95HSRule(ok);
        manager->updateLast10Judges();

        if(KOManager != nullptr)
        {
            KOManager->updateActualGroup(manager->getActualJumper());
            KOManager->updateJumpersSortedByResults();
            KOManager->updateStatuses();
        }
        // Advancement colours are not displayed during bulk playback.
        // Round setup consumes these statuses, so calculate them at its boundary.
        if(manager->checkRoundEnd())manager->updateCompetitorsAdvanceStatuses();

        refreshWindSnapshot();
        updateActualInrunSnow();

        if(manager->isAllJumpsAreFinished() == false)
            manager->setActualJumperToNextUnfinished();
        if(manager->checkRoundEnd() && (manager->getActualRound() != manager->getCompetitionRules()->getRounds().count() && manager->getActualRound() != manager->getCompetitionInfo()->getExceptionalRoundsCount())){
            if(type == CompetitionRules::Individual)
            {
                auto &nextRound=manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()];
                const int groupMethod=nextRound.getKoGroupsSelectionType();
                if(property("quickSeasonSimulation").toBool() && groupMethod==CompetitionRules::Manual)nextRound.setKoGroupsSelectionType(CompetitionRules::Random);
                indManager->setupNextRound();
                nextRound.setKoGroupsSelectionType(groupMethod);advanceRoundWeather();
                IndividualCompetitionManager * indManager = dynamic_cast<IndividualCompetitionManager *>(manager);
                if(indManager != nullptr)
                {
                    if(KOManager != nullptr)
                    {
                        delete KOManager;
                        KOManager = nullptr;
                        indManager->setKOManager(nullptr);
                        delete KOGroupsResultsModel;
                        ui->tableView_KOGroupResults->hide();
                        startListModel->setKOGroups(nullptr);
                    }
                    if(indManager->getCompetitionRules()->getRoundsReference()[manager->getActualRound() - 1].getKO() == true)
                    {
                        KOManager = new KORoundManager(indManager->getRoundsKOGroupsReference()[manager->getActualRound() - 1], manager->getResults(), &indManager->getCompetitionRules()->getRoundsReference()[manager->getActualRound() - 1], dynamic_cast<IndividualCompetitionManager *>(manager));
                        KOManager->updateJumpersSortedByResults();
                        if(manager->effectiveRoundsCount() > manager->getActualRound())
                            KOManager->setLuckyLosersCount(manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()].getCount() - (KOManager->getGroups()->count() * KOManager->getRoundInfo()->getAdvancingFromKOGroup()));
                        else
                            KOManager->setLuckyLosersCount(0);
                        KOManager->updateActualGroup(manager->getActualJumper());
                        KOManager->setIndManager(dynamic_cast<IndividualCompetitionManager *>(manager));
                        indManager->setKOManager(KOManager);
                        KOGroupsResultsModel = new KOGroupResultsTableModel(KOManager, &dynamic_cast<IndividualCompetitionManager *>(manager)->getRoundsKOGroupsReference()[manager->getActualRound() - 1]->first(), this);
                        ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
                        ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
                        ui->tableView_KOGroupResults->show();
                        startListModel->setKOGroups(KOManager->getGroups());
                    }
                }
            }
            else if(type == CompetitionRules::Team){
                tmManager->setupNextRound();advanceRoundWeather();
                teamResultsTreeModel->setTeams(&dynamic_cast<TeamCompetitionManager *>(manager)->getRoundsTeamsReference()[0]);
            }
        }
        else if(type == CompetitionRules::Team && (tmManager->getActualGroup() != tmManager->getCompetitionRules()->getJumpersInTeamCount())){
            if(tmManager->checkGroupEnd()){
                tmManager->setupNextGroup();
            }
        }
    }

    startListModel->refresh();
    bulkSimulationInProgress = false;
    manager->updateLeaderResult();
    manager->updateLastQualifiedResult();
    // A quick season simulation never shows this window: it keeps the results state but
    // skips rebuilding tables, labels and the virtual classification preview.
    const bool headless=property("quickSeasonSimulation").toBool();
    if(!headless){
        refreshWindSnapshot();
        emit manager->actualJumperChanged();
    }
    if(getType() == CompetitionRules::Individual){
        if(!headless){
            ui->tableView_results->setModel(nullptr);
            ui->tableView_results->setModel(resultsTableModel);
            ResponsiveWindowUtils::configureTableColumns(ui->tableView_results);
        }
        if(KOManager != nullptr)
        {
            KOManager->updateActualGroup(manager->getActualJumper());
            KOManager->updateJumpersSortedByResults();
            KOManager->updateStatuses();
            KOGroupsResultsModel->setGroup(KOManager->getActualGroup());
            manager->updateLastQualifiedResult();
            if(!headless){
                updateToAdvanceDistanceLabel();
                ui->tableView_KOGroupResults->setModel(nullptr);
                ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
                ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
            }
        }
    }
    else if(getType() == CompetitionRules::Team && !headless){
        teamResultsTreeModel->setupTreeItems();
        teamResultsTreeView->setModel(nullptr);
        teamResultsTreeView->setModel(teamResultsTreeModel);
        ResponsiveWindowUtils::configureTreeColumns(teamResultsTreeView);
        teamResultsTreeView->expandToDepth(0);
    }//teams sie psuje kiedy jest ostatnia seria

    manager->updateLast10Judges();
    if(!headless){
        updateToBeatDistanceLabel();
        updateToAdvanceDistanceLabel();
        updatePointsToTheLeaderLabel();
        updateAvgWindLabel();
        updateActualInrunSnowLevelLabel();
        emit ui->comboBox_virtualClassification->currentIndexChanged(ui->comboBox_virtualClassification->currentIndex());
    }

    manager->updateCompetitorsAdvanceStatuses();
    checkRecordsByResults(manager->getResults());

    if(manager->checkCompetitionEnd() == true){
        setupGoToNextButtonForCompetitionEnd();
        showMessageBoxForCompetitionEnd();
    }
    if(!headless)refreshAutomaticJumpPreview(jumperResultsWidget,manager->getResults(),lastSimulatedJumper);
}

void CompetitionManagerWindow::autoSimulateGroup()
{
    if(jumpInProgress || bulkSimulationInProgress)return;
    if(property("resultHistoryPaused").toBool())return;
    if(manager->checkCompetitionEnd())
        return;
    if(!quietSimulation && QMessageBox::question(this, tr("Automatyczna symulacja grupy"),
                             tr("Rozegrać automatycznie wszystkie pozostałe skoki w aktualnej grupie?"),
                             QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;

    setAutomaticPlayback(false);
    QScopedValueRollback<bool> bulk(bulkSimulationInProgress, true);gateQualityCache.clear();
    jumperResultsWidget->hide();
    Jumper *lastSimulatedJumper = nullptr;
    teamResultsTreeModel->setLastTeam(nullptr);
    if(getType() == CompetitionRules::Team){
        TeamCompetitionManager * tmManager = dynamic_cast<TeamCompetitionManager *>(manager);
        while(tmManager->checkGroupEnd() != true){
            JumpData jump = simulateCurrentJump();
        notifyTeamDisqualification(jump);
            lastSimulatedJumper = jump.getJumper();
            if(manipulationPending)
            {
                currentInputJumpManipulator = JumpManipulator();
                updateManipulationIndicator(false);
            }
            jump.setCompetition(manager->getCompetitionInfo());
            tmManager->getResults()->addJump(tmManager->getActualTeam(), jump);
            teamResultsTreeModel->setLastTeam(tmManager->getActualTeam());
            tmManager->getResults()->getResultOfTeam(tmManager->getActualTeam())->updateTeamJumpersResults();

            int status = StartListCompetitorStatus::Finished;
            if(jump.getDSQ())
                status = StartListCompetitorStatus::Dsq;
            else if(jump.getDNS())
                status = StartListCompetitorStatus::Dns;
            StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setJumpStatus(status);

            bool ok = false;
            if(jump.getLanding().getType() == Landing::Fall && jump.getDistance() >= 0.95 * jump.getHill()->getHSPoint() && manager->getCompetitionRules()->getHas95HSRule()){
                ok = true;
            }
            StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setQualifiedBy95HSRule(ok);
            manager->updateLastQualifiedResult();
            manager->updateLeaderResult();
            manager->updateLast10Judges();

            manager->updateCompetitorsAdvanceStatuses();

            refreshWindSnapshot();
            updateActualInrunSnow();
            if(manager->isAllJumpsAreFinished() == false)
                manager->setActualJumperToNextUnfinished();
        }

        startListModel->refresh();
        bulkSimulationInProgress = false;
        emit manager->actualJumperChanged();
        teamResultsTreeModel->setupTreeItems();
        teamResultsTreeView->setModel(nullptr);
        teamResultsTreeView->setModel(teamResultsTreeModel);
        ResponsiveWindowUtils::configureTreeColumns(teamResultsTreeView);
        teamResultsTreeView->expandToDepth(0);

        manager->updateLast10Judges();
        updateToBeatDistanceLabel();
        updateToAdvanceDistanceLabel();
        updatePointsToTheLeaderLabel();
        updateAvgWindLabel();
        updateActualInrunSnowLevelLabel();

        manager->updateCompetitorsAdvanceStatuses();
        checkRecordsByResults(manager->getResults());
        emit ui->comboBox_virtualClassification->currentIndexChanged(ui->comboBox_virtualClassification->currentIndex());

        if(manager->checkCompetitionEnd() == true){
            setupGoToNextButtonForCompetitionEnd();
            showMessageBoxForCompetitionEnd();
        }
        else if(manager->checkRoundEnd() == true){
            setupGoToNextButtonForNextRound();
            showMessageBoxForNextRound();
        }
        else if(tmManager->checkGroupEnd() == true){
            setupGoToNextButtonForNextGroup();
            showMessageBoxForNextGroup();
        }
        refreshAutomaticJumpPreview(jumperResultsWidget,manager->getResults(),lastSimulatedJumper);
    }
}

void CompetitionManagerWindow::autoSimulateJumps()
{
    if(jumpInProgress || bulkSimulationInProgress)return;
    if(property("resultHistoryPaused").toBool())return;
    if(manager->checkCompetitionEnd())
        return;

    bool ok = true;
    const int jumpsCount = quietSimulation ? quietCount : QInputDialog::getInt(this, tr("Symulacja kilku skoków"),
                                                tr("Liczba kolejnych skoków (maksymalnie 10 000)"),
                                                5, 1, 10000, 1, &ok);
    if(ok == true){
        setAutomaticPlayback(false);
    QScopedValueRollback<bool> bulk(bulkSimulationInProgress, true);gateQualityCache.clear();
        jumperResultsWidget->hide();
        Jumper *lastSimulatedJumper = nullptr;
        for(int i = 0; i < jumpsCount; i++){
            IndividualCompetitionManager * indManager = dynamic_cast<IndividualCompetitionManager *>(manager);
            TeamCompetitionManager * tmManager = dynamic_cast<TeamCompetitionManager *>(manager);
            JumpData jump = simulateCurrentJump();
        notifyTeamDisqualification(jump);
            lastSimulatedJumper = jump.getJumper();
            if(manipulationPending)
            {
                currentInputJumpManipulator = JumpManipulator();
                updateManipulationIndicator(false);
            }
            jump.setCompetition(manager->getCompetitionInfo());
            if(type == CompetitionRules::Individual){
                indManager->getResults()->addJump(indManager->getActualJumper(), jump);
            }
            else if(type == CompetitionRules::Team){
                tmManager->getResults()->addJump(tmManager->getActualTeam(), jump);
            teamResultsTreeModel->setLastTeam(tmManager->getActualTeam());
                tmManager->getResults()->getResultOfTeam(tmManager->getActualTeam())->updateTeamJumpersResults();
            }

            checkRecords(jump);

            int status = StartListCompetitorStatus::Finished;
            if(jump.getDSQ())
                status = StartListCompetitorStatus::Dsq;
            else if(jump.getDNS())
                status = StartListCompetitorStatus::Dns;
            StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setJumpStatus(status);

            bool ok = false;
            if(jump.getLanding().getType() == Landing::Fall && jump.getDistance() >= 0.95 * jump.getHill()->getHSPoint() && manager->getCompetitionRules()->getHas95HSRule()){
                ok = true;
            }
            StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setQualifiedBy95HSRule(ok);
            manager->updateLastQualifiedResult();
            manager->updateLeaderResult();
            manager->updateLast10Judges();

            if(KOManager != nullptr)
            {
                KOManager->updateActualGroup(manager->getActualJumper());
                KOManager->updateJumpersSortedByResults();
                KOManager->updateStatuses();
            }
            manager->updateCompetitorsAdvanceStatuses();

            refreshWindSnapshot();
            updateActualInrunSnow();
            if(type == CompetitionRules::Individual)
                resultsTableModel->setLastJumper(manager->getActualJumper());
            else
                teamResultsTreeModel->setLastTeam(static_cast<TeamCompetitionManager*>(manager)->getActualTeam());

            if(manager->isAllJumpsAreFinished() == false)
                manager->setActualJumperToNextUnfinished();

            if(manager->checkCompetitionEnd() == true)
                break;
            if(quietSimulation && manager->checkRoundEnd()) // the 3D view shows the break before the next round
                break;
            if(manager->checkRoundEnd() && (manager->getActualRound() != manager->getCompetitionRules()->getRounds().count() && manager->getActualRound() != manager->getCompetitionInfo()->getExceptionalRoundsCount()) && i+1 < jumpsCount){
                if(type == CompetitionRules::Individual)
                {
                    if(getType() == CompetitionRules::Individual)
                        resultsTableModel->setLastJumper(nullptr);
                    indManager->setupNextRound();advanceRoundWeather();
                    IndividualCompetitionManager * indManager = dynamic_cast<IndividualCompetitionManager *>(manager);
                    if(indManager != nullptr)
                    {
                        if(KOManager != nullptr)
                        {
                            delete KOManager;
                            KOManager = nullptr;
                            indManager->setKOManager(nullptr);
                            delete KOGroupsResultsModel;
                            ui->tableView_KOGroupResults->hide();
                            startListModel->setKOGroups(nullptr);
                        }
                        if(indManager->getCompetitionRules()->getRoundsReference()[manager->getActualRound() - 1].getKO() == true)
                        {
                            KOManager = new KORoundManager(indManager->getRoundsKOGroupsReference()[manager->getActualRound() - 1], manager->getResults(), &indManager->getCompetitionRules()->getRoundsReference()[manager->getActualRound() - 1], dynamic_cast<IndividualCompetitionManager *>(manager));
                            KOManager->updateJumpersSortedByResults();
                            if(manager->effectiveRoundsCount() > manager->getActualRound())
                                KOManager->setLuckyLosersCount(manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()].getCount() - (KOManager->getGroups()->count() * KOManager->getRoundInfo()->getAdvancingFromKOGroup()));
                            else
                                KOManager->setLuckyLosersCount(0);
                            KOManager->updateActualGroup(manager->getActualJumper());
                            KOManager->setIndManager(dynamic_cast<IndividualCompetitionManager *>(manager));
                            indManager->setKOManager(KOManager);
                            KOGroupsResultsModel = new KOGroupResultsTableModel(KOManager, &dynamic_cast<IndividualCompetitionManager *>(manager)->getRoundsKOGroupsReference()[manager->getActualRound() - 1]->first(), this);
                            ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
                            ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
                            ui->tableView_KOGroupResults->show();
                            startListModel->setKOGroups(KOManager->getGroups());
                        }
                    }
                }
                else if(type == CompetitionRules::Team){
                    teamResultsTreeModel->setLastTeam(nullptr);
                    tmManager->setupNextRound();advanceRoundWeather();
                    teamResultsTreeModel->setTeams(&dynamic_cast<TeamCompetitionManager *>(manager)->getRoundsTeamsReference()[0]);
                }
            }
            else if(type == CompetitionRules::Team && (tmManager->getActualGroup() != tmManager->getCompetitionRules()->getJumpersInTeamCount())){
                if(tmManager->checkGroupEnd()){
                    tmManager->setupNextGroup();
                }
            }
        }

        startListModel->refresh();
        bulkSimulationInProgress = false;
        emit manager->actualJumperChanged();
        if(getType() == CompetitionRules::Individual){
            ui->tableView_results->setModel(nullptr);
            ui->tableView_results->setModel(resultsTableModel);
            ResponsiveWindowUtils::configureTableColumns(ui->tableView_results);
            if(KOManager != nullptr)
            {
                KOManager->updateActualGroup(manager->getActualJumper());
                KOManager->updateJumpersSortedByResults();
                KOManager->updateStatuses();
                KOGroupsResultsModel->setGroup(KOManager->getActualGroup());
                manager->updateLastQualifiedResult();
                updateToAdvanceDistanceLabel();
                ui->tableView_KOGroupResults->setModel(nullptr);
                ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
                ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
            }
        }
        else if(getType() == CompetitionRules::Team){
            teamResultsTreeModel->setupTreeItems();
            teamResultsTreeView->setModel(nullptr);
            teamResultsTreeView->setModel(teamResultsTreeModel);
            ResponsiveWindowUtils::configureTreeColumns(teamResultsTreeView);
            teamResultsTreeView->expandToDepth(0);
        }

        manager->updateLast10Judges();
        updateToBeatDistanceLabel();
        updateToAdvanceDistanceLabel();
        updatePointsToTheLeaderLabel();
        updateAvgWindLabel();
        updateActualInrunSnowLevelLabel();
        emit ui->comboBox_virtualClassification->currentIndexChanged(ui->comboBox_virtualClassification->currentIndex());

        manager->updateCompetitorsAdvanceStatuses();

        if(manager->checkCompetitionEnd() == true){
            if(getType() == CompetitionRules::Individual)
                resultsTableModel->setLastJumper(nullptr);
            else
                teamResultsTreeModel->setLastTeam(nullptr);
            setupGoToNextButtonForCompetitionEnd();
            showMessageBoxForCompetitionEnd();
        }
        else if(quietSimulation && manager->checkRoundEnd())setupGoToNextButtonForNextRound();
        refreshAutomaticJumpPreview(jumperResultsWidget,manager->getResults(),lastSimulatedJumper);
    }
}

void CompetitionManagerWindow::showPersonalBestNotification(const QString &title, const QString &message)
{
    QMessageBox box(QMessageBox::Information, title, message, QMessageBox::Ok, this);
    QAbstractButton *dontShowButton = box.addButton(
        tr("Nie pokazuj podczas tego konkursu"), QMessageBox::ActionRole);
    box.exec();

    if(box.clickedButton() == dontShowButton)
        personalBestNotificationsSuppressed = true;
}

void CompetitionManagerWindow::checkRecords(JumpData &jump, bool multipleRecords)
{
    if(jump.getDNS())return;
    // Many jumps simulated in the 3D view: only a new record of the hill is told.
    const bool announce=!property("quickSeasonSimulation").toBool() && !quietSimulation,in3D=jump3DOpen && !multipleRecords && !quietSimulation;
    const auto metres=[](double distance){return QLocale().toString(distance,'f',1)+" m";};
    if(jump.getJumper() && !originalPersonalBests.contains(jump.getJumper()))originalPersonalBests.insert(jump.getJumper(),jump.getJumper()->getPersonalBest());
    if(jump.getHill() && !originalHillRecords.contains(jump.getHill()))originalHillRecords.insert(jump.getHill(),jump.getHill()->getRecord());
    if(jump.getCompetition()->getRulesPointer()->getHillRecordBreaking() == true && (jump.getLanding().getType() == Landing::TelemarkLanding || jump.getLanding().getType() == Landing::BothLegsLanding) && (singleCompetition == false || GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords() == true)){
        if(roundDoubleToHalf(jump.getDistance()) == roundDoubleToHalf(jump.getHill()->getRecord()) && multipleRecords == false)
        {
            if(in3D)emit jump3DNotice(tr("Wyrównany rekord skoczni"),metres(jump.getDistance()));
            else if(announce)QMessageBox::information(this, QObject::tr("Wyrównanie rekordu skoczni"), tr("%1 wyrównał rekord skoczni %2, wynoszący %3m").arg(jump.getJumper()->getTextInfo()).arg(jump.getHill()->getHillText()).arg(QString::number(jump.getHill()->getRecord(), 'f', 1)), QMessageBox::Ok);
        }
        else if(roundDoubleToHalf(jump.getDistance()) > roundDoubleToHalf(jump.getHill()->getRecord()))
        {
            if(in3D || (quietSimulation && jump3DOpen))emit jump3DNotice(tr("Rekord skoczni"),tr("%1 (poprzedni %2)").arg(metres(jump.getDistance()),metres(jump.getHill()->getRecord())));
            else if(announce)QMessageBox::information(this, QObject::tr("Nowy rekord skoczni"), tr("Po skoku na odległość %1m, %2 ustanowił nowy rekord skoczni %3 (wcześniej %4m).").arg(QString::number(jump.getDistance(), 'f', 1)).arg(jump.getJumper()->getTextInfo()).arg(jump.getHill()->getHillText()).arg(QString::number(jump.getHill()->getRecord(), 'f', 1)), QMessageBox::Ok);

            if(singleCompetition){
                if(GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords() == true)
                    jump.getHill()->setRecord(jump.getDistance());
            }
            else{
                    jump.getHill()->setRecord(jump.getDistance());
            }
            ui->label_record->setText(tr("Rekord: ") + QString::number(jump.getHill()->getRecord(), 'f', 1));
    }
    }

    if(jump.getHill()->getHillType() == Hill::Flying && (jump.getLanding().getType() == Landing::TelemarkLanding || jump.getLanding().getType() == Landing::BothLegsLanding)  && (singleCompetition == false || GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords() == true)){
    if(roundDoubleToHalf(jump.getDistance()) == roundDoubleToHalf(jump.getJumper()->getPersonalBest()) && multipleRecords == false && personalBestNotificationsSuppressed == false)
    {
        if(in3D)emit jump3DNotice(tr("Wyrównany rekord życiowy"),metres(jump.getDistance()));
        else if(!quietSimulation)QMessageBox::information(this, QObject::tr("Wyrównanie rekordu życiowego"), tr("%1 wyrównał swój własny rekord życiowy, skacząc %2m").arg(jump.getJumper()->getTextInfo()).arg(QString::number(jump.getDistance(), 'f', 1)), QMessageBox::Ok);
    }
    else if(roundDoubleToHalf(jump.getDistance()) > roundDoubleToHalf(jump.getJumper()->getPersonalBest()))
    {
        if(in3D)emit jump3DNotice(tr("Rekord życiowy"),tr("%1 (poprzedni %2)").arg(metres(jump.getDistance()),metres(jump.getJumper()->getPersonalBest())));
        else if(personalBestNotificationsSuppressed == false && !quietSimulation)
            showPersonalBestNotification(
                tr("Pobicie rekordu życiowego"),
                tr("%1 pobił swój własny rekord życiowy, skacząc %2m (poprzedni rekord: %3m)")
                    .arg(jump.getJumper()->getTextInfo())
                    .arg(QString::number(jump.getDistance(), 'f', 1))
                    .arg(QString::number(jump.getJumper()->getPersonalBest(), 'f', 1)));

       qDebug()<<"singleCompetition: "<<singleCompetition;
       qDebug()<<"GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords(): "<<GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords();
       if(singleCompetition){
            if(GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords() == true)
                    jump.getJumper()->setPersonalBest(jump.getDistance());
       }
       else
            jump.getJumper()->setPersonalBest(jump.getDistance());
    }
    }
}

void CompetitionManagerWindow::checkRecordsByResults(CompetitionResults *results)
{
    for(auto & result : results->getResultsReference())
    {
    for(auto & jump : result.getJumpsReference())
    {
       checkRecords(jump, true);
    }
    for(auto & res : result.getTeamJumpersResultsReference())
    {
       for(auto & jump : res.getJumpsReference())
       {
         checkRecords(jump, true);
       }
    }
    }
}

void CompetitionManagerWindow::setLiveStage(int stage)
{
    if(liveStage==stage)return;
    liveStage=stage;emit liveStageChanged(stage);
}

double CompetitionManagerWindow::jump3DLine(double distance) const
{
    const double k=manager->getCompetitionInfo()->getHill()->getKPoint();
    return distance<k*.7 || distance>k*1.3?-1.:distance; // the same limits as on the labels
}

int CompetitionManagerWindow::actualStartNumber()
{
    return startNumber(manager->getActualJumper());
}

int CompetitionManagerWindow::startNumber(const Jumper *jumper) const
{
    if(const int known=manager->renewedNumbers.value(jumper,0))return known;
    if(const int known=startNumbers.value(jumper,0))return known;
    const auto &rounds=manager->getCompetitionRules()->getRoundsReference();
    const auto bib=[&](int i,int n){return rounds.isEmpty()?i+1:rounds.first().bib(i,n);};
    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(manager);teams && !teams->getRoundsTeamsReference().isEmpty()) {
        const auto &order=teams->getRoundsTeamsReference().first();
        for(int i=0;i<order.size();++i)for(const auto *member:order[i]->getJumpersReference())if(member==jumper)return bib(i,order.size());
    } else if(auto *single=dynamic_cast<IndividualCompetitionManager *>(manager);single && !single->getRoundsJumpersReference().isEmpty()) {
        const auto &order=single->getRoundsJumpersReference().first();
        for(int i=0;i<order.size();++i)if(order[i]==jumper)return bib(i,order.size());
    }
    const auto &current=manager->getStartListStatusesReference();
    for(int i=0;i<current.size();++i)if(current[i].getJumper()==jumper)return bib(i,current.size());
    return 1;
}

void CompetitionManagerWindow::publishLatestJump(const QImage &picture)
{
    // The latest jump is the one with the latest simulated start time; it is read from the
    // current results so no pointer kept from an earlier preview can be stale.
    JumpData *latest=nullptr;double latestTime=-1;
    const auto visit=[&](CompetitionSingleResult &result){
        for(auto &jump:result.getJumpsReference()){const double time=jump.getSimulationV2Data().value("startSeconds").toDouble(-1);if(time>latestTime){latestTime=time;latest=&jump;}}
    };
    if(manager && manager->getResults())for(auto &result:manager->getResults()->getResultsReference()){
        visit(result);for(auto &member:result.getTeamJumpersResultsReference())visit(member);
    }
    ResultsImage::publishJump(this,latest,picture);
}

CompetitionManagerWindow::Jump3DNext CompetitionManagerWindow::jump3DNext()
{
    if(!manager || jumpInProgress || !manager->getActualJumper() || !ui->pushButton_jump->isEnabled() || manager->isAllJumpsAreFinished())return {};
    Jump3DNext next;next.athlete=manager->getActualJumper();next.number=actualStartNumber();
    next.gate=manager->getCoachGateForNextJumper()?manager->getActualCoachGate():manager->getActualGate();
    next.toBeat=jump3DLine(manager->getToBeatLineDistance());next.toAdvance=jump3DLine(manager->getToAdvanceLineDistance());
    return next;
}

void CompetitionManagerWindow::setJump3DOpen(bool open)
{
    if(open==jump3DOpen)return;
    jump3DOpen=open;emit jump3DChanged();
}

void CompetitionManagerWindow::simulateIn3D(const QString &part,int count)
{
    if(!jump3DOpen || !manager || manager->checkCompetitionEnd() || manager->checkRoundEnd())return;
    QScopedValueRollback<bool> quiet(quietSimulation,true);quietCount=std::clamp(count,1,10000);
    if(part=="jumps")autoSimulateJumps();
    else if(part=="group" && getType()==CompetitionRules::Team)autoSimulateGroup();
    else if(part=="round")autoSimulateRound();
    else if(part=="competition")autoSimulateCompetition();
    if(!manager->checkCompetitionEnd() && !manager->checkRoundEnd()){applyAutomaticGate(this);refreshNextAthlete();}
}

void CompetitionManagerWindow::setJudgeSeat(int seat)
{
    seat=seat>=0 && seat<5?seat:-1;if(seat==judging)return;
    judging=seat;emit judgeChanged();
}

bool CompetitionManagerWindow::giveStyleMark(double mark)
{
    if(!judgeWaits || !std::isfinite(mark) || mark<1 || mark>20)return false;
    judgeMark=std::round(mark*2)/2;emit judgeChanged();return true;
}

// The result of whoever has just jumped; in a team event the one of the athlete, not of the team.
CompetitionSingleResult *CompetitionManagerWindow::latestResult()
{
    if(type==CompetitionRules::Individual)return manager->getResults()->getResultOfIndividualJumper(manager->getActualJumper());
    auto *team=manager->getResults()->getResultOfTeam(static_cast<TeamCompetitionManager *>(manager)->getActualTeam());
    return team?team->getTeamJumperResult(manager->getActualJumper()):nullptr;
}

// A mark of the viewer takes the place of the simulated one; points, places and advancement follow it.
void CompetitionManagerWindow::reviseStyleMark(int seat,double mark)
{
    auto *result=type==CompetitionRules::Individual?manager->getResults()->getResultOfIndividualJumper(manager->getActualJumper())
        :manager->getResults()->getResultOfTeam(static_cast<TeamCompetitionManager *>(manager)->getActualTeam());
    if(!result || result->getJumpsReference().isEmpty())return;
    auto &jump=result->getJumpsReference().last();auto marks=jump.getJudges();
    if(jump.getJumper()!=manager->getActualJumper() || seat<0 || seat>=marks.size() || !jump.getHill())return;
    marks[seat]=mark;jump.setJudges(marks);JumpSimulator::score(jump,*jump.getHill(),*manager->getCompetitionRules());
    result->updatePointsSum();if(type==CompetitionRules::Team)result->updateTeamJumpersResults();
    standingsAfterJump();
    if(auto *shown=latestResult()){jumperResultsWidget->setJumperResult(shown);jumperResultsWidget->fillWidget();}
}

void CompetitionManagerWindow::standingsAfterJump()
{
    manager->updateLastQualifiedResult();
    manager->updateLeaderResult();
    manager->updateLast10Judges();
    if(KOManager != nullptr)
    {
        KOManager->updateActualGroup(manager->getActualJumper());
        KOManager->updateJumpersSortedByResults();
        KOManager->updateStatuses();
    }
    manager->updateCompetitorsAdvanceStatuses();
}

void CompetitionManagerWindow::setJump3DCue(int cue)
{
    if(cue<=jump3DCue)return;
    jump3DCue=cue;emit jump3DChanged();
}

SimulationV2::EngineParameters CompetitionManagerWindow::jump3DModel() const
{
    return Playground::engineParameters(simulator.simulationBalanceProfile());
}

void CompetitionManagerWindow::setAutomaticPlayback(bool enabled)
{
    autoPlayback=enabled;
    if(enabled)scheduleAutomaticJump();
    else automaticJumpTimer->stop();
}

int CompetitionManagerWindow::automaticSeconds() const
{
    return autoPlayback && automaticJumpTimer->isActive() && !property("liveConfigurationOpen").toBool()?(automaticJumpTimer->remainingTime()+999)/1000:0;
}

void CompetitionManagerWindow::scheduleAutomaticJump()
{
    if(!autoPlayback)return;
    if(!manager || manager->checkCompetitionEnd() || manager->checkRoundEnd()
       || (dynamic_cast<TeamCompetitionManager *>(manager) && static_cast<TeamCompetitionManager *>(manager)->checkGroupEnd())) {
        setAutomaticPlayback(false);return;
    }
    if(!jumpInProgress)automaticJumpTimer->start(qBound(1,QSettings().value("quickUi/liveWaitSeconds",5).toInt(),3600)*1000);
}

void CompetitionManagerWindow::executeLiveCompetitionEffects()
{
    disableCompetitionManagementButtons();
    auto *tabs=jumperResultsWidget->getUi()->tabWidget_jumps;
    auto *info=tabs->count()?qobject_cast<JumpDataDetailedInfoWindow *>(tabs->widget(tabs->count()-1)):nullptr;
    if(!info || !info->getJumpData())return;
    info->show();
    auto *c=&GlobalAppSettings::get()->getJumpDataInfoChoiceReference();
    const auto *rules=manager->getCompetitionRules();
    const bool judges=rules->getHasJudgesPoints() && !info->getJumpData()->getDSQ() && !info->getJumpData()->getDNS();
    const bool in3D=jump3DOpen;
    const auto wait=[this,in3D](int milliseconds){
        if(in3D && !jump3DOpen)return isVisible(); // the preview was closed: show the result at once
        QEventLoop loop;QTimer timer;timer.setSingleShot(true);
        connect(&timer,&QTimer::timeout,&loop,&QEventLoop::quit);
        connect(this,&QDialog::finished,&loop,&QEventLoop::quit);
        if(in3D)connect(this,&CompetitionManagerWindow::jump3DChanged,&loop,[this,&loop]{if(!jump3DOpen)loop.quit();});
        timer.start(milliseconds);loop.exec();return isVisible();
    };
    // Waits for a moment of the 3D animation, or for a fixed time in the ordinary coverage.
    const auto until=[this,in3D,&wait](int cue,int milliseconds){
        if(!in3D)return wait(milliseconds);
        if(jump3DOpen && jump3DCue<cue) {
            QEventLoop loop;QTimer timeout;timeout.setSingleShot(true);
            connect(&timeout,&QTimer::timeout,&loop,&QEventLoop::quit);
            connect(this,&QDialog::finished,&loop,&QEventLoop::quit);
            connect(this,&CompetitionManagerWindow::jump3DChanged,&loop,[this,cue,&loop]{if(!jump3DOpen || jump3DCue>=cue)loop.quit();});
            timeout.start(60000);loop.exec();
        }
        return isVisible();
    };
    const auto conceal=[this](QWidget *info){
    jumperResultsWidget->getUi()->label_actualPosition->hide();
    jumperResultsWidget->getUi()->label_pointsSum->hide();
    for(const auto *name:{"label_distance","label_judges","label_judgesPoints","label_points","label_landingType","label_averageWind","label_windPoints","label_gatePoints","label_totalCompensation","label_takeoffRating","label_flightRating","label_random","label_snowRain","label_positionInRound","label_positionInGroup","label_positionInCompetition"})
        if(auto *label=info->findChild<QLabel *>(name))label->hide();
    };
    conceal(info);
    setProperty("liveJudgeCount",0);
    setProperty("liveJudgeMask",0);
    setProperty("liveWindVisible",false);
    setProperty("liveWindFinal",false);
    auto *jump=info->getJumpData();
    const auto forecast=manager->property("predictedMeasuredWind");
    const double forecastWind=forecast.isValid()?forecast.toDouble():WindsCalculator::getAveragedWind(actualWinds,rules->getWindAverageCalculatingType()).getStrengthToAveragedWind();
    double intermediateWind=(forecastWind+jump->getAveragedWind())*.5;
    const auto exactField=currentInputJumpManipulator.getExactSimulationWind();
    const auto field=exactField?exactField:simulationWeather;
    if(field && simulationMeasurement && (exactField || currentInputJumpManipulator.getExactWinds().isEmpty())) {
        const auto metadata=jump->getSimulationV2Data();
        const double k=jump->getHill()->getKPoint();
        const double secondsPerK=Playground::engineParameters(simulator.simulationBalanceProfile()).flight.secondsPerK;
        SimulationV2::FlightResult partial;
        partial.distance=metadata.value("rawDistance").toDouble(jump->getDistance())*.5;
        partial.duration=partial.distance/k*secondsPerK;
        const double start=metadata.value("startSeconds").toDouble();
        for(double x=0;x<partial.distance;x+=1) {
            const double length=qMin(1.,partial.distance-x);
            const auto wind=field->wind(x,start+x/k*secondsPerK);
            partial.experiencedWind.head+=wind.head*length;
            partial.experiencedWind.cross+=wind.cross*length;
        }
        if(partial.distance>0){partial.experiencedWind.head/=partial.distance;partial.experiencedWind.cross/=partial.distance;}
        intermediateWind=simulationMeasurement->measure(*field,partial,start);
    }
    setProperty("liveIntermediateWind",intermediateWind);
    const int durationMs=qBound(3,QSettings().value("quickUi/liveFlightSeconds",7).toInt(),3600)*1000;
    const int scalableMs=durationMs-1000;
    const int firstWindMs=qRound(scalableMs*2.5/9.);
    const int landingMs=qRound(scalableMs*5./9.);
    if(!until(1,firstWindMs))return;
    setProperty("liveWindVisible",true);emit liveStageChanged(1);
    if(!until(2,landingMs-firstWindMs))return;
    info->getUi()->label_distance->setVisible(c->getDistance());
    info->getUi()->label_landingType->setVisible(c->getLandingType());
    setLiveStage(2);
    if(judges) {
        info->getUi()->label_judges->setVisible(c->getJudges());
        setLiveStage(4);
        const int count=qMin(5,jump->getJudges().size());
        // The viewer who is one of the judges gives a mark any time after the landing, the others do not wait for it.
        judgeMark=0;judgeWaits=in3D && jump3DOpen && judging>=0 && judging<count;const int own=judgeWaits?judging:-1;emit judgeChanged();
        const auto given=qScopeGuard([this]{if(judgeWaits){judgeWaits=false;emit judgeChanged();}});
        QVector<double> intervals;double sum=0;
        for(int i=0;i<count;++i){const double value=.35+QRandomGenerator::global()->generateDouble()*1.3;intervals.append(value);sum+=value;}
        const int windowMs=in3D?(jump3DCue>=3?600:3600):scalableMs-landingMs; // short when the animation was skipped
        const auto updateMarks=[&info,count](int mask){QStringList texts;for(int i=0;i<count;++i)texts.append(mask & (1<<i)?QString::number(info->getJumpData()->getJudges()[i],'f',1):QString::fromUtf8("—"));info->getUi()->label_judges->setText(texts.join(" | "));};
        updateMarks(0);
        QVector<int> order;for(int i=0;i<count;++i)order.append(i);
        for(int i=count-1;i>0;--i)order.swapItemsAt(i,QRandomGenerator::global()->bounded(i+1));
        if(own>=0){order.removeOne(own);order.append(own);}
        int elapsed=0,mask=0;
        for(int i=0;i<count;++i) {
            if(order[i]==own) {
                while(isVisible() && jump3DOpen && judging==own && judgeMark<=0) {
                    QEventLoop loop;
                    connect(this,&QDialog::finished,&loop,&QEventLoop::quit);
                    connect(this,&CompetitionManagerWindow::judgeChanged,&loop,&QEventLoop::quit);
                    connect(this,&CompetitionManagerWindow::jump3DChanged,&loop,&QEventLoop::quit);
                    loop.exec();
                }
                if(!isVisible())return;
                judgeWaits=false;
                if(judgeMark>0) {
                    reviseStyleMark(own,judgeMark);
                    info=tabs->count()?qobject_cast<JumpDataDetailedInfoWindow *>(tabs->widget(tabs->count()-1)):nullptr;
                    if(!info || !info->getJumpData())return;
                    jump=info->getJumpData();info->show();conceal(info);
                    info->getUi()->label_distance->setVisible(c->getDistance());info->getUi()->label_landingType->setVisible(c->getLandingType());info->getUi()->label_judges->setVisible(c->getJudges());
                }
                mask|=1<<own;setProperty("liveJudgeMask",mask);updateMarks(mask);setProperty("liveJudgeCount",i+1);emit judgeChanged();emit liveStageChanged(4);
                continue;
            }
            const int delay=i==count-1?windowMs-elapsed:qRound(windowMs*intervals[i]/sum);
            if(!wait(qMax(1,delay)))return;
            elapsed+=delay;mask|=(1<<order[i]);setProperty("liveJudgeMask",mask);updateMarks(mask);setProperty("liveJudgeCount",i+1);emit liveStageChanged(4);
        }
    }
    setProperty("liveWindFinal",true);
    info->getUi()->label_averageWind->setVisible(c->getAveragedWind());
    info->getUi()->label_windPoints->setVisible(c->getWindCompensation() && rules->getHasWindCompensations());
    info->getUi()->label_gatePoints->setVisible(c->getGateCompensation() && rules->getHasGateCompensations());
    info->getUi()->label_totalCompensation->setVisible(c->getTotalCompensation() && (rules->getHasWindCompensations() || rules->getHasGateCompensations()));
    emit liveStageChanged(getLiveStage());
    if(!wait(1000))return;
    info->getUi()->label_judgesPoints->setVisible(judges && c->getJudgesPoints());
    info->getUi()->label_points->setVisible(c->getPoints());
    info->getUi()->label_positionInRound->setVisible(c->getJumpPositionInRound());
    jumperResultsWidget->getUi()->label_actualPosition->setVisible(c->getPositionAfterJump());
    jumperResultsWidget->getUi()->label_pointsSum->show();
    setLiveStage(5);
    ui->tableView_results->setUpdatesEnabled(true);
    if(KOManager)ui->tableView_KOGroupResults->setUpdatesEnabled(true);
    if(teamResultsTreeView)teamResultsTreeView->setUpdatesEnabled(true);
    if(in3D)until(3,0); // the jumper reaches the outrun before the next one is called
}

void CompetitionManagerWindow::checkForEasterEggs()
{
    //6000
    //50000000
    CompetitionInfo * c = manager->getCompetitionInfo();
    if(c->getHill()->getName() == "Innsbruck" && c->getHill()->getKPoint() == 120)
    {
        if(MyRandom::randomInt(1, 6000) == 10)
        {
            QString jumperText = manager->getActualJumper()->getNameAndSurname();
            QString secondText;
            if(MyRandom::randomInt(1, 2000) == 2)
         secondText = tr("Niestety fatalne wieści dopłynęły do nas z austriackiego Innsbrucka. Nie udało się odratować %1 który zmarł na miejscu.").arg(jumperText);
            else if(MyRandom::randomInt(1, 2000) < 200)
         secondText = tr("Zawodnik został poważnie poturbowany ale nic nie zagraża jego życiu.");
            else
         secondText = tr("Zawodnik na szczęście wyszedł bez szwanku.");
         QMessageBox::warning(this, tr("Niebezpieczna sytuacja na skoczni"), tr("Zawodnik %1 nie zdążył wyhamować i w niebezpieczny sposób przeleciał przez bandę.\n%2").arg(jumperText).arg(secondText), tr("Jestem wzruszony"), tr("Dobrze tak temu łajdakowi"), tr("Mam nadzieje że wzrost populacji krokodyli nastąpi maksymalnie do 2028 roku"));
        }
    }
    if(MyRandom::randomInt(1, 50000000) == 2)
    {
        QMessageBox::critical(this, tr("Koniec konkursu!!!"), tr("Niestety konkurs musi zostać odwołany w trybie NATYCHMIASTOWYM. Pod skocznią wykryto bombę która w każdej chwili może wybuchnąć. Przepraszamy za niedogodności."), tr("XD"), tr("Ez super mega ok"), tr("Też tak myślę"));
        close();
    }
}

bool CompetitionManagerWindow::getSingleCompetition() const
{
    return singleCompetition;
}

void CompetitionManagerWindow::setSingleCompetition(bool newSingleCompetition)
{
    singleCompetition = newSingleCompetition;
}

KORoundManager *CompetitionManagerWindow::getKOManager() const
{
    return KOManager;
}

void CompetitionManagerWindow::setKOManager(KORoundManager *newKOManager)
{
    KOManager = newKOManager;
}

KOGroupResultsTableModel *CompetitionManagerWindow::getKOGroupsResultsModel() const
{
    return KOGroupsResultsModel;
}

void CompetitionManagerWindow::setKOGroupsResultsModel(KOGroupResultsTableModel *newKOGroupsResultsModel)
{
    KOGroupsResultsModel = newKOGroupsResultsModel;
}

InrunSnowGenerator CompetitionManagerWindow::getInrunSnowGenerator() const
{
    return inrunSnowGenerator;
}

void CompetitionManagerWindow::setInrunSnowGenerator(const InrunSnowGenerator &newInrunSnowGenerator)
{
    inrunSnowGenerator = newInrunSnowGenerator;
    actualInrunSnow = inrunSnowGenerator.getBaseInrunSnow();
    updateActualInrunSnowLevelLabel();
}

void CompetitionManagerWindow::cancelCompetition()
{
    if(property("resultHistoryPaused").toBool() || jumpInProgress)return;
    QMessageBox question(QMessageBox::Question,tr("Odwołanie konkursu"),
        tr("Odwołać to wydarzenie? Wyniki zostaną usunięte. Po odwołanych kwalifikacjach awansują wszyscy zawodnicy."),QMessageBox::NoButton,this);
    auto *cancel=question.addButton(tr("Odwołaj wydarzenie"),QMessageBox::DestructiveRole);
    question.addButton(tr("Wróć"),QMessageBox::RejectRole);question.exec();
    if(question.clickedButton()!=cancel)return;
    setAutomaticPlayback(false);
    restoreAbandonedRecords();
    manager->getCompetitionInfo()->setCancelled(true);
    manager->getResults()->getResultsReference().clear();
    accept();
}

void CompetitionManagerWindow::cancelActualRound()
{
    if(jumpInProgress || bulkSimulationInProgress)return;
    if(property("resultHistoryPaused").toBool())return;
    if(QMessageBox::question(this, tr("Odwołanie aktualnej serii"),
                             tr("Odwołać aktualną serię? Wszystkie skoki oddane w tej serii zostaną usunięte."),
                             QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;

    setAutomaticPlayback(false);
    Jumper *previewJumper=!jumperResultsWidget->isHidden() && jumperResultsWidget->getJumperResult() ? jumperResultsWidget->getJumperResult()->getJumper() : nullptr;
    jumperResultsWidget->hide();

    for(auto & res : manager->getResults()->getResultsReference()){
        const int previousRound=qMin(res.getScoringRound(),manager->getActualRound()-1);
        const int perRound=res.getType()==CompetitionSingleResult::TeamResult?qMax(1,manager->getCompetitionRules()->getJumpersInTeamCount()):1;
        const int remaining=qMin(int(res.getJumpsReference().size()),(manager->getActualRound()-1)*perRound);
        res.getJumpsReference().resize(remaining);
        res.updatePointsSum(previousRound);
        res.updateTeamJumpersResults();
    }
    if(manager->getActualRound()>1)manager->getCompetitionInfo()->setExceptionalRoundsCount(manager->getActualRound()-1);
    else {manager->getResults()->getResultsReference().clear();manager->getCompetitionInfo()->setCancelled(true);}
    manager->getResults()->sortInDescendingOrder();

    startListModel->refresh();
    if(getType() == CompetitionRules::Individual){
        ui->tableView_results->setModel(nullptr);
        ui->tableView_results->setModel(resultsTableModel);
        ResponsiveWindowUtils::configureTableColumns(ui->tableView_results);
        if(KOManager != nullptr)
        {
            KOManager->updateActualGroup(manager->getActualJumper());
            KOManager->updateJumpersSortedByResults();
            KOManager->updateStatuses();
            KOGroupsResultsModel->setGroup(KOManager->getActualGroup());
            manager->updateLastQualifiedResult();
            updateToAdvanceDistanceLabel();
            ui->tableView_KOGroupResults->setModel(nullptr);
            ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
            ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
        }
    }
    else if(getType() == CompetitionRules::Team){
        teamResultsTreeModel->setupTreeItems();
        teamResultsTreeView->setModel(nullptr);
        teamResultsTreeView->setModel(teamResultsTreeModel);
        ResponsiveWindowUtils::configureTreeColumns(teamResultsTreeView);
        teamResultsTreeView->expandToDepth(0);
    }

    setupGoToNextButtonForCompetitionEnd();
    showMessageBoxForCompetitionEnd();
    refreshAutomaticJumpPreview(jumperResultsWidget,manager->getResults(),previewJumper);
}
//dlaczego jak dodaje trzecii vector z drużynami, to pierwszy się zmienia?
// W roundsTeams jest ta sama wartość ale we wskaźniku do niego jest 0 elementów, czyli być może istnieje dalej w pamięci i ma 0 elementów, ale w roundsTeams pojawił się nowy który ma te 12 ale inny adres.
// Teorytycznie nowe przypisanie wskaźnika do model.teams powinno zadziałać, ale jakie jest rozwiązanie tego problemu w sposób "czysty?"

void CompetitionManagerWindow::notifyTeamDisqualification(const JumpData &jump)
{
    if(property("quickSeasonSimulation").toBool() || type!=CompetitionRules::Team || !jump.getDSQ())return;
    auto *team=static_cast<TeamCompetitionManager *>(manager)->getActualTeam();
    QMessageBox::information(this,tr("Dyskwalifikacja drużyny"),tr("%1: dyskwalifikacja zawodnika %2 oznacza dyskwalifikację całej drużyny. Pozostali zawodnicy tej drużyny nie oddadzą kolejnych skoków w tym konkursie.").arg(team?team->getCountryCode():QString(),jump.getJumper()?jump.getJumper()->getNameAndSurname():QString()),QMessageBox::Ok);
}

void CompetitionManagerWindow::setSimulationWeather(std::shared_ptr<const SimulationV2::WeatherField> field,SimulationV2::Seed qualitySeed,double seconds)
{
    if(!field || !manager || !manager->getCompetitionInfo() || !manager->getCompetitionInfo()->getHill()
        || !manager->getCompetitionInfo()->getHill()->getSimulationProfile() || !std::isfinite(seconds) || seconds<0 || seconds>1e12-100000)
        throw std::invalid_argument("Continuous contest weather requires a new hill and a valid logical clock");
    simulationWeather=std::move(field);simulationQualitySeed=qualitySeed;simulationSeconds=seconds;windRound=manager?manager->getActualRound():1;
    simulationMeasurement=std::make_shared<SimulationV2::FieldWindMeasurement>(manager->getCompetitionInfo()->getHill()->getKPoint(),*manager->getCompetitionRules(),Playground::measurementParameters(simulator.simulationBalanceProfile()));
    ui->pushButton_generateNewWinds->setText(tr("Odczekaj 30 s"));
    ui->pushButton_generateNewWinds->setToolTip(tr("Przesuń czas konkursu o 30 sekund. Pogoda zmienia się zgodnie z wybranym scenariuszem."));
    ui->pushButton_windsGeneratorSettings->setEnabled(bool(simulationWeatherSetup));
    ui->pushButton_inrunSnowGeneratorSettings->setEnabled(bool(simulationWeatherSetup));
    refreshWindSnapshot();updateActualInrunSnow();updateAvgWindLabel();updateActualInrunSnowLevelLabel();
    updateToBeatDistanceLabel();updateToAdvanceDistanceLabel();
}

void CompetitionManagerWindow::bindWeatherSetup(SimulationWeatherSetup *setup,SimulationV2::Seed seed,double seconds)
{
    if(!setup || !setup->values().value("ready").toBool())throw std::invalid_argument("Contest weather setup must be ready");
    disconnect(weatherSetupConnection);simulationWeatherSetup=setup;
    setSimulationWeather(setup->field(),seed,seconds);
    weatherSetupConnection=connect(setup,&SimulationWeatherSetup::changed,this,[this]{
        if(simulationWeatherSetup && simulationWeatherSetup->field()!=simulationWeather)
            setSimulationWeather(simulationWeatherSetup->field(),simulationQualitySeed,simulationSeconds);
    });
}

void CompetitionManagerWindow::editSimulationWeather()
{
    if(!simulationWeatherSetup)return;
    auto *setup=simulationWeatherSetup.data();
    QDialog dialog(this);dialog.setObjectName("continuousWeatherEditor");dialog.setWindowTitle(tr("Warunki"));
    dialog.setProperty("weatherSetup",QVariant::fromValue(static_cast<QObject *>(setup)));
    auto *layout=new QVBoxLayout(&dialog);layout->addWidget(createWeatherSetupEditor(setup,&dialog));
    auto *close=new QDialogButtonBox(QDialogButtonBox::Close,&dialog);layout->addWidget(close);
    connect(close,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    setup->setPreviewSeconds(0);setup->setPreviewOrigin(simulationSeconds);
    const QScopedValueRollback<bool> editing(jumpInProgress,true);
    dialog.exec();setup->setPreviewOrigin(0);
}

void CompetitionManagerWindow::refreshWindSnapshot(bool includeManipulation)
{
    const auto field=includeManipulation && currentInputJumpManipulator.getExactSimulationWind()?currentInputJumpManipulator.getExactSimulationWind():simulationWeather;
    if(field)setActualWinds(SimulationV2::fieldWindSnapshot(*field,manager->getCompetitionInfo()->getHill()->getKPoint(),simulationSeconds));
    else setActualWinds(windsGenerator.generateWinds());
    // Keep simulation inputs current without constructing an invisible UI forecast.
    if(bulkSimulationInProgress)return;
    QVariantList preview;
    if(field) {
        const double width=manager->getCompetitionInfo()->getHill()->getKPoint()*1.2/6;
        for(int i=0;i<6;++i) {
            const double distance=(i+.5)*width;const auto wind=field->wind(distance,simulationSeconds);
            const double strength=std::hypot(wind.head,wind.cross);
            double direction=strength>1e-9?std::atan2(wind.cross,wind.head)*180/3.14159265358979323846:0;
            if(direction<0)direction+=360;
            preview.append(QVariantMap{{"distance",distance},{"begin",i*width},{"end",(i+1)*width},{"head",wind.head},
                {"cross",wind.cross},{"strength",strength},{"direction",direction},{"available",true}});
        }
    }
    if(field && manager->getCompetitionRules()->getWindMeasurementType()!=CompetitionRules::LegacyWindMeasurement) {
        const double k=manager->getCompetitionInfo()->getHill()->getKPoint();
        SimulationV2::FlightResult snapshot;snapshot.distance=k;
        for(int i=0;i<24;++i)snapshot.experiencedWind.head+=field->wind((i+.5)*k/24,simulationSeconds).head/24;
        manager->setProperty("predictedMeasuredWind",SimulationV2::FieldWindMeasurement(k,*manager->getCompetitionRules()).measure(*field,snapshot,simulationSeconds));
    } else manager->setProperty("predictedMeasuredWind",QVariant());
    setProperty("simulationWindPreview",preview);setProperty("simulationWindPreviewTime",simulationSeconds);
}

JumpData CompetitionManagerWindow::simulateCurrentJump(bool skip)
{
    lastJumper=manager->getActualJumper();
    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(manager))lastTeam=teams->getActualTeam();
    if(!skip)applyAutomaticGate(this);
    if(skip && !simulationWeather) {
        JumpData jump(manager->getActualJumper(),manager->getCompetitionInfo()->getHill());
        jump.setDNS(true);jump.setGate(manager->getActualGate());return jump;
    }
    setupSimulator();simulator.setSimulationSkip(skip);simulator.simulateJump();simulator.setSimulationSkip(false);
    if(simulationWeather)simulationSeconds+=30;
    auto jump=simulator.getJumpData();
#ifdef SJ_QUICK_UI
    if(!jump.getDNS() && !jump.getDSQ() && jump.getJumper() && jump.getHill()){
        auto field=currentInputJumpManipulator.getExactSimulationWind();
        if(!field && currentInputJumpManipulator.getExactWinds().isEmpty())field=simulationWeather;
        Jump3DScript::remember(jump,field,jump3DModel(),actualStartNumber(),QuickBroadcast::leaderBib(*this,jump.getJumper()));
    }
#endif
    auto *seasonWindow=qobject_cast<SimulationSaveManagerWindow *>(parentWidget());
    auto *save=seasonWindow ? seasonWindow->getSimulationSave() : nullptr;
    if(save && save->getActualSeason() && save->getActualSeason()->getDatesEnabled()
        && save->formEngine().enabled && !jump.getDNS() && jump.getJumper() && !jump.getSimulationV2Data().isEmpty()) {
        const auto &states=save->formEngine().states;
        const auto state=states.constFind(jump.getJumper()->getIDStr());
        if(state!=states.cend()) {
            auto data=jump.getSimulationV2Data();
            data["formRegime"]=state->regime;
            jump.setSimulationV2Data(data);
        }
    }
    return jump;
}

void CompetitionManagerWindow::setupSimulator()
{
    simulator.setDayFormSeed(property("dayFormSeed").isValid()?std::optional<SimulationV2::Seed>(property("dayFormSeed").toULongLong()):std::nullopt);
    if(simulationWeather) {
        simulator.setSimulationWeather(simulationWeather,simulationMeasurement);
        simulator.setSimulationTime(simulationSeconds);
        simulator.setSimulationSeed(SimulationV2::deriveSeed(simulationQualitySeed,static_cast<SimulationV2::Seed>(std::floor(simulationSeconds/30))));
    }
    setProperty("gateUndoAvailable",false);setProperty("gateSuggestionDelta",QVariant());
    simulator.setGate(manager->getActualGate());
    simulator.setHasCoachGate(manager->getCoachGateForNextJumper());
    simulator.setCoachGate(manager->getActualCoachGate());
    simulator.setCompetitionStartGate(manager->getRoundsStartingGatesReference()[manager->getActualRound() - 1]);
    simulator.setJumper(manager->getActualJumper());
    simulator.setHill(manager->getCompetitionInfo()->getHill());
    simulator.setManipulator(&this->currentInputJumpManipulator);
    simulator.setCompetitionRules(manager->getCompetitionRules());
    simulator.setDSQBaseProbability(manager->getBaseDSQProbability());
    simulator.setWinds(actualWinds);
    updateActualInrunSnow();
    simulator.setInrunSnow(actualInrunSnow);
    qDebug()<<"importance: "<<manager->getCompetitionInfo()->getJumpsImportance();
    simulator.setJumpsImportance(manager->getCompetitionInfo()->getJumpsImportance());
    switch(manager->getCompetitionInfo()->getSerieType()) {
    case CompetitionInfo::Training:simulator.setSimulationEvent(SimulationV2::EventKind::Training);break;
    case CompetitionInfo::TrialRound:simulator.setSimulationEvent(SimulationV2::EventKind::Trial);break;
    case CompetitionInfo::Qualifications:simulator.setSimulationEvent(SimulationV2::EventKind::Qualification);break;
    default:simulator.setSimulationEvent(SimulationV2::EventKind::Competition);break;
    }
}

void CompetitionManagerWindow::skipCurrentJump()
{
    if(property("resultHistoryPaused").toBool() || property("liveConfigurationOpen").toBool() || jumpInProgress || !ui->pushButton_jump->isEnabled())return;
    const bool live=GlobalAppSettings::get()->getLiveCompetition();GlobalAppSettings::get()->setLiveCompetition(false);
    skipRequested=true;on_pushButton_jump_clicked();skipRequested=false;
    GlobalAppSettings::get()->setLiveCompetition(live);
}

void CompetitionManagerWindow::on_pushButton_jump_clicked()
{
    if(property("resultHistoryPaused").toBool() || property("liveConfigurationOpen").toBool() || jumpInProgress || !ui->pushButton_jump->isEnabled())
        return;

    jumpInProgress = true;
    automaticJumpTimer->stop();
    const bool in3D=jump3DOpen && !skipRequested;
    const bool progressive=GlobalAppSettings::get()->getLiveCompetition() || in3D;
    jump3DCue=0;
    const int startNumber=actualStartNumber();
    setProperty("liveJudgeCount",0);
    setProperty("liveJudgeMask",0);
    setProperty("liveWindVisible",false);
    setProperty("liveWindFinal",false);
    if(progressive)setLiveStage(1);
    disableCompetitionManagementButtons();

    if(progressive){
        if(manager->getCompetitionInfo()->getRulesPointer()->getCompetitionType() == CompetitionRules::Individual){
            ui->tableView_results->setUpdatesEnabled(false);
            if(KOManager != nullptr)
                ui->tableView_KOGroupResults->setUpdatesEnabled(false);
        }
        if(teamResultsTreeView != nullptr)
            teamResultsTreeView->setUpdatesEnabled(false);
        //ui->tableView_results->show();

    }
    IndividualCompetitionManager * indManager = dynamic_cast<IndividualCompetitionManager *>(manager);
    TeamCompetitionManager * tmManager = dynamic_cast<TeamCompetitionManager *>(manager);
    const bool skip=skipRequested;skipRequested=false;
    JumpData jump=simulateCurrentJump(skip);
    // The automatic gate may have moved just now, so the lines of this jump are read only here.
    const double toBeat=jump3DLine(manager->getToBeatLineDistance()),toAdvance=jump3DLine(manager->getToAdvanceLineDistance());
        notifyTeamDisqualification(jump);
    jump.setCompetition(manager->getCompetitionInfo());
    if(type == CompetitionRules::Individual){
        indManager->getResults()->addJump(indManager->getActualJumper(), jump);
    }
    else if(type == CompetitionRules::Team){
        tmManager->getResults()->addJump(tmManager->getActualTeam(), jump);
            teamResultsTreeModel->setLastTeam(tmManager->getActualTeam());
        tmManager->getResults()->getResultOfTeam(tmManager->getActualTeam())->updateTeamJumpersResults();
    }

    int status = StartListCompetitorStatus::Finished;
    if(jump.getDSQ())
        status = StartListCompetitorStatus::Dsq;
    else if(jump.getDNS())
        status = StartListCompetitorStatus::Dns;

    StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setJumpStatus(status);

    bool ok = false;
    if(jump.getLanding().getType() == Landing::Fall && jump.getDistance() >= 0.95 * jump.getHill()->getHSPoint() && manager->getCompetitionRules()->getHas95HSRule())
        ok = true;
    StartListCompetitorStatus::getStatusOfJumper(manager->getActualJumper(), manager->getStartListStatusesReference())->setQualifiedBy95HSRule(ok);
    standingsAfterJump();

    CompetitionSingleResult *displayedResult = latestResult();
    if(displayedResult != nullptr)
    {
        if(jumperResultsWidget->isHidden())
            jumperResultsWidget->show();
        jumperResultsWidget->setJumperResult(displayedResult);
        jumperResultsWidget->fillWidget();
    }
    else
        jumperResultsWidget->hide();
    {
        const auto manipulated=currentInputJumpManipulator.getExactSimulationWind();
        jump3DField=manipulated?manipulated:currentInputJumpManipulator.getExactWinds().isEmpty()?simulationWeather:nullptr;
        replayed=ReplayedJump();
        if(!jump.getDSQ() && !jump.getDNS()) {
            const auto forecast=manager->property("predictedMeasuredWind");
            replayed.jump=std::make_shared<JumpData>(jump);replayed.toBeat=toBeat;replayed.toAdvance=toAdvance;replayed.number=startNumber;
            replayed.forecast=forecast.isValid()?forecast.toDouble():ui->label_actualAvgWind->text().section(' ',0,0).toDouble(); // of this jump, still unchanged
            replayed.wind=property("simulationWindPreview").toList();replayed.field=jump3DField;
        }
        if(in3D)emit jump3DStarted(jump,toBeat,toAdvance,startNumber);
    }
    if(progressive && !jump.getDSQ() && !jump.getDNS())
        executeLiveCompetitionEffects();
    else if(progressive) {
        setLiveStage(5);
        ui->tableView_results->setUpdatesEnabled(true);
        if(KOManager)ui->tableView_KOGroupResults->setUpdatesEnabled(true);
        if(teamResultsTreeView)teamResultsTreeView->setUpdatesEnabled(true);
    }
    if(!isVisible()){jumpInProgress=false;setLiveStage(0);setAutomaticPlayback(false);return;}
    if(!bulkSimulationInProgress && !property("liveDiscordUrl").toString().isEmpty())
        ResultsImage::sendLiveJump(this,&jump);
    if(isVisible())checkForEasterEggs();

    startListModel->refresh();
    const QModelIndex completedJumperIndex = startListModel->index(manager->getActualStartListIndex(), 0);
    ui->listView_startList->scrollTo(completedJumperIndex);
    if(getType() == CompetitionRules::Individual){
        resultsTableModel->setLastJumper(manager->getActualJumper());
        ui->tableView_results->setModel(nullptr);
        ui->tableView_results->setModel(resultsTableModel);
        ResponsiveWindowUtils::configureTableColumns(ui->tableView_results);

        if(KOManager != nullptr)
        {
            KOManager->updateActualGroup(manager->getActualJumper());
            KOManager->updateJumpersSortedByResults();
            KOManager->updateStatuses();
            KOGroupsResultsModel->setGroup(KOManager->getActualGroup());
            manager->updateLastQualifiedResult();
            updateToAdvanceDistanceLabel();
            ui->tableView_KOGroupResults->setModel(nullptr);
            ui->tableView_KOGroupResults->setModel(KOGroupsResultsModel);
            ResponsiveWindowUtils::configureTableColumns(ui->tableView_KOGroupResults);
        }
    }
    else if(getType() == CompetitionRules::Team){
        teamResultsTreeModel->setLastTeam(static_cast<TeamCompetitionManager*>(manager)->getActualTeam());
        teamResultsTreeModel->setupTreeItems();
        teamResultsTreeView->setModel(nullptr);
        teamResultsTreeView->setModel(teamResultsTreeModel);
        ResponsiveWindowUtils::configureTreeColumns(teamResultsTreeView);
        teamResultsTreeView->expandToDepth(0);
    }

    manager->setCoachGateForNextJumper(false);
    manager->setActualCoachGate(0);
    {
        const QSignalBlocker blocker(ui->spinBox_actualGate);
        ui->spinBox_actualGate->setValue(manager->getActualGate());
    }
    if(manager->isAllJumpsAreFinished() == false)
        manager->setActualJumperToNextUnfinished();
    refreshWindSnapshot();
    updateActualInrunSnow();
    currentInputJumpManipulator = JumpManipulator();
    updateManipulationIndicator(false);

    updateAvgWindLabel();
    updateActualInrunSnowLevelLabel();
    manager->updateLastQualifiedResult();
    manager->updateLeaderResult();
    manager->updateLast10Judges();
    updateToBeatDistanceLabel();
    updateToAdvanceDistanceLabel();
    updatePointsToTheLeaderLabel();
    if(jump3DOpen)applyAutomaticGate(this); // the next athlete is shown on the gate of the jump

    if(isVisible())checkRecords(jump);
    emit ui->comboBox_virtualClassification->currentIndexChanged(ui->comboBox_virtualClassification->currentIndex());

    if(manager->checkCompetitionEnd()){
        if(getType() == CompetitionRules::Individual)
            resultsTableModel->setLastJumper(nullptr);
        else
            teamResultsTreeModel->setLastTeam(nullptr);
        setupGoToNextButtonForCompetitionEnd();
        showMessageBoxForCompetitionEnd();
    }
    else if(manager->checkRoundEnd()){
        if(getType() == CompetitionRules::Individual)
            resultsTableModel->setLastJumper(nullptr);
        else
            teamResultsTreeModel->setLastTeam(nullptr);
        setupGoToNextButtonForNextRound();
        showMessageBoxForNextRound();
    }
    else if(getType() == CompetitionRules::Team)
    {
        if(tmManager->checkGroupEnd()){
            teamResultsTreeModel->setLastTeam(nullptr);
            setupGoToNextButtonForNextGroup();
            showMessageBoxForNextGroup();
        }
    }

    jumpInProgress = false;
    if(ui->pushButton_goToNext->isHidden())
    {
        enableCompetitionManagementButtons();
        focusCurrentJumper();
        ui->pushButton_jump->setFocus();
    }
    setLiveStage(0);
    scheduleAutomaticJump();
}

void CompetitionManagerWindow::showResultJump(const QModelIndex &index,int round)
{
    if(getLiveStage()>0 || !index.isValid())return;
    CompetitionSingleResult *result=nullptr;
    if(index.model()==teamResultsTreeModel && type==CompetitionRules::Team){
        const auto header=index.parent().isValid()?index.parent():index;
        auto *teamResult=manager->getResults()->getResultByIndex(header.row());
        if(!teamResult || !teamResult->getTeam())return;
        if(index.parent().isValid()){
            int row=0;for(auto *jumper:teamResult->getTeam()->getJumpersReference())if(auto *member=teamResult->getTeamJumperResult(jumper)){if(row++==index.row()){result=member;break;}}
        }else{
            const int size=qMax(1,manager->getCompetitionRules()->getJumpersInTeamCount());
            const int end=round>0?qMin(round*size,int(teamResult->getJumps().size())):teamResult->getJumps().size();
            if(round>0 && end<=(round-1)*size)return;
            if(end>0)result=teamResult->getTeamJumperResult(teamResult->getJumps().at(end-1).getJumper());
        }
    }else if(index.model()==resultsTableModel)result=manager->getResults()->getResultByIndex(index.row());
    if(!result || result->getJumpsReference().isEmpty() || (round>0 && round>result->getJumpsReference().size()))return;
    jumperResultsWidget->setJumperResult(result);jumperResultsWidget->fillWidget();
    if(round>0)jumperResultsWidget->selectRound(round-1);
    jumperResultsWidget->show();
}

void CompetitionManagerWindow::on_tableView_results_doubleClicked(const QModelIndex &index){showResultJump(index);}


void CompetitionManagerWindow::on_pushButton_generateNewWinds_clicked()
{
    if(simulationWeather)simulationSeconds+=30;
    refreshWindSnapshot();
    if(manager->getActualStartListIndex() > 0){
        manager->updateLeaderResult();
        manager->updateLast10Judges();
        updateToBeatDistanceLabel();
        updateToAdvanceDistanceLabel();
    }
    updateAvgWindLabel();
    if(jump3DOpen)applyAutomaticGate(this);
}


void CompetitionManagerWindow::on_pushButton_windsGeneratorSettings_clicked()
{
    if(simulationWeather){editSimulationWeather();return;}
    QDialog dialog(this);
    dialog.setWindowFlags(Qt::Window);
    dialog.setWindowTitle(tr("Wiatr"));
    dialog.setStyleSheet("background-color: rgb(225, 225, 225);");
    dialog.setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    dialog.setLayout(new QVBoxLayout(&dialog));

    WindsGeneratorSettingsEditorWidget * editor = new WindsGeneratorSettingsEditorWidget(&dialog);
    editor->setWindGenerationSettings(&manager->getWindGenerationSettingsReference());
    editor->setRemovingSubmitButtons(true);
    editor->setKPoint(manager->getCompetitionInfo()->getHill()->getKPoint());
    editor->setSettingsCount(WindsGenerator::calculateWindsCountByKPoint(editor->getKPoint()));
    editor->fillSettingsInputs();

    ResponsiveWindowUtils::addScrollableContent(&dialog, editor);
    connect(editor, &WindsGeneratorSettingsEditorWidget::submitted, &dialog, &QDialog::accept);
    ResponsiveWindowUtils::fitToAvailableScreen(&dialog, QSize(560, 640));

    if(dialog.exec() == QDialog::Accepted){
        manager->setWindGenerationSettings(editor->getWindsGenerationSettingsFromInputs());
        windsGenerator.setGenerationSettings(manager->getWindGenerationSettingsReference());
        refreshWindSnapshot();updateAvgWindLabel();
        updateToBeatDistanceLabel();updateToAdvanceDistanceLabel();
    }

}

void CompetitionManagerWindow::on_pushButton_inrunSnowGeneratorSettings_clicked()
{
    if(simulationWeather){editSimulationWeather();return;}
    QDialog dialog(this);
    dialog.setWindowFlags(Qt::Window);
    dialog.setWindowTitle(tr("Śnieg"));
    dialog.setStyleSheet("background-color: rgb(225, 225, 225);");
    dialog.setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    dialog.setLayout(new QVBoxLayout(&dialog));

    InrunSnowGeneratorSettingsEditorWidget * editor = new InrunSnowGeneratorSettingsEditorWidget(&dialog);
    editor->setGenerator(&inrunSnowGenerator);
    editor->fillInputs();

    ResponsiveWindowUtils::addScrollableContent(&dialog, editor);
    connect(editor, &InrunSnowGeneratorSettingsEditorWidget::submitted, &dialog, &QDialog::accept);
    ResponsiveWindowUtils::fitToAvailableScreen(&dialog, QSize(460, 420));

    if(dialog.exec() == QDialog::Accepted){
        inrunSnowGenerator.setBaseInrunSnow(editor->getBase());
        inrunSnowGenerator.setInrunSnowDeviation(editor->getDeviation());
        actualInrunSnow = editor->getBase();
        updateActualInrunSnowLevelLabel();
    }
}

void CompetitionManagerWindow::on_pushButton_manipulateJump_clicked()
{
    if(!manager || jumpInProgress || manager->isAllJumpsAreFinished() || property("resultHistoryPaused").toBool())return;
    JumpManipulatorConfigWindow window(this);
    window.setWindGenerationSettings(&manager->getWindGenerationSettingsReference());
    window.setKPoint(manager->getCompetitionInfo()->getHill()->getKPoint());
    const bool modern=bool(manager->getCompetitionInfo()->getHill()->getSimulationProfile());
    if(modern) {
        window.configureSimulationV2(currentInputJumpManipulator,*manager->getCompetitionInfo()->getHill()->getSimulationProfile(),actualWinds,manager->getCompetitionRules()->getHasDsq());
        window.setProperty("manipulationAthlete",manager->getActualJumper()?manager->getActualJumper()->getNameAndSurname():QString());
        window.setProperty("manipulationCountry",manager->getActualJumper()?manager->getActualJumper()->getCountryCode():QString());
    }
    connect(&window, &JumpManipulatorConfigWindow::submitted, &window, &JumpManipulatorConfigWindow::accept);
    if(window.exec() == QDialog::Accepted){
        JumpManipulator manipulator = window.getJumpManipulatorFromInputs();
        currentInputJumpManipulator = (manipulator);
        updateManipulationIndicator(!modern || manipulator.simulationInput().active() || !manipulator.getExactWinds().isEmpty());
        if(modern && simulationWeather)refreshWindSnapshot(true);
        if(!modern && manipulator.getExactWinds().size() > 0)
            setActualWinds(manipulator.getExactWinds());      
        updateAvgWindLabel();
        updateActualInrunSnowLevelLabel();
        updateToBeatDistanceLabel();
        updateToAdvanceDistanceLabel();
    }
}


void CompetitionManagerWindow::on_pushButton_coachGate_clicked()
{
    if(!manager || jumpInProgress || manager->isAllJumpsAreFinished())return;
    const int juryGate = manager->getActualGate();
    const int maxReduction = juryGate - ui->spinBox_actualGate->minimum();
    if(maxReduction <= 0)
    {
        QMessageBox::information(this, tr("Obniżenie belki"),
                                 tr("Belka jest już ustawiona na najniższej dostępnej pozycji."), QMessageBox::Ok);
        return;
    }
    bool ok = false;
    const int previousReduction = manager->getCoachGateForNextJumper() ? juryGate-manager->getActualCoachGate() : 1;
    const int reduction = QInputDialog::getInt(this, tr("Obniżenie belki na życzenie trenera"), tr("O ile stopni obniżyć belkę?\nAby uzyskać dodatkową rekompensatę, zawodnik musi osiągnąć 95% punktu HS (%1 m)").arg(QString::number((std::ceil(manager->getCompetitionInfo()->getHill()->getHSPoint() * 0.95 * 2) / 2))), qBound(0,previousReduction,maxReduction), 0, maxReduction, 1, &ok);
    if(!ok)return;
    setProperty("gateUndoAvailable",false);setProperty("gateSuggestionDelta",QVariant());
    manager->setCoachGateForNextJumper(reduction > 0);
    manager->setActualCoachGate(reduction > 0 ? juryGate-reduction : 0);
    {
        const QSignalBlocker blocker(ui->spinBox_actualGate);
        ui->spinBox_actualGate->setValue(reduction > 0 ? manager->getActualCoachGate() : juryGate);
    }
    manager->updateLast10Judges();
    updateToAdvanceDistanceLabel();
    updateToBeatDistanceLabel();
}

QVector<Wind> CompetitionManagerWindow::getActualWinds() const
{
    return actualWinds;
}

QVector<Wind> & CompetitionManagerWindow::getActualWindsReference()
{
    return actualWinds;
}

void CompetitionManagerWindow::setActualWinds(const QVector<Wind> &newActualWinds)
{
    actualWinds = newActualWinds;
    manager->setActualWinds(&actualWinds);
}

void CompetitionManagerWindow::on_comboBox_virtualClassification_currentIndexChanged(int index)
{
    if(singleCompetition == false){
    if(index > 0 && singleCompetition == false)
    {
        index--;
        const auto &choices=manager->getCompetitionInfo()->getClassificationsReference();
        if(index<0 || index>=choices.size() || !choices[index])return;
        Classification * classification = new Classification(*choices[index]);
        classification->getResultsReference().erase(std::remove(classification->getResultsReference().begin(),classification->getResultsReference().end(),nullptr),classification->getResultsReference().end());
        for(auto &result:classification->getResultsReference()){
            result=classification->ownResult(std::make_unique<ClassificationSingleResult>(*result));result->setClassification(classification);
        }
        for(auto & singleRes : classification->getResultsReference())
        {
            if(singleRes->getCompetitionsResultsReference().contains(&this->manager->getCompetitionInfo()->getResultsReference()) == false)
                singleRes->getCompetitionsResultsReference().push_back(&this->manager->getCompetitionInfo()->getResultsReference());
            singleRes->updateSingleResults();
            singleRes->updatePointsSum();
        }
        classification->sortInDescendingOrder();
        virtualClassificationTableView->setClassification(classification);
        virtualClassificationTableView->fillTable();

        virtualClassifications.push_back(classification);
    }
    else
    {
        Classification * classification = new Classification("Ok");
        virtualClassificationTableView->setClassification(classification);
        virtualClassificationTableView->fillTable();
        virtualClassifications.push_back(classification);
    }
    }
}


void CompetitionManagerWindow::on_checkBox_liveCompetition_stateChanged(int arg1)
{
    GlobalAppSettings::get()->setLiveCompetition(arg1);
}

void CompetitionManagerWindow::closeEvent(QCloseEvent *event)
{
    if(jumpInProgress)
    {
        QMessageBox::information(this, tr("Skok w toku"),
                                 tr("Poczekaj na zakończenie aktualnego skoku, a następnie spróbuj ponownie."),
                                 QMessageBox::Ok);
        event->ignore();
        return;
    }

    if(automaticJumpTimer)setAutomaticPlayback(false);
    if(manager == nullptr)
    {
        event->accept();
        return;
    }
    if(manager->getCompetitionInfo()->getCancelled() || manager->checkCompetitionEnd())
    {
        setResult(QDialog::Accepted);
        event->accept();
        return;
    }

    const bool later=canPutAside();
    const QString text=later
        ? tr("Konkurs można zapisać i dokończyć później. Wyjście bez zapisywania usunie %1.").arg(resumedCompetition?tr("skoki oddane od ostatniego zapisu"):tr("oddane skoki"))
        : (resumedCompetition
            ? tr("Wyjść bez zakończenia wydarzenia? Skoki oddane od ostatniego zapisu zostaną usunięte.")
            : tr("Wyjść bez zakończenia wydarzenia? Oddane skoki zostaną usunięte. Wydarzenie będzie można rozpocząć ponownie."))
            +(asideAllowed && manager->getActualRound()<manager->effectiveRoundsCount() ? " "+tr("Konkurs można zapisać po zakończeniu serii.") : QString());
    QMessageBox question(QMessageBox::Question,tr("Wyjście z konkursu"),text,QMessageBox::NoButton,this);
    auto *keep=later?question.addButton(tr("Zapisz i wróć później"),QMessageBox::AcceptRole):nullptr;
    auto *leave=question.addButton(tr("Wyjdź bez zapisywania"),QMessageBox::DestructiveRole);
    question.addButton(tr("Wróć"),QMessageBox::RejectRole);question.exec();
    if(keep && question.clickedButton()==keep){putAside();event->setAccepted(!aside.isEmpty());return;}
    if(question.clickedButton()!=leave){event->ignore();return;}
    restoreAbandonedRecords();
    done(QDialog::Rejected);
    event->accept();
}

void CompetitionManagerWindow::allowPuttingAside(bool resumed)
{
    asideAllowed=true;resumedCompetition=resumed;
}

bool CompetitionManagerWindow::canPutAside() const
{
    return asideAllowed && manager && !jumpInProgress && !bulkSimulationInProgress && manager->checkRoundEnd() && !manager->checkCompetitionEnd();
}

void CompetitionManagerWindow::putAside()
{
    if(!canPutAside())return;
    if(const auto waiting=property("replacesSaved").toString();!waiting.isEmpty()) {
        QMessageBox box(QMessageBox::Question,tr("Zapisany konkurs"),tr("Czeka już zapisany konkurs: %1. Można przechować tylko jeden. Zastąpić go tym konkursem?").arg(waiting),QMessageBox::NoButton,this);
        auto *yes=box.addButton(tr("Zastąp"),QMessageBox::AcceptRole);box.addButton(tr("Wróć"),QMessageBox::RejectRole);box.exec();
        if(box.clickedButton()!=yes)return;
    }
    setAutomaticPlayback(false);
    auto state=PausedCompetition::capture(*manager);
    QJsonObject window{{"seconds",simulationSeconds},{"quality-seed",QString::number(simulationQualitySeed)},
        {"snow",inrunSnowGenerator.getBaseInrunSnow()},{"snow-deviation",inrunSnowGenerator.getInrunSnowDeviation()}};
    if(property("dayFormSeed").isValid())window["day-form-seed"]=QString::number(property("dayFormSeed").toULongLong());
    if(simulationWeatherSetup)window["weather"]=simulationWeatherSetup->saved();
    // Records wait with the competition: until its end they are not in the books.
    QJsonObject bests,numbers;
    for(auto it=startNumbers.cbegin();it!=startNumbers.cend();++it)numbers[it.key()->getIDStr()]=it.value();
    for(auto it=originalPersonalBests.cbegin();it!=originalPersonalBests.cend();++it)if(it.key()->getPersonalBest()!=it.value())bests[it.key()->getIDStr()]=it.key()->getPersonalBest();
    for(const auto &status:manager->getStartListStatusesReference())
        if(auto *j=status.getJumper())numbers[j->getIDStr()]=startNumber(j);
    for(auto it=manager->renewedNumbers.cbegin();it!=manager->renewedNumbers.cend();++it)numbers[it.key()->getIDStr()]=it.value();
    window["personal-bests"]=bests;window["numbers"]=numbers;
    if(auto *hill=manager->getCompetitionInfo()->getHill();hill && originalHillRecords.contains(hill) && originalHillRecords.value(hill)!=hill->getRecord())window["hill-record"]=hill->getRecord();
    if(jump3DOpen){window["in3D"]=true;if(property("sky3D").isValid())window["sky"]=property("sky3D").toInt();}
    state["window"]=window;aside=state;
    restoreAbandonedRecords();
    done(QDialog::Rejected);
}

void CompetitionManagerWindow::resume(const QJsonObject &saved,bool shown)
{
    const auto window=saved["window"].toObject();
    auto *hill=manager->getCompetitionInfo()->getHill();
    allowPuttingAside(true);
    setInrunSnowGenerator(InrunSnowGenerator(window["snow"].toDouble(),window["snow-deviation"].toDouble()));
    setProperty("dayFormSeed",window.contains("day-form-seed")?QVariant::fromValue<qulonglong>(window["day-form-seed"].toString().toULongLong()):QVariant());
    if(window.contains("weather") && hill->getSimulationProfile()) {
        auto *setup=new SimulationWeatherSetup(this);
        setup->setDate(manager->getCompetitionInfo()->getScheduledDate());setup->setHill(*hill->getSimulationProfile());
        setup->restore(window["weather"].toObject());
        bindWeatherSetup(setup,window["quality-seed"].toString().toULongLong(),window["seconds"].toDouble());
    }
    const auto bests=window["personal-bests"].toObject(),numbers=window["numbers"].toObject();
    for(const auto &status:manager->getCompetitionInfo()->getResultsReference().getResultsReference()) {
        QVector<Jumper *> members;if(status.getJumper())members.append(status.getJumper());else if(status.getTeam())members=status.getTeam()->getJumpers();
        for(auto *jumper:members) {
            const auto id=jumper->getIDStr();
            if(numbers.contains(id))startNumbers[jumper]=numbers[id].toInt();
            if(!originalPersonalBests.contains(jumper))originalPersonalBests.insert(jumper,jumper->getPersonalBest());
            if(bests.contains(id))jumper->setPersonalBest(qMax(jumper->getPersonalBest(),bests[id].toDouble()));
        }
    }
    if(!originalHillRecords.contains(hill))originalHillRecords.insert(hill,hill->getRecord());
    if(window.contains("hill-record"))hill->setRecord(qMax(hill->getRecord(),window["hill-record"].toDouble()));

    lastJumper=manager->getActualJumper();
    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(manager))lastTeam=teams->getActualTeam();
    if(KOManager) {
        KOManager->updateActualGroup(manager->getActualJumper());KOManager->updateJumpersSortedByResults();KOManager->updateStatuses();
        KOGroupsResultsModel->setGroup(KOManager->getActualGroup());
    }
    manager->updateCompetitorsAdvanceStatuses();
    manager->updateLastQualifiedResult();manager->updateLeaderResult();manager->updateLast10Judges();
    if(teamResultsTreeModel) {
        teamResultsTreeModel->setTeams(&static_cast<TeamCompetitionManager *>(manager)->getRoundsTeamsReference()[0]);teamResultsTreeModel->setupTreeItems();
        teamResultsTreeView->setModel(nullptr);teamResultsTreeView->setModel(teamResultsTreeModel);teamResultsTreeView->expandToDepth(0);
    }
    startListModel->refresh();
    emit manager->actualJumperChanged();
    updateToBeatDistanceLabel();updateToAdvanceDistanceLabel();updatePointsToTheLeaderLabel();updateAvgWindLabel();updateActualInrunSnowLevelLabel();
    ui->label_record->setText(tr("Rekord: ")+QString::number(hill->getRecord(),'f',1));
    setupGoToNextButtonForNextRound();
    if(shown && window["in3D"].toBool()){qApp->setProperty("playIn3D",true);if(window.contains("sky"))qApp->setProperty("look3D",window["sky"].toInt());}
}

void CompetitionManagerWindow::restoreAbandonedRecords()
{
    for(auto it=originalPersonalBests.cbegin();it!=originalPersonalBests.cend();++it)it.key()->setPersonalBest(it.value());
    for(auto it=originalHillRecords.cbegin();it!=originalHillRecords.cend();++it)it.key()->setRecord(it.value());
    originalPersonalBests.clear();originalHillRecords.clear();
}

void CompetitionManagerWindow::reject(){close();}

void CompetitionManagerWindow::advanceRoundWeather()
{
    if(!manager)return;
    const int round=manager->getActualRound();
    if(simulationWeather && round>windRound)simulationSeconds+=900.*(round-windRound);
    windRound=round;
    refreshWindSnapshot();updateActualInrunSnow();updateAvgWindLabel();
    applyAutomaticGate(this);
}

void CompetitionManagerWindow::suggestCurrentGate(bool undo)
{
    const bool automatic=property("applyingAutomaticGate").toBool();
    if(!manager || (jumpInProgress && !automatic) || manager->checkCompetitionEnd() || manager->checkRoundEnd() || property("resultHistoryPaused").toBool())return;
    const int previous=manager->getActualGate();
    const bool previousCoach=manager->getCoachGateForNextJumper();
    const int previousEffective=previousCoach?manager->getActualCoachGate():previous;
    const int coachReduction=previousCoach?qMax(0,previous-manager->getActualCoachGate()):0;
    int target=previous;
    if(undo) {
        if(!property("gateUndoAvailable").toBool())return;
        target=property("gatePreviousValue").toInt();
    } else {
        auto *hill=manager->getCompetitionInfo()->getHill();
        if(!hill || !hill->getSimulationProfile() || hill->getPointsForGate()<=0 || hill->getPointsForMeter()<=0)return;
        JumpSimulator preview;JumpManipulator neutral;
        preview.setDayFormSeed(property("dayFormSeed").isValid()?std::optional<SimulationV2::Seed>(property("dayFormSeed").toULongLong()):std::nullopt);
        neutral.setExactSimulationWind(currentInputJumpManipulator.getExactSimulationWind());
        neutral.setExactWinds(currentInputJumpManipulator.getExactWinds());
        preview.setHill(hill);preview.setCompetitionRules(manager->getCompetitionRules());preview.setManipulator(&neutral);
        preview.setWinds(actualWinds);preview.setInrunSnow(actualInrunSnow);preview.setSimulationTime(simulationSeconds);
        if(simulationWeather)preview.setSimulationWeather(simulationWeather,simulationMeasurement);
        switch(manager->getCompetitionInfo()->getSerieType()) {
        case CompetitionInfo::Training:preview.setSimulationEvent(SimulationV2::EventKind::Training);break;
        case CompetitionInfo::TrialRound:preview.setSimulationEvent(SimulationV2::EventKind::Trial);break;
        case CompetitionInfo::Qualifications:preview.setSimulationEvent(SimulationV2::EventKind::Qualification);break;
        default:preview.setSimulationEvent(SimulationV2::EventKind::Competition);break;
        }
        Jumper *best=nullptr;double longest=-1;
        preview.setGate(previous);
        QVector<Jumper *> candidates;
        if(auto *individual=dynamic_cast<IndividualCompetitionManager *>(manager);individual && !individual->getRoundsJumpersReference().isEmpty())
            candidates=individual->getRoundsJumpersReference().first();
        else if(auto *teams=dynamic_cast<TeamCompetitionManager *>(manager);teams && !teams->getRoundsTeamsReference().isEmpty()){
            for(auto *team:teams->getRoundsTeamsReference().first())if(team)
                for(auto *jumper:team->getJumpers())if(jumper && !candidates.contains(jumper))candidates.append(jumper);
        }else for(const auto &status:manager->getStartListStatusesReference())if(status.getJumper())candidates.append(status.getJumper());
        QMap<int,QPair<Jumper *,double>> strongest;
        for(auto *jumper:candidates) {
            if(!jumper || !jumper->getSimulationProfile())continue;
            double quality;
            if(bulkSimulationInProgress && gateQualityCache.contains(jumper))quality=gateQualityCache.value(jumper);
            else {
                preview.setJumper(jumper);quality=preview.previewQuality();
                if(bulkSimulationInProgress)gateQualityCache.insert(jumper,quality);
            }
            const int specialist=jumper->getSimulationProfile()->perks[1];
            if(!strongest.contains(specialist) || quality>strongest[specialist].second)strongest[specialist]={jumper,quality};
        }
        // For the same specialization the flight is monotone in starting quality.
        // Only its strongest athlete can determine the safe gate.
        // The previews are independent pure calculations, so they run in parallel on separate
        // copies of the simulator. The longest is chosen in the same order as before.
        QVector<Jumper *> leaders;for(const auto &candidate:strongest)leaders.append(candidate.first);
        const std::function<double(Jumper *)> previewLeader=[&preview](Jumper *jumper){
            JumpSimulator local(preview);local.setJumper(jumper);return local.previewDistance();
        };
        const QVector<double> distances=QtConcurrent::blockingMapped<QVector<double>>(leaders,previewLeader);
        for(int i=0;i<leaders.size();++i)if(distances[i]>longest){longest=distances[i];best=leaders[i];}
        if(!best)return;
        preview.setJumper(best);
        int low=ui->spinBox_actualGate->minimum(),high=ui->spinBox_actualGate->maximum();
        const double realHs=hill->getSimulationProfile()->realHs();
        const auto safeAt=[&](int gate){preview.setGate(gate);return preview.previewDistance()<=realHs;};
        // The automatic gate only moves by more than one step. Distance grows with the gate, so
        // at most one more preview decides whether the full search below could find such a move:
        // a safe current gate means a lower one is safe too, an unsafe one means a higher is unsafe.
        const bool safeNow=longest<=realHs;
        if(automatic && (previous-1<=low || safeNow || safeAt(previous-1)) && (previous+2>high || !safeNow || !safeAt(previous+2)))return;
        while(low<high){const int middle=(low+high+1)/2;if(safeAt(middle))low=middle;else high=middle-1;}
        target=low;
        if(automatic && std::abs(target-previous)<=1)return;
        setProperty("gatePreviousValue",previous);
        setProperty("gatePreviousCoach",manager->getCoachGateForNextJumper());
        setProperty("gatePreviousCoachValue",manager->getActualCoachGate());
    }
    setProperty("applyingGateSuggestion",true);
    const bool unchangedDisplay=ui->spinBox_actualGate->value()==target;
    ui->spinBox_actualGate->setValue(target);
    if(unchangedDisplay && (previous!=target || previousCoach))emit ui->spinBox_actualGate->valueChanged(target);
    // A coach gate can make the displayed value equal the suggestion while the jury gate differs.
    if(manager->getActualGate()!=target || manager->getCoachGateForNextJumper()) {
        manager->setActualGate(target);manager->setCoachGateForNextJumper(false);manager->setActualCoachGate(0);
    }
    if(undo && property("gatePreviousCoach").toBool()) {
        manager->setCoachGateForNextJumper(true);manager->setActualCoachGate(property("gatePreviousCoachValue").toInt());
        const QSignalBlocker blocker(ui->spinBox_actualGate);ui->spinBox_actualGate->setValue(manager->getActualCoachGate());
    }
    if(automatic && coachReduction>0){
        const int coach=qMax(ui->spinBox_actualGate->minimum(),target-coachReduction);
        manager->setCoachGateForNextJumper(coach<target);manager->setActualCoachGate(coach<target?coach:0);
        const QSignalBlocker blocker(ui->spinBox_actualGate);ui->spinBox_actualGate->setValue(coach<target?coach:target);
    }
    setProperty("applyingGateSuggestion",false);
    setProperty("gateUndoAvailable",!automatic && !undo && (target!=previous || previousCoach));
    setProperty("gateSuggestionDelta",undo?QVariant():QVariant(target-previousEffective));
    updateToAdvanceDistanceLabel();updateToBeatDistanceLabel();
}

void CompetitionManagerWindow::lowerCoachGateOne()
{
    if(!manager || jumpInProgress || manager->checkRoundEnd() || manager->checkCompetitionEnd() || property("resultHistoryPaused").toBool())return;
    const int current=manager->getCoachGateForNextJumper()?manager->getActualCoachGate():manager->getActualGate();
    if(current<=ui->spinBox_actualGate->minimum())return;
    setProperty("gateUndoAvailable",false);setProperty("gateSuggestionDelta",QVariant());
    const double threshold=std::ceil(manager->getCompetitionInfo()->getHill()->getHSPoint()*.95*2)/2;
    if(QMessageBox::question(this,tr("Obniżenie belki"),
        tr("Obniżyć belkę o 1 na życzenie trenera? Aby otrzymać dodatkową rekompensatę, trzeba skoczyć co najmniej 95% HS (%1 m).")
            .arg(QLocale().toString(threshold,'f',1)),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    manager->setCoachGateForNextJumper(true);manager->setActualCoachGate(current-1);
    {const QSignalBlocker blocker(ui->spinBox_actualGate);ui->spinBox_actualGate->setValue(current-1);}
    manager->updateLast10Judges();updateToAdvanceDistanceLabel();updateToBeatDistanceLabel();
}

double CompetitionManagerWindow::currentPotential(Jumper *jumper) const {
    if(!jumper || !manager || !manager->getCompetitionInfo()->getHill())return 0;
    const auto *event=manager->getCompetitionInfo();std::optional<SimulationV2::Seed> day;
    if(property("dayFormSeed").isValid())day=property("dayFormSeed").toULongLong();
    try {
        return SimulationV2::jumperPotential(*jumper,*event->getHill(),
            Playground::engineParameters(event->simulationBalance?*event->simulationBalance:BalanceRuntime::gameCapture(event->getHill()->getKPoint())),
            simulationWeather.get(),manager->getActualGate(),SimulationV2::EventKind::Competition,day,simulationSeconds);
    } catch(const std::exception &) {const auto profile=jumper->getSimulationProfile();return profile?profile->overall+(profile->form-50)*.3:0;}
}
