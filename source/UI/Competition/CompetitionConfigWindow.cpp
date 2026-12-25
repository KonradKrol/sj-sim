#include "../../simulation-v2/JumperPotential.h"
#include "../../simulation-v2/FieldWindMeasurement.h"
#include "../../competitions/StartListOrderSource.h"
#include <algorithm>
#include <QSettings>
#include <QRandomGenerator>
#include "../../balance/BalanceRuntime.h"
#include "../../playground/PlaygroundModel.h"
#include <QObject>
#include "CompetitionConfigWindow.h"
#include "ui_CompetitionConfigWindow.h"

#include "../EditorWidgets/HillEditorWidget.h"
#include "../EditorWidgets/WindsGeneratorSettingsEditorWidget.h"
#include "../EditorWidgets/CompetitionRulesEditorWidget.h"
#include "../EditorWidgets/ConfigSelections.h"
#include "../EditorWidgets/TeamsEditing/TeamEditorWidget.h"
#include "../EditorWidgets/EditStartListWithJumpersListsWindow.h"
#include "../../global/GlobalDatabase.h"
#include "../../global/GlobalSimulationSettings.h"
#include "../../global/CountryFlagsManager.h"
#include "../../global/AppPaths.h"
#include "../../competitions/CompetitionManagers/IndividualCompetitionManager.h"
#include "../../competitions/CompetitionManagers/TeamCompetitionManager.h"
#include "../../competitions/CompetitionResults.h"
#include "../../competitions/PausedCompetition.h"
#include "../../global/UserDataPaths.h"
#include <QSaveFile>
#include "../../utilities/functions.h"
#include "CompetitionManagerWindow.h"
#include "RandomWindConfigWindow.h"
#include "StartListByOtherCompetitionConfigWindow.h"
#include "../ResponsiveWindowUtils.h"

#include <QSizePolicy>
#include <QBoxLayout>
#include <QStringListModel>
#include <QStringList>
#include <QCompleter>
#include <QFileDialog>
#include <QFile>
#include <QKeySequence>
#include <QMessageBox>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QResizeEvent>
#include <limits>
#include <memory>
#include <algorithm>
#include "../../simulation-v2/ProfileBridge.h"
#include "../../simulation-v2/FieldWindMeasurement.h"
#include "../EditorWidgets/SimulationProfileEditor.h"
#include "../EditorWidgets/WeatherSetupEditor.h"
#include <QFormLayout>
#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include <QSignalBlocker>
#include <QTimer>
#include <QStandardItemModel>
#include <QDir>
#include <QJsonArray>
#include <QRandomGenerator>

CompetitionConfigWindow::CompetitionConfigWindow(short type, QWidget *parent, SimulationSave *save,
    DataSource source,const SimulationV2::CatalogPaths &paths) :
    QDialog(parent),
    ui(new Ui::SingleCompetitionConfigWindow),
    type(type),
    simulationSave(save),source(source),catalogPaths(paths),catalog(paths)
{
    ui->setupUi(this);
    if(type==SingleCompetition){
        auto *daily=new QCheckBox(tr("Wylosuj formę dnia"),this);daily->setObjectName("checkBox_dailyForm");
        daily->setChecked(QSettings().value("competition/dailyForm",true).toBool());
        daily->setToolTip(tr("Jedna dyspozycja zawodnika na kwalifikacje i wszystkie serie konkursu."));
        connect(daily,&QCheckBox::toggled,this,[](bool value){QSettings().setValue("competition/dailyForm",value);});
        ui->verticalLayout->addWidget(daily);
        auto *resume=new QPushButton(tr("Wznów konkurs"),this);resume->setObjectName("resumeSavedCompetition");resume->hide();
        connect(resume,&QPushButton::clicked,this,&CompetitionConfigWindow::resumeSavedCompetition);
        auto *forget=new QPushButton(tr("Usuń zapis"),this);forget->setObjectName("deleteSavedCompetition");forget->hide();
        connect(forget,&QPushButton::clicked,this,[this]{
            QMessageBox box(QMessageBox::Question,tr("Usuń zapisany konkurs"),tr("Usunąć zapisany konkurs %1? Nie będzie można go dokończyć.").arg(savedName),QMessageBox::NoButton,this);
            auto *yes=box.addButton(tr("Usuń zapis"),QMessageBox::DestructiveRole);box.addButton(tr("Wróć"),QMessageBox::RejectRole);box.exec();
            if(box.clickedButton()==yes)deleteSavedCompetition();
        });
        readSavedCompetition();
    }

    for(auto *widget:QList<QWidget *>{ui->label_jumpsImportance,ui->doubleSpinBox_jumpsImportance,ui->comboBox_jumpsImportancePreset})widget->hide();
    setMinimumSize(640, 480);
    ui->splitter_configuration->setStretchFactor(0, 2);
    ui->splitter_configuration->setStretchFactor(1, 5);
    ui->splitter_configuration->setStretchFactor(2, 2);
    ui->splitter_configuration->setSizes({260, 640, 280});
    ui->verticalLayout_4->setAlignment(Qt::AlignTop);
    ui->verticalLayout_hillEditorWidget->setAlignment(Qt::AlignTop);
    ui->verticalLayout_2->setAlignment(Qt::AlignTop);
    ui->verticalLayout->addWidget(ui->pushButton_submit, 0, Qt::AlignHCenter);
    const int submitHeight = qBound(50, ui->pushButton_submit->fontMetrics().height() + 18, 64);
    ui->pushButton_submit->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->pushButton_submit->setFixedHeight(submitHeight);
    ui->pushButton_submit->setMinimumWidth(250);
    ui->pushButton_submit->setMaximumWidth(360);
    ui->pushButton_submit->setDefault(true);
    ui->pushButton_submit->setToolTip(tr("Sprawdź ustawienia i rozpocznij symulację (Enter)"));
    ui->spinBox_startGate->setMinimum(0);
    ui->pushButton_autoGate->setToolTip(tr("Dobierz bezpieczną belkę na podstawie najmocniejszego zawodnika"));
    ui->pushButton_loadJumpers->setToolTip(tr("Wczytaj listę zawodników z pliku JSON"));
    ui->pushButton_jumpersLists->hide();
    if(simulationSave != nullptr)
        seasonCompetition = simulationSave->getNextCompetition();
    if(type==SeasonCompetition && SimulationSave::activeRosterFeatureEnabled()) {
        const auto id=simulationSave->getActualSeason()->getActualCalendar()->jumpersListId();
        if(!id.isEmpty() && !simulationSave->setActiveJumpersListId(id))simulationSave->getActualSeason()->getActualCalendar()->setJumpersListId(QString());
    }
    ui->spinBox_dsqProbability->setValue(GlobalSimulationSettings::get()->getBaseDsqProbability());
    delete ui->page_2;
    ui->toolBox->removeItem(1);
    setWindowFlags(Qt::Window);
        setupHillToolBoxItem();

    windsGeneratorSettingsEditor = new WindsGeneratorSettingsEditorWidget(this);
    windsGeneratorSettingsEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    windsGeneratorSettingsEditor->setRemovingSubmitButtons(true);
    windsGeneratorSettingsEditor->removeSubmitButton();
    inrunSnowGeneratorSettingsEditor = new InrunSnowGeneratorSettingsEditorWidget(this);
    inrunSnowGeneratorSettingsEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    inrunSnowGeneratorSettingsEditor->removeSubmitButton();
    competitionRulesEditor = new CompetitionRulesEditorWidget(this);
    competitionRulesEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    competitionRulesEditor->removeSubmitButton();
    competitionRulesEditor->setCompetitionRules(new CompetitionRules(tr("Zasady")));
    competitionRulesEditor->setParent(this);

    ui->toolBox->raise();
    //ui->label_title->raise();
    ui->toolBox->addItem(windsGeneratorSettingsEditor, tr("Ustawienia generatora wiatru"));
    push_button_randomWind = new QPushButton(tr("Losowe ustawienia generatora wiatru"));
    push_button_randomWind->setParent(windsGeneratorSettingsEditor);
    push_button_randomWind->setStyleSheet("QPushButton{\nborder: 2px solid rgb(0, 59, 23);\nborder-radius: 6px;\ncolor: rgb(0, 0, 0);\nbackground-color: rgb(160, 182, 217);\npadding: 2px;\n}\nQPushButton:hover{\nbackground-color: rgb(138, 157, 189);\n}");
    if(QBoxLayout *windEditorLayout = qobject_cast<QBoxLayout *>(windsGeneratorSettingsEditor->layout()))
        windEditorLayout->insertWidget(0, push_button_randomWind, 0, Qt::AlignTop);
    connect(push_button_randomWind, &QPushButton::clicked, this, [this](){
        RandomWindConfigWindow window;
        if(window.exec() == QDialog::Accepted){
            WindGenerationSettings::randomizeSettings(windsGeneratorSettingsEditor->getWindGenerationSettings(), window.getLotability(), window.getDirection());
            windsGeneratorSettingsEditor->fillSettingsInputs();
       }
    });

    ui->toolBox->addItem(inrunSnowGeneratorSettingsEditor, tr("Ustawienia generatora śniegu na najeździe"));
    setupCompetitionRulesToolBoxItem();

    if(getType() == SingleCompetition)
    {
        ui->comboBox_classification->hide();
        ui->comboBox_competition->hide();
        ui->pushButton_defaultStartListOrder->hide();
        ui->pushButton_orderByJumpersList->hide();
        ui->pushButton_byOtherComp->hide();
        ui->label_3->hide();

        ConfigSelections::importancePresets(ui->comboBox_jumpsImportancePreset,ui->doubleSpinBox_jumpsImportance,GlobalDatabase::get()->getJumpsImportancePresetsReference());
    }
    else
    {
        ui->label_jumpsImportance->hide();
        ui->doubleSpinBox_jumpsImportance->hide();
        ui->comboBox_jumpsImportancePreset->hide();

        int compType = seasonCompetition->getRulesPointer()->getCompetitionType();
        for(auto & classification : Classification::getSpecificTypeClassifications(simulationSave->getActualSeason()->getActualCalendar()->getClassificationsReference(), compType))
            if(classification){
                const bool empty=classification->getRankedResults().isEmpty();
                ui->comboBox_classification->addItem(classification->getName()+(empty?tr(" (brak wyników)"):QString()));
                if(auto *model=qobject_cast<QStandardItemModel *>(ui->comboBox_classification->model()))
                    if(auto *item=model->item(ui->comboBox_classification->count()-1))item->setEnabled(!empty);
            }

        QVector<CompetitionInfo *> competitions = CompetitionInfo::getSpecificTypeMainCompetitions(simulationSave->getActualSeason()->getActualCalendar()->getCompetitionsReference(), compType);
        for(auto & competition : competitions)
        {
            int competitionIndex = simulationSave->getActualSeason()->getActualCalendar()->getCompetitionMainIndex(simulationSave->getActualSeason()->getActualCalendar()->getCompetitionsReference(), competition); //Index konkursu na głównej liście (bez treningów i serii próbnych)
            if(competitionIndex < SeasonCalendar::getCompetitionMainIndex(simulationSave->getActualSeason()->getActualCalendar()->getCompetitionsReference(), simulationSave->getNextCompetition())){
                Hill * hill = competition->getHill();
                ui->comboBox_competition->addItem(QIcon(CountryFlagsManager::getFlagPixmap(hill->getCountryCode().toLower())),
                                              QString::number(competitionIndex + 1) + ". " + hill->getName() + " HS" + QString::number(hill->getHSPoint()));
            }
        }

        if(seasonCompetition->getRulesPointer()->getCompetitionType() == CompetitionRules::Team)
            ui->pushButton_defaultStartListOrder->hide();
    }

    if(getType() == SingleCompetition && !usesCanonicalCatalog())
    {
        competitionJumpers = MyFunctions::convertToVectorOfPointers(
            &GlobalDatabase::get()->getEditableGlobalJumpers());
        competitionTeams = Team::constructTeamsVectorByJumpersList(
            competitionJumpers, competitionRulesEditor->getJumpersCountInTeam());
    }

    jumpersListView = new DatabaseItemsListView(DatabaseItemsListView::SeasonJumpersItems, false, true, true, this);
    jumpersListView->getListView()->setSelectionMode(QAbstractItemView::ExtendedSelection);
    jumpersListView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    if(getType() == SingleCompetition)
        jumpersListView->setSeasonJumpers(&competitionJumpers);
    else{
        jumpersListView->setType(DatabaseItemsListView::SeasonJumpersItems);
        auto *calendar=simulationSave->getActualSeason()->getActualCalendar();
        auto *comp=seasonCompetition;
        if(auto *owner=calendar->getMainCompetitionForEvent(seasonCompetition);
            owner && owner->getTrialRound()==seasonCompetition && owner->getRules().getCompetitionType()==CompetitionRules::Individual)
            comp=owner;
        if(auto *trial=seasonCompetition->getTrialRound(); trial && trial->getPlayed()
            && !trial->getCancelled() && !trial->getStartListReference().isEmpty()
            && seasonCompetition->getRules().getCompetitionType()==CompetitionRules::Individual
            && trial->getRules().getCompetitionType()==CompetitionRules::Individual) {
            individualStartListLocked=true;
            seasonCompetitionJumpers=trial->getStartList();
        } else {
            if((comp->getAdvancementCompetition() != nullptr) && seasonCompetition->getRulesPointer()->getCompetitionType() == CompetitionRules::Individual){
                if(comp->getAdvancementCompetition()->getCancelled() == false)
                    seasonCompetitionJumpers = IndividualCompetitionManager::getFilteredJumpersAfterQualifications(comp, simulationSave->getJumpersReference());
                else{
                    for(auto & jp : simulationSave->activeRosterFeatureEnabled() ? simulationSave->activeJumpers() : simulationSave->getJumpersReference())
                    {
                        seasonCompetitionJumpers.push_back(jp);
                    }
                    if(!SimulationSave::activeRosterFeatureEnabled()) for(auto & list : simulationSave->getJumpersListsReference())
                    {
                        if(list.getIsDefault() == false)
                        {
                            for(auto & jp : list.getJumpersReference()){
                                MyFunctions::removeFromVector(seasonCompetitionJumpers, jp);
                            }
                        }
                        else
                        {
                            for(auto & jp : list.getJumpersReference()){
                                if(seasonCompetitionJumpers.contains(jp) == false)
                                    seasonCompetitionJumpers.push_back(jp);
                            }
                        }
                    }
                }
            }
            else if(comp->getAdvancementClassification() != nullptr && seasonCompetition->getRulesPointer()->getCompetitionType() == CompetitionRules::Individual)
                seasonCompetitionJumpers = IndividualCompetitionManager::getFilteredJumpersByClassification(comp, comp->getAdvancementClassification(), simulationSave->getJumpersReference());
            else{
                for(auto & jp : simulationSave->activeRosterFeatureEnabled() ? simulationSave->activeJumpers() : simulationSave->getJumpersReference())
                {
                    seasonCompetitionJumpers.push_back(jp);
                }
                if(!SimulationSave::activeRosterFeatureEnabled()) for(auto & list : simulationSave->getJumpersListsReference())
                {
                    if(list.getIsDefault() == false)
                    {
                        for(auto & jp : list.getJumpersReference()){
                            MyFunctions::removeFromVector(seasonCompetitionJumpers, jp);
                        }
                    }
                    else
                    {
                        for(auto & jp : list.getJumpersReference()){
                            if(seasonCompetitionJumpers.contains(jp) == false)
                                seasonCompetitionJumpers.push_back(jp);
                        }
                    }
                }
            }
            for(int i=seasonCompetitionJumpers.size()-1;i>=0;--i)
                if(!seasonCompetitionJumpers[i] || simulationSave->archivedProfiles.contains(seasonCompetitionJumpers[i]->getIDStr()))
                    seasonCompetitionJumpers.removeAt(i);
            if(seasonCompetition->getRules().getCompetitionType()==CompetitionRules::Individual) {

            const auto source=StartListOrder::resolve(simulationSave->getActualSeason()->getActualCalendar(),comp,CompetitionRules::Individual);
            if(source.competition)IndividualCompetitionManager::setStartListOrderByCompetitionResults(seasonCompetitionJumpers,source.competition);
            else if(source.classification && !source.classification->getRankedResults().isEmpty())IndividualCompetitionManager::setStartListOrderByClassification(seasonCompetitionJumpers,source.classification);
            else std::shuffle(seasonCompetitionJumpers.begin(),seasonCompetitionJumpers.end(),*QRandomGenerator::global());
            }
            if(comp!=seasonCompetition && !comp->getRulesPointer()->getRoundsReference().isEmpty()) {
                auto &round=comp->getRulesPointer()->getRoundsReference().first();
                if(round.getKO() && round.getKoGroupsSelectionType()!=CompetitionRules::Manual) {
                    auto groups=KOGroup::constructKOGroups(&round,&seasonCompetitionJumpers,round.getKoGroupsSelectionType(),comp, [this](Jumper *j){return currentPotential(j);});
                    const auto ordered=KOGroup::getJumpersFromGroups(&groups);
                    if(ordered.size()==seasonCompetitionJumpers.size())seasonCompetitionJumpers=ordered;
                }
            }
        }
        jumpersListView->setSeasonJumpers(&seasonCompetitionJumpers);
    }
    jumpersListView->setupListModel();
    ui->verticalLayout_startList->addWidget(jumpersListView);

    teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams);
    if(getType() == SingleCompetition)
        teamsSquadsModel->setJumpersInTeam(competitionRulesEditor->getJumpersCountInTeam());
    else teamsSquadsModel->setJumpersInTeam(seasonCompetition->getRulesPointer()->getJumpersInTeamCount());
    teamsSquadsModel->setupTreeItems();
    teamsTreeView = new TeamsSquadsTreeView(teamsSquadsModel, this);
    teamsTreeView->setMinimumWidth(220);
    teamsTreeView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    jumpersListView->setMinimumWidth(220);
    jumpersListView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->verticalLayout_startList->addWidget(teamsTreeView);

    if(getType() == SeasonCompetition)
    {
        if(seasonCompetition->getRulesPointer()->getCompetitionType() == CompetitionRules::Individual){
            jumpersListView->setHidden(false);
            teamsTreeView->setHidden(true);
            ui->pushButton_jumpersLists->show();
        }
        else if(seasonCompetition->getRulesPointer()->getCompetitionType() == CompetitionRules::Team){
            jumpersListView->setHidden(true);
            teamsTreeView->setHidden(false);
            ui->pushButton_jumpersLists->hide();
        }

        ui->pushButton_loadJumpers->hide();
        setWindowTitle(tr("Konfiguracja konkursu"));
        ui->toolBox->widget(0)->hide();
        ui->toolBox->removeItem(0);
        ui->toolBox->widget(2)->hide();
        ui->toolBox->removeItem(2);

        windsGeneratorSettingsEditor->setKPoint(seasonCompetition->getHill()->getKPoint());
        windsGeneratorSettingsEditor->setWindGenerationSettings(new QVector<WindGenerationSettings>());
        windsGeneratorSettingsEditor->fillWindGenerationSettingsByDefault();
        // With a new-engine hill the weather setup replaces this legacy editor (see setupWeather),
        // so its per-sector inputs are never shown; the settings are read directly instead.
        const bool weatherReplacesWindEditor=simulationSave && simulationSave->getEngineVersion()==2 && seasonCompetition->getHill()->getSimulationProfile();
        if(!weatherReplacesWindEditor)windsGeneratorSettingsEditor->fillSettingsInputs();

        if(seasonCompetition->getRulesPointer()->getCompetitionType() == CompetitionRules::Team)
        {
            auto *calendar=simulationSave->getActualSeason()->getActualCalendar();
            auto *comp=seasonCompetition;
            if(auto *owner=calendar->getMainCompetitionForEvent(seasonCompetition);
                owner && owner->getTrialRound()==seasonCompetition)comp=owner;
            if(comp->getAdvancementCompetition() != nullptr && !comp->getAdvancementCompetition()->getCancelled())
            {
                competitionTeams = TeamCompetitionManager::getFilteredTeamsAfterQualifications(comp);
            }
            else
            {
                competitionTeams = Team::constructTeamsVectorByJumpersList(seasonCompetitionJumpers, seasonCompetition->getRulesPointer()->getJumpersInTeamCount());
                if(comp->getAdvancementClassification())
                    competitionTeams = TeamCompetitionManager::getFilteredTeamsByClassification(comp, comp->getAdvancementClassification(), competitionTeams);
            }

        const auto source=StartListOrder::resolve(simulationSave->getActualSeason()->getActualCalendar(),comp,CompetitionRules::Team);
        if(source.competition)TeamCompetitionManager::setStartListOrderByCompetitionResults(competitionTeams,source.competition);
        else if(source.classification && !source.classification->getRankedResults().isEmpty())TeamCompetitionManager::setStartListOrderByClassification(competitionTeams,source.classification);
        else std::shuffle(competitionTeams.begin(),competitionTeams.end(),*QRandomGenerator::global());
            teamsSquadsModel->setupTreeItems();
            teamsTreeView->setModel(teamsSquadsModel);
            //teamsTreeView->getTreeView()->expandToDepth(0);
            connect(jumpersListView, &DatabaseItemsListView::remove, this, [this](){
                competitionTeams = Team::constructTeamsVectorByJumpersList(seasonCompetitionJumpers, seasonCompetition->getRulesPointer()->getJumpersInTeamCount());
                teamsSquadsModel->setupTreeItems();
                teamsTreeView->setModel(teamsSquadsModel);
                teamsTreeView->getTreeView()->expandToDepth(0);
            });
        }
    }
    else if(getType() == SingleCompetition)
    {
        checkBox_singleCompetitionQualifications = new QCheckBox(tr("Przeprowadź kwalifikacje"), this);
        checkBox_singleCompetitionQualifications->setStyleSheet("color: rgb(30, 30, 30);\nQCheckBox::indicator{\nwidth: 40px;\nheight: 30px;\n}");
        checkBox_singleCompetitionQualifications->setFont(QFont("Quicksand Medium", 12, 650));
        ui->verticalLayout_competitionOptions->insertWidget(0, checkBox_singleCompetitionQualifications);

        checkBox_singleCompetitionSortByQualifications = new QCheckBox(tr("Ułóż 1. serię według wyników kwalifikacji"), this);
        checkBox_singleCompetitionSortByQualifications->setObjectName("checkBox_sortByQualifications");
        checkBox_singleCompetitionSortByQualifications->setToolTip(tr("Zawodnicy w pierwszej serii skaczą od najsłabszego do najlepszego wyniku kwalifikacji. Dotyczy konkursów indywidualnych bez grup KO."));
        checkBox_singleCompetitionSortByQualifications->setEnabled(false);
        ui->verticalLayout_competitionOptions->insertWidget(1, checkBox_singleCompetitionSortByQualifications);
        connect(checkBox_singleCompetitionQualifications, &QCheckBox::toggled, checkBox_singleCompetitionSortByQualifications, &QWidget::setEnabled);

        setWindowTitle(QObject::tr("Konfiguracja szybkiego konkursu"));
    }
    connect(competitionRulesEditor, &CompetitionRulesEditorWidget::jumpersCountInTeamChanged, this, [this](){
        competitionTeams = Team::constructTeamsVectorByJumpersList(competitionJumpers, competitionRulesEditor->getJumpersCountInTeam());
        delete teamsSquadsModel;
        teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams, competitionRulesEditor->getJumpersCountInTeam());
        teamsSquadsModel->setupTreeItems();
        teamsTreeView->setModel(teamsSquadsModel);
        teamsTreeView->getTreeView()->expandToDepth(0);
        //emit teamsSquadsModel->dataChanged(teamsSquadsModel->index(0, 0, QModelIndex()), teamsSquadsModel->createIndex());
    });

    if(hillEditor)connect(hillEditor, &HillEditorWidget::KPointInputChanged, this, [this](){
        windsGeneratorSettingsEditor->setKPoint(hillEditor->getKPointFromInput());
        windsGeneratorSettingsEditor->setWindGenerationSettings(new QVector<WindGenerationSettings>());
        windsGeneratorSettingsEditor->fillWindGenerationSettingsByDefault();
        windsGeneratorSettingsEditor->fillSettingsInputs();
    });
    connect(competitionRulesEditor, &CompetitionRulesEditorWidget::competitionTypeChanged, this, [this](){
        if(competitionRulesEditor->getCompetitionTypeFromInput() == CompetitionRules::Individual){
            jumpersListView->setHidden(false);
            teamsTreeView->setHidden(true);
            if(seasonCompetition != nullptr)
                ui->pushButton_jumpersLists->show();
            else
                ui->pushButton_jumpersLists->hide();
        }
        else if(competitionRulesEditor->getCompetitionTypeFromInput() == CompetitionRules::Team){
            jumpersListView->setHidden(true);
            teamsTreeView->setHidden(false);
            ui->pushButton_jumpersLists->hide();
        }
    });

    connect(teamsTreeView, &TeamsSquadsTreeView::needToUpdateModel, this, [this]{
        int count = competitionRulesEditor->getJumpersCountInTeam();
        if(seasonCompetition != nullptr)
            count = seasonCompetition->getRulesPointer()->getJumpersInTeamCount();
        teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams, count );
        teamsSquadsModel->setupTreeItems();
        teamsTreeView->setModel(teamsSquadsModel);
    });


    connect(teamsTreeView, &TeamsSquadsTreeView::treeViewDoubleClicked, this, [this](const QModelIndex & index){
        if(squadsLocked)return;
        if(getType() == SeasonCompetition)
            if(seasonCompetition->getAdvancementCompetition() != nullptr || seasonCompetition->getAdvancementClassification() != nullptr)
                return;
        TreeItem * item = static_cast<TreeItem *>(index.internalPointer());
        int teamIndex = 0;
        if(item->getParentItem() == teamsSquadsModel->getRootItem()){
            teamIndex = item->row();
        }
        else{
            teamIndex = item->getParentItem()->row();
        }

        TeamEditorWidget * editor = new TeamEditorWidget(&competitionTeams[teamIndex]);
        if(getType() == SingleCompetition)
            editor->setJumpersCount(competitionRulesEditor->getJumpersCountInTeam());
        else editor->setJumpersCount(seasonCompetition->getRulesPointer()->getJumpersInTeamCount());
        editor->getModel()->setJumpersInTeamCount(editor->getJumpersCount());

        editor->setAttribute(Qt::WA_DeleteOnClose);
        editor->fillWidgetInputs();
        editor->show();
        QDialog dialog(this);
        dialog.setLayout(new QHBoxLayout());
        dialog.layout()->addWidget(editor);
        dialog.setModal(true);
        connect(editor, &TeamEditorWidget::submitted, &dialog, &QDialog::accept);
        if(dialog.exec() == QDialog::Accepted){
            competitionTeams[teamIndex] = editor->constructTeamFromWidgetInput();
            teamsTreeView->setModel(nullptr);
            delete teamsSquadsModel;
            teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams);
            if(getType() == SingleCompetition)
                teamsSquadsModel->setJumpersInTeam(competitionRulesEditor->getJumpersCountInTeam());
            else teamsSquadsModel->setJumpersInTeam(seasonCompetition->getRulesPointer()->getJumpersInTeamCount());
            teamsSquadsModel->setupTreeItems();
            teamsTreeView->setModel(teamsSquadsModel);
            teamsTreeView->getTreeView()->expandToDepth(0);
        }
    });

    ui->verticalLayout_startList->addSpacerItem(new QSpacerItem(0, 0, QSizePolicy::Maximum, QSizePolicy::Maximum));

    if(getType() == SingleCompetition)
        emit competitionRulesEditor->competitionTypeChanged();

    KOGroupsList = new KOGroupsListView(this);
    if(getType() == SingleCompetition)
    {
        KOGroupsList->setJumpersList(&competitionJumpers);
    }
    else{
        KOGroupsList->setJumpersList(&seasonCompetitionJumpers);
    }
    KOGroupsList->hide();
    comboBox_groupsSelectionType = new QComboBox(this);
    comboBox_groupsSelectionType->setObjectName("comboBox_groupsSelectionType");
    comboBox_groupsSelectionType->addItem(tr("Dobierz grupy"));
    comboBox_groupsSelectionType->addItem(tr("Klasycznie"));
    comboBox_groupsSelectionType->addItem(tr("Równomiernie (1, 11, 21…)"));
    comboBox_groupsSelectionType->addItem(tr("Losowo (Z podziałem na koszyki)"));
    comboBox_groupsSelectionType->addItem(tr("Losowo"));
    comboBox_groupsSelectionType->addItem(tr("Ręcznie"));
    comboBox_groupsSelectionType->addItem(tr("Na zakładkę (1, 20, 21…)"));
    comboBox_groupsSelectionType->addItem(tr("Losowo koszykami bez rodaków"));
    comboBox_groupsSelectionType->addItem(tr("Wyrównany potencjał grup"));
    ui->verticalLayout_startList->addWidget(comboBox_groupsSelectionType);
    comboBox_groupsSelectionType->hide();
    ui->verticalLayout_startList->addWidget(KOGroupsList);

    if(getType() == SingleCompetition){
        /*RoundInfo roundInfo;//= competitionRulesEditor->getRoundsFromInput().at(0);
        roundInfo.setAdvancingFromKOGroup(1);
        roundInfo.setCountInKOGroup(2);
        roundInfo.setKO(true);
        if(competitionRulesEditor->getCompetitionTypeFromInput() == CompetitionRules::Individual){
            QVector<Jumper *> jms = MyFunctions::convertToVectorOfPointers(&competitionJumpers);
            competitionGroups = KOGroup::constructDefaultKOGroups(&roundInfo, &jms, KOGroup::Random, nullptr);
        }*/
        KOGroupsList->setKOGroups(&competitionGroups);
    }
    else{
        KOGroupsList->setKOGroups(&seasonCompetitionGroups);
    }

    if(getType() == SingleCompetition){
        if(competitionRulesEditor->getRoundsFromInput().count() > 0){
            if(competitionRulesEditor->getRoundsFromInput().at(0).getKO() == true)
            {
                jumpersListView->hide();
                teamsTreeView->hide();
                KOGroupsList->show();
                comboBox_groupsSelectionType->show();
                KOGroupsList->fillListLayout();
            }
            else{
                KOGroupsList->hide();
                comboBox_groupsSelectionType->hide();
                emit competitionRulesEditor->competitionTypeChanged();
            }
        }
    }
    else{
        if(seasonCompetition != nullptr){
            if(seasonCompetition->getRulesPointer()->getRoundsReference().isEmpty() == false && seasonCompetition->getRulesPointer()->getRoundsReference()[0].getKO() == true)
            {
                jumpersListView->hide();
                teamsTreeView->hide();
                KOGroupsList->show();
                comboBox_groupsSelectionType->show();

                auto &round=seasonCompetition->getRulesPointer()->getRoundsReference().first();
                if(individualStartListLocked) {
                    const int size=qMax(1,round.getCountInKOGroup());
                    for(int i=0;i<seasonCompetitionJumpers.size();i+=size) {
                        KOGroup group;
                        group.setNumber(seasonCompetitionGroups.size()+1);
                        group.setJumpers(seasonCompetitionJumpers.mid(i,size));
                        seasonCompetitionGroups.append(group);
                    }
                    KOGroupsList->setEnabled(false);
                    comboBox_groupsSelectionType->setEnabled(false);
                } else {
                    seasonCompetitionGroups=KOGroup::constructKOGroups(&round,&seasonCompetitionJumpers,round.getKoGroupsSelectionType(),seasonCompetition,[this](Jumper *j){return currentPotential(j);});
                }
                KOGroupsList->fillListLayout();
            }
            else{
                KOGroupsList->hide();
                comboBox_groupsSelectionType->hide();
            }
        }
    }
    connect(competitionRulesEditor, &CompetitionRulesEditorWidget::KORoundChanged, this, [this](){
        if(competitionRulesEditor->getRoundsFromInput().count() > 0){
            if (competitionRulesEditor->getRoundsFromInput().at(0).getKO() == true
                && checkBox_singleCompetitionQualifications->isChecked() == false) {
                jumpersListView->hide();
                teamsTreeView->hide();
                KOGroupsList->show();
                comboBox_groupsSelectionType->show();
                KOGroupsList->fillListLayout();
            } else {
                KOGroupsList->hide();
                comboBox_groupsSelectionType->hide();
                emit competitionRulesEditor->competitionTypeChanged();
            }
        }
    });
    if(type == SingleCompetition){
    connect(checkBox_singleCompetitionQualifications, &QCheckBox::stateChanged, this, [this, type]() {     
        if (competitionRulesEditor->getRoundsFromInput().count() > 0) {
            if (competitionRulesEditor->getRoundsFromInput().at(0).getKO() == true
                && checkBox_singleCompetitionQualifications->isChecked() == false) {
                jumpersListView->hide();
                teamsTreeView->hide();
                KOGroupsList->show();
                comboBox_groupsSelectionType->show();
                KOGroupsList->fillListLayout();
            } else {
                KOGroupsList->hide();
                comboBox_groupsSelectionType->hide();
                emit competitionRulesEditor->competitionTypeChanged();
            }
        }
        });
    }
    if(getType() == SingleCompetition)
        emit competitionRulesEditor->KORoundChanged();

    connect(comboBox_groupsSelectionType, qOverload<int>(&QComboBox::activated), this, [this](int index){
        if(startListLocked() || index<=0 || index>=comboBox_groupsSelectionType->count())return;
        if(getType()==SingleCompetition){
            const auto rounds=competitionRulesEditor->getRoundsFromInput();
            if(rounds.isEmpty() || !rounds.first().getKO())return;
            auto round=rounds.first();
            competitionGroups=KOGroup::constructKOGroups(&round,&competitionJumpers,index-1,nullptr, [this](Jumper *j){return currentPotential(j);});
        }else{
            if(!seasonCompetition || seasonCompetition->getRulesPointer()->getRoundsReference().isEmpty())return;
            auto &round=seasonCompetition->getRulesPointer()->getRoundsReference().first();
            if(!round.getKO())return;
            seasonCompetitionGroups=KOGroup::constructKOGroups(&round,&seasonCompetitionJumpers,index-1,seasonCompetition, [this](Jumper *j){return currentPotential(j);});
        }
        KOGroupsList->fillListLayout();
    });

    if(getType()==SingleCompetition){
        emit ui->comboBox_existingHill->currentIndexChanged(ui->comboBox_existingHill->currentIndex());
        emit existingCompetitionRulesComboBox->currentIndexChanged(existingCompetitionRulesComboBox->currentIndex());
    }
    configureSeasonSquads();
    if(individualStartListLocked)jumpersListView->setEnabled(false);
    if(type==SeasonCompetition && !squadsLocked && seasonCompetition->getRulesPointer()->getCompetitionType()==CompetitionRules::Team)setTeamEligibility(seasonCompetitionJumpers);
    autoCompleteTeams(false);
    auto *completeTeams=new QPushButton(tr("Dobierz automatycznie"),this);completeTeams->setObjectName("autoCompleteTeams");
    ui->verticalLayout_startList->insertWidget(0,completeTeams);
    auto showCompleter=[this,completeTeams]{completeTeams->setVisible(!squadsLocked && (seasonCompetition?seasonCompetition->getRulesPointer()->getCompetitionType():competitionRulesEditor->getCompetitionTypeFromInput())==CompetitionRules::Team);};
    showCompleter();connect(competitionRulesEditor,&CompetitionRulesEditorWidget::competitionTypeChanged,this,showCompleter);
    connect(completeTeams,&QPushButton::clicked,this,[this]{autoCompleteTeams();});
    if(automaticGateEnabled())on_pushButton_autoGate_clicked();
    if(!usesCanonicalCatalog())connect(ui->comboBox_existingHill, qOverload<int>(&QComboBox::currentIndexChanged),
            this, [this]{if(automaticGateEnabled())on_pushButton_autoGate_clicked();});
    updateResponsiveLayout(width());
    ResponsiveWindowUtils::manageWindowGeometry(this, "CompetitionConfigWindow");
    if(usesCanonicalCatalog())setupCanonicalCatalog();
    else if(type==SeasonCompetition && simulationSave && simulationSave->getEngineVersion()==2
            && seasonCompetition && seasonCompetition->getHill() && seasonCompetition->getHill()->getSimulationProfile()) {
        setupWeather();updateCanonicalGateSuggestion(automaticGateEnabled());
    }
}

QStringList CompetitionConfigWindow::squadSnapshot() const {
    QStringList snapshot;for(const auto &team:competitionTeams){snapshot.append(team.getIDStr());for(auto *jumper:team.getJumpers())snapshot.append(jumper?jumper->getIDStr():QString());}return snapshot;
}
QStringList CompetitionConfigWindow::squadMembershipSnapshot() const {
    // Starting order and transient team IDs do not change a country's squad.
    QStringList snapshot;
    for(const auto &team:competitionTeams) {
        QStringList members;for(auto *jumper:team.getJumpers())members.append(jumper?jumper->getIDStr():QString());
        snapshot.append(team.getCountryCode()+":"+members.join(","));
    }
    snapshot.sort();return snapshot;
}
void CompetitionConfigWindow::autoCompleteTeams(bool ask) {
    if(squadsLocked || (!ask && property("trainingSquadSuggestion").toBool()))return;
    if(!ask && simulationSave && !simulationSave->getAutoSquadsEnabled())return;
    if(ask && !autoSquadSnapshot.isEmpty() && autoSquadSnapshot!=squadSnapshot()
        && QMessageBox::question(this,tr("Dobierz automatycznie"),tr("Zastąpić ręcznie ustawione składy i kolejność zawodników?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    const int count=seasonCompetition?seasonCompetition->getRulesPointer()->getJumpersInTeamCount():competitionRulesEditor->getJumpersCountInTeam();
    const auto selected=type==SingleCompetition?competitionJumpers:seasonCompetitionJumpers;
    const auto pool=teamEligibilityPool();QVector<Jumper *> eligible;
    for(auto *j:selected)if(pool.contains(j))eligible.append(j);
    auto rebuilt=Team::constructTeamsVectorByJumpersList(eligible,count);
    QVector<Team> ordered;
    for(const auto &existing:competitionTeams)for(int i=0;i<rebuilt.size();++i)if(rebuilt[i].getCountryCode()==existing.getCountryCode()){
        auto team=rebuilt.takeAt(i);team.setID(existing.getID());ordered.append(team);break;
    }
    competitionTeams=ordered+rebuilt;
    for(auto &team:competitionTeams)team.arrangeSquad(count,2.,configuredHill().getKPoint());
    autoSquadSnapshot=squadSnapshot();if(teamsSquadsModel)teamsSquadsModel->setupTreeItems();
}

void CompetitionConfigWindow::configureSeasonSquads() {
    if(!simulationSave || !seasonCompetition || seasonCompetition->getRules().getCompetitionType()!=CompetitionRules::Team)return;
    auto *calendar=simulationSave->getActualSeason()->getActualCalendar();
    auto *locked=calendar->teamSquadLock(seasonCompetition);
    auto *source=locked?locked:calendar->previousTeamTraining(seasonCompetition);
    if(locked && locked==seasonCompetition->getTrialRound()){
        competitionTeams=locked->getTeams();
    } else if(source){
        const auto available=seasonCompetitionJumpers;
        for(auto &team:competitionTeams)for(const auto &suggested:source->getTeams())if(team.getCountryCode()==suggested.getCountryCode()){
            auto members=suggested.getJumpers();
            if(!locked)for(int i=members.size()-1;i>=0;--i)if(!available.contains(members[i]))members.removeAt(i);
            if(members.size()>=seasonCompetition->getRules().getJumpersInTeamCount())team.setJumpers(members);
        }
        setProperty("trainingSquadSuggestion",!locked);
    }
    squadsLocked=locked;
    teamsSquadsModel->setupTreeItems();
    auto *note=new QLabel(locked?tr("Składy i kolejność ustalone w kwalifikacjach lub próbnej. Obowiązują do końca tego konkursu.")
        :source?tr("Podpowiedziano składy z ostatniego treningu drużynowego. Możesz je jeszcze zmienić.")
        :seasonCompetition->getSerieType()==CompetitionInfo::Training?tr("Składy treningowe są robocze. Nie blokują składów na kwalifikacje ani konkurs.")
        :tr("Po rozpoczęciu kwalifikacji lub próbnej zawodnicy i ich kolejność zostaną ustaleni do końca konkursu."),this);
    note->setVisible(locked || source || seasonCompetition->getSerieType()==CompetitionInfo::Training || seasonCompetition->getTrialRound() || !seasonCompetition->getQualifyingCompetitions().isEmpty());
    note->setObjectName("teamSquadPolicy");note->setWordWrap(true);ui->verticalLayout_startList->insertWidget(0,note);
    lockedSquadSnapshot=squadMembershipSnapshot();
    if(locked){teamsTreeView->setEnabled(false);jumpersListView->setEnabled(false);}
}

CompetitionConfigWindow::~CompetitionConfigWindow()
{
    delete ui;
}

Hill CompetitionConfigWindow::configuredHill() const
{
    if(getType()==SeasonCompetition)return seasonCompetition && seasonCompetition->getHill()?*seasonCompetition->getHill():Hill();
    return usesCanonicalCatalog() && hillDraft?hillDraft->configuredHill():hillEditor->getHillFromWidgetInput();
}

QVector<Jumper *> CompetitionConfigWindow::availableJumpers() const
{
    if(usesCanonicalCatalog())return sourceJumpers+importedJumpers;
    if(getType()==SeasonCompetition)return simulationSave?simulationSave->availableJumpers():QVector<Jumper *>();
    QVector<Jumper *> values;for(auto &athlete:GlobalDatabase::get()->getEditableGlobalJumpers())values.append(&athlete);return values;
}

QVector<Jumper *> CompetitionConfigWindow::teamEligibilityPool() const
{
    auto pool=availableJumpers();
    const auto *qualifier=seasonCompetition?seasonCompetition->getAdvancementCompetition():nullptr;
    if(seasonCompetition && ((qualifier && !qualifier->getCancelled()) || seasonCompetition->getAdvancementClassification())) {
        if(!eligibilityCountriesReady){for(const auto &team:competitionTeams)eligibilityCountries.insert(team.getCountryCode());eligibilityCountriesReady=true;}
        pool.erase(std::remove_if(pool.begin(),pool.end(),[&](Jumper *j){return !j || !eligibilityCountries.contains(j->getCountryCode());}),pool.end());
    }
    return pool;
}
void CompetitionConfigWindow::setTeamEligibility(const QVector<Jumper *> &selected)
{
    if(squadsLocked)return;
    const auto pool=teamEligibilityPool();QVector<Jumper *> eligible;QSet<Jumper *> chosen;
    for(auto *j:selected)if(j && pool.contains(j) && !chosen.contains(j)){chosen.insert(j);eligible.append(j);}
    if(type==SingleCompetition)competitionJumpers=eligible;else seasonCompetitionJumpers=eligible;
    const int count=seasonCompetition?seasonCompetition->getRulesPointer()->getJumpersInTeamCount():competitionRulesEditor->getJumpersCountInTeam();QSet<QString> countries;
    QHash<QString,int> eligibleCounts;
    for(auto *jumper:eligible)++eligibleCounts[jumper->getCountryCode()];
    competitionTeams.erase(std::remove_if(competitionTeams.begin(),competitionTeams.end(),[&](const Team &team){
        return eligibleCounts.value(team.getCountryCode())<count;
    }),competitionTeams.end());
    for(auto &team:competitionTeams) {
        countries.insert(team.getCountryCode());auto lineup=team.getJumpers();
        while(lineup.size()<count)lineup.append(nullptr);
        for(int i=0;i<lineup.size();++i)if((lineup[i] && !chosen.contains(lineup[i])) || (!lineup[i] && i>=count)) {
            if(i<count)lineup[i]=nullptr;else {lineup.removeAt(i);--i;}
        }
        for(auto *j:eligible)if(j->getCountryCode()==team.getCountryCode() && !lineup.contains(j))lineup.append(j);
        team.setJumpers(lineup);
    }
    for(auto *j:eligible)if(eligibleCounts.value(j->getCountryCode())>=count && !countries.contains(j->getCountryCode())){
        countries.insert(j->getCountryCode());Team team;team.setCountryCode(j->getCountryCode());
        QVector<Jumper *> lineup(count,nullptr);for(auto *candidate:eligible)if(candidate->getCountryCode()==j->getCountryCode())lineup.append(candidate);
        team.setJumpers(lineup);competitionTeams.append(team);
    }
    if(teamsSquadsModel)teamsSquadsModel->setupTreeItems();
    jumpersListView->setupListModel();
    if(usesCanonicalCatalog())updateCanonicalReadiness();
}

void CompetitionConfigWindow::setupCanonicalCatalog()
{
    hillDraft=new SimulationProfileDraft(DataPack::Hills,this);
    setupWeather();
    setProperty("hillDraft",QVariant::fromValue(static_cast<QObject *>(hillDraft)));
    hillEditor->hide();
    ui->verticalLayout_hillEditorWidget->addWidget(createSimulationProfileEditor(hillDraft,true,this));
    auto *sources=new QWidget(this);auto *form=new QFormLayout(sources);
    for(auto entry:{qMakePair(&athletePack,tr("Paczka zawodników")),qMakePair(&hillPack,tr("Paczka skoczni")),qMakePair(&rulesPack,tr("Paczka zasad"))}) {
        *entry.first=new QComboBox(sources);form->addRow(entry.second,*entry.first);
    }
    athletePack->setObjectName("comboBox_athletePack");hillPack->setObjectName("comboBox_hillPack");rulesPack->setObjectName("comboBox_rulesPack");
    ui->verticalLayout_hillEditorWidget->insertWidget(0,sources);
    catalogStatus=new QLabel(tr("Wczytywanie paczek…"),this);catalogStatus->setObjectName("label_catalogStatus");catalogStatus->setWordWrap(true);
    ui->verticalLayout_hillEditorWidget->insertWidget(1,catalogStatus);
    auto *details=new QPushButton(tr("Szczegóły wczytywania"),this);details->setObjectName("pushButton_catalogDetails");details->hide();
    ui->verticalLayout_hillEditorWidget->insertWidget(2,details);
    auto *gateLabel=new QLabel(this);gateLabel->setObjectName("label_suggestedGate");form->addRow(gateLabel);
    connect(details,&QPushButton::clicked,this,[this]{QMessageBox box(QMessageBox::Information,tr("Wczytywanie paczek"),tr("Uwagi: %1").arg(snapshot.issues.size()),QMessageBox::Ok,this);box.setDetailedText(snapshot.issues.join('\n'));box.exec();});
    ui->pushButton_submit->setEnabled(false);
    connect(athletePack,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{if(!filling)selectCanonicalPack(DataPack::Jumpers);});
    connect(hillPack,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{if(!filling)selectCanonicalPack(DataPack::Hills);});
    connect(rulesPack,QOverload<int>::of(&QComboBox::currentIndexChanged),this,[this]{if(!filling)selectCanonicalPack(DataPack::Rules);});
    connect(hillDraft,&SimulationProfileDraft::changed,this,[this]{
        if(hillDraft->valid()) {
            const auto hill=hillDraft->configuredHill();
            weatherSetup->setHill(*hill.getSimulationProfile());
        } else weatherSetup->clearHill();
        updateCanonicalReadiness();
    });
    QTimer::singleShot(0,this,&CompetitionConfigWindow::loadCanonicalCatalog);
}

void CompetitionConfigWindow::setupWeather()
{
    weatherSetup=new SimulationWeatherSetup(this);
    setProperty("weatherSetup",QVariant::fromValue(static_cast<QObject *>(weatherSetup)));
    for(int i=ui->toolBox->count()-1;i>=0;--i)if(ui->toolBox->widget(i)==windsGeneratorSettingsEditor || ui->toolBox->widget(i)==inrunSnowGeneratorSettingsEditor) {
        ui->toolBox->widget(i)->hide();ui->toolBox->removeItem(i);
    }
    ui->toolBox->addItem(createWeatherSetupEditor(weatherSetup,this),tr("Warunki"));
    for(auto *widget:QList<QWidget *>{ui->label_jumpsImportance,ui->doubleSpinBox_jumpsImportance,ui->comboBox_jumpsImportancePreset})widget->hide();
    ui->spinBox_startGate->setMaximum(200);
    gateSuggestionTimer=new QTimer(this);gateSuggestionTimer->setSingleShot(true);gateSuggestionTimer->setInterval(40);
    connect(weatherSetup,&SimulationWeatherSetup::changed,gateSuggestionTimer,QOverload<>::of(&QTimer::start));
    connect(gateSuggestionTimer,&QTimer::timeout,this,[this]{updateCanonicalGateSuggestion();});
    connect(ui->spinBox_startGate,QOverload<int>::of(&QSpinBox::valueChanged),gateSuggestionTimer,QOverload<>::of(&QTimer::start));
    connect(competitionRulesEditor,&CompetitionRulesEditorWidget::KORoundChanged,gateSuggestionTimer,QOverload<>::of(&QTimer::start));
    connect(competitionRulesEditor,&CompetitionRulesEditorWidget::competitionTypeChanged,gateSuggestionTimer,QOverload<>::of(&QTimer::start));
    connect(competitionRulesEditor,&CompetitionRulesEditorWidget::jumpersCountInTeamChanged,gateSuggestionTimer,QOverload<>::of(&QTimer::start));
    for(auto *input:competitionRulesEditor->findChildren<QCheckBox *>())connect(input,&QCheckBox::toggled,gateSuggestionTimer,QOverload<>::of(&QTimer::start));
    if(type==SeasonCompetition && seasonCompetition && seasonCompetition->getHill()) {
        const auto *season=simulationSave->getActualSeason();
        weatherSetup->setDate(season && season->getDatesEnabled()?seasonCompetition->getScheduledDate():QDate());
        weatherSetup->setHill(*seasonCompetition->getHill()->getSimulationProfile());
    }
}

void CompetitionConfigWindow::loadCanonicalCatalog()
{
    const auto *db=GlobalDatabase::get();const auto packs=db->getPacks();
    const QStringList active{db->activePackId(DataPack::Jumpers),db->activePackId(DataPack::Hills),db->activePackId(DataPack::Rules)};
    const auto maximum=GlobalSimulationSettings::get()->getMaxSkills();const auto service=catalog;
    auto *watcher=new QFutureWatcher<SimulationV2::CatalogSnapshot>(this);
    connect(watcher,&QFutureWatcher<SimulationV2::CatalogSnapshot>::finished,this,[this,watcher]{
        snapshot=watcher->result();watcher->deleteLater();
        // Publish pointers only after every implicitly shared vector has its own storage.
        snapshot.packs.detach();for(auto &pack:snapshot.packs){pack.data.jumpers.detach();pack.data.hills.detach();pack.data.rules.detach();}
        filling=true;
        for(const auto &pack:snapshot.packs) {
            auto *combo=pack.data.kind==DataPack::Jumpers?athletePack:pack.data.kind==DataPack::Hills?hillPack:rulesPack;
            combo->addItem(pack.data.name,pack.data.id);
        }
        athletePack->setCurrentIndex(athletePack->findData(snapshot.active.value(0)));
        hillPack->setCurrentIndex(hillPack->findData(snapshot.active.value(1)));
        rulesPack->setCurrentIndex(rulesPack->findData(snapshot.active.value(2)));
        filling=false;ready=true;
        selectCanonicalPack(DataPack::Jumpers);selectCanonicalPack(DataPack::Hills);selectCanonicalPack(DataPack::Rules);
        updateCanonicalGateSuggestion(automaticGateEnabled());
    });
    watcher->setFuture(QtConcurrent::run([=]{return service.load(packs,maximum,active);}));
}

void CompetitionConfigWindow::selectCanonicalPack(DataPack::Kind kind)
{
    if(!ready)return;
    auto *selector=kind==DataPack::Jumpers?athletePack:kind==DataPack::Hills?hillPack:rulesPack;
    const auto id=selector->currentData().toString();
    SimulationV2::CatalogPack *selected=nullptr;
    for(auto &pack:snapshot.packs)if(pack.data.kind==kind && pack.data.id==id){selected=&pack;break;}
    if(selected && snapshot.selectionWritable){QString error;if(!catalog.select(snapshot,kind,id,error))snapshot.issues.append(error);}
    filling=true;
    if(kind==DataPack::Jumpers) {
        sourceJumpers.clear();importedJumpers.clear();importNotice.clear();
        if(selected)for(auto &athlete:selected->data.jumpers)sourceJumpers.append(&athlete);
        competitionJumpers=sourceJumpers;refreshCanonicalRoster();
    } else {
        auto *items=kind==DataPack::Hills?ui->comboBox_existingHill:existingCompetitionRulesComboBox;items->clear();
        if(selected) {
            if(kind==DataPack::Hills){
                QHash<QString,QIcon> icons;
                QStringList sources;
                QHash<QString,QString> flags;
                for(const auto &hill:selected->data.hills){
                    const auto country=hill.getCountryCode();
                    if(!icons.contains(country)){
                        icons.insert(country,QIcon(CountryFlagsManager::getFlagPixmap(country)));
                        flags.insert(country,AppPaths::flagUrl(country));
                    }
                    items->addItem(icons.value(country),hill.getName()+" HS"+QString::number(hill.getHSPoint()));
                    sources.append(flags.value(country));
                }
                items->setProperty("quickOptionImageSources",sources);
            }
            else {for(const auto &rules:selected->data.rules)items->addItem(rules.getName());items->setCurrentIndex(qMax(0,selected->data.defaultRule("competition")));}
        }
    }
    filling=false;
    if(kind==DataPack::Hills)selectCanonicalHill(ui->comboBox_existingHill->currentIndex());
    else if(kind==DataPack::Rules)selectCanonicalRules(existingCompetitionRulesComboBox->currentIndex());
    updateCanonicalReadiness();
}

void CompetitionConfigWindow::selectCanonicalHill(int index)
{
    if(!ready)return;
    const auto *pack=snapshot.find(DataPack::Hills,hillPack->currentData().toString());
    if(index<0 && ui->comboBox_existingHill->count()){ui->comboBox_existingHill->setCurrentIndex(0);return;}
    if(pack && index>=0 && index<pack->data.hills.size())hillDraft->load(pack->data.hills[index]);
    else hillDraft->clear();
    updateCanonicalGateSuggestion(automaticGateEnabled());
}

void CompetitionConfigWindow::selectCanonicalRules(int index)
{
    if(!ready)return;
    if(index<0 && existingCompetitionRulesComboBox->count()){existingCompetitionRulesComboBox->setCurrentIndex(0);return;}
    for(auto &pack:snapshot.packs)if(pack.data.kind==DataPack::Rules && pack.data.id==rulesPack->currentData().toString() && index>=0 && index<pack.data.rules.size()) {
        competitionRulesEditor->setCompetitionRules(&pack.data.rules[index]);competitionRulesEditor->fillCompetitionRulesInputs();
        emit competitionRulesEditor->competitionTypeChanged();emit competitionRulesEditor->jumpersCountInTeamChanged();emit competitionRulesEditor->KORoundChanged();break;
    }
    updateCanonicalReadiness();
}

void CompetitionConfigWindow::refreshCanonicalRoster()
{
    competitionGroups.clear();const QSignalBlocker blocker(comboBox_groupsSelectionType);comboBox_groupsSelectionType->setCurrentIndex(0);
    jumpersListView->setupListModel();KOGroupsList->fillListLayout();
    competitionTeams=Team::constructTeamsVectorByJumpersList(competitionJumpers,competitionRulesEditor->getJumpersCountInTeam());
    autoCompleteTeams(false);
    teamsSquadsModel->setupTreeItems();
}

void CompetitionConfigWindow::updateCanonicalReadiness()
{
    if(!hillDraft || !catalogStatus)return;
    ui->pushButton_submit->setEnabled(ready && hillDraft->valid() && !competitionJumpers.isEmpty() && existingCompetitionRulesComboBox->currentIndex()>=0);
    if(!ready)return;
    QStringList messages;

    if(sourceJumpers.isEmpty() && importedJumpers.isEmpty())messages.append(tr("Dodaj zawodników w bazie danych lub wybierz inną paczkę."));
    if(!hillDraft->valid())messages.append(tr("Dodaj skocznię w bazie danych lub wybierz inną paczkę."));
    if(existingCompetitionRulesComboBox->currentIndex()<0)messages.append(tr("Wybierz paczkę z zasadami konkursu."));
    messages.removeDuplicates();
    findChild<QPushButton *>("pushButton_catalogDetails")->hide();
    catalogStatus->setText(messages.join('\n'));catalogStatus->setVisible(!messages.isEmpty());
    if(gateSuggestionTimer)gateSuggestionTimer->start();
}

void CompetitionConfigWindow::updateCanonicalGateSuggestion(bool apply)
{
    const int gate=suggestedGate();setProperty("suggestedGate",gate);
    if(apply && gate>=0)ui->spinBox_startGate->setValue(gate);
    if(gateSuggestionTimer)gateSuggestionTimer->stop();
    auto *label=findChild<QLabel *>("label_suggestedGate");if(!label)return;
    const int delta=gate-ui->spinBox_startGate->value();
    label->setText(gate<0?tr("Sugerowana belka: —"):tr("Sugerowana belka: %1 (%2%3)").arg(gate).arg(delta>0?"+":"").arg(delta));
}

void CompetitionConfigWindow::persistCanonicalRecords(const Hill &hill)
{
    QStringList issues;
    for(auto kind:{DataPack::Jumpers,DataPack::Hills}) {
        auto *combo=kind==DataPack::Jumpers?athletePack:hillPack;
        const auto *pack=snapshot.find(kind,combo->currentData().toString());if(!pack)continue;
        const SimulationV2::ProfilePackRepository repository(kind==DataPack::Jumpers?SimulationV2::ProfilePackKind::Athletes:SimulationV2::ProfilePackKind::Hills,kind==DataPack::Jumpers?catalogPaths.athletes:catalogPaths.hills);
        QJsonObject current;QString error;
        const QString file=repository.filePath(QJsonObject{{"id",pack->data.id}});
        if(!repository.read(file,current,error)){issues.append(error);continue;}
        auto profiles=current["profiles"].toArray();bool changed=false;
        for(int i=0;i<profiles.size();++i) {
            auto profile=profiles[i].toObject();double record=0;const auto id=profile["id"].toString();
            if(kind==DataPack::Hills && id==hill.getIDStr())record=hill.getRecord();
            else if(kind==DataPack::Jumpers)for(auto *athlete:sourceJumpers)if(athlete->getIDStr()==id){record=athlete->getPersonalBest();break;}
            const QString key=kind==DataPack::Hills?"record":"personalBest";
            if(record>profile[key].toDouble()){profile[key]=record;profiles[i]=profile;changed=true;}
        }
        if(changed){current["profiles"]=profiles;if(!repository.save(current,error))issues.append(error);}
    }
    if(!issues.isEmpty())QMessageBox::warning(this,tr("Nie zapisano rekordów"),issues.join('\n'),QMessageBox::Ok);
}

int CompetitionConfigWindow::getJumpersCountInTeam() const
{
    return competitionRulesEditor->getJumpersCountInTeam();
}

int CompetitionConfigWindow::getStartingGateFromInput() const
{
    return ui->spinBox_startGate->value();
}

int CompetitionConfigWindow::getBaseDSQProbability() const
{
    return ui->spinBox_dsqProbability->value();
}

WindsGeneratorSettingsEditorWidget *CompetitionConfigWindow::getWindGeneratorSettingsWidget()
{
    return windsGeneratorSettingsEditor;
}

InrunSnowGeneratorSettingsEditorWidget *CompetitionConfigWindow::getInrunSnowGeneratorSettingsWidget()
{
    return inrunSnowGeneratorSettingsEditor;
}

void CompetitionConfigWindow::setClassificationsComboBoxIndex(int index)
{
    ui->comboBox_classification->setCurrentIndex(index);
    emit ui->comboBox_classification->activated(index);
}

void CompetitionConfigWindow::setupHillToolBoxItem()
{
    ui->comboBox_existingHill->clear();
    // A season event always uses its calendar hill and the hill page is removed below, so the
    // list of all hills and the hill editor are not built for it.
    if(type==SeasonCompetition)return;
    if(!usesCanonicalCatalog())for(const auto & hill : GlobalDatabase::get()->getEditableGlobalHills())
    {
        ui->comboBox_existingHill->addItem(QIcon(QPixmap(CountryFlagsManager::getFlagPixmap(hill.getCountryCode().toLower()))) ,hill.getName() + " HS" + QString::number(hill.getHSPoint()));
    }

    hillEditor = new HillEditorWidget(this);
    hillEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Maximum);
    hillEditor->removeSubmitButton();
    ui->verticalLayout_hillEditorWidget->addWidget(hillEditor);

    connect(ui->comboBox_existingHill, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](){
        int selected = ui->comboBox_existingHill->currentIndex();
        if(usesCanonicalCatalog()){if(!filling)selectCanonicalHill(selected);return;}
        if(selected<0 && ui->comboBox_existingHill->count()>0){ui->comboBox_existingHill->setCurrentIndex(0);return;}
        if(selected >= 0 && selected<GlobalDatabase::get()->getEditableGlobalHills().size()){
            hillEditor->setHill(&GlobalDatabase::get()->getEditableGlobalHills()[selected]);
            hillEditor->fillHillInputs();
            emit hillEditor->KPointInputChanged(hillEditor->getHill()->getKPoint());
        }
        else hillEditor->resetHillInputs();
    });
}

void CompetitionConfigWindow::setupCompetitionRulesToolBoxItem()
{
    existingCompetitionRulesComboBox = new QComboBox();
    existingCompetitionRulesComboBox->setObjectName("comboBox_existingCompetitionRules");
    QStringList rulesStringList;
    if(!usesCanonicalCatalog())for(const auto & rule : GlobalDatabase::get()->getEditableCompetitionRules())
    {
        rulesStringList.push_back(rule.getName());
    }
    QStringListModel * existingCompetitionRulesModel = new QStringListModel(rulesStringList, this);
    existingCompetitionRulesComboBox->setModel(existingCompetitionRulesModel);

    competitionRulesParentWidget = new QWidget(this);
    competitionRulesToolBoxItemLayout = new QVBoxLayout(competitionRulesParentWidget);
    competitionRulesToolBoxItemLayout->setAlignment(Qt::AlignTop);
    existingRulesLabelAndComboBoxLayout = new QVBoxLayout();
    competitionRulesToolBoxItemLayout->addLayout(existingRulesLabelAndComboBoxLayout);
    //competitionRulesToolBoxItemLayout->addSpacerItem(new QSpacerItem(35, 35, QSizePolicy::Maximum, QSizePolicy::Maximum));
    competitionRulesToolBoxItemLayout->addWidget(competitionRulesEditor);
    //competitionRulesToolBoxItemLayout->addSpacerItem(new QSpacerItem(35, 35, QSizePolicy::Expanding, QSizePolicy::Expanding));

    existingCompetitionRulesLabel = new QLabel(tr("Istniejące zasady konkursu"), competitionRulesParentWidget);
    existingCompetitionRulesLabel->setStyleSheet("color: rgb(20, 20, 20);");
    QFont font;
    font.setPointSize(12);
    font.setBold(true);
    font.setFamily("Quicksand [PfEd]");
    existingCompetitionRulesLabel->setFont(font);
    existingRulesLabelAndComboBoxLayout->addWidget(existingCompetitionRulesLabel);
    existingRulesLabelAndComboBoxLayout->addWidget(existingCompetitionRulesComboBox);

    ui->toolBox->addItem(competitionRulesParentWidget, tr("Zasady konkursu"));

    connect(existingCompetitionRulesComboBox, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](){
        int selected = existingCompetitionRulesComboBox->currentIndex();
        if(usesCanonicalCatalog()){if(!filling)selectCanonicalRules(selected);return;}
        if(selected<0 && existingCompetitionRulesComboBox->count()>0){existingCompetitionRulesComboBox->setCurrentIndex(0);return;}
        if(selected >= 0 && selected<GlobalDatabase::get()->getEditableCompetitionRules().size()){
            CompetitionRules * rules = &GlobalDatabase::get()->getEditableCompetitionRules()[selected];
            competitionRulesEditor->setCompetitionRules(rules);
            competitionRulesEditor->fillCompetitionRulesInputs();
            emit competitionRulesEditor->competitionTypeChanged();
            emit competitionRulesEditor->jumpersCountInTeamChanged();
            emit competitionRulesEditor->KORoundChanged();
        }
        else competitionRulesEditor->resetInputs();
    });
}

QVector<KOGroup> CompetitionConfigWindow::getSeasonCompetitionGroups() const
{
    return seasonCompetitionGroups;
}

QVector<KOGroup> &CompetitionConfigWindow::getSeasonCompetitionGroupsReference()
{
    return seasonCompetitionGroups;
}

void CompetitionConfigWindow::setSeasonCompetitionGroups(const QVector<KOGroup> &newSeasonCompetitionGroups)
{
    seasonCompetitionGroups = newSeasonCompetitionGroups;
}

QVector<KOGroup> CompetitionConfigWindow::getCompetitionGroups() const
{
    return competitionGroups;
}

void CompetitionConfigWindow::setCompetitionGroups(const QVector<KOGroup> &newCompetitionGroups)
{
    competitionGroups = newCompetitionGroups;
}

QVector<Jumper *> CompetitionConfigWindow::getSeasonCompetitionJumpers() const
{
    return seasonCompetitionJumpers;
}

void CompetitionConfigWindow::setSeasonCompetitionJumpers(const QVector<Jumper *> &newSeasonCompetitionJumpers)
{
    seasonCompetitionJumpers = newSeasonCompetitionJumpers;
}

QVector<KOGroup> &CompetitionConfigWindow::getCompetitionGroupsReference()
{
    return competitionGroups;
}

SimulationSave *CompetitionConfigWindow::getSimulationSave() const
{
    return simulationSave;
}

void CompetitionConfigWindow::setSimulationSave(SimulationSave *newSimulationSave)
{
    simulationSave = newSimulationSave;
}

CompetitionInfo *CompetitionConfigWindow::getSeasonCompetition() const
{
    return seasonCompetition;
}

void CompetitionConfigWindow::setSeasonCompetition(CompetitionInfo *newSeasonCompetition)
{
    seasonCompetition = newSeasonCompetition;
}

TeamsSquadsTreeModel *CompetitionConfigWindow::getTeamsSquadsModel() const
{
    return teamsSquadsModel;
}

void CompetitionConfigWindow::setTeamsSquadsModel(TeamsSquadsTreeModel *newTeamsSquadsModel)
{
    teamsSquadsModel = newTeamsSquadsModel;
}

void CompetitionConfigWindow::setCompetitionJumpers(const QVector<Jumper *> &newCompetitionJumpers)
{
    competitionJumpers = newCompetitionJumpers;
}

QVector<Team> CompetitionConfigWindow::getCompetitionTeams() const
{
    return competitionTeams;
}

QVector<Team> &CompetitionConfigWindow::getCompetitionTeamsReference()
{
    return competitionTeams;
}

void CompetitionConfigWindow::setCompetitionTeams(const QVector<Team> &newCompetitionTeams)
{
    competitionTeams = newCompetitionTeams;
}

QVector<Jumper *> CompetitionConfigWindow::getCompetitionJumpers() const
{
    return competitionJumpers;
}

QVector<Jumper *> &CompetitionConfigWindow::getCompetitionJumpersReference()
{
    return competitionJumpers;
}

HillEditorWidget *CompetitionConfigWindow::getHillEditor() const
{
    return hillEditor;
}

void CompetitionConfigWindow::setHillEditor(HillEditorWidget *newHillEditor)
{
    hillEditor = newHillEditor;
}

CompetitionRulesEditorWidget *CompetitionConfigWindow::getCompetitionRulesEditor() const
{
    return competitionRulesEditor;
}

void CompetitionConfigWindow::setCompetitionRulesEditor(CompetitionRulesEditorWidget *newCompetitionRulesEditor)
{
    competitionRulesEditor = newCompetitionRulesEditor;
}

WindsGeneratorSettingsEditorWidget *CompetitionConfigWindow::getWindGeneratorSettingsEditor()
{
    return windsGeneratorSettingsEditor;
}

void CompetitionConfigWindow::setWindGeneratorSettingsEditor(WindsGeneratorSettingsEditorWidget *newWindsGeneratorSettingsEditor)
{
    windsGeneratorSettingsEditor = newWindsGeneratorSettingsEditor;
}

short CompetitionConfigWindow::getType() const
{
    return type;
}

void CompetitionConfigWindow::setType(short newType)
{
    type = newType;
}

bool CompetitionConfigWindow::validateSimulationInputs()
{
    if(squadsLocked && squadMembershipSnapshot()!=lockedSquadSnapshot){QMessageBox::warning(this,tr("Składy są już ustalone"),tr("Zawodnicy i kolejność muszą pozostać takie jak w rozegranych kwalifikacjach lub próbnej."));return false;}
    if(usesCanonicalCatalog() && (!ready || !hillDraft->valid() || existingCompetitionRulesComboBox->currentIndex()<0)) {
        QMessageBox::warning(this,tr("Niepełna konfiguracja"),tr("Poczekaj na paczki i wybierz skocznię oraz zasady konkursu."),QMessageBox::Ok);return false;
    }
    CompetitionRules rules = getType() == SeasonCompetition
        ? *seasonCompetition->getRulesPointer()
        : competitionRulesEditor->getCompetitionRulesFromWidgetInputs();

    if(rules.getRoundsReference().isEmpty())
    {
        QMessageBox::warning(this, tr("Brak serii"),
                             tr("Konkurs musi zawierać co najmniej jedną serię."), QMessageBox::Ok);
        return false;
    }

    if(getType() == SingleCompetition)
    {
        const Hill hill = configuredHill();
        if(hill.getKPoint() <= 0 || hill.getHSPoint() <= 0 || hill.getHSPoint() < hill.getKPoint())
        {
            QMessageBox::warning(this, tr("Nieprawidłowa skocznia"),
                                 tr("Wybierz lub skonfiguruj skocznię z dodatnim punktem K oraz punktem HS nie mniejszym od K."), QMessageBox::Ok);
            return false;
        }
    }

    if(rules.getCompetitionType() == CompetitionRules::Individual)
    {
        const QVector<Jumper *> &jumpers = getType() == SeasonCompetition
            ? seasonCompetitionJumpers
            : competitionJumpers;
        bool validStartList = !jumpers.isEmpty();
        for(Jumper *jumper : jumpers)
            validStartList = validStartList && jumper != nullptr;
        if(!validStartList)
        {
            QMessageBox::warning(this, tr("Pusta lista startowa"),
                                 tr("Dodaj co najmniej jednego prawidłowego zawodnika przed rozpoczęciem konkursu."), QMessageBox::Ok);
            return false;
        }

        const RoundInfo &firstRound = rules.getRoundsReference().first();
        const bool groupsWillBeGeneratedAfterQualifications =
            getType() == SingleCompetition
            && checkBox_singleCompetitionQualifications != nullptr
            && checkBox_singleCompetitionQualifications->isChecked();
        if(firstRound.getKO() && !groupsWillBeGeneratedAfterQualifications)
        {
            QVector<KOGroup> &groups = getType() == SeasonCompetition
                ? seasonCompetitionGroups
                : competitionGroups;
            const QVector<Jumper *> groupedJumpers = KOGroup::getJumpersFromGroups(&groups);
            bool completeGroups = !groups.isEmpty() && groupedJumpers.count() == jumpers.count();
            for(Jumper *jumper : jumpers)
                completeGroups = completeGroups && groupedJumpers.count(jumper) == 1;
            if(!completeGroups)
            {
                QMessageBox::warning(this, tr("Niekompletne grupy KO"),
                                     tr("Wybierz sposób tworzenia grup i upewnij się, że każdy zawodnik znajduje się w grupie KO."), QMessageBox::Ok);
                return false;
            }
        }
    }
    else
    {
        if(competitionTeams.isEmpty())
        {
            QMessageBox::warning(this, tr("Brak drużyn"),
                                 tr("Dodaj co najmniej jedną drużynę przed rozpoczęciem konkursu."), QMessageBox::Ok);
            return false;
        }

        const int requiredJumpers = rules.getJumpersInTeamCount();
        if(requiredJumpers <= 0)
        {
            QMessageBox::warning(this, tr("Nieprawidłowy skład drużyny"),
                                 tr("Liczba zawodników w drużynie musi być większa od zera."), QMessageBox::Ok);
            return false;
        }
        for(Team &team : competitionTeams)
        {
            if(!team.hasValidLineup(requiredJumpers))
            {
                QMessageBox::warning(this, tr("Niekompletna drużyna"),
                                     tr("Każda drużyna musi mieć co najmniej %1 zawodników z imieniem lub nazwiskiem w składzie.").arg(requiredJumpers), QMessageBox::Ok);
                return false;
            }
        }
    }

    const Hill selectedHill=configuredHill();
    const bool newHill=bool(selectedHill.getSimulationProfile());
    if(newHill && (ui->spinBox_startGate->value()<0 || ui->spinBox_startGate->value()>200)) {
        QMessageBox::warning(this,tr("Nieprawidłowa belka"),tr("Wybierz belkę w zakresie od 0 do 200."),QMessageBox::Ok);
        return false;
    }
    QVector<Jumper *> selectedAthletes;
    if(rules.getCompetitionType()==CompetitionRules::Individual)
        selectedAthletes=getType()==SeasonCompetition?seasonCompetitionJumpers:competitionJumpers;
    else for(const auto &team:competitionTeams)for(auto *athlete:team.getJumpers())selectedAthletes.append(athlete);
    for(auto *athlete:selectedAthletes)if(athlete && bool(athlete->getSimulationProfile())!=newHill) {
        QMessageBox::warning(this,tr("Niezgodne profile"),
            tr("Zawodnicy i skocznia muszą korzystać z tej samej wersji modelu. Wybierz zgodne paczki; nie można mieszać dawnych umiejętności z nowymi profilami."),QMessageBox::Ok);
        return false;
    }

    return true;
}

namespace {
QString singleResultsName(CompetitionInfo &info)
{
    const QDate date = QDate::currentDate();
    const QTime time = QTime::currentTime();
    return QString("%1-%2-%3 %4 (%5-%6)").arg(QString::number(date.day())).arg(QString::number(date.month())).arg(QString::number(date.year())).arg(info.getHill()->getName() + " HS" + QString::number(info.getHill()->getHSPoint())).arg(QString::number(time.hour())).arg(QString::number(time.minute()));
}
QString savedCompetitionFile() {return UserDataPaths::path("PausedCompetition.json");}
}

void CompetitionConfigWindow::readSavedCompetition()
{
    savedName.clear();savedAfter=0;
    QFile file(savedCompetitionFile());
    if(file.open(QIODevice::ReadOnly) && file.size()<64*1024*1024) {
        const auto state=QJsonDocument::fromJson(file.readAll()).object();
        if(PausedCompetition::rounds(state)>0){savedName=state["name"].toString();savedAfter=PausedCompetition::rounds(state);}
    }
}

void CompetitionConfigWindow::keepCompetition(QJsonObject state,const Hill &hill,const QVector<Jumper *> &athletes)
{
    QJsonArray list;for(const auto *jumper:athletes)if(jumper)list.append(Jumper::getJsonObject(*jumper));
    state["athletes"]=list;state["hill"]=Hill::getJsonObject(hill);state["name"]=hill.getName()+" HS"+QString::number(hill.getHSPoint());
    const auto data=QJsonDocument(state).toJson(QJsonDocument::Compact);
    QDir().mkpath(QFileInfo(savedCompetitionFile()).absolutePath());QSaveFile file(savedCompetitionFile());
    if(!file.open(QIODevice::WriteOnly) || file.write(data)!=data.size() || !file.commit())
        QMessageBox::critical(this,tr("Nie zapisano konkursu"),tr("Nie udało się zapisać pliku %1\n%2").arg(file.fileName(),file.errorString()));
    readSavedCompetition();
}

void CompetitionConfigWindow::deleteSavedCompetition()
{
    QFile::remove(savedCompetitionFile());readSavedCompetition();
}

void CompetitionConfigWindow::resumeSavedCompetition()
{
    QFile file(savedCompetitionFile());if(!file.open(QIODevice::ReadOnly)){readSavedCompetition();return;}
    const auto state=QJsonDocument::fromJson(file.readAll()).object();file.close();
    // The competition brings its own athletes and hill: the lists of this window may be different by now.
    std::vector<std::unique_ptr<Jumper>> athletes;QVector<Jumper *> field;
    for(const auto &value:state["athletes"].toArray()){athletes.push_back(std::make_unique<Jumper>(Jumper::getFromJson(value.toObject())));field.append(athletes.back().get());}
    Hill hill=Hill::getFromJson(state["hill"].toObject());
    IdentifiableObjectsStorage storage;storage.add(field);storage.add(&hill);
    CompetitionInfo info;info.setHill(&hill);info.setSerieType(CompetitionInfo::Competition);
    QString error;const auto manager=PausedCompetition::restore(state,info,storage,error);
    if(!manager){QMessageBox::warning(this,tr("Nie można wznowić konkursu"),error);return;}
    {
        CompetitionManagerWindow window(manager.get(),this,true);window.resume(state);
        const bool finished=window.exec()==QDialog::Accepted;
        if(!window.stateAside().isEmpty()){keepCompetition(window.stateAside(),hill,field);return;}
        if(!finished)return;
    }
    info.saveToCsvFile("results/single-competitions/csv/",singleResultsName(info)+".csv");
    if(GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords()) {
        for(auto *jumper:field) {
            for(auto *own:sourceJumpers)if(own->getID()==jumper->getID())own->setPersonalBest(qMax(own->getPersonalBest(),jumper->getPersonalBest()));
            if(usesCanonicalCatalog())continue;
            auto *global=MyFunctions::getVectorItemByID(GlobalDatabase::get()->getEditableGlobalJumpers(),jumper->getID());
            if(global && jumper->getPersonalBest()>global->getPersonalBest())global->setPersonalBest(jumper->getPersonalBest());
        }
        if(usesCanonicalCatalog())persistCanonicalRecords(hill);
        else if(auto *global=MyFunctions::getVectorItemByID(GlobalDatabase::get()->getEditableGlobalHills(),hill.getID());global && hill.getRecord()>global->getRecord())global->setRecord(hill.getRecord());
    }
    deleteSavedCompetition();
}

void CompetitionConfigWindow::on_pushButton_submit_clicked()
{
    if(!validateSimulationInputs())
        return;

    if(getType()==SingleCompetition){
        auto *daily=findChild<QCheckBox *>("checkBox_dailyForm");
        setProperty("dayFormSeed",daily && daily->isChecked()?(property("dayFormSeed").isValid()?property("dayFormSeed"):QVariant::fromValue<qulonglong>(QRandomGenerator::system()->generate64())):QVariant());
    }
    emit submitted();
    if(getType() == SeasonCompetition)
        accept();
    switch(getType())
    {
    case SingleCompetition:{
        const auto beforeTeams=competitionTeams;
        QHash<Jumper *,double> beforePersonalBests;for(auto *jumper:competitionJumpers)if(jumper)beforePersonalBests.insert(jumper,jumper->getPersonalBest());
        const auto restorePreparation=[&]{
            setProperty("dayFormSeed",QVariant());
            if(weatherSetup)weatherSetup->reroll();
            competitionTeams=beforeTeams;for(auto it=beforePersonalBests.cbegin();it!=beforePersonalBests.cend();++it)it.key()->setPersonalBest(it.value());};
        double simulationSeconds=0;
        const auto qualitySeed=QRandomGenerator::global()->generate64();
        CompetitionInfo qualsInfo;
        Hill qualificationsHill = configuredHill();
        qualsInfo.setHill(&qualificationsHill);
        qualsInfo.setRules(competitionRulesEditor->getCompetitionRulesFromWidgetInputs());
        qualsInfo.setSerieType(CompetitionInfo::Qualifications);
        qualsInfo.setExceptionalRoundsCount(1);
        qualsInfo.setJumpsImportance(ui->doubleSpinBox_jumpsImportance->value() / 1.373015873015873);
        int type = competitionRulesEditor->getCompetitionTypeFromInput();

        for(auto & team : competitionTeams)
            Team::cutTeamJumpers(&team, competitionRulesEditor->getJumpersCountInTeam());

        AbstractCompetitionManager * competitionManager = nullptr;
        if(type == CompetitionRules::Individual)
            competitionManager = new IndividualCompetitionManager();
        else if(type == CompetitionRules::Team)
            competitionManager = new TeamCompetitionManager();

        const std::unique_ptr<AbstractCompetitionManager> competitionManagerOwner(competitionManager);
        AbstractCompetitionManager * qualificationsManager = nullptr;
        std::unique_ptr<AbstractCompetitionManager> qualificationsManagerOwner;
        if(checkBox_singleCompetitionQualifications->isChecked() == true){
            if(type == CompetitionRules::Individual)
                qualificationsManager = new IndividualCompetitionManager();
            else if(type == CompetitionRules::Team)
                qualificationsManager = new TeamCompetitionManager();

            qualificationsManagerOwner.reset(qualificationsManager);
            qualificationsManager->getRoundsStartingGatesReference().push_back(ui->spinBox_startGate->value());

            if(type == CompetitionRules::Individual){
                static_cast<IndividualCompetitionManager *>(qualificationsManager)->getRoundsJumpersReference().push_back(competitionJumpers);
                qualsInfo.getRoundsKOGroupsReference().push_back(QVector<KOGroup>());
                static_cast<IndividualCompetitionManager *>(qualificationsManager)->getRoundsKOGroupsReference().push_back(&qualsInfo.getRoundsKOGroupsReference().last());
                //if(competitionRulesEditor->getRoundsFromInput().at(0).getKO() == true)
                  //  static_cast<IndividualCompetitionManager *>(qualificationsManager)->getRoundsKOGroupsReference().push_back(competitionGroups);
            }
            else if(type == CompetitionRules::Team){
                qualsInfo.setTeams(competitionTeams);
                qualsInfo.getTeamsReference().detach();
                QVector<Team *> teams;
                for(auto & t : qualsInfo.getTeamsReference())
                    teams.push_back(&t);
                static_cast<TeamCompetitionManager *>(qualificationsManager)->getRoundsTeamsReference().push_back(teams);
            }

            qualificationsManager->setCompetitionInfo(&qualsInfo);
            qualificationsManager->getCompetitionInfo()->setSerieType(CompetitionInfo::Qualifications);
            qualificationsManager->setCompetitionRules(qualsInfo.getRulesPointer());
            qualificationsManager->setQualificationFixedLimit(!qualsInfo.getRulesPointer()->getRoundsReference().isEmpty() && qualsInfo.getRulesPointer()->getRoundsReference().first().getKO());
            qualificationsManager->setResults(&qualsInfo.getResultsReference());
            qualificationsManager->setActualGate(ui->spinBox_startGate->value());
            qualificationsManager->getRoundsStartingGatesReference().push_back(qualificationsManager->getActualGate());
            qualificationsManager->setActualRound(1);
            if(type == CompetitionRules::Team)
                static_cast<TeamCompetitionManager *>(qualificationsManager)->setActualGroup(1);

            if(type == CompetitionRules::Team)
                dynamic_cast<TeamCompetitionManager *>(qualificationsManager)->setupStartListStatusesForActualRound(true);
            else
                qualificationsManager->setupStartListStatusesForActualRound();
            qualificationsManager->setActualStartListIndex(0);
            qualificationsManager->setBaseDSQProbability(ui->spinBox_dsqProbability->value());
            qualificationsManager->setWindGenerationSettings(windsGeneratorSettingsEditor->getWindsGenerationSettingsFromInputs());
            QVector<RoundInfo> qualsRounds = {
                RoundInfo(0, false),
                RoundInfo(qualificationsManager->getCompetitionRules()->getRounds().at(0).getCount(), qualificationsManager->getCompetitionRules()->getRounds().at(0).getSortStartList())
            };
            qualsRounds.first().reverseBibs=qualsInfo.getRulesPointer()->getRoundsReference().first().reverseBibs;
            qualsRounds.last().setKO(false);
            qualificationsManager->getCompetitionRules()->setRounds(qualsRounds);

            CompetitionManagerWindow qualsWindow(qualificationsManager, this, true);
            qualsWindow.setInrunSnowGenerator(InrunSnowGenerator(inrunSnowGeneratorSettingsEditor->getBase(), inrunSnowGeneratorSettingsEditor->getDeviation()));
            if(weatherSetup)qualsWindow.bindWeatherSetup(weatherSetup,qualitySeed,simulationSeconds);
            connect(qualsWindow.getManager(), &AbstractCompetitionManager::competitionEnd, &qualsWindow, [&qualsWindow](){
                qualsWindow.showMessageBoxForQualificationsEnd();
            });
            if(qualsWindow.exec() != QDialog::Accepted){restorePreparation();return;}
            simulationSeconds=qualsWindow.getSimulationSeconds();
        }

        CompetitionInfo info;
        Hill competitionHill = configuredHill();
        competitionHill.setRecord(std::max(competitionHill.getRecord(),qualificationsHill.getRecord()));
        info.setHill(&competitionHill);
        info.setRules(competitionRulesEditor->getCompetitionRulesFromWidgetInputs());
        info.setSerieType(CompetitionInfo::Competition);
        info.setJumpsImportance(ui->doubleSpinBox_jumpsImportance->value());

        //competitionManager->setStartingJumpers(startListDisplayWidget->getIndividualCompetitionJumpers());
        //Wypełnić

        competitionManager->setCompetitionInfo(&info);
        competitionManager->setCompetitionRules(info.getRulesPointer());
        competitionManager->setResults(&info.getResultsReference());
        competitionManager->setActualGate(ui->spinBox_startGate->value());
        competitionManager->setActualRound(1);
        if(type == CompetitionRules::Team)
            static_cast<TeamCompetitionManager *>(competitionManager)->setActualGroup(1);
        competitionManager->setBaseDSQProbability(ui->spinBox_dsqProbability->value());
        competitionManager->setWindGenerationSettings(windsGeneratorSettingsEditor->getWindsGenerationSettingsFromInputs());

        if(qualsInfo.getResultsReference().getResultsReference().count() > 0 && qualsInfo.getCancelled() == false){
            if(type == CompetitionRules::Individual){
                if (competitionRulesEditor->getRoundsFromInput().at(0).getKO() == true) {
                    RoundInfo rinf = competitionRulesEditor->getRoundsFromInput().at(0);

                    bool sortStartList = qualificationsManager->getCompetitionRules()
                                             ->getRoundsReference()[1]
                                             .getSortStartList();
                    qualificationsManager->getCompetitionRules()->getRoundsReference()[1].setSortStartList(true);
                    qualificationsManager->getCompetitionRules()->getRoundsReference()[0].setSortStartList(true);
                    QVector<Jumper *> jumpers = static_cast<IndividualCompetitionManager *>(qualificationsManager)->getFilteredJumpersForNextRound();
                    qualificationsManager->getCompetitionRules()->getRoundsReference()[1].setSortStartList(sortStartList);
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().push_back(jumpers);

                    info.getRoundsKOGroupsReference().push_back(KOGroup::constructKOGroups(&rinf, &static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().last(), rinf.getKoGroupsSelectionType(), competitionManager->getCompetitionInfo(), [this](Jumper *j){return currentPotential(j);}));
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().last() = KOGroup::getJumpersFromGroups(&info.getRoundsKOGroupsReference().last());
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsKOGroupsReference().push_back(&info.getRoundsKOGroupsReference().last());
                }
                else
                {
                    auto firstRoundJumpers = static_cast<IndividualCompetitionManager *>(qualificationsManager)->getFilteredJumpersForNextRound();
                    if(checkBox_singleCompetitionSortByQualifications && checkBox_singleCompetitionSortByQualifications->isChecked())
                        IndividualCompetitionManager::setStartListOrderByCompetitionResults(firstRoundJumpers, &qualsInfo);
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().push_back(firstRoundJumpers);
                    info.getRoundsKOGroupsReference().push_back(QVector<KOGroup>());
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsKOGroupsReference().push_back(&info.getRoundsKOGroupsReference().last());
                }



                /*static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().push_back(static_cast<IndividualCompetitionManager *>(qualificationsManager)->getFilteredJumpersForNextRound());
                info.getRoundsKOGroupsReference().push_back(QVector<KOGroup>());
                static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsKOGroupsReference().push_back(&info.getRoundsKOGroupsReference().last());*/
            }
            else if(type == CompetitionRules::Team){
                info.setTeams(competitionTeams);
                static_cast<TeamCompetitionManager *>(qualificationsManager)->updateTeamsVectorByQualifications(info.getTeamsReference());

                static_cast<TeamCompetitionManager *>(competitionManager)->getRoundsTeamsReference().push_back(MyFunctions::convertToVectorOfPointers(&info.getTeamsReference()));
            }
            competitionManager->setActualGate(qualificationsManager->getActualGate());
            competitionManager->setWindGenerationSettings(qualificationsManager->getWindGenerationSettingsReference());
        }
        else{
            if(type == CompetitionRules::Individual){
                if(competitionRulesEditor-> getRoundsFromInput().at(0).getKO() == true){
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().push_back(KOGroup::getJumpersFromGroups(&competitionGroups));
                    info.getRoundsKOGroupsReference().push_back(competitionGroups);
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsKOGroupsReference().push_back(&info.getRoundsKOGroupsReference().last());
                }
                else
                {
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().push_back(competitionJumpers);
                    info.getRoundsKOGroupsReference().push_back(QVector<KOGroup>());
                    static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsKOGroupsReference().push_back(&info.getRoundsKOGroupsReference().last());
                }
            }
            else if(type == CompetitionRules::Team){
                info.setTeams(competitionTeams);
                info.getTeamsReference().detach();
                QVector<Team *> teams;
                for(auto & t : info.getTeamsReference())
                    teams.push_back(&t);
                static_cast<TeamCompetitionManager *>(competitionManager)->getRoundsTeamsReference().push_back(teams);
            }
        }
        if(type == CompetitionRules::Team)
            dynamic_cast<TeamCompetitionManager *>(competitionManager)->setupStartListStatusesForActualRound(true);
        else
            competitionManager->setupStartListStatusesForActualRound();
        competitionManager->setActualStartListIndex(0);
        competitionManager->getRoundsStartingGatesReference().push_back(competitionManager->getActualGate());

        {
            CompetitionManagerWindow window(competitionManager, this, true);
            window.setInrunSnowGenerator(InrunSnowGenerator(inrunSnowGeneratorSettingsEditor->getBase(), inrunSnowGeneratorSettingsEditor->getDeviation()));
            if(weatherSetup)window.bindWeatherSetup(weatherSetup,qualitySeed,simulationSeconds);
            window.allowPuttingAside();window.setProperty("replacesSaved",savedName);
            const bool finished=window.exec() == QDialog::Accepted;
            if(!window.stateAside().isEmpty()) {
                if(qualificationsManager)qualsInfo.saveToCsvFile("results/single-competitions/csv/",singleResultsName(qualsInfo)+" (Q).csv");
                QVector<Jumper *> field=competitionJumpers;
                for(const auto &team:beforeTeams)for(auto *jumper:team.getJumpers())if(jumper && !field.contains(jumper))field.append(jumper);
                const auto state=window.stateAside();restorePreparation();keepCompetition(state,competitionHill,field);return;
            }
            if(!finished){restorePreparation();return;}
            this->setModal(true);
        }
        competitionTeams = Team::constructTeamsVectorByJumpersList(competitionJumpers, competitionRulesEditor->getJumpersCountInTeam());

        setProperty("dayFormSeed",QVariant());
        if(weatherSetup)weatherSetup->reroll();
        const QString name = singleResultsName(info);
        info.saveToCsvFile("results/single-competitions/csv/", name + ".csv");
        if(qualificationsManager != nullptr){
            qualsInfo.saveToCsvFile("results/single-competitions/csv/", name + " (Q)"+".csv");
        }

        Hill * hill = nullptr;
        if(!usesCanonicalCatalog() && ui->comboBox_existingHill->currentIndex() >= 0 && ui->comboBox_existingHill->currentIndex()<GlobalDatabase::get()->getEditableGlobalHills().size())
            hill = &GlobalDatabase::get()->getEditableGlobalHills()[ui->comboBox_existingHill->currentIndex()];
        if(hill != nullptr && GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords() == true){
            if(qualsInfo.getHill()->getRecord() > hill->getRecord())
            hill->setRecord(qualsInfo.getHill()->getRecord());
            if(info.getHill()->getRecord() > hill->getRecord())
                hill->setRecord(info.getHill()->getRecord());
        }
        if(usesCanonicalCatalog() && GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords()) {
            competitionHill.setRecord(std::max(competitionHill.getRecord(),qualificationsHill.getRecord()));
            persistCanonicalRecords(competitionHill);
        }
        if(!usesCanonicalCatalog() && GlobalSimulationSettings::get()->getUpdateGlobalDatabaseRecords() == true)
        {
            for(auto & jumper : competitionJumpers)
            {
                Jumper * globalJumper = MyFunctions::getVectorItemByID(GlobalDatabase::get()->getEditableGlobalJumpers(), jumper->getID());
                if(globalJumper && jumper->getPersonalBest() > globalJumper->getPersonalBest())
                    globalJumper->setPersonalBest(jumper->getPersonalBest());
            }
        }

    }
        break;
    }

}

void CompetitionConfigWindow::updateResponsiveLayout(int windowWidth)
{
    const bool useCompactLayout = windowWidth < 1100;
    if(useCompactLayout == compactLayout)
        return;

    compactLayout = useCompactLayout;
    ui->splitter_configuration->setOrientation(compactLayout ? Qt::Vertical : Qt::Horizontal);
    if(compactLayout)
        ui->splitter_configuration->setSizes({190, qMax(180, height() / 2), 150});
    else
        ui->splitter_configuration->setSizes({260, qMax(440, windowWidth - 540), 280});
}

void CompetitionConfigWindow::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    updateResponsiveLayout(event->size().width());
}

void CompetitionConfigWindow::on_pushButton_loadJumpers_clicked()
{
    if(getType() == SingleCompetition){
        QUrl fileUrl = QFileDialog::getOpenFileUrl(this, tr("Wybierz plik z zawodnikami"), QUrl(), "JSON (*.json)");
        if(fileUrl.isEmpty())
            return;

        QFile file(fileUrl.toLocalFile());
        if(!(file.open(QIODevice::ReadOnly | QIODevice::Text)) || file.size()>20*1024*1024)
        {
            QMessageBox message(QMessageBox::Icon::Critical, tr("Nie można otworzyć pliku z zawodnikami"), tr("Nie udało się otworzyć wybranego pliku\nUpewnij się, że istnieje tam taki plik lub ma on odpowiednie uprawnienia"),  QMessageBox::StandardButton::Ok);
            message.setModal(true);
            message.exec();
            return;
        }
        const QByteArray contents = file.readAll();
        file.close();
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(contents, &parseError);
        if(parseError.error != QJsonParseError::NoError || !document.isObject() || (!document.object().value("jumpers").isArray() && !(usesCanonicalCatalog() && document.object().value("format")=="sj-sim-athlete-pack")))
        {
            QMessageBox::warning(this, tr("Nieprawidłowy plik zawodników"),
                                 tr("Wybrany plik nie zawiera prawidłowej listy zawodników JSON.\n%1")
                                     .arg(parseError.error == QJsonParseError::NoError ? QString() : parseError.errorString()),
                                 QMessageBox::Ok);
            return;
        }
        QVector<Jumper> jumpers = Jumper::getVectorFromJson(contents);
        if(usesCanonicalCatalog()) {
            DataPack pack;QString error;
            if(document.object().value("format")=="sj-sim-athlete-pack") {
                if(!DataPack::fromJson(document.object(),pack,error)){QMessageBox::warning(this,tr("Nieprawidłowa paczka"),error,QMessageBox::Ok);return;}
                jumpers=pack.jumpers;
            }
            DataPack old;old.name=tr("Import zawodników");
            for(const auto &athlete:jumpers)if(!athlete.getSimulationProfile())old.jumpers.append(athlete);
            if(!old.jumpers.isEmpty()) {
                SimulationV2::PackMigration converted;
                if(!SimulationV2::approximateLegacyPack(old,GlobalSimulationSettings::get()->getMaxSkills(),converted,error)){QMessageBox::warning(this,tr("Nie udało się przeliczyć zawodników"),error,QMessageBox::Ok);return;}
                QVector<Jumper> updated;int legacyIndex=0;
                for(const auto &athlete:jumpers)updated.append(athlete.getSimulationProfile()?athlete:converted.pack.jumpers[legacyIndex++]);
                jumpers=updated;importNotice=converted.warning;
            } else importNotice.clear();
        }
        if(jumpers.isEmpty() == false){
            competitionJumpers.clear();importedJumpers.clear();
            for(auto & j : jumpers) {
                if(usesCanonicalCatalog()) {
                    auto profile=*j.getSimulationProfile();profile.id=QUuid::createUuid().toString(QUuid::WithoutBraces);QString error;
                    if(!j.setSimulationProfile(profile,error))continue;
                    j.setSimulationPackContext({},QFileInfo(fileUrl.toLocalFile()).absolutePath());
                }
                importedStorage.push_back(std::make_unique<Jumper>(j));auto *athlete=importedStorage.back().get();
                competitionJumpers.append(athlete);importedJumpers.append(athlete);
            }
            jumpersListView->setSeasonJumpers(&competitionJumpers);
            delete jumpersListView->getListModel();
            jumpersListView->setupListModel();

            competitionTeams = Team::constructTeamsVectorByJumpersList(competitionJumpers, competitionRulesEditor->getJumpersCountInTeam());
            teamsTreeView->setModel(nullptr);
            delete teamsSquadsModel;
            teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams, competitionRulesEditor->getJumpersCountInTeam());
            teamsSquadsModel->setupTreeItems();
            teamsTreeView->setModel(teamsSquadsModel);
            teamsTreeView->getTreeView()->expandToDepth(0);
            if(usesCanonicalCatalog()){refreshCanonicalRoster();updateCanonicalReadiness();}
        }
        else
            QMessageBox::warning(this, tr("Pusta lista zawodników"),
                                 tr("Wybrany plik nie zawiera żadnych prawidłowych zawodników."), QMessageBox::Ok);
    }
}

void CompetitionConfigWindow::on_comboBox_competition_activated(int index)
{
    if(startListLocked())return;
    if(index > 0)
    {
        index--; //Nie liczymy pierwszego item'a - "Według konkursu"
        int type = seasonCompetition->getRulesPointer()->getCompetitionType();
        QVector<CompetitionInfo *> competitions = CompetitionInfo::getSpecificTypeMainCompetitions(simulationSave->getActualSeason()->getActualCalendar()->getCompetitionsReference(), type);
        CompetitionInfo * competition = SeasonCalendar::getMainCompetitionByIndex(competitions, index);
        if(type == CompetitionRules::Individual){
            IndividualCompetitionManager::setStartListOrderByCompetitionResults(seasonCompetitionJumpers, competition);
            if(seasonCompetition->getRulesPointer()->getRoundsReference().isEmpty() == false && seasonCompetition->getRulesPointer()->getRoundsReference()[0].getKO() == true)
                if(comboBox_groupsSelectionType->currentIndex() > 0){
                    seasonCompetitionGroups = KOGroup::constructKOGroups(&seasonCompetition->getRulesPointer()->getRoundsReference()[0], &seasonCompetitionJumpers, comboBox_groupsSelectionType->currentIndex() - 1, seasonCompetition, [this](Jumper *j){return currentPotential(j);});
                    KOGroupsList->setKOGroups(&seasonCompetitionGroups);
                    KOGroupsList->fillListLayout();
                }
            emit jumpersListView->getListModel()->dataChanged(jumpersListView->getListModel()->index(0, 0), jumpersListView->getListModel()->index(jumpersListView->getListModel()->rowCount() - 1));
        }
        else{
            TeamCompetitionManager::setStartListOrderByCompetitionResults(competitionTeams, competition);
            teamsTreeView->setModel(nullptr);
            delete teamsSquadsModel;
            teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams, seasonCompetition->getRulesPointer()->getJumpersInTeamCount());
            teamsSquadsModel->setupTreeItems();
            teamsTreeView->setModel(teamsSquadsModel);
            teamsTreeView->getTreeView()->expandToDepth(0);
        }
    }
}

void CompetitionConfigWindow::on_comboBox_classification_activated(int index)
{
    if(startListLocked())return;
    if(index > 0 && seasonCompetition && simulationSave && simulationSave->getActualSeason() && simulationSave->getActualSeason()->getActualCalendar())
    {
        index--; // First entry is the placeholder.
        int type = seasonCompetition->getRulesPointer()->getCompetitionType();
        const auto choices=Classification::getSpecificTypeClassifications(simulationSave->getActualSeason()->getActualCalendar()->getClassificationsReference(),type);
        if(index<0 || index>=choices.size() || !choices[index])return;
        if(choices[index]->getRankedResults().isEmpty()){
            return;
        }
        Classification *classification=choices[index];
        if(type == CompetitionRules::Individual)
        {
            IndividualCompetitionManager::setStartListOrderByClassification(seasonCompetitionJumpers, classification);
            if(seasonCompetition->getRulesPointer()->getRoundsReference().isEmpty() == false && seasonCompetition->getRulesPointer()->getRoundsReference()[0].getKO() == true)
                if(comboBox_groupsSelectionType->currentIndex() > 0){
                    seasonCompetitionGroups = KOGroup::constructKOGroups(&seasonCompetition->getRulesPointer()->getRoundsReference()[0], &seasonCompetitionJumpers, comboBox_groupsSelectionType->currentIndex() - 1, seasonCompetition, [this](Jumper *j){return currentPotential(j);});
                    KOGroupsList->setKOGroups(&seasonCompetitionGroups);
                    KOGroupsList->fillListLayout();
                }
            emit jumpersListView->getListModel()->dataChanged(jumpersListView->getListModel()->index(0, 0), jumpersListView->getListModel()->index(jumpersListView->getListModel()->rowCount() - 1));
        }
        else{
            TeamCompetitionManager::setStartListOrderByClassification(competitionTeams, classification);
            teamsTreeView->setModel(nullptr);
            delete teamsSquadsModel;
            teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams, seasonCompetition->getRulesPointer()->getJumpersInTeamCount());
            teamsSquadsModel->setupTreeItems();
            teamsTreeView->setModel(teamsSquadsModel);
            teamsTreeView->getTreeView()->expandToDepth(0);
        }
    }
}

void CompetitionConfigWindow::on_pushButton_sortStartListRandomly_clicked()
{
    if(startListLocked())return;
    int compType = 0;
    if(type == CompetitionConfigWindow::SeasonCompetition)
        compType = seasonCompetition->getRulesPointer()->getCompetitionType();
    else
        compType = competitionRulesEditor->getCompetitionRulesFromWidgetInputs().getCompetitionType();
    if(compType == CompetitionRules::Individual){
        if(type == CompetitionConfigWindow::SeasonCompetition)
            IndividualCompetitionManager::setStartListOrderRandomly(seasonCompetitionJumpers);
        else
            IndividualCompetitionManager::setStartListOrderRandomly(competitionJumpers);
    }
    else
    {
        TeamCompetitionManager::setStartListOrderRandomly(competitionTeams);
    }
    emit jumpersListView->getListModel()->dataChanged(jumpersListView->getListModel()->index(0, 0), jumpersListView->getListModel()->index(jumpersListView->getListModel()->rowCount() - 1));

    delete teamsSquadsModel;
    int count = 0;
    if(type == CompetitionConfigWindow::SeasonCompetition)
        count = seasonCompetition->getRulesPointer()->getJumpersInTeamCount();
    else count = competitionRulesEditor->getJumpersCountInTeam();
    teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams, count);
    teamsSquadsModel->setupTreeItems();
    teamsTreeView->setModel(teamsSquadsModel);
    teamsTreeView->getTreeView()->expandToDepth(0);
}

void CompetitionConfigWindow::on_pushButton_sortStartListByCountries_clicked()
{
    if(startListLocked())return;
    QVector<QString> countries;
    int compType = 0;
    if(type == CompetitionConfigWindow::SeasonCompetition)
        compType = seasonCompetition->getRulesPointer()->getCompetitionType();
    else
        compType = competitionRulesEditor->getCompetitionRulesFromWidgetInputs().getCompetitionType();
    if(compType == CompetitionRules::Individual)
    {
        if(type == CompetitionConfigWindow::SeasonCompetition){
            for(auto & jp : seasonCompetitionJumpers)
                if(countries.contains(jp->getCountryCode()) == false)
                    countries.push_back(jp->getCountryCode());

            IndividualCompetitionManager::setStartListOrderByCountries(countries, seasonCompetitionJumpers);
            if(seasonCompetition->getRulesPointer()->getRoundsReference().isEmpty() == false && seasonCompetition->getRulesPointer()->getRoundsReference()[0].getKO() == true){
                seasonCompetitionGroups = KOGroup::constructKOGroups(&seasonCompetition->getRulesPointer()->getRoundsReference()[0], &seasonCompetitionJumpers, comboBox_groupsSelectionType->currentIndex() - 1, seasonCompetition, [this](Jumper *j){return currentPotential(j);});
                KOGroupsList->setKOGroups(&seasonCompetitionGroups);
                KOGroupsList->fillListLayout();
            }
        }
        else
        {
            for(auto & jp : competitionJumpers)
                if(countries.contains(jp->getCountryCode()) == false)
                    countries.push_back(jp->getCountryCode());

            IndividualCompetitionManager::setStartListOrderByCountries(countries, competitionJumpers);
            if(competitionRulesEditor->getRoundsFromInput().count() > 0){
            RoundInfo ri = competitionRulesEditor->getRoundsFromInput().at(0);
            if(ri.getKO() == true){
                competitionGroups = KOGroup::constructKOGroups(&ri, &competitionJumpers, comboBox_groupsSelectionType->currentIndex() - 1, nullptr, [this](Jumper *j){return currentPotential(j);});
                KOGroupsList->setKOGroups(&competitionGroups);
                KOGroupsList->fillListLayout();
            }
            }
        }

    emit jumpersListView->getListModel()->dataChanged(jumpersListView->getListModel()->index(0, 0), jumpersListView->getListModel()->index(jumpersListView->getListModel()->rowCount() - 1));

    delete teamsSquadsModel;
    int count = 0;
    if(type == CompetitionConfigWindow::SeasonCompetition)
        count = seasonCompetition->getRulesPointer()->getJumpersInTeamCount();
    else count = competitionRulesEditor->getJumpersCountInTeam();
    teamsSquadsModel = new TeamsSquadsTreeModel(&competitionTeams, count);
    teamsSquadsModel->setupTreeItems();
    teamsTreeView->setModel(teamsSquadsModel);
    teamsTreeView->getTreeView()->expandToDepth(0);
    }
}

void CompetitionConfigWindow::on_pushButton_defaultStartListOrder_clicked()
{
    if(startListLocked())return;
    int type = seasonCompetition->getRulesPointer()->getCompetitionType();
    if(type == CompetitionRules::Individual)
    {
        IndividualCompetitionManager::setStartListOrderByDefault(&simulationSave->getJumpersReference(), seasonCompetitionJumpers);
        if(seasonCompetition->getRulesPointer()->getRoundsReference().isEmpty() == false && seasonCompetition->getRulesPointer()->getRoundsReference()[0].getKO() == true){
                seasonCompetitionGroups = KOGroup::constructKOGroups(&seasonCompetition->getRulesPointer()->getRoundsReference()[0], &seasonCompetitionJumpers, comboBox_groupsSelectionType->currentIndex() - 1, seasonCompetition, [this](Jumper *j){return currentPotential(j);});
                KOGroupsList->setKOGroups(&seasonCompetitionGroups);
                KOGroupsList->fillListLayout();
            }
        emit jumpersListView->getListModel()->dataChanged(jumpersListView->getListModel()->index(0, 0), jumpersListView->getListModel()->index(jumpersListView->getListModel()->rowCount() - 1));
    }
}

void CompetitionConfigWindow::on_pushButton_orderByJumpersList_clicked()
{
    if(seasonCompetition->getRulesPointer()->getCompetitionType() == CompetitionRules::Individual)
    {
        QInputDialog dialog;
        dialog.setOptions(QInputDialog::UseListViewForComboBoxItems);
        QStringList items;
        for(auto & list : simulationSave->getJumpersListsReference())
                items.push_back(list.getName());
        dialog.setComboBoxItems(items);
        dialog.setWindowTitle(tr("Wybierz listę zawodników"));
        if(dialog.exec() == QDialog::Accepted)
        {
            IndividualCompetitionManager::setStartListOrderByJumpersList(&simulationSave->getJumpersListsReference()[items.indexOf(dialog.textValue())], seasonCompetitionJumpers);
        }
    }
}

void CompetitionConfigWindow::on_pushButton_jumpersLists_clicked()
{
    if(startListLocked() || !seasonCompetition || !simulationSave)return;
    EditStartListWithJumpersListsWindow * window = new EditStartListWithJumpersListsWindow(this);
    window->setLists(&simulationSave->getJumpersListsReference());
    window->setupWidgets();
    if(window->exec() == QDialog::Accepted)
    {
        QSet<Jumper *> addedJumpers;
        int i = 0;
        for(auto & status : window->constructJumpersListsStatuses())
        {
            if(status.second == JumpersListsListItemWidget::Select && seasonCompetition->getAdvancementCompetition() == nullptr && seasonCompetition->getAdvancementClassification() == nullptr)
            {
                for(auto & jumper : status.first->getJumpersReference())
                {
                    if(seasonCompetitionJumpers.contains(jumper) == false){
                        seasonCompetitionJumpers.insert(i, jumper);
                        i++;
                        addedJumpers.insert(jumper);
                      }
                }
            }
            else if(status.second == JumpersListsListItemWidget::Unselect)
            {
                for(auto & jumper : status.first->getJumpersReference())
                {
                    if(seasonCompetitionJumpers.contains(jumper) == true && addedJumpers.contains(jumper) == false)
                        MyFunctions::removeFromVector(seasonCompetitionJumpers, jumper);
                }
            }
        }
        if(auto *source=seasonCompetition->getAdvancementCompetition(); source && !source->getCancelled())
            seasonCompetitionJumpers=IndividualCompetitionManager::getFilteredJumpersAfterQualifications(seasonCompetition,seasonCompetitionJumpers);
        else if(auto *classification=seasonCompetition->getAdvancementClassification())
            seasonCompetitionJumpers=IndividualCompetitionManager::getFilteredJumpersByClassification(seasonCompetition,classification,seasonCompetitionJumpers);
        jumpersListView->setupListModel();
    }
}


int CompetitionConfigWindow::suggestedGate() {
    if(usesCanonicalCatalog() && (!ready || !hillDraft || !hillDraft->valid()))return -1;
    const auto jumpers=type==SeasonCompetition?seasonCompetitionJumpers:competitionJumpers;
    Hill hill=configuredHill();
    if(!std::isfinite(hill.getHSPoint()) || hill.getHSPoint()<=0 || hill.getKPoint()<=0 || hill.getPointsForGate()<=0 || hill.getPointsForMeter()<=0)return -1;
    const auto hillProfile=hill.getSimulationProfile();
    SimulationV2::EventKind event=SimulationV2::EventKind::Competition;
    if(type==SeasonCompetition)switch(seasonCompetition->getSerieType()) {
    case CompetitionInfo::Training:event=SimulationV2::EventKind::Training;break;
    case CompetitionInfo::TrialRound:event=SimulationV2::EventKind::Trial;break;
    case CompetitionInfo::Qualifications:event=SimulationV2::EventKind::Qualification;break;
    default:break;
    }
    const auto snapshot=seasonCompetition && seasonCompetition->simulationBalance
        ? *seasonCompetition->simulationBalance : BalanceRuntime::gameCapture(hill.getKPoint());
    const auto balance=Playground::engineParameters(snapshot);
    const SimulationV2::QualityModel quality(balance.quality,SimulationV2::HillSkillCurve(balance.skillAnchors,balance.curveExtension));
    Jumper *best=nullptr;double strength=-std::numeric_limits<double>::infinity();
    for(auto *jumper:jumpers)if(jumper) {
        const auto profile=jumper->getSimulationProfile();
        if(bool(profile)!=bool(hillProfile))return -1;
        double value;
        if(profile)value=quality.baseline(SimulationV2::athleteInput(*profile),hillProfile->k,hillProfile->takeoffBias(),event).value();
        else {const auto *skills=jumper->getJumperSkillsPointer();value=skills->getTakeoffTechnique()*.8225+skills->getFlightTechnique()*.81+skills->getForm()*.3675;}
        if(value>strength){strength=value;best=jumper;}
    }
    if(!best)return -1;
    CompetitionRules rules=type==SeasonCompetition?seasonCompetition->getRules():competitionRulesEditor->getCompetitionRulesFromWidgetInputs();
    JumpManipulator manipulation;JumpSimulator simulator;
    simulator.setSimulationBalanceProfile(snapshot);
    simulator.setJumper(best);simulator.setHill(&hill);simulator.setCompetitionRules(&rules);simulator.setManipulator(&manipulation);
    simulator.setSimulationEvent(event);
    if(weatherSetup){
        simulator.setSimulationWeather(weatherSetup->field(),std::make_shared<SimulationV2::FieldWindMeasurement>(hill.getKPoint(),rules));
    }else{
        QVector<Wind> winds;
        const auto settings=windsGeneratorSettingsEditor->getWindsGenerationSettingsFromInputs();
        for(const auto &setting:settings){Wind wind;wind.setDirection(setting.getBaseDirection());wind.setStrength(setting.getBaseWindStrength());winds.append(wind);}
        simulator.setWinds(winds);simulator.setInrunSnow(inrunSnowGeneratorSettingsEditor->getBase());
    }
    int low=0,high=hillProfile?std::min(200,ui->spinBox_startGate->maximum()):ui->spinBox_startGate->maximum();
    while(low<high) {
        const int middle=(low+high+1)/2;simulator.setGate(middle);simulator.setCompetitionStartGate(middle);
        const double distance=simulator.previewDistance();if(!std::isfinite(distance))return -1;
        if(distance<=hill.getRealHS()*.97)low=middle;else high=middle-1;
    }
    return low;
}
void CompetitionConfigWindow::on_pushButton_autoGate_clicked()
{
    if(weatherSetup){updateCanonicalGateSuggestion(true);return;}
    const int gate = suggestedGate();
    if (gate >= 0)
        ui->spinBox_startGate->setValue(gate);
}

void CompetitionConfigWindow::on_pushButton_byOtherComp_clicked()
{
    if(startListLocked() || !seasonCompetition || !simulationSave)return;
    StartListByOtherCompetitionConfigWindow window(this);
    window.setSave(simulationSave);
    window.setCompetitionType(seasonCompetition->getRules().getCompetitionType());
    window.setupComboBox();
    if(window.exec()!=QDialog::Accepted)return;
    auto *source=window.getCompetition();
    if(!source || source==seasonCompetition)return;

    const bool keepParticipants=window.getCheckBoxState();
    if(seasonCompetition->getRules().getCompetitionType()==CompetitionRules::Individual){
        const auto sourceOrder=source->getStartList();
        if(keepParticipants){
            auto unmatched=seasonCompetitionJumpers;
            QVector<Jumper *> matched;
            for(auto *jumper:sourceOrder)if(unmatched.removeOne(jumper))matched.append(jumper);
            std::shuffle(unmatched.begin(),unmatched.end(),*QRandomGenerator::global());
            seasonCompetitionJumpers=unmatched+matched;
        } else {
            seasonCompetitionJumpers=sourceOrder;
        }
        jumpersListView->setupListModel();
    } else {
        const auto current=competitionTeams;
        QVector<Team> ordered;
        for(const auto &team:source->getTeams()){
            auto existing=std::find_if(current.cbegin(),current.cend(),[&](const Team &candidate){
                return candidate.getCountryCode()==team.getCountryCode();
            });
            if(existing!=current.cend())ordered.append(*existing);
        }
        if(keepParticipants){
            auto unmatched=current;
            unmatched.erase(std::remove_if(unmatched.begin(),unmatched.end(),[&](const Team &team){
                return Team::containsTeamByCode(ordered,team.getCountryCode());
            }),unmatched.end());
            std::shuffle(unmatched.begin(),unmatched.end(),*QRandomGenerator::global());
            ordered=unmatched+ordered;
        }
        competitionTeams=ordered;
        teamsSquadsModel->setupTreeItems();
    }
}

double CompetitionConfigWindow::currentPotential(Jumper *jumper,bool scored) {
    if(!jumper)return 0;
    try {
    std::optional<SimulationV2::Seed> day;
    if(simulationSave && simulationSave->getActualSeason()->getDatesEnabled() && seasonCompetition && seasonCompetition->getScheduledDate().isValid())
        day=SimulationV2::deriveSeed(simulationSave->formEngine().seed,quint64(seasonCompetition->getScheduledDate().toJulianDay()));
    else if(auto *enabled=findChild<QCheckBox *>("checkBox_dailyForm");enabled && enabled->isChecked()) {
        if(!property("dayFormSeed").isValid())setProperty("dayFormSeed",QVariant::fromValue<qulonglong>(QRandomGenerator::global()->generate64()));
        day=property("dayFormSeed").toULongLong();
    }
    const auto type=seasonCompetition?seasonCompetition->getSerieType()
        :scored && checkBox_singleCompetitionQualifications && checkBox_singleCompetitionQualifications->isChecked()
            ?CompetitionInfo::Qualifications:CompetitionInfo::Competition;
    const auto event=type==CompetitionInfo::Training?SimulationV2::EventKind::Training:type==CompetitionInfo::TrialRound?SimulationV2::EventKind::Trial:type==CompetitionInfo::Qualifications?SimulationV2::EventKind::Qualification:SimulationV2::EventKind::Competition;
    const auto hill=configuredHill();
    const auto snapshot=seasonCompetition && seasonCompetition->simulationBalance
        ? *seasonCompetition->simulationBalance : BalanceRuntime::gameCapture(hill.getKPoint());
    const auto parameters=Playground::engineParameters(snapshot);
    const auto weather=weatherSetup?weatherSetup->field():nullptr;
    const int gate=getStartingGateFromInput();
    const auto athlete=jumper->getSimulationProfile();
    const auto venue=hill.getSimulationProfile();
    if(!scored || !athlete || !venue)
        return SimulationV2::jumperPotential(*jumper,hill,parameters,weather.get(),gate,event,day);

    const auto rules=seasonCompetition?seasonCompetition->getRules():competitionRulesEditor->getCompetitionRulesFromWidgetInputs();
    SimulationV2::JumpRequest request;
    request.athlete=SimulationV2::athleteInput(*athlete);
    if(day)request.athlete.form=AutoForm::dailyForm(request.athlete.form,*day,jumper->getIDStr());
    request.hill=SimulationV2::hillInput(*venue);
    request.event=event;
    request.scoring.juryGate=request.scoring.referenceGate=gate;
    request.scoring.judges=rules.getHasJudgesPoints();
    request.scoring.windCompensation=rules.getHasWindCompensations();
    request.scoring.gateCompensation=rules.getHasGateCompensations();
    request.captureExposure=true;
    struct CalmWeather final:SimulationV2::WeatherField {
        SimulationV2::Wind wind(double,double) const override { return {}; }
        double precipitation(double) const override { return 0.; }
    } calm;
    const auto &field=weather?*weather:static_cast<const SimulationV2::WeatherField &>(calm);
    const SimulationV2::Engine engine(parameters);
    const SimulationV2::FieldWindMeasurement measurement(hill.getKPoint(),rules,Playground::measurementParameters(snapshot));
    // Common draws keep small skill differences from getting buried in sampling noise.
    constexpr int samples=16;
    double total=0;
    for(int sample=0;sample<samples;++sample){
        SimulationV2::SeededRandom random(SimulationV2::deriveSeed(0x534a53494dULL,sample));
        total+=engine.simulate(request,random,field,measurement).score.total;
    }
    return total/samples;
    } catch(const std::exception &) {
        const auto profile=jumper->getSimulationProfile();return profile?profile->overall+(profile->form-50)*.3:0;
    }
}
