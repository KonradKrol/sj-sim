#include "../../competitions/PausedCompetition.h"
#include "../../global/AppPaths.h"
#include "../../global/UserDataPaths.h"
#include "../../seasons/SeasonChronology.h"
#include "../../form-engine/DailyForm.h"
#include <algorithm>
#include <stdexcept>
#include <QCryptographicHash>
#include "../../seasons/CalendarDateValidation.h"
#include "../Quick/QuickRoster.h"
#include "../DatabaseEditor/ListModels/JumpersListsListModel.h"
#include "../DatabaseEditor/ListModels/SeasonJumpersListModel.h"
#include "../DatabaseEditor/ListModels/SeasonHillsListModel.h"
#include <QObject>
#include "SimulationSaveManagerWindow.h"
#include <QSettings>
#include "../ResultsShowing/ResultsHistoryWidget.h"
#include "ui_SimulationSaveManagerWindow.h"
#include "../../global/GlobalAppSettings.h"
#include "../../global/CountryFlagsManager.h"
#include "../../global/CountryCodes.h"
#include <QDir>
#include <QUrl>
#include "../../global/GlobalDatabase.h"
#include "../../utilities/functions.h"
#include "../../competitions/CompetitionManagers/IndividualCompetitionManager.h"
#include "../../competitions/CompetitionManagers/TeamCompetitionManager.h"
#include "../Competition/CompetitionConfigWindow.h"
#include "../Competition/CompetitionManagerWindow.h"
#include "../EditorWidgets/WindsGeneratorSettingsEditorWidget.h"
#include "../EditorWidgets/InrunSnowGeneratorSettingsEditorWidget.h"
#include "../EditorWidgets/JumpersListEditorWindow.h"
#include "../ResultsShowing/JumpDataDetailedInfoWindow.h"
#include "../Competition/JumperCompetitionResultsWidget.h"
#include "../Competition/Results/ResultsTableModel.h"
#include "../Competition/Results/TeamResultsTreeModel.h"
#include "../FormGenerator/JumpersFormGeneratorConfigWindow.h"
#include "Stats/JumperStatsWindow.h"
#include "Stats/ApperanceInClassificationWindow.h"
#include "Stats/SimulationRatingsWindow.h"
#include "NewSeasonConfiguratorWindow.h"
#include "../ResponsiveWindowUtils.h"
#include "../EditorWidgets/SimulationProfileEditor.h"
#include "../../simulation-v2/ProfileDraft.h"
#include <QMessageBox>
#include <QCheckBox>
#include <memory>
#include <QTimer>
#include <QProgressDialog>
#include <QElapsedTimer>
#include "../ResultsImage/ResultsImage.h"
#include <limits>
#include <QRandomGenerator>
#include <QPushButton>
#include <QSignalBlocker>
#include <QScopedValueRollback>
#include <QInputDialog>
#include <QDesktopServices>
#include <QTableView>
#include <QFileDialog>
#include <QTreeView>
#include <QLabel>
#include <QResizeEvent>
#include <QSplitter>
#include <QApplication>
#include <QTabWidget>
#include <memory>

namespace {
void recordNonStarterForms(CompetitionInfo &event,SimulationSave &save,const QVariant &daySeed)
{
    QSet<Jumper *> jumpersWithForm;
    for(auto &result:event.getResultsReference().getResultsReference()){
        const auto &jumps=result.getJumpsReference();
        if(std::any_of(jumps.cbegin(),jumps.cend(),[](const JumpData &jump){
            return !jump.getDNS() && jump.getJumperForm()>=1 && jump.getJumperForm()<=100;
        }))jumpersWithForm.insert(result.getJumper());
    }
    const auto &session=save.formEngine();
    event.nonStarterForms.clear();
    for(auto *athlete:save.getJumpersReference()){
        if(!athlete || jumpersWithForm.contains(athlete))continue;
        const auto profile=athlete->getSimulationProfile();
        if(!profile)continue;
        const auto id=athlete->getIDStr();
        CompetitionInfo::FormSnapshot snapshot{profile->form,-1,{}};
        if(session.enabled && daySeed.isValid()){
            const auto state=session.states.constFind(id);
            if(state!=session.states.cend())snapshot.regime=state->regime;
        }
        if(daySeed.isValid())snapshot.bonus=AutoForm::dailyForm(snapshot.form,daySeed.toULongLong(),id)-snapshot.form;
        event.nonStarterForms.insert(id,snapshot);
    }
}
}

SimulationSaveManagerWindow::SimulationSaveManagerWindow(SimulationSave *save, QWidget *parent) :
    QDialog(parent),
    ui(new Ui::SimulationSaveManagerWindow),
    simulationSave(save)
{
    ui->setupUi(this);
    qApp->setProperty("seasonFormHidden",!simulationSave->getShowForm());
    auto *quickSimulate=new QPushButton(tr("Szybko przesymuluj"),this);
    quickSimulate->setObjectName("quickSimulateNextCompetition");quickSimulate->hide();
    connect(quickSimulate,&QPushButton::clicked,this,[this]{if(quickSimulation)return;QScopedValueRollback<bool> quick(quickSimulation,true);on_pushButton_competitionConfig_clicked();});

    auto *again=new QPushButton(tr("Zacznij od nowa"),this);
    again->setObjectName("restartPausedCompetition");again->hide();
    connect(again,&QPushButton::clicked,this,[this]{
        auto *next=simulationSave->getNextCompetition();if(!next || next->paused.isEmpty())return;
        QMessageBox box(QMessageBox::Question,tr("Zacznij konkurs od nowa"),tr("Usunąć zapisane skoki i zacząć ten konkurs od początku?"),QMessageBox::NoButton,this);
        auto *yes=box.addButton(tr("Zacznij od nowa"),QMessageBox::DestructiveRole);box.addButton(tr("Wróć"),QMessageBox::RejectRole);box.exec();
        if(box.clickedButton()!=yes)return;
        next->paused={};markSeasonChanged();fillNextCompetitionInformations();on_pushButton_competitionConfig_clicked();
    });

    auto *batch=new QPushButton(tr("Przesymuluj N wydarzeń"),this);
    batch->setObjectName("developerSimulateContests");batch->hide();
    connect(batch,&QPushButton::clicked,this,[this]{
        if(quickSimulation)return;
        const int remaining=pendingSeasonEventsCount();
        if(!remaining){QMessageBox::information(this,tr("Szybka symulacja"),tr("Nie ma już wydarzeń do rozegrania w tym sezonie."));return;}
        bool accepted=false;
        const int requested=QInputDialog::getInt(this,tr("Szybka symulacja"),
            tr("Ile wydarzeń przesymulować? Liczy się każde wydarzenie: trening, seria próbna, kwalifikacje i konkurs.\nPozostało w sezonie: %1. Większa liczba rozegra sezon do końca.").arg(remaining),
            std::min(10,remaining),1,std::numeric_limits<int>::max(),1,&accepted);
        if(!accepted)return;
        const int count=std::min(requested,remaining);
        QProgressDialog progress(tr("Symulowanie wydarzeń…"),tr("Przerwij"),0,count,this);
        progress.setWindowModality(Qt::WindowModal);progress.setMinimumDuration(0);progress.setValue(0);progress.show();
        simulateSeasonEvents(count,&progress);
        progress.close();
    });

    auto *cancelNext=new QPushButton(tr("Odwołaj najbliższe wydarzenie"),this);
    cancelNext->setObjectName("pushButton_cancelNextCompetition");cancelNext->hide();
    connect(cancelNext,&QPushButton::clicked,this,&SimulationSaveManagerWindow::cancelNextEvent);
    auto *advanceForm=new QPushButton(tr("Przesymuluj formę"),this);
    advanceForm->setObjectName("developerAdvanceForm");advanceForm->hide();
    connect(advanceForm,&QPushButton::clicked,this,[this] {
        bool accepted=false;
        const int days=QInputDialog::getInt(this,tr("Przesymuluj formę"),
            tr("Liczba dni dla wszystkich skoczków (bez zmiany dat kalendarza):"),30,1,36525,1,&accepted);
        if(!accepted)return;
        auto &engine=simulationSave->formEngine();
        AutoForm::Checkpoint checkpoint(engine,simulationSave->getJumpersReference());
        QDate anchor=QDate::currentDate();
        if(auto *next=simulationSave->getNextCompetition();next && next->getScheduledDate().isValid())anchor=next->getScheduledDate();
        QString error;
        try {
            for(auto *athlete:simulationSave->getJumpersReference()) {
                if(!athlete || !athlete->getSimulationProfile())continue;
                auto profile=*athlete->getSimulationProfile();const auto key=athlete->getIDStr();
                if(!engine.states.contains(key)) {
                    const auto hash=QCryptographicHash::hash(key.toUtf8(),QCryptographicHash::Sha256);quint64 stream=0;
                    for(int i=0;i<8;++i)stream=(stream<<8)|quint8(hash[i]);
                    engine.states.insert(key,AutoForm::initialize(profile.form,anchor,SimulationV2::deriveSeed(engine.seed,stream),engine.config,profile.perks[3]));
                }
                auto &state=engine.states[key];const auto date=state.date;
                AutoForm::advance(state,date.addDays(days),profile.perks[3],engine.config);
                state.date=date;profile.form=state.displayed();
                if(!athlete->setSimulationProfile(profile,error))throw std::runtime_error(error.toStdString());
            }
        } catch(const std::exception &exception) {
            checkpoint.restore();QMessageBox::warning(this,tr("Nie zmieniono formy"),QString::fromUtf8(exception.what()));return;
        }
        checkpoint.commit();refreshProfileDrafts();
        auto *model=jumpersListView->getListModel();
        if(model->rowCount()>0)emit model->dataChanged(model->index(0),model->index(model->rowCount()-1));
        markSeasonChanged();fillNextCompetitionInformations();
    });
    auto *automaticForm=new QCheckBox(tr("Automatyczna forma zawodników"),this);
    automaticForm->setObjectName("automaticFormEnabled");automaticForm->setChecked(simulationSave->formEngine().enabled);automaticForm->hide();
    automaticForm->setToolTip(tr("Forma zmienia się wraz z datami wydarzeń. Wymaga włączonych dat; przy aktywnej funkcji nie można zmieniać formy ręcznie."));
    connect(automaticForm,&QCheckBox::toggled,this,[this,automaticForm](bool enabled){
        if(!enabled && !property("disableAutoFormFromNotice").toBool() && simulationSave->formEngine().enabled &&
           QMessageBox::question(this,tr("Wyłącz autoformę"),tr("Wyłączyć automatyczną zmianę formy zawodników?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes) {
            QSignalBlocker guard(automaticForm);automaticForm->setChecked(true);return;
        }
        AutoForm::Checkpoint checkpoint(simulationSave->formEngine(),simulationSave->getJumpersReference());
        QString error;const auto *season=simulationSave->getActualSeason();
        bool accepted=simulationSave->formEngine().setEnabled(enabled,season && season->getDatesEnabled() && simulationSave->getEngineVersion()==2,error);
        if(accepted && enabled) {
            const auto block=SeasonChronology::inspect(season,simulationSave->getNextCompetition());
            auto *next=block.blocked()?block.event:simulationSave->getNextCompetition();
            if(!block.stale && !block.invalidDate && !block.invalidOrder && next && next->getScheduledDate().isValid())
                accepted=simulationSave->formEngine().update(next->getScheduledDate(),simulationSave->getJumpersReference(),true,error);
        }
        if(!accepted){
            checkpoint.restore();QSignalBlocker blocker(automaticForm);automaticForm->setChecked(simulationSave->formEngine().enabled);
            QMessageBox::warning(this,tr("Automatyczna forma"),error);return;
        }
        checkpoint.commit();
        refreshProfileDrafts();markSeasonChanged();emit autoFormNoticeChanged();
    });
    setWindowFlags(Qt::Window);
    setMinimumSize(640, 480);
    ui->splitter_manager->setStretchFactor(0, 4);
    ui->splitter_manager->setStretchFactor(1, 1);
    ui->splitter_manager->setSizes({980, 300});
    ui->verticalLayout_4->setStretch(0, 0);
    ui->verticalLayout_4->setStretch(1, 1);
    ui->gridLayout_header->setVerticalSpacing(8);
    ui->label_saveName->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    const QList<QPushButton *> headerButtons = {
        ui->pushButton_formGenerator,
        ui->pushButton,
        ui->pushButton_saveToFile,
        ui->pushButton_saveAsCopy,
        ui->pushButton_repairDatabase
    };
    for(QPushButton *button : headerButtons)
    {
        button->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
        button->setFixedHeight(42);
    }
    ui->label_3->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    ui->label_nextCompetitionIndexAndHill->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    ui->label_nextCompetitionIndexAndHill->setWordWrap(true);
    ui->label_nextCompetitionIndexAndHill->setAlignment(Qt::AlignCenter);
    ui->pushButton_competitionConfig->setMaximumHeight(46);

    // Calendar data loaded from older saves may contain a missing or stale hill
    // reference. Repair it before any widget or diagnostic code dereferences it.
    if(simulationSave->getActualSeason() != nullptr
        && simulationSave->getActualSeason()->getActualCalendar() != nullptr
        && !simulationSave->getHillsReference().isEmpty())
    {
        simulationSave->getActualSeason()->getActualCalendar()->fixCompetitionsHills(
            &simulationSave->getHillsReference(), simulationSave->getHillsReference().first());
    }

    ui->toolBox->setCurrentIndex(0);
    ui->toolBox_2->setCurrentIndex(0);
    ui->label_saveName->setText(simulationSave->getName());
    ui->label_saveName->setToolTip(simulationSave->getName());
    ui->label_seasonNumber->setText(QString::number(simulationSave->getActualSeason()->getSeasonNumber()));
    if(simulationSave->getActualSeason()->getActualCalendar() != nullptr)
        ui->label_calendarName->setText(simulationSave->getActualSeason()->getActualCalendar()->getName());
    else
        ui->label_calendarName->setText(tr("BRAK"));
    ui->comboBox_archiveSeason->setCurrentIndex(0);

    // Track the active library; the former removal warning remains hidden.
    profileLibraryPage=ui->toolBox->currentIndex();
    connect(ui->toolBox,&QTabWidget::currentChanged,this,[this](int index){profileLibraryPage=index;});

    //-----//

    jumpersListView = new DatabaseItemsListView(DatabaseItemsListView::SeasonJumpersItems, true, false, true, this);
    jumpersListView->setProperty("simulationV2",simulationSave->getEngineVersion()==2);
    jumpersListView->getListView()->setProperty("quickSingleClickEdit",true);
    jumpersListView->setSeasonJumpers(&simulationSave->getJumpersReference());
    jumpersListView->setupListModel();
    ui->verticalLayout_jumpersList->addWidget(jumpersListView);

    jumperEditor = new JumperEditorWidget();
    jumperEditor->hide();
    ui->verticalLayout_jumperEditor->addWidget(jumperEditor);
    athleteDraft=new SimulationProfileDraft(DataPack::Jumpers,this);
    athleteDraft->setAppearanceSources(&simulationSave->getJumpersReference());
    athleteDraft->setObjectName("seasonAthleteDraft");
    athleteProfileEditor=createSimulationProfileEditor(athleteDraft,false,this);
    athleteProfileEditor->setProperty("simulationDraft",QVariant::fromValue<QObject *>(athleteDraft));
    athleteProfileEditor->setProperty("simulationDraftSeason",true);
    athleteProfileEditor->hide();
    ui->verticalLayout_jumperEditor->addWidget(athleteProfileEditor);
    connect(athleteDraft,&SimulationProfileDraft::changed,this,[this]{
        if(loadingProfileDraft)return;
        const int row=simulationSave->getJumpersReference().indexOf(editedAthlete);
        if(row<0 || !athleteDraft->valid() || !athleteDraft->message().isEmpty())return;
        auto configured=athleteDraft->configuredJumper();
        if(simulationSave->formEngine().enabled && simulationSave->getActualSeason()->getDatesEnabled()){
            auto profile=*configured.getSimulationProfile();profile.form=editedAthlete->getSimulationProfile()->form;QString error;if(!configured.setSimulationProfile(profile,error))return;
        }
        *editedAthlete=configured;
        auto diagnostic=simulationSave->formEngine().diagnostic(*editedAthlete);diagnostic["automatic"]=simulationSave->formEngine().enabled && simulationSave->getActualSeason()->getDatesEnabled();diagnostic["hidden"]=!simulationSave->getShowForm();athleteDraft->setFormDiagnostic(diagnostic);
        emit jumpersListView->getListModel()->dataChanged(jumpersListView->getListModel()->index(row),jumpersListView->getListModel()->index(row));
    });
    connect(athleteDraft,&SimulationProfileDraft::formSteerRequested,this,[this](int action,int value){
        const int row=simulationSave->getJumpersReference().indexOf(editedAthlete);
        if(row<0)return;
        QString error;
        const auto *next=simulationSave->getNextCompetition();
        const QDate nextDate=next ? next->getScheduledDate() : QDate();
        if(!simulationSave->formEngine().steer(*editedAthlete,action,value,error,nextDate)){QMessageBox::warning(this,tr("Zmiana formy"),error);return;}
        markSeasonChanged();
        refreshProfileDrafts();
        emit jumpersListView->getListModel()->dataChanged(jumpersListView->getListModel()->index(row),jumpersListView->getListModel()->index(row));
    });
    connect(jumpersListView, &DatabaseItemsListView::listViewDoubleClicked, this, [this](const QModelIndex & index){
        if(index.row()<0 || index.row()>=simulationSave->getJumpersReference().size())return;
        editedAthlete=simulationSave->getJumpersReference()[index.row()];
        const bool modern=bool(editedAthlete->getSimulationProfile());
        athleteProfileEditor->setVisible(modern);
        if(modern){jumperEditor->hide();refreshProfileDrafts();return;}
        jumperEditor->show();
        jumperEditor->setJumper(editedAthlete);
        if(simulationSave->getShowInstability() == true)
            jumperEditor->setFormInstability(simulationSave->getJumperFormInstability(jumperEditor->getJumper()));
        else jumperEditor->setFormInstability(nullptr);
        jumperEditor->fillJumperInputs();
        jumperEditor->setShowForm(simulationSave->getShowForm());
    });
    connect(jumperEditor, &JumperEditorWidget::submitted, this, [this](){
        const int idx=simulationSave->getJumpersReference().indexOf(jumperEditor->getJumper());
        if(idx<0 || jumperEditor->getJumper()->getSimulationProfile())return;
        *simulationSave->getJumpersReference()[idx] = jumperEditor->getJumperFromWidgetInput();
        simulationSave->getJumpersFormInstabilitiesReference()[jumperEditor->getJumper()] = jumperEditor->getFormInstabilityFromUI();
        emit jumpersListView->getListModel()->dataChanged(jumpersListView->getListModel()->index(idx), jumpersListView->getListModel()->index(idx));
    });

    //-----//

    hillsListView = new DatabaseItemsListView(DatabaseItemsListView::SeasonHillsItems, true, false, true, this);
    hillsListView->setProperty("simulationV2",simulationSave->getEngineVersion()==2);
    hillsListView->getListView()->setProperty("quickSingleClickEdit",true);
    hillsListView->setSeasonHills(&simulationSave->getHillsReference());
    hillsListView->setupListModel();
    ui->verticalLayout_hillsList->addWidget(hillsListView);

    hillEditor = new HillEditorWidget();
    hillEditor->hide();
    ui->verticalLayout_hillEditor->addWidget(hillEditor);
    hillDraft=new SimulationProfileDraft(DataPack::Hills,this);
    hillDraft->setObjectName("seasonHillDraft");
    hillProfileEditor=createSimulationProfileEditor(hillDraft,true,this);
    hillProfileEditor->setProperty("simulationDraft",QVariant::fromValue<QObject *>(hillDraft));
    hillProfileEditor->setProperty("simulationDraftHill",true);
    hillProfileEditor->setProperty("simulationDraftSeason",true);
    hillProfileEditor->hide();
    ui->verticalLayout_hillEditor->addWidget(hillProfileEditor);
    connect(hillDraft,&SimulationProfileDraft::changed,this,[this]{
        if(loadingProfileDraft)return;
        const int row=simulationSave->getHillsReference().indexOf(editedHill);
        if(row<0 || !hillDraft->valid() || !hillDraft->message().isEmpty())return;
        *editedHill=hillDraft->configuredHill();
        emit hillsListView->getListModel()->dataChanged(hillsListView->getListModel()->index(row),hillsListView->getListModel()->index(row));
    });
    connect(hillsListView, &DatabaseItemsListView::listViewDoubleClicked, this, [this](const QModelIndex & index){
        if(index.row()<0 || index.row()>=simulationSave->getHillsReference().size())return;
        editedHill=simulationSave->getHillsReference()[index.row()];
        const bool modern=bool(editedHill->getSimulationProfile());
        hillProfileEditor->setVisible(modern);
        if(modern){hillEditor->hide();QScopedValueRollback<bool> loading(loadingProfileDraft,true);hillDraft->load(*editedHill);return;}
        hillEditor->show();
        hillEditor->setHill(editedHill);
        hillEditor->fillHillInputs();
    });
    connect(hillEditor, &HillEditorWidget::submitted, this, [this](){
        const int idx=simulationSave->getHillsReference().indexOf(hillEditor->getHill());
        if(idx<0 || hillEditor->getHill()->getSimulationProfile())return;
        *simulationSave->getHillsReference()[idx] = hillEditor->getHillFromWidgetInput();
        emit hillsListView->getListModel()->dataChanged(hillsListView->getListModel()->index(idx), hillsListView->getListModel()->index(idx));
    });
    connect(hillsListView, &DatabaseItemsListView::insert, this, [this](){
        SeasonCalendar *actualCalendar = simulationSave->getActualSeason()->getActualCalendar();
        if(actualCalendar != nullptr && !simulationSave->getHillsReference().isEmpty())
            actualCalendar->fixCompetitionsHills(&simulationSave->getHillsReference(), simulationSave->getHillsReference().first());
    });

    //-----//

    rulesListView = new DatabaseItemsListView(DatabaseItemsListView::CompetitionRulesItems, true, true, true, this);
    rulesListView->setCompetitionRules(&simulationSave->getCompetitionRulesReference());
    rulesListView->setupListModel();
    ui->verticalLayout_rulesList->addWidget(rulesListView);

    rulesEditor = new CompetitionRulesEditorWidget();
    rulesEditor->hide();
    ui->verticalLayout_rulesEditor->addWidget(rulesEditor);
    connect(rulesListView, &DatabaseItemsListView::listViewDoubleClicked, this, [this](const QModelIndex & index){
        rulesEditor->show();
        rulesEditor->setCompetitionRules(&simulationSave->getCompetitionRulesReference()[index.row()]);
        rulesEditor->fillCompetitionRulesInputs();
    });
    connect(rulesEditor, &CompetitionRulesEditorWidget::submitted, this, [this](){
        int idx = rulesListView->getLastDoubleClickedIndex();
        simulationSave->getCompetitionRulesReference()[idx] = rulesEditor->getCompetitionRulesFromWidgetInputs();
        emit rulesListView->getListModel()->dataChanged(rulesListView->getListModel()->index(idx), rulesListView->getListModel()->index(idx));
    });

    //-----//

    SeasonCalendar *actualCalendar = simulationSave->getActualSeason()->getActualCalendar();
    if(actualCalendar != nullptr && !simulationSave->getHillsReference().isEmpty())
        actualCalendar->fixCompetitionsHills(&simulationSave->getHillsReference(), simulationSave->getHillsReference().first());
    editingCalendar=actualCalendar;
    selectableHills=simulationSave->availableHills();
    calendarTableModel = new CalendarEditorTableModel(actualCalendar, &selectableHills, &simulationSave->getCompetitionRulesReference(), simulationSave->getNextCompetitionIndex(), this);
    QVector<Classification *> *activeClassifications = actualCalendar != nullptr
        ? &actualCalendar->getClassificationsReference()
        : &emptyClassifications;
    calendarEmptyStateLabel = new QLabel(tr("Utwórz kalendarz, a następnie kliknij go dwukrotnie, aby rozpocząć edycję."), this);
    calendarEmptyStateLabel->setAlignment(Qt::AlignCenter);
    calendarEmptyStateLabel->setWordWrap(true);
    calendarEmptyStateLabel->setVisible(actualCalendar == nullptr);
    ui->verticalLayout_calendar->addWidget(calendarEmptyStateLabel);
    calendarEditor = new CalendarEditorWidget(calendarTableModel, activeClassifications, this);
    calendarEditor->setSave(simulationSave);
    calendarEditor->setEnabled(actualCalendar != nullptr);
    ui->verticalLayout_calendar->addWidget(calendarEditor);
    ui->pushButton_repairDatabase->setEnabled(actualCalendar != nullptr && !simulationSave->getHillsReference().isEmpty());
    ui->pushButton_repairDatabase->setToolTip(actualCalendar != nullptr
        ? tr("Sprawdź i napraw powiązania w aktualnym zapisie")
        : tr("Najpierw utwórz i wybierz kalendarz"));
    calendarsListView = new DatabaseItemsListView(DatabaseItemsListView::CalendarItems, true, true, true, this);
    calendarsListView->setAddKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_A);
    calendarsListView->setUpKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Up);
    calendarsListView->setDownKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Down);
    calendarsListView->setRemoveKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_D);
    calendarsListView->hideInstructions();
    calendarsListView->setCalendars(&simulationSave->getActualSeason()->getCalendarsReference());
    calendarsListView->setupListModel();
    ui->verticalLayout_calendarsListView->insertWidget(0, calendarsListView);

    //-----//

    classificationEditor = new ClassificationEditorWidget();
    classificationEditor->hide();
    classificationEditor->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Minimum);
    classificationEditor->setParent(this);
    ui->verticalLayout_classificationEditor->addWidget(classificationEditor);

    classificationsListView = new DatabaseItemsListView(DatabaseItemsListView::ClassificationItems, true, true, true, this);
    classificationsListView->setClassifications(activeClassifications);
    classificationsListView->setupListModel();
    classificationsListView->setEnabled(actualCalendar != nullptr);
    classificationEditor->setEnabled(actualCalendar != nullptr);
    ui->lineEdit_calendarName->setEnabled(actualCalendar != nullptr);
    classificationsListView->selectOnlyFirstRow();
    ui->verticalLayout_classificationsList->addWidget(classificationsListView);
    connect(classificationsListView, &DatabaseItemsListView::listViewDoubleClicked, this, [this](const QModelIndex &index){
        auto *calendar=editingCalendar;
        if(!calendar || !index.isValid() || index.row()<0 || index.row()>=calendar->getClassificationsReference().size())return;
        Classification * classification = calendar->getClassificationsReference()[index.row()];
        classificationEditor->show();
        if(classificationEditor->getClassification() != nullptr)
            classificationEditor->resetInputs();
        classificationEditor->setClassification(classification);
        classificationEditor->fillInputs();
    });
    connect(classificationEditor, &ClassificationEditorWidget::submitted, this, [this](){
        auto *calendar=editingCalendar;
        const int row=calendar?calendar->getClassificationsReference().indexOf(classificationEditor->getClassification()):-1;
        if(!calendar || row<0 || row>=calendar->getClassificationsReference().size() || classificationEditor->getClassification()!=calendar->getClassificationsReference()[row])return;
        bool classificationWasUsed = false;
        for(auto & comp : editingCalendar->getCompetitionsReference())
        {
            if(comp->getSerieType() == CompetitionInfo::Qualifications || comp->getSerieType() == CompetitionInfo::Competition){
                if(!comp->getPlayed())continue;
                if(MyFunctions::vectorContainsByID(comp->getClassificationsReference(), classificationEditor->getClassification()))
                {
                    classificationWasUsed = true;
                    break;
                }
            }
        }
        if(classificationWasUsed == false){
            if(classificationsListView->getListView()->selectionModel()->selectedRows().count() > 0)
            {
                std::unique_ptr<Classification> input(classificationEditor->getClassificationFromInputs());
                auto *existing=calendar->getClassificationsReference()[row];
                existing->setName(input->getName());existing->setClassificationType(input->getClassificationType());
                existing->copyConfiguration(*input);
                emit classificationsListView->getListModel()->dataChanged(classificationsListView->getListModel()->index(row,0),classificationsListView->getListModel()->index(row,0));
                emit calendarTableModel->dataChanged(calendarTableModel->index(0,0),calendarTableModel->index(calendarTableModel->rowCount()-1,6));
                setupClassificationsComboBox();
            }
        }
        else
        {
            calendar->getClassificationsReference()[row]->setName(classificationEditor->findChild<QLineEdit *>("lineEdit_name")->text().trimmed());
            emit classificationsListView->getListModel()->dataChanged(classificationsListView->getListModel()->index(row,0),classificationsListView->getListModel()->index(row,0));
            setupClassificationsComboBox();
        }
    });
    connect(classificationsListView, &DatabaseItemsListView::insert, this, [this](){
        editingCalendar->fixCompetitionsClassifications();
        setupClassificationsComboBox();
        emit ui->comboBox_classifications->currentIndexChanged(0);
        emit calendarTableModel->dataChanged(calendarTableModel->index(0, 0), calendarTableModel->index(calendarTableModel->rowCount() - 1, 6));
    });
    connect(classificationsListView, &DatabaseItemsListView::remove, this, [this](){
        editingCalendar->fixCompetitionsClassifications();
        setupClassificationsComboBox();
        if(ui->comboBox_classifications->count() > 0)
            emit ui->comboBox_classifications->currentIndexChanged(0);
        emit calendarTableModel->dataChanged(calendarTableModel->index(0, 0), calendarTableModel->index(calendarTableModel->rowCount() - 1, 6));
    });
    classificationResultsTableView = new ClassificationResultsTableView(false, nullptr, this);
    classificationResultsTableView->setSave(simulationSave);
    classificationResultsTableView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    classificationResultsTableView->setMinimumHeight(160);
    ui->verticalLayout_classificationResults->addWidget(classificationResultsTableView);

    setupClassificationsComboBox();
    if(ui->comboBox_classifications->count() > 0)
    {
        emit ui->comboBox_classifications->currentIndexChanged(0);
    }

    if(simulationSave->getActualSeason()->getActualCalendar() != nullptr)
    {
        competitionsArchiveModel = new CompetitionsArchiveListModel(&simulationSave->getActualSeason()->getActualCalendar()->getCompetitionsReference(), this);
        classificationsArchiveModel = new ClassificationsArchiveListModel(&simulationSave->getActualSeason()->getActualCalendar()->getClassificationsReference(), this);
    }
    else
    {
        competitionsArchiveModel = new CompetitionsArchiveListModel(&emptyArchiveCompetitions, this);
        classificationsArchiveModel = new ClassificationsArchiveListModel(&emptyArchiveClassifications, this);
    }

    ui->comboBox_archiveSeason->clear();
    for(auto & season : simulationSave->getSeasonsReference())
    {
        ui->comboBox_archiveSeason->insertItem(0, QString::number(season.getSeasonNumber()));
    }
    ui->comboBox_archiveCalendar->setCurrentIndex(0);
    if(simulationSave->getActualSeason()->getActualCalendar())
        ui->comboBox_archiveCalendar->setCurrentIndex(simulationSave->getActualSeason()->getCalendarsReference().indexOf(simulationSave->getActualSeason()->getActualCalendar()));

    ui->listView_competitionsArchive->setModel(competitionsArchiveModel);
    ui->listView_classificationsArchive->setModel(classificationsArchiveModel);

    archiveClassificationResults = new ClassificationResultsTableView(false, nullptr, this);
    archiveClassificationResults->setSave(simulationSave);
    archiveClassificationResults->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    archiveClassificationResults->setMinimumHeight(160);
    ui->verticalLayout_archiveClassificationResults->addWidget(archiveClassificationResults);
    syncArchiveCalendars();

    connect(classificationResultsTableView->getTableView(), &QTableView::doubleClicked, this, [this](const QModelIndex & index){
        showClassificationApperanceWindowAfterListClick(index, classificationResultsTableView->getClassification());
    });
    connect(archiveClassificationResults->getTableView(), &QTableView::doubleClicked, this, [this](const QModelIndex & index){
        if(!archiveClassificationResults->historical())showClassificationApperanceWindowAfterListClick(index, archiveClassificationResults->getClassification());
    });

    jumpersListsListView = new DatabaseItemsListView(DatabaseItemsListView::JumpersListsItems, true, true, true, this);
    jumpersListsListView->setMinimumWidth(220);
    jumpersListsListView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    jumpersListsListView->setJumpersLists(&simulationSave->getJumpersListsReference());
    jumpersListsListView->setupListModel();
    jumpersListsListView->selectOnlyFirstRow();
    ui->verticalLayout_jumpersListsListView->addWidget(jumpersListsListView);
    connect(jumpersListsListView, &DatabaseItemsListView::listViewDoubleClicked, this, [this](const QModelIndex & index){
        SaveJumpersList * list = &simulationSave->getJumpersListsReference()[index.row()];
        JumpersListEditorWindow * editor = new JumpersListEditorWindow(this, list->getName(), SimulationSave::activeRosterFeatureEnabled() ? simulationSave->activeJumpersListId()==list->getId() : list->getIsDefault());
        editor->setCountryLimits(list->getCountryLimits());
        editor->setAllJumpers(simulationSave->getJumpersReference());
        editor->setSelectedJumpers(list->getJumpersReference());
        editor->updateUnselectedJumpers();
        editor->getSelectedJumpersListView()->setSeasonJumpers(&editor->getSelectedJumpersReference());
        editor->getSelectedJumpersListView()->setupListModel();
        editor->getSelectedJumpersListView()->hideInstructions();
        editor->getUnselectedJumpersListView()->setSeasonJumpers(&editor->getUnselectedJumpersReference());
        editor->getUnselectedJumpersListView()->setupListModel();
        editor->getUnselectedJumpersListView()->hideInstructions();

        if(editor->exec() == QDialog::Accepted)
        {
            list->setJumpers(editor->getSelectedJumpers());
            list->setName(editor->getNameFromLineEdit());
            list->setCountryLimits(editor->getCountryLimits());
            if(SimulationSave::activeRosterFeatureEnabled()) {
                if(editor->getIsDefaultFromCheckBox())simulationSave->setActiveJumpersListId(list->getId());
                else if(simulationSave->activeJumpersListId()==list->getId())simulationSave->setActiveJumpersListId(QString());
            } else list->setIsDefault(editor->getIsDefaultFromCheckBox());
            markSeasonChanged();
            jumpersListsListView->setupListModel();
            emit jumpersListsListView->getListModel()->dataChanged(jumpersListsListView->getListModel()->index(0), jumpersListsListView->getListModel()->index(jumpersListsListView->getListModel()->rowCount() - 1));
            rosterNoticeText.clear();lastActiveRosterId=activeRosterId();
            emit rosterChoicesChanged();
        }
    });

    {
        QSignalBlocker compactSaveFileBlocker(ui->checkBox_compactSaveFile);
        QSignalBlocker showFormBlocker(ui->checkBox_showForm);
        QSignalBlocker showInstabilityBlocker(ui->checkBox_showInstability);
        ui->checkBox_compactSaveFile->setChecked(simulationSave->getSaveFileSizeReduce());
        ui->checkBox_compactSaveFile->hide();
        ui->checkBox_showForm->setChecked(simulationSave->getShowForm());
        ui->checkBox_showInstability->setChecked(simulationSave->getShowInstability());
        if(simulationSave->getEngineVersion()==2) {
            ui->checkBox_showForm->hide();
            ui->checkBox_showInstability->hide();
        }
    }

    ui->checkBox_autoSquads->setChecked(simulationSave->getAutoSquadsEnabled());
    ui->checkBox_autoGate->setChecked(simulationSave->getAutoGateEnabled());
    connect(ui->checkBox_autoSquads,&QCheckBox::toggled,this,[this](bool value){simulationSave->setAutoSquadsEnabled(value);markSeasonChanged();});
    connect(ui->checkBox_autoGate,&QCheckBox::toggled,this,[this](bool value){simulationSave->setAutoGateEnabled(value);markSeasonChanged();});

    connect(ui->checkBox_calendarDates,&QCheckBox::toggled,this,[this](bool enabled){
        auto *season=simulationSave->getActualSeason();
        if(season->hasStarted() || (!enabled && season->getDatesEnabled() &&
           QMessageBox::question(this,tr("Wyłącz daty zawodów"),tr("Wyłączyć daty zawodów? Autoforma i forma dnia przestaną działać."),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)) {
            QSignalBlocker guard(ui->checkBox_calendarDates);ui->checkBox_calendarDates->setChecked(season->getDatesEnabled());return;
        }
        season->setDatesEnabled(enabled);
        if(!enabled){QString error;simulationSave->formEngine().setEnabled(false,false,error);refreshProfileDrafts();emit autoFormNoticeChanged();}
        fillNextCompetitionInformations();emit calendarEditor->changed();
    });

    connect(this,&SimulationSaveManagerWindow::actualCalendarChanged,this,[this]{
        simulationSave->updateNextCompetitionIndex();fillNextCompetitionInformations();updateCompetitionConfigButton();setupClassificationsComboBox();
        const auto *active=simulationSave->getActualSeason()->getActualCalendar();ui->label_calendarName->setText(active?active->getName():tr("Brak"));
        syncArchiveCalendars();
    });

    const auto activateCalendar = [this](const QModelIndex &index){
        if(!index.isValid()
            || index.row() < 0
            || index.row() >= simulationSave->getActualSeason()->getCalendarsReference().count())
            return;
        setEditingCalendar(simulationSave->getActualSeason()->getCalendarsReference()[index.row()]);
    };
    connect(calendarsListView, &DatabaseItemsListView::listViewClicked, this, activateCalendar);
    connect(calendarsListView, &DatabaseItemsListView::listViewDoubleClicked, this, activateCalendar);
    connect(calendarsListView, &DatabaseItemsListView::insert, this, [this](const QVector<int> &){
        const QVector<SeasonCalendar *> &calendars = simulationSave->getActualSeason()->getCalendarsReference();
        if(simulationSave->getActualSeason()->getActualCalendar() == nullptr && calendars.count() == 1){
            simulationSave->getActualSeason()->setActualCalendar(calendars.first());
            emit actualCalendarChanged();
        }
        else
            highlightActualCalendar();
    });
    connect(calendarsListView, &DatabaseItemsListView::remove, this, [this](const QVector<int> &){
        const QVector<SeasonCalendar *> &calendars = simulationSave->getActualSeason()->getCalendarsReference();
        SeasonCalendar *actualCalendar = simulationSave->getActualSeason()->getActualCalendar();
        if(!calendars.contains(actualCalendar)){
            simulationSave->getActualSeason()->setActualCalendar(calendars.isEmpty() ? nullptr : calendars.first());
            emit actualCalendarChanged();
        }
        if(!calendars.contains(editingCalendar))setEditingCalendar(calendars.isEmpty()?nullptr:calendars.first());
        highlightActualCalendar();
    });
    connect(calendarsListView, &DatabaseItemsListView::up, this, &SimulationSaveManagerWindow::highlightActualCalendar);
    connect(calendarsListView, &DatabaseItemsListView::down, this, &SimulationSaveManagerWindow::highlightActualCalendar);
    connect(calendarsListView,&DatabaseItemsListView::insert,this,&SimulationSaveManagerWindow::syncArchiveCalendars);
    connect(calendarsListView,&DatabaseItemsListView::remove,this,&SimulationSaveManagerWindow::syncArchiveCalendars);
    connect(calendarsListView,&DatabaseItemsListView::up,this,&SimulationSaveManagerWindow::syncArchiveCalendars);
    connect(calendarsListView,&DatabaseItemsListView::down,this,&SimulationSaveManagerWindow::syncArchiveCalendars);
    connect(this, &SimulationSaveManagerWindow::editingCalendarChanged, this, [this](){
        SeasonCalendar *actualCalendar = editingCalendar;
        classificationEditor->setClassification(nullptr);classificationEditor->hide();
        classificationsListView->setLastDoubleClickedIndex(-1);
        if(actualCalendar == nullptr) {
            calendarTableModel->applyChange([this]{calendarTableModel->setCalendar(nullptr);});
            calendarEditor->setClassificationsList(&emptyClassifications);
            calendarEditor->setEnabled(false);
            classificationsListView->setEnabled(false);
            classificationEditor->hide();
            classificationEditor->setEnabled(false);
            ui->lineEdit_calendarName->clear();
            ui->lineEdit_calendarName->setEnabled(false);

            ui->pushButton_repairDatabase->setEnabled(false);
            calendarEmptyStateLabel->show();

            return;
        }
        calendarEmptyStateLabel->hide();
        calendarEditor->setEnabled(true);
        classificationsListView->setEnabled(true);
        classificationEditor->setEnabled(true);
        ui->lineEdit_calendarName->setEnabled(true);
        calendarTableModel->setCalendar(actualCalendar);
        calendarEditor->setSave(simulationSave);
        calendarEditor->setClassificationsList(&actualCalendar->getClassificationsReference());
        calendarEditor->updateTable();
        ui->pushButton_repairDatabase->setEnabled(!simulationSave->getHillsReference().isEmpty());
        ui->pushButton_repairDatabase->setToolTip(tr("Sprawdź i napraw powiązania w aktualnym zapisie"));
        ui->lineEdit_calendarName->setText(actualCalendar->getName());
        classificationsListView->setClassifications(&actualCalendar->getClassificationsReference());
        classificationsListView->setupListModel();
        highlightActualCalendar();
    });
    connectCalendarEditorSignals();
    highlightActualCalendar();

    autosaveTimer=new QTimer(this);
    autosaveTimer->setObjectName("seasonAutosaveTimer");
    autosaveTimer->setSingleShot(true);
    autosaveTimer->setInterval(15000);
    connect(autosaveTimer,&QTimer::timeout,this,[this]{
        if(simulationSave->getAutosaveEnabled() && hasUnsavedSeasonChanges())saveSeasonChanges();
    });
    connect(calendarEditor,&CalendarEditorWidget::changed,this,&SimulationSaveManagerWindow::markSeasonChanged);
    connect(athleteDraft,&SimulationProfileDraft::changed,this,[this]{if(!loadingProfileDraft)markSeasonChanged();});
    connect(hillDraft,&SimulationProfileDraft::changed,this,[this]{if(!loadingProfileDraft)markSeasonChanged();});
    connect(jumperEditor,&JumperEditorWidget::submitted,this,&SimulationSaveManagerWindow::markSeasonChanged);
    connect(hillEditor,&HillEditorWidget::submitted,this,&SimulationSaveManagerWindow::markSeasonChanged);
    connect(rulesEditor,&CompetitionRulesEditorWidget::submitted,this,&SimulationSaveManagerWindow::markSeasonChanged);
    connect(classificationEditor,&ClassificationEditorWidget::submitted,this,&SimulationSaveManagerWindow::markSeasonChanged);
    connect(this,&SimulationSaveManagerWindow::actualCalendarChanged,this,&SimulationSaveManagerWindow::markSeasonChanged);
    for(auto *list:{jumpersListView,hillsListView,rulesListView,classificationsListView,calendarsListView,jumpersListsListView}){
        connect(list,&DatabaseItemsListView::insert,this,&SimulationSaveManagerWindow::markSeasonChanged);
        connect(list,&DatabaseItemsListView::remove,this,&SimulationSaveManagerWindow::markSeasonChanged);
        connect(list,&DatabaseItemsListView::up,this,&SimulationSaveManagerWindow::markSeasonChanged);
        connect(list,&DatabaseItemsListView::down,this,&SimulationSaveManagerWindow::markSeasonChanged);
    }
    seasonRosterEditor=new QuickRoster(this,this);
    if(!simulationSave->getJumpersLists().isEmpty())selectRoster(simulationSave->getJumpersLists().first().getId());
    lastActiveRosterId=activeRosterId();
    auto rosterCatalogChanged=[this]{
        if(lastActiveRosterId!=QStringLiteral("-1") && activeRosterId()==QStringLiteral("-1"))rosterNoticeText=tr("Usunięto aktywną listę. Wybrano wszystkich zawodników.");
        lastActiveRosterId=activeRosterId();
        for(auto &season:simulationSave->getSeasonsReference())for(auto *calendar:season.getCalendarsReference()){
            if(!calendar || calendar->jumpersListId().isEmpty())continue;
            bool exists=false;for(const auto &list:simulationSave->getJumpersListsReference())if(list.getId()==calendar->jumpersListId())exists=true;
            if(!exists)calendar->setJumpersListId(QString());
        }
        if(SimulationSave::activeRosterFeatureEnabled() && simulationSave->activeJumpersListId().isEmpty())simulationSave->setActiveJumpersListId(QString());
        if(editedRosterId.isEmpty() && !simulationSave->getJumpersLists().isEmpty())selectRoster(simulationSave->getJumpersLists().first().getId());
        publishRosters();
    };
    connect(jumpersListsListView,&DatabaseItemsListView::insert,this,rosterCatalogChanged);
    connect(jumpersListsListView,&DatabaseItemsListView::remove,this,rosterCatalogChanged);
    connect(jumpersListsListView,&DatabaseItemsListView::up,this,rosterCatalogChanged);
    connect(jumpersListsListView,&DatabaseItemsListView::down,this,rosterCatalogChanged);

    updateResponsiveLayout(width());
    ResponsiveWindowUtils::manageWindowGeometry(this, "SimulationSaveManagerWindow");
}

bool SimulationSaveManagerWindow::autoFormNoticeVisible() const
{
    return simulationSave->formEngine().enabled && !QSettings().value("onboarding/autoFormNoticeDismissed",false).toBool();
}
void SimulationSaveManagerWindow::dismissAutoFormNotice(bool disable)
{
    if(disable) {
        setProperty("disableAutoFormFromNotice",true);
        if(auto *toggle=findChild<QCheckBox *>("automaticFormEnabled"))toggle->setChecked(false);
        setProperty("disableAutoFormFromNotice",false);
        if(simulationSave->formEngine().enabled)return;
    }
    QSettings().setValue("onboarding/autoFormNoticeDismissed",true);
    emit autoFormNoticeChanged();
}

bool SimulationSaveManagerWindow::autosaveEnabled() const { return simulationSave->getAutosaveEnabled(); }

// The save's long-standing "show-form" flag: hides the form on the season athlete card and the
// form of the day next to jumps. The competition screen reads it from the application property.
bool SimulationSaveManagerWindow::formHidden() const { return !simulationSave->getShowForm(); }

void SimulationSaveManagerWindow::setFormHidden(bool hidden)
{
    if(hidden==formHidden())return;
    simulationSave->setShowForm(!hidden);qApp->setProperty("seasonFormHidden",hidden);
    saveSimulationSettings();refreshProfileDrafts();emit formHiddenChanged();
}

void SimulationSaveManagerWindow::setAutosaveEnabled(bool enabled)
{
    if(enabled==simulationSave->getAutosaveEnabled())return;
    const bool previous=simulationSave->getAutosaveEnabled();
    const bool pending=autosaveTimer && autosaveTimer->isActive();
    simulationSave->setAutosaveEnabled(enabled);
    if(!simulationSave->saveToFile(UserDataPaths::path("Saves/"))){
        simulationSave->setAutosaveEnabled(previous);
        if(pending && previous && autosaveTimer)autosaveTimer->start();
    } else if(autosaveTimer)autosaveTimer->stop();
    emit autosaveEnabledChanged();
}

void SimulationSaveManagerWindow::markSeasonChanged()
{
    ++seasonRevision;
    if(autosaveTimer && simulationSave->getAutosaveEnabled())autosaveTimer->start();
}

QVariantList SimulationSaveManagerWindow::rosterEntries() const {
    QVariantList entries;
    for(const auto &list:simulationSave->getJumpersLists()){
        QSet<QString> countries;for(auto *jumper:list.getJumpers())if(jumper)countries.insert(jumper->getCountryCode());
        entries.append(QVariantMap{{"id",list.getId()},{"name",list.getName()},{"count",list.getJumpers().size()},{"countries",countries.size()},{"active",simulationSave->activeJumpersListId()==list.getId()},{"editing",editedRosterId==list.getId()}});
    }
    return entries;
}
QString SimulationSaveManagerWindow::editingRosterName() const {
    for(const auto &list:simulationSave->getJumpersLists())if(list.getId()==editedRosterId)return list.getName();return {};
}
QObject *SimulationSaveManagerWindow::rosterEditor() const {return seasonRosterEditor;}
void SimulationSaveManagerWindow::publishRosters() {
    if(rosterPublishPending)return;rosterPublishPending=true;
    QTimer::singleShot(0,this,[this]{
        rosterPublishPending=false;
        bool exists=false;for(const auto &list:simulationSave->getJumpersLists())if(list.getId()==editedRosterId)exists=true;
        if(!exists){editedRosterId=simulationSave->getJumpersLists().isEmpty()?QString():simulationSave->getJumpersLists().first().getId();if(seasonRosterEditor)seasonRosterEditor->setSeasonRoster(editedRosterId);}
        if(auto *model=jumpersListsListView->getListModel();model && model->rowCount()>0)emit model->dataChanged(model->index(0,0),model->index(model->rowCount()-1,0));
        emit rosterChoicesChanged();
    });
}
QString SimulationSaveManagerWindow::createRoster() {
    QString name=tr("Nowa lista");int suffix=2;
    auto used=[&](const QString &text){for(const auto &list:simulationSave->getJumpersLists())if(list.getName().compare(text,Qt::CaseInsensitive)==0)return true;return false;};
    while(used(name))name=tr("Nowa lista %1").arg(suffix++);
    SaveJumpersList list(name);auto *model=qobject_cast<JumpersListsListModel *>(jumpersListsListView->getListModel());
    if(!model || !model->insertList(model->rowCount(),list))return {};
    selectRoster(list.getId());markSeasonChanged();publishRosters();openRosterWorkspace(list.getId());return list.getId();
}
bool SimulationSaveManagerWindow::selectRoster(const QString &id) {
    bool found=false;for(const auto &list:simulationSave->getJumpersLists())if(list.getId()==id)found=true;
    if(!found)return false;if(editedRosterId==id)return true;
    editedRosterId=id;if(seasonRosterEditor)seasonRosterEditor->setSeasonRoster(id);publishRosters();return true;
}
bool SimulationSaveManagerWindow::renameRoster(const QString &id,const QString &name) {
    const auto cleaned=name.trimmed();if(cleaned.isEmpty())return false;
    for(auto &list:simulationSave->getJumpersListsReference())if(list.getId()==id){if(list.getName()!=cleaned){list.setName(cleaned);markSeasonChanged();}publishRosters();return true;}
    return false;
}
bool SimulationSaveManagerWindow::removeRoster(const QString &id) {
    auto &lists=simulationSave->getJumpersListsReference();int row=-1;for(int i=0;i<lists.size();++i)if(lists[i].getId()==id){row=i;break;}if(row<0)return false;
    removedRoster=lists[row];removedRosterIndex=row;removedRosterWasActive=simulationSave->activeJumpersListId()==id;removedRosterCalendars.clear();
    auto *model=qobject_cast<JumpersListsListModel *>(jumpersListsListView->getListModel());if(!model || !model->removeRow(row)){removedRoster.reset();return false;}
    if(removedRosterWasActive){simulationSave->setActiveJumpersListId(QString());rosterNoticeText=tr("Usunięto aktywną listę. Wybrano wszystkich zawodników.");}
    for(auto &season:simulationSave->getSeasonsReference())for(auto *calendar:season.getCalendarsReference())if(calendar && calendar->jumpersListId()==id){removedRosterCalendars.insert(calendar->getIDStr());calendar->setJumpersListId(QString());}
    if(editedRosterId==id){editedRosterId=lists.isEmpty()?QString():lists[qMin(row,int(lists.size())-1)].getId();if(seasonRosterEditor)seasonRosterEditor->setSeasonRoster(editedRosterId);}
    lastActiveRosterId=activeRosterId();markSeasonChanged();publishRosters();return true;
}
bool SimulationSaveManagerWindow::restoreRoster() {
    if(!removedRoster)return false;
    for(const auto &list:simulationSave->getJumpersLists())if(list.getId()==removedRoster->getId())return false;
    auto *model=qobject_cast<JumpersListsListModel *>(jumpersListsListView->getListModel());const auto list=*removedRoster;
    if(!model || !model->insertList(qBound(0,removedRosterIndex,model->rowCount()),list))return false;
    if(removedRosterWasActive && simulationSave->activeJumpersListId().isEmpty())simulationSave->setActiveJumpersListId(list.getId());
    for(auto &season:simulationSave->getSeasonsReference())for(auto *calendar:season.getCalendarsReference())if(calendar && removedRosterCalendars.contains(calendar->getIDStr()) && calendar->jumpersListId().isEmpty())calendar->setJumpersListId(list.getId());
    removedRoster.reset();removedRosterCalendars.clear();rosterNoticeText.clear();lastActiveRosterId=activeRosterId();selectRoster(list.getId());markSeasonChanged();publishRosters();return true;
}
void SimulationSaveManagerWindow::openRosterWorkspace(const QString &id) {
    if(!id.isEmpty())selectRoster(id);
    for(int i=0;i<ui->toolBox->count();++i)if(ui->toolBox->widget(i)->isAncestorOf(jumpersListsListView)){ui->toolBox->setCurrentIndex(i);emit rosterWorkspaceRequested(i);break;}
}
void SimulationSaveManagerWindow::setRosterMembers(const QString &id,const QVector<Jumper *> &members) {
    QSet<Jumper *> allowed;for(auto *actor:simulationSave->getJumpers())allowed.insert(actor);for(auto *actor:members)if(!allowed.contains(actor))return;
    for(auto &list:simulationSave->getJumpersListsReference())if(list.getId()==id){if(list.getJumpers()!=members){list.setJumpers(members);markSeasonChanged();publishRosters();}return;}
}
void SimulationSaveManagerWindow::setRosterCountryLimits(const QString &id,const QMap<QString,int> &limits) {
    for(auto &list:simulationSave->getJumpersListsReference())if(list.getId()==id){if(list.getCountryLimits()!=limits){list.setCountryLimits(limits);markSeasonChanged();publishRosters();}return;}
}

QVariantList SimulationSaveManagerWindow::rosterChoices() const
{
    QVariantList choices;
    choices.append(QVariantMap{{"id",QStringLiteral("-1")},{"label",tr("Wszyscy zawodnicy (%1)").arg(simulationSave->getJumpersReference().size())}});
    for(const auto &list:simulationSave->getJumpersListsReference())
        choices.append(QVariantMap{{"id",list.getId()},{"label",list.getJumpers().isEmpty()?tr("%1 (wszyscy)").arg(list.getName()):QStringLiteral("%1 (%2)").arg(list.getName()).arg(list.getJumpers().size())}});
    return choices;
}

QString SimulationSaveManagerWindow::activeRosterId() const
{
    const auto id=simulationSave->activeJumpersListId();return id.isEmpty()?QStringLiteral("-1"):id;
}

bool SimulationSaveManagerWindow::selectActiveRoster(const QString &id)
{
    if(id==activeRosterId())return true;
    if(!simulationSave->setActiveJumpersListId(id))return false;
    if(auto *model=jumpersListsListView->getListModel();model && model->rowCount()>0)
        emit model->dataChanged(model->index(0,0),model->index(model->rowCount()-1,0));
    rosterNoticeText.clear();lastActiveRosterId=activeRosterId();
    markSeasonChanged();publishRosters();return true;
}

void SimulationSaveManagerWindow::updateResponsiveLayout(int windowWidth)
{
    const bool useCompactLayout = windowWidth < 700;
    const bool wrapHeaderActions = windowWidth < 900;
    if(useCompactLayout == compactLayout && wrapHeaderActions == headerActionsWrapped)
        return;

    compactLayout = useCompactLayout;
    headerActionsWrapped = wrapHeaderActions;
    ui->gridLayout_header->removeWidget(ui->pushButton_formGenerator);
    ui->gridLayout_header->removeWidget(ui->pushButton);
    ui->gridLayout_header->removeWidget(ui->pushButton_saveToFile);
    ui->gridLayout_header->removeWidget(ui->pushButton_saveAsCopy);
    ui->gridLayout_header->removeWidget(ui->pushButton_repairDatabase);
    if(headerActionsWrapped)
    {
        ui->gridLayout_header->addWidget(ui->pushButton_formGenerator, 1, 0);
        ui->gridLayout_header->addWidget(ui->pushButton, 1, 1);
        ui->gridLayout_header->addWidget(ui->pushButton_saveToFile, 2, 0);
        ui->gridLayout_header->addWidget(ui->pushButton_saveAsCopy, 2, 1);
        ui->gridLayout_header->addWidget(ui->pushButton_repairDatabase, 2, 2);
    }
    else
    {
        ui->gridLayout_header->addWidget(ui->pushButton_formGenerator, 1, 0);
        ui->gridLayout_header->addWidget(ui->pushButton, 1, 1);
        ui->gridLayout_header->addWidget(ui->pushButton_saveToFile, 1, 2);
        ui->gridLayout_header->addWidget(ui->pushButton_saveAsCopy, 1, 3);
        ui->gridLayout_header->addWidget(ui->pushButton_repairDatabase, 1, 4);
    }
    ui->splitter_manager->setOrientation(compactLayout ? Qt::Vertical : Qt::Horizontal);
    if(compactLayout)
        ui->splitter_manager->setSizes({qMax(260, height() * 2 / 3), 180});
    else
        ui->splitter_manager->setSizes({qMax(700, windowWidth - 300), 300});
}

void SimulationSaveManagerWindow::resizeEvent(QResizeEvent *event)
{
    QDialog::resizeEvent(event);
    updateResponsiveLayout(event->size().width());
}

void SimulationSaveManagerWindow::showClassificationApperanceWindowAfterListClick(const QModelIndex &index, Classification * classification)
{
    // A team row already opens the contribution breakdown in ClassificationResultsTableView;
    // opening this window as well showed a second dialog after the first one was closed.
    if(!classification || classification->getClassificationType()==Classification::Team)return;
    if(index.column() == 1)
    {
         ApperanceInClassificationWindow * window = new ApperanceInClassificationWindow(this);
         if(classification->getClassificationType() == Classification::Individual){
             Jumper * jumper = classification->getResultByIndex(index.row())->getJumper();
             window->setJumper(jumper);
         }
         else{
             QString teamCode = classification->getResultByIndex(index.row())->getTeamCode();
             window->setTeamCode(teamCode);
         }
         window->setClassification(classification);

         Season * classificationSeason = nullptr;
         for(auto & season : simulationSave->getSeasonsReference())
         {
             for(auto & cal : season.getCalendarsReference())
             {
                 for(auto & classification : cal->getClassificationsReference())
                     if(classification == window->getClassification())
                         classificationSeason = &season;
             }
         }
         window->setSeason(classificationSeason);

         if(classification->getClassificationType() == Classification::Individual){
             QHash<Jumper *, QHash<CompetitionInfo *, int>> archiveResults; //Tu są pozycje danego zawodnika z danych etapów klasyfikacji. 
             archiveResults = classification->constructJumpersArchiveResults(classificationSeason, classificationSeason->getCalendarsReference()[ui->comboBox_archiveCalendar->currentIndex()]);
             window->setArchiveResults(archiveResults.value(window->getJumper())); //Daliśmy do windowa informacje o pozycjach Kamila Stocha w różnych etapach klasyfikacji
         }
         else{
             QHash<QString, QHash<CompetitionInfo *, int>> archiveResults;
             archiveResults = classification->constructTeamsArchiveResults(classificationSeason, classificationSeason->getCalendarsReference()[ui->comboBox_archiveCalendar->currentIndex()]);
             window->setArchiveResults(archiveResults.value(window->getTeamCode()));
        }
         window->fillWindow();

         if(window->exec() == QDialog::Accepted){

         }
    }
}

DatabaseItemsListView *SimulationSaveManagerWindow::getCalendarsListView() const
{
    return calendarsListView;
}

void SimulationSaveManagerWindow::focusCalendarTab(bool create,bool addCompetition)
{
    ui->toolBox->setCurrentIndex(3);
    calendarsListView->getListView()->setFocus();
    emit calendarRequested(create,addCompetition);
}

void SimulationSaveManagerWindow::setCalendarsListView(DatabaseItemsListView *newCalendarsListView)
{
    calendarsListView = newCalendarsListView;
}

SimulationSaveManagerWindow::~SimulationSaveManagerWindow()
{
    qApp->setProperty("seasonFormHidden",false);
    if(autosaveTimer && hasUnsavedSeasonChanges() && simulationSave->getAutosaveEnabled()){
        autosaveTimer->stop();
        saveSeasonChanges();
    }
    delete ui;
}

void SimulationSaveManagerWindow::setEditingCalendar(SeasonCalendar *calendar) {
    if(calendar && !simulationSave->getActualSeason()->getCalendarsReference().contains(calendar))return;
    if(editingCalendar==calendar){highlightActualCalendar();refreshCalendarState();return;}editingCalendar=calendar;emit editingCalendarChanged();refreshCalendarState();
}
void SimulationSaveManagerWindow::activateEditingCalendar() {
    if(!editingCalendar)return;
    simulationSave->getActualSeason()->setActualCalendar(editingCalendar);emit actualCalendarChanged();
}
void SimulationSaveManagerWindow::refreshCalendarState() {
    if(simulationSave && simulationSave->getActualSeason())simulationSave->getActualSeason()->synchronizeClassificationYears();
    if(editingCalendar){
        editingCalendar->updateCompetitionsQualifyingCompetitions();int boundary=0;
        const auto &events=editingCalendar->getCompetitionsReference();
        while(boundary<events.size() && (events[boundary]->getPlayed()||events[boundary]->getCancelled()))++boundary;
        calendarTableModel->setDontModifyBefore(boundary);
    }
    if(editingCalendar && classificationsListView) {
        if(classificationsListView->getListModel()->rowCount()!=editingCalendar->getClassificationsReference().size())classificationsListView->setupListModel();
        else emit classificationsListView->getListModel()->dataChanged(classificationsListView->getListModel()->index(0,0),classificationsListView->getListModel()->index(classificationsListView->getListModel()->rowCount()-1,0));
    }
    simulationSave->updateNextCompetitionIndex();fillNextCompetitionInformations();updateCompetitionConfigButton();setupClassificationsComboBox();
    syncArchiveCalendars();
    emit calendarTableModel->dataChanged(calendarTableModel->index(0,0),calendarTableModel->index(calendarTableModel->rowCount()-1,9));
}
void SimulationSaveManagerWindow::connectCalendarEditorSignals()
{
    connect(calendarEditor,&CalendarEditorWidget::changed,this,&SimulationSaveManagerWindow::refreshCalendarState);
    connect(calendarEditor,&CalendarEditorWidget::calendarPresetLoaded,this,[this]{
        classificationEditor->setClassification(nullptr);classificationEditor->hide();classificationsListView->setLastDoubleClickedIndex(-1);
        classificationsListView->setClassifications(editingCalendar?&editingCalendar->getClassificationsReference():&emptyClassifications);classificationsListView->setupListModel();refreshCalendarState();
    });
}

void SimulationSaveManagerWindow::highlightActualCalendar()
{
    SeasonCalendar *actualCalendar = editingCalendar;
    if(actualCalendar == nullptr || calendarsListView->getListModel() == nullptr)
        return;

    const int row = simulationSave->getActualSeason()->getCalendarsReference().indexOf(actualCalendar);
    if(row < 0)
        return;

    const QModelIndex index = calendarsListView->getListModel()->index(row);
    QItemSelectionModel *selectionModel = calendarsListView->getListView()->selectionModel();
    selectionModel->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    calendarsListView->getListView()->scrollTo(index);
}

void SimulationSaveManagerWindow::showJumperAndHillsEditingHelp()
{
    if(GlobalAppSettings::get()->getShowSeasonJumpersAndHillsHelp() == true){
    QMessageBox box;
    box.setWindowTitle(tr("Edycja zawodników i skoczni"));
    box.setText(tr("BARDZO WAŻNE: Zawodników i skoczni które dodano, nie można już później usunąć. Bądź ostrożny podczas dodawania!"));
    QAbstractButton *pButtonDontShow = box.addButton(tr("Nie pokazuj ponownie"), QMessageBox::ActionRole);
    box.setStandardButtons(QMessageBox::Ok);
    box.setDefaultButton(QMessageBox::Ok);
    box.exec();
    if(box.clickedButton() == pButtonDontShow)
    {
        GlobalAppSettings::get()->setShowSeasonJumpersAndHillsHelp(false);
        GlobalAppSettings::get()->writeToJson();
    }
    }
}

void SimulationSaveManagerWindow::fillNextCompetitionInformations()
{
    emit chronologyChanged();
    if(auto *automaticForm=findChild<QCheckBox *>("automaticFormEnabled")){
        if(simulationSave->formEngine().enabled && (!simulationSave->getActualSeason() || !simulationSave->getActualSeason()->getDatesEnabled() || simulationSave->getEngineVersion()!=2)){
            QString error;simulationSave->formEngine().setEnabled(false,false,error);
        }
        QSignalBlocker blocker(automaticForm);automaticForm->setChecked(simulationSave->formEngine().enabled);
        automaticForm->setEnabled(simulationSave->getEngineVersion()==2 && simulationSave->getActualSeason() && simulationSave->getActualSeason()->getDatesEnabled());
    }
    if(auto *cancel=findChild<QPushButton *>("pushButton_cancelNextCompetition")){
        auto *next=simulationSave->getNextCompetition();cancel->setEnabled(next && !next->getPlayed() && !next->getCancelled());
    }

    {QSignalBlocker guard(ui->checkBox_calendarDates);auto *season=simulationSave->getActualSeason();ui->checkBox_calendarDates->setChecked(season->getDatesEnabled());ui->checkBox_calendarDates->setEnabled(!season->hasStarted());}
    if(simulationSave->getActualSeason() != nullptr
        && simulationSave->getActualSeason()->getActualCalendar() != nullptr)
        simulationSave->getActualSeason()->getActualCalendar()->normalizeCompetitionEvents();
    simulationSave->updateNextCompetitionIndex();
    SeasonCalendar * calendar = simulationSave->getActualSeason()->getActualCalendar();
    CompetitionInfo * next = simulationSave->getNextCompetition();
    if(calendar != nullptr && next != nullptr && next->getHill() != nullptr){
        int competitionIndex = calendar->getCompetitionsReference().indexOf(next);
        QString text = QString::number(competitionIndex + 1) + ". " + next->getHill()->getName() + " HS" + QString::number(next->getHill()->getHSPoint());
        if(simulationSave->getActualSeason()->getDatesEnabled() && next->getScheduledDate().isValid())text += " · " + next->getScheduledDate().toString("dd.MM.yyyy");
        ui->label_nextCompetitionIndexAndHill->setText(text);
        ui->label_hillFlag->setPixmap(CountryFlagsManager::getFlagPixmap(next->getHill()->getCountryCode().toLower()).scaled(ui->label_hillFlag->size()));
        switch(next->getSerieType())
        {
        case CompetitionInfo::Competition:
            ui->label_serieTypeAndTrainingIndex->setText(tr("Konkurs"));
            break;
        case CompetitionInfo::Qualifications:
            ui->label_serieTypeAndTrainingIndex->setText(tr("Kwalifikacje"));
            break;
        case CompetitionInfo::TrialRound:
            ui->label_serieTypeAndTrainingIndex->setText(tr("Seria próbna"));
            break;
        case CompetitionInfo::Training:
        {
            int trainingIndex = calendar->getTrainingNumber(next);
            if(trainingIndex < 0)
                trainingIndex = 1;
            ui->label_serieTypeAndTrainingIndex->setText(tr("Trening ") + QString::number(trainingIndex));
            break;
        }
        }

        emit calendarTableModel->dataChanged(calendarTableModel->index(0, 0), calendarTableModel->index(calendarTableModel->rowCount() - 1, calendarTableModel->columnCount() - 1));
    }
    else{
        ui->label_nextCompetitionIndexAndHill->setText(QObject::tr("BRAK"));
        ui->label_hillFlag->setText("");
        ui->label_serieTypeAndTrainingIndex->setText("");
    }
}

SeasonCalendar *SimulationSaveManagerWindow::overviewStandingsCalendar() const
{
    const auto *season=simulationSave->getActualSeason();
    if(!season)return nullptr;
    auto *active=season->getActualCalendar();
    if(active && !active->getClassificationsReference().isEmpty())return active;
    if(simulationSave->getNextCompetition() || !checkSeasonEnd())return active;

    for(auto *calendar:season->getCalendars()) {
        if(!calendar)continue;
        for(const auto *ranking:calendar->getClassificationsReference()) {
            if(ranking && !ranking->getRankedResults().isEmpty())return calendar;
        }
    }
    return active;
}

void SimulationSaveManagerWindow::setupClassificationsComboBox()
{
    if(simulationSave && simulationSave->getActualSeason())simulationSave->getActualSeason()->synchronizeClassificationYears();
    auto *previous=classificationResultsTableView?classificationResultsTableView->getClassification():nullptr;
    disconnectComboBox();ui->comboBox_classifications->clear();auto *active=overviewStandingsCalendar();
    if(active){for(auto *entry:active->getClassificationsReference())ui->comboBox_classifications->addItem(entry->getName());const int row=active->getClassificationsReference().indexOf(previous);ui->comboBox_classifications->setCurrentIndex(row>=0?row:ui->comboBox_classifications->count()>0?0:-1);}
    connectComboBox();if(classificationResultsTableView)whenClassificationsComboBoxIndexChanged(ui->comboBox_classifications->currentIndex());
}

void SimulationSaveManagerWindow::connectComboBox()
{
    connect(ui->comboBox_classifications, qOverload<int>(&QComboBox::currentIndexChanged), this, &SimulationSaveManagerWindow::whenClassificationsComboBoxIndexChanged);
}

void SimulationSaveManagerWindow::disconnectComboBox()
{
    disconnect(ui->comboBox_classifications, qOverload<int>(&QComboBox::currentIndexChanged), this, &SimulationSaveManagerWindow::whenClassificationsComboBoxIndexChanged);
}

void SimulationSaveManagerWindow::setupNextSeasonConfigButton()
{
    ui->pushButton_competitionConfig->setText(tr("Konfiguruj nowy sezon"));
    ui->pushButton_competitionConfig->setToolTip(QString());
    ui->pushButton_competitionConfig->setEnabled(true);
}

void SimulationSaveManagerWindow::updateCompetitionConfigButton()
{
    SeasonCalendar *calendar = simulationSave->getActualSeason()->getActualCalendar();
    if(calendar == nullptr)
    {
        ui->pushButton_competitionConfig->setText(simulationSave->getActualSeason()->getCalendarsReference().isEmpty()?tr("Utwórz kalendarz"):tr("Wybierz aktywny kalendarz"));
        ui->pushButton_competitionConfig->setToolTip(tr("Przejdź do karty Kalendarz"));
        ui->pushButton_competitionConfig->setEnabled(true);
    }
    else if(calendar->getCompetitionsReference().isEmpty())
    {
        ui->pushButton_competitionConfig->setText(tr("Dodaj konkurs w kalendarzu"));
        ui->pushButton_competitionConfig->setToolTip(tr("Dodaj konkurs w aktualnym kalendarzu"));
        ui->pushButton_competitionConfig->setEnabled(true);
    }
    else if(SeasonChronology::inspect(simulationSave->getActualSeason(),simulationSave->getNextCompetition()).blocked()) {
        ui->pushButton_competitionConfig->setText(tr("Zablokowane — kolejność wydarzeń"));
        ui->pushButton_competitionConfig->setToolTip(chronology().value("message").toString());
        ui->pushButton_competitionConfig->setEnabled(false);
    }
    else if(!CalendarDateValidation::issues(calendar,simulationSave->getActualSeason()->getDatesEnabled()).isEmpty()) {
        ui->pushButton_competitionConfig->setText(tr("Popraw daty w kalendarzu"));
        ui->pushButton_competitionConfig->setToolTip(tr("Popraw błędy dat przed rozpoczęciem konkursu."));
        ui->pushButton_competitionConfig->setEnabled(false);
    }
    else if(auto *next=simulationSave->getNextCompetition(); next && calendar->getMainCompetitionForEvent(next) && calendar->getMainCompetitionForEvent(next)->getPendingAdvancementCompetition()) {
        ui->pushButton_competitionConfig->setText(tr("Popraw kolejność kwalifikacji"));ui->pushButton_competitionConfig->setToolTip(tr("Źródło kwalifikacji musi poprzedzać konkurs. Powiązanie zostało zachowane."));ui->pushButton_competitionConfig->setEnabled(false);
    }
    else if(simulationSave->getNextCompetition() != nullptr)
    {
        ui->pushButton_competitionConfig->setText(simulationSave->getNextCompetition()->paused.isEmpty()?tr("Konfiguruj konkurs"):tr("Wznów konkurs"));
        ui->pushButton_competitionConfig->setToolTip(QString());
        ui->pushButton_competitionConfig->setEnabled(true);
    }
    else if(checkSeasonEnd())
    {
        setupNextSeasonConfigButton();
    }
    else
    {
        ui->pushButton_competitionConfig->setText(tr("Wybierz kalendarz z konkursem"));
        ui->pushButton_competitionConfig->setToolTip(tr("Wybierz kalendarz zawierający nierozgrany konkurs"));
        ui->pushButton_competitionConfig->setEnabled(false);
    }
    if(auto *quick=findChild<QPushButton *>("quickSimulateNextCompetition"))
        quick->setEnabled(simulationSave->getNextCompetition() && !SeasonChronology::inspect(simulationSave->getActualSeason(),simulationSave->getNextCompetition()).blocked()
            && CalendarDateValidation::issues(calendar,simulationSave->getActualSeason()->getDatesEnabled()).isEmpty());

}

void SimulationSaveManagerWindow::configNextSeason()
{
    if(nextSeasonTransitionRunning || !simulationSave || !simulationSave->getActualSeason())return;
    QScopedValueRollback<bool> transition(nextSeasonTransitionRunning,true);
    if(!checkSeasonEnd()) {
        QMessageBox::information(this,tr("Nowy sezon"),tr("Najpierw rozegraj lub odwołaj pozostałe wydarzenia sezonu."));return;
    }
    const auto *previous=simulationSave->getActualSeason();
    const auto number=qint64(previous->getSeasonNumber())+1;
    QMessageBox dialog(QMessageBox::NoIcon,tr("Nowy sezon %1").arg(number),
        tr("Skoczkowie, ich forma, skocznie, zasady i listy pozostają. Wyniki poprzedniego sezonu znajdziesz w archiwum."),QMessageBox::NoButton,this);
    dialog.setObjectName("nextSeasonTransition");
    auto *repeat=new QCheckBox(tr("Powtórz kalendarze"),&dialog);repeat->setObjectName("nextSeasonRepeatCalendars");
    repeat->setChecked(!previous->getCalendars().isEmpty());repeat->setEnabled(!previous->getCalendars().isEmpty());dialog.setCheckBox(repeat);
    const auto updateSummary=[&] {
        dialog.setInformativeText(repeat->isChecked()
            ? tr("Konkursy i klasyfikacje bez wyników. Daty przesuniemy o rok.")
            : tr("Rozpoczniesz z pustym kalendarzem. Potem możesz wczytać preset lub dodać konkursy."));
    };
    connect(repeat,&QCheckBox::toggled,&dialog,updateSummary);updateSummary();
    auto *start=dialog.addButton(tr("Rozpocznij sezon %1").arg(number),QMessageBox::AcceptRole);start->setObjectName("nextSeasonStart");
    dialog.addButton(QMessageBox::Cancel);dialog.setDefaultButton(start);dialog.exec();
    if(dialog.clickedButton()!=start)return;
    Season season;QString error;
    try {
        if(!previous->prepareNext(repeat->isChecked(),season,error)) {
            QMessageBox::warning(this,tr("Nie można rozpocząć sezonu"),error);return;
        }
    } catch(const std::exception &failure) {
        QMessageBox::warning(this,tr("Nie można rozpocząć sezonu"),QString::fromUtf8(failure.what()));return;
    }
    // Leave the old editor before QVector growth can move the season value.
    setEditingCalendar(nullptr);
    QVector<SeasonCalendar *> detachedCalendars;
    calendarsListView->setCalendars(&detachedCalendars);calendarsListView->setupListModel();
    simulationSave->getSeasonsReference().append(season);
    simulationSave->setActualSeason(&simulationSave->getSeasonsReference().last());
    simulationSave->updateNextCompetitionIndex();
    calendarsListView->setCalendars(&simulationSave->getActualSeason()->getCalendarsReference());
    calendarsListView->setupListModel();
    setEditingCalendar(simulationSave->getActualSeason()->getActualCalendar());
    {
        const QSignalBlocker blocker(ui->comboBox_archiveSeason);
        ui->comboBox_archiveSeason->clear();
        for(const auto &entry:simulationSave->getSeasonsReference())ui->comboBox_archiveSeason->insertItem(0,QString::number(entry.getSeasonNumber()));
        ui->comboBox_archiveSeason->setCurrentIndex(0);
    }
    ui->label_seasonNumber->setText(QString::number(number));
    classificationResultsTableView->setClassification(nullptr);classificationResultsTableView->fillTable();
    setupClassificationsComboBox();syncArchiveCalendars();
    fillNextCompetitionInformations();refreshProfileDrafts();
    emit actualCalendarChanged();emit editingCalendarChanged();
    markSeasonChanged();
    if(simulationSave->getAutosaveEnabled())saveSeasonChanges();
}

bool SimulationSaveManagerWindow::checkSeasonEnd() const
{
    for(const auto *calendar:simulationSave->getActualSeason()->getCalendars()) {
        if(!calendar)continue;
        for(const auto *event:calendar->getCompetitions())
            if(SeasonChronology::pending(event))return false;
    }
    return true;
}

void SimulationSaveManagerWindow::whenClassificationsComboBoxIndexChanged(int index)
{
    if(!classificationResultsTableView)return;auto *active=overviewStandingsCalendar();
    Classification *entry=active && index>=0 && index<active->getClassificationsReference().size()?active->getClassificationsReference()[index]:nullptr;
    classificationResultsTableView->setClassification(entry);classificationResultsTableView->fillTable();
}

SimulationSave *SimulationSaveManagerWindow::getSimulationSave() const
{
    return simulationSave;
}

void SimulationSaveManagerWindow::on_pushButton_competitionConfig_clicked()
{
    const auto chronologyBlock=SeasonChronology::inspect(simulationSave->getActualSeason(),simulationSave->getNextCompetition());
    if(chronologyBlock.blocked()) {
        QMessageBox box(QMessageBox::Warning,tr("Zachowaj kolejność wydarzeń"),SeasonChronology::description(chronologyBlock),QMessageBox::NoButton,this);
        auto *go=box.addButton(tr("Przejdź do wydarzenia"),QMessageBox::AcceptRole);box.addButton(tr("Wróć"),QMessageBox::RejectRole);box.exec();
        if(box.clickedButton()==go)goToChronologyBlocker();return;
    }

    const auto dateIssues=CalendarDateValidation::issues(simulationSave->getActualSeason()->getActualCalendar(),simulationSave->getActualSeason()->getDatesEnabled());
    if(!dateIssues.isEmpty()){QMessageBox::warning(this,tr("Popraw daty w kalendarzu"),dateIssues.join("\n"));focusCalendarTab(false,true);return;}

    if(auto *active=simulationSave->getActualSeason()->getActualCalendar())if(auto *next=simulationSave->getNextCompetition())if(auto *main=active->getMainCompetitionForEvent(next);main && main->getPendingAdvancementCompetition())return;

    if(simulationSave->getActualSeason()->getActualCalendar() == nullptr)
    {
        const bool create=simulationSave->getActualSeason()->getCalendarsReference().isEmpty();focusCalendarTab(create,create);
        return;
    }

    if(simulationSave->getActualSeason()->getActualCalendar()->getCompetitionsReference().isEmpty()) {setEditingCalendar(simulationSave->getActualSeason()->getActualCalendar());focusCalendarTab(false,true);return;}

    if(checkSeasonEnd() == true)
    {
        configNextSeason();
    }
    else if(simulationSave->getNextCompetition() != nullptr){
        auto *next=simulationSave->getNextCompetition();
        auto *calendar=simulationSave->getActualSeason()->getActualCalendar();
        auto *owner=calendar->getMainCompetitionForEvent(next);
        if(auto *source=calendar->teamSquadLock(next);source && (next->getRules().getCompetitionType()!=CompetitionRules::Team || next->getRules().getJumpersInTeamCount()!=source->getRules().getJumpersInTeamCount())){
            QMessageBox::warning(this,tr("Składy są już ustalone"),tr("Przywróć liczbę zawodników w drużynie używaną w rozegranych kwalifikacjach lub próbnej."));focusCalendarTab(false,true);return;
        }
        if(next->getSerieType()==CompetitionInfo::TrialRound && owner && owner->getRules().getCompetitionType()==CompetitionRules::Team
            && (next->getRules().getCompetitionType()!=CompetitionRules::Team || next->getRules().getJumpersInTeamCount()!=owner->getRules().getJumpersInTeamCount()) && !next->getPlayed()) {
            QMessageBox repair(QMessageBox::Question,tr("Próbna przed konkursem drużynowym"),tr("Próbna musi mieć drużynowe zasady i taką samą liczbę zawodników w drużynie jak konkurs główny. Trening może pozostać indywidualny."),QMessageBox::Cancel,this);
            auto *convert=repair.addButton(tr("Dopasuj próbną do konkursu"),QMessageBox::AcceptRole);repair.exec();
            if(repair.clickedButton()!=convert)return;
            auto rules=next->getRules();rules.setCompetitionType(CompetitionRules::Team);rules.setJumpersInTeamCount(owner->getRules().getJumpersInTeamCount());next->setRules(rules);markSeasonChanged();
        }
        for(auto *target:calendar->getCompetitionsReference())if(target->getAdvancementCompetition()==next && (target->getRules().getCompetitionType()!=next->getRules().getCompetitionType() || target->getRules().getCompetitionType()==CompetitionRules::Team && target->getRules().getJumpersInTeamCount()!=next->getRules().getJumpersInTeamCount())){
            QMessageBox::warning(this,tr("Sprawdź kwalifikacje"),tr("Kwalifikacje i konkurs główny muszą mieć ten sam rodzaj oraz zgodną liczbę zawodników w drużynie."));focusCalendarTab(false,true);return;
        }
        // Do not serialize a partially running competition from an idle timer.
        // A batch saves once after its last event instead of before and after every event.
        if(autosaveTimer && batchSimulation)autosaveTimer->stop();
        else if(autosaveTimer && hasUnsavedSeasonChanges() && simulationSave->getAutosaveEnabled()){
            autosaveTimer->stop();
            if(!saveSeasonChanges())return;
        }
        if(!next->paused.isEmpty() && !batchSimulation && PausedCompetition::changedSince(next->paused,*next)) {
            QMessageBox box(QMessageBox::Question,tr("Wznów konkurs"),tr("Po zapisaniu konkursu zmieniono jego zasady albo skocznię. Wznowiony konkurs dokończysz na zasadach z dnia zapisu."),QMessageBox::NoButton,this);
            auto *go=box.addButton(tr("Wznów konkurs"),QMessageBox::AcceptRole);auto *again=box.addButton(tr("Zacznij od nowa"),QMessageBox::DestructiveRole);
            box.addButton(tr("Wróć"),QMessageBox::RejectRole);box.exec();
            if(box.clickedButton()==again)next->paused={};
            else if(box.clickedButton()!=go)return;
        }
        const CompetitionInfo beforeStart=*next;
        AutoForm::Checkpoint formCheckpoint(simulationSave->formEngine(),simulationSave->getJumpersReference());
        QString formError;
        if(!simulationSave->formEngine().update(next->getScheduledDate(),simulationSave->getJumpersReference(),simulationSave->getActualSeason()->getDatesEnabled(),formError)){
            QMessageBox::warning(this,tr("Automatyczna forma"),formError);return;
        }
        if(!batchSimulation)refreshProfileDrafts();
        // Put aside after one of its rounds: it goes on from there, without the preparation.
        const bool resuming=!next->paused.isEmpty();
        std::unique_ptr<CompetitionConfigWindow> configWindow;
        if(!resuming){configWindow=std::make_unique<CompetitionConfigWindow>(CompetitionConfigWindow::SeasonCompetition,this,simulationSave);configWindow->setModal(true);}

        if(configWindow && next->getRules().getCompetitionType()==CompetitionRules::Team && next->startListSortMode==0 && Classification::getSpecificTypeClassifications(simulationSave->getActualSeason()->getActualCalendar()->getClassificationsReference(), simulationSave->getNextCompetition()->getRulesPointer()->getCompetitionType()).count() > 0)
            configWindow->setClassificationsComboBoxIndex(1);

        if(configWindow && quickSimulation)QMetaObject::invokeMethod(configWindow.get(),"on_pushButton_submit_clicked",Qt::DirectConnection);
        if(resuming || (quickSimulation?configWindow->result():configWindow->exec()) == QDialog::Accepted)
        {
            CompetitionInfo * competition = simulationSave->getNextCompetition();
            int type = competition->getRulesPointer()->getCompetitionType();

            std::unique_ptr<AbstractCompetitionManager> managerOwner;
            std::unique_ptr<CompetitionManagerWindow> managerWindow;
            AbstractCompetitionManager * competitionManager = nullptr;
            if(resuming) {
                const auto saved=competition->paused;QString error;
                IdentifiableObjectsStorage storage;storage.add(simulationSave->getJumpersReference());storage.add(simulationSave->getHillsReference());
                managerOwner=PausedCompetition::restore(saved,*competition,storage,error);
                if(!managerOwner) {
                    formCheckpoint.restore();refreshProfileDrafts();
                    *competition=beforeStart;competition->getResultsReference().fixSingleResultsJumps();
                    QMessageBox::warning(this,tr("Nie można wznowić konkursu"),error+"\n"+tr("Możesz rozpocząć ten konkurs od nowa."));
                    return;
                }
                competitionManager=managerOwner.get();
                managerWindow=std::make_unique<CompetitionManagerWindow>(competitionManager,this);managerWindow->resume(saved,!quickSimulation);
                type=competition->getRulesPointer()->getCompetitionType();
            } else {
                for (auto & team : configWindow->getCompetitionTeamsReference())
                    Team::cutTeamJumpers(&team, competition->getRulesPointer()->getJumpersInTeamCount());

                if(type == CompetitionRules::Individual)
                    competitionManager = new IndividualCompetitionManager();
                else if(type == CompetitionRules::Team)
                    competitionManager = new TeamCompetitionManager();
                managerOwner.reset(competitionManager);

                if(competition->getQualifyingCompetitionsReference().count() > 0
                    && competition->getQualifyingCompetitionsReference()[0]->getRulesPointer()->getRoundsReference().isEmpty() == false)
                    competitionManager->setAltQualifiersLimit(competition->getQualifyingCompetitionsReference()[0]->getRulesPointer()->getRoundsReference()[0].getCount());

                competitionManager->setCompetitionInfo(competition);
                competitionManager->setCompetitionRules(competition->getRulesPointer());
                competitionManager->setResults(&competition->getResultsReference());
                competitionManager->setActualGate(configWindow->getStartingGateFromInput());
                competitionManager->setActualRound(1);
                if(type == CompetitionRules::Team)
                    static_cast<TeamCompetitionManager *>(competitionManager)->setActualGroup(1);
                competitionManager->setBaseDSQProbability(configWindow->getBaseDSQProbability());
                competitionManager->setWindGenerationSettings(configWindow->getWindGeneratorSettingsEditor()->getWindsGenerationSettingsFromInputs());

                if(type == CompetitionRules::Individual){
                    if(competition->getRulesPointer()->getRoundsReference().isEmpty() == false && competition->getRulesPointer()->getRoundsReference()[0].getKO())
                    {
                        competition->getRoundsKOGroupsReference().push_back(configWindow->getSeasonCompetitionGroups());
                        static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsKOGroupsReference().push_back(&competition->getRoundsKOGroupsReference().last());
                        static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().push_back(KOGroup::getJumpersFromGroups(&competition->getRoundsKOGroupsReference().first()));
                    }
                    else{
                        static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().push_back(configWindow->getSeasonCompetitionJumpers());
                        competition->getRoundsKOGroupsReference().push_back(QVector<KOGroup>());
                        static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsKOGroupsReference().push_back(&competition->getRoundsKOGroupsReference().last());
                    }
                    competition->setStartList(static_cast<IndividualCompetitionManager *>(competitionManager)->getRoundsJumpersReference().first());

                }
                else if(type == CompetitionRules::Team){
                    competition->setTeams(configWindow->getCompetitionTeamsReference());
                    static_cast<TeamCompetitionManager *>(competitionManager)->getRoundsTeamsReference().push_back(MyFunctions::convertToVectorOfPointers(&competition->getTeamsReference()));
                }

                if(type == CompetitionRules::Team)
                    dynamic_cast<TeamCompetitionManager *>(competitionManager)->setupStartListStatusesForActualRound(true);
                else
                    competitionManager->setupStartListStatusesForActualRound();
                competitionManager->setActualStartListIndex(0);
                competitionManager->getRoundsStartingGatesReference().push_back(competitionManager->getActualGate());

                managerWindow=std::make_unique<CompetitionManagerWindow>(competitionManager,this);managerWindow->allowPuttingAside();
                managerWindow->setInrunSnowGenerator(InrunSnowGenerator(configWindow->getInrunSnowGeneratorSettingsWidget()->getBase(), configWindow->getInrunSnowGeneratorSettingsWidget()->getDeviation()));
                if(configWindow->getWeatherSetup())
                    managerWindow->bindWeatherSetup(configWindow->getWeatherSetup(),QRandomGenerator::global()->generate64());
            }
            if(quickSimulation){
                managerWindow->setProperty("quickSeasonSimulation",true);
                managerWindow->setProperty("forceAutomaticGate",true);
                managerWindow->autoSimulateCompetition();
                managerWindow->done(competitionManager->checkCompetitionEnd()?QDialog::Accepted:QDialog::Rejected);
            }
            if((quickSimulation?managerWindow->result():managerWindow->exec()) != QDialog::Accepted){
                // Left for good: the event is as it was. Put aside: the saved rounds wait for it, the form stays at its date.
                const QJsonObject aside=managerWindow->stateAside();
                if(aside.isEmpty())formCheckpoint.restore();else {formCheckpoint.commit();simulationSave->getActualSeason()->markStarted();}
                refreshProfileDrafts();
                managerWindow.reset();managerOwner.reset();
                *competition=beforeStart;
                competition->getResultsReference().fixSingleResultsJumps();
                if(!aside.isEmpty())competition->paused=aside;
                simulationSave->updateNextCompetitionIndex();fillNextCompetitionInformations();
                markSeasonChanged();
                if(!aside.isEmpty()){if(autosaveTimer)autosaveTimer->stop();saveSeasonChanges();}
                return;
            }
            competition->paused={};
            if(type==CompetitionRules::Individual && competition->getSerieType()==CompetitionInfo::Competition
                && simulationSave->getEngineVersion()==2)
                recordNonStarterForms(*competition,*simulationSave,managerWindow->property("dayFormSeed"));
            simulationSave->getActualSeason()->markStarted();
            formCheckpoint.commit();if(!batchSimulation)refreshProfileDrafts();
            {
                competition->setPlayed(true);
                for(auto & classification : competition->getClassificationsReference())
                {
                    for(auto & competitionSingleResult : competition->getResultsReference().getResultsReference())
                    {
                        if(classification->getClassificationType() == Classification::Individual)
                        {
                            int count = 1;
                            if(competitionSingleResult.getTeam() != nullptr)
                                count = competitionSingleResult.getTeam()->getJumpersCount();

                            for(int i=0; i<count; i++)
                            {
                                Jumper * jumper = competitionSingleResult.getJumper();
                                if(competitionSingleResult.getTeam() != nullptr)
                                    jumper = competitionSingleResult.getTeam()->getJumpersReference()[i];

                                ClassificationSingleResult * classificationResult = classification->getResultOfIndividualJumper(jumper);
                                if(classificationResult == nullptr){
                                    classification->getResultsReference().push_back(classification->ownResult(std::make_unique<ClassificationSingleResult>(classification, jumper)));
                                    classificationResult = classification->getResultOfIndividualJumper(jumper);
                                }
                                if(MyFunctions::vectorContains(classificationResult->getCompetitionsResultsReference(), &competition->getResultsReference()) == false){
                                    classificationResult->getCompetitionsResultsReference().push_back(&competition->getResultsReference());
                                    classificationResult->updateSingleResults();

                                }
                            }
                        }
                        else if(classification->getClassificationType() == Classification::Team)
                        {
                            QString countryCode;
                            if(competitionSingleResult.getJumper() != nullptr)
                                countryCode = competitionSingleResult.getJumper()->getCountryCode();
                            else if(competitionSingleResult.getTeam() != nullptr)
                                countryCode = competitionSingleResult.getTeam()->getCountryCode();

                            ClassificationSingleResult * classificationResult = classification->getResultOfTeam(countryCode);
                            if(classificationResult == nullptr){
                                classification->getResultsReference().push_back(classification->ownResult(std::make_unique<ClassificationSingleResult>(classification, countryCode)));
                                classificationResult = classification->getResultOfTeam(countryCode);
                            }
                            if(MyFunctions::vectorContains(classificationResult->getCompetitionsResultsReference(), &competition->getResultsReference()) == false){
                                classificationResult->getCompetitionsResultsReference().push_back(&competition->getResultsReference());
                                classificationResult->updateSingleResults();

                            }
                        }
                    }
                    classification->updatePointsSums();
                    classification->sortInDescendingOrder();
                }
                if(batchSimulation){
                    // Views, profile drafts and the save file are refreshed once by finishSeasonEventsBatch().
                    competition->getResultsReference().fixSingleResultsJumps();
                    simulationSave->updateNextCompetitionIndex();
                    markSeasonChanged();
                    if(autosaveTimer)autosaveTimer->stop();
                } else {
                    if(ui->comboBox_classifications->count() > 0)
                        emit ui->comboBox_classifications->currentIndexChanged(ui->comboBox_classifications->currentIndex());
                    fixAllSingleResultsJumps();
                    simulationSave->updateNextCompetitionIndex();
                    refreshProfileDrafts();
                    fillNextCompetitionInformations();
                    updateArchive();
                    markSeasonChanged();
                    if(simulationSave->getAutosaveEnabled()){
                        if(autosaveTimer)autosaveTimer->stop();
                        saveSeasonChanges();
                    }
                }


                if(checkSeasonEnd())
                {
                    if(!batchSimulation)setupClassificationsComboBox();
                    if(!quickSimulation)QMessageBox::information(this, tr("Koniec sezonu"), tr("Sezon dobiegł końca! Aby skonfigurować kolejny sezon, wciśnij odpowiedni przycisk w oknie."), QMessageBox::Ok);
                    setupNextSeasonConfigButton();
                }
                else if(!quickSimulation && simulationSave->getNextCompetition() == nullptr)
                    QMessageBox::information(this, tr("Koniec kalendarza"), tr("Nie ma więcej zaplanowanych konkursów w tym kalendarzu. Czas na rozegranie konkursów z innych kalendarzy!"), QMessageBox::Ok);
            }
        } else {formCheckpoint.restore();refreshProfileDrafts();*next=beforeStart;simulationSave->updateNextCompetitionIndex();fillNextCompetitionInformations();}
    }
    else
    {
        QMessageBox::information(this, tr("Koniec kalendarza"), tr("Nie ma więcej zaplanowanych konkursów w tym kalendarzu. Czas na rozegranie konkursów z innych kalendarzy!"), QMessageBox::Ok);
    }
}

void SimulationSaveManagerWindow::on_pushButton_saveToFile_clicked()
{
    const auto block=SeasonChronology::inspect(simulationSave->getActualSeason(),simulationSave->getNextCompetition());
    if(block.stale || block.invalidDate || block.invalidOrder) {
        QMessageBox::warning(this,tr("Popraw kalendarz"),SeasonChronology::description(block));goToChronologyBlocker();return;
    }

    const auto dateIssues=CalendarDateValidation::issues(simulationSave->getActualSeason()->getActualCalendar(),simulationSave->getActualSeason()->getDatesEnabled());
    if(!dateIssues.isEmpty()){QMessageBox::warning(this,tr("Popraw daty w kalendarzu"),dateIssues.join("\n"));focusCalendarTab(false,true);return;}

    if(autosaveTimer)autosaveTimer->stop();
    if(saveSeasonChanges())
        QMessageBox::information(this, tr("Zapis do pliku"), tr("Pomyślnie zapisano aktualny zapis symulacji do pliku"), QMessageBox::Ok);
    else markSeasonChanged();
}

void SimulationSaveManagerWindow::on_pushButton_saveAsCopy_clicked()
{
    QString dir = QFileDialog::getExistingDirectory(this, tr("Otwórz folder"));
    if(dir.isEmpty())
        return;
    bool ok;
    QString name = QInputDialog::getText(this, tr("Nazwa kopii zapisu symulacji"), tr("Nazwa kopii"), QLineEdit::Normal, simulationSave->getName() + "copy", &ok);
    name = name.trimmed();
    if(!ok)
        return;
    if(name.isEmpty() || name.contains('/') || name.contains('\\'))
    {
        QMessageBox::warning(this, tr("Nieprawidłowa nazwa kopii"),
                             tr("Wpisz nazwę pliku, która nie zawiera ukośników."), QMessageBox::Ok);
        return;
    }
    if(!simulationSave->saveToFile(dir + "/", name))
        return;
    qDebug()<<"dir: "<<dir;
    qDebug()<<"name "<<name;
    QMessageBox::information(this, tr("Kopia zapisu symulacji"), tr("Pomyślnie zapisano kopię aktualnego zapisu symulacji do pliku"), QMessageBox::Ok);
}

void SimulationSaveManagerWindow::on_pushButton_repairDatabase_clicked()
{
    SeasonCalendar * calendar = simulationSave->getActualSeason()->getActualCalendar();
    if(calendar == nullptr || simulationSave->getHillsReference().isEmpty())
    {
        QMessageBox::warning(this, tr("Naprawa bazy danych"),
                             tr("Najpierw utwórz i wybierz kalendarz oraz upewnij się, że zapis zawiera co najmniej jedną skocznię."), QMessageBox::Ok);
        return;
    }

    if(QMessageBox::question(this, tr("Naprawa bazy danych"),
                             tr("Funkcja poprawi powiązania kalendarza, a następnie zapisze symulację. Kontynuować?"),
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    QProgressDialog dialog;
    dialog.setStyleSheet("QProgressDialog{background-color: white; color: black;}");
    dialog.setMinimum(0);
    dialog.setMaximum(11);
    dialog.setValue(0);
    dialog.setMinimumDuration(0);
    dialog.setWindowTitle(QObject::tr("Naprawia zapisów symulacji "));
    //dialog.setLabelText(QString(QObject::tr("Postęp naprawy zapisu symulacji: %1 z %2")).arg(QString::number(dialog.value())).arg(QString::number(dialog.maximum())));
    dialog.setWindowModality(Qt::WindowModal);
    dialog.show();

    calendar->fixCompetitionsClassifications();
    dialog.setValue(dialog.value() + 1);
    QCoreApplication::processEvents();
    calendar->fixAdvancementClassifications();
    dialog.setValue(dialog.value() + 1);
    QCoreApplication::processEvents();
    calendar->fixAdvancementCompetitions();
    dialog.setValue(dialog.value() + 1);
    QCoreApplication::processEvents();
    calendar->fixCompetitionsHills(&simulationSave->getHillsReference(), simulationSave->getHillsReference().first());
    dialog.setValue(dialog.value() + 1);
    QCoreApplication::processEvents();
    simulationSave->repairDatabase();
    dialog.setValue(dialog.value() + 1);
    QCoreApplication::processEvents();
    const bool saved = saveSeasonChanges();
    dialog.setValue(dialog.value() + 1);
    QCoreApplication::processEvents();

    if(saved)
        QMessageBox::information(this, tr("Naprawa bazy danych"), tr("Naprawiono bazę danych tego zapisu symulacji i zapisano do pliku."), QMessageBox::Ok);
}


void SimulationSaveManagerWindow::syncArchiveCalendars()
{
    const int index=ui->comboBox_archiveSeason->currentIndex();
    if(index<0 || index>=simulationSave->getSeasonsReference().size())return;
    auto *season=&simulationSave->getSeasonsReference()[simulationSave->getSeasonsReference().size()-1-index];
    const auto selected=ui->comboBox_archiveCalendar->currentData().toString();
    {
        const QSignalBlocker block(ui->comboBox_archiveCalendar);ui->comboBox_archiveCalendar->clear();
        for(auto *calendar:season->getCalendarsReference())ui->comboBox_archiveCalendar->addItem(calendar->getName(),calendar->getIDStr());
        int row=ui->comboBox_archiveCalendar->findData(selected);
        if(row<0)row=season==simulationSave->getActualSeason()?season->getCalendarsReference().indexOf(season->getActualCalendar()):0;
        ui->comboBox_archiveCalendar->setCurrentIndex(ui->comboBox_archiveCalendar->count()?qBound(0,row,ui->comboBox_archiveCalendar->count()-1):-1);
    }
    updateArchive();
}
void SimulationSaveManagerWindow::on_comboBox_archiveSeason_currentIndexChanged(int)
{
    syncArchiveCalendars();
}

void SimulationSaveManagerWindow::on_comboBox_archiveCalendar_currentIndexChanged(int index)
{
    updateArchive();
}

int SimulationSaveManagerWindow::pendingSeasonEventsCount() const
{
    auto *season=simulationSave->getActualSeason();if(!season)return 0;
    int remaining=0;
    for(auto *calendar:season->getCalendars())for(auto *event:calendar->getCompetitions())
        if(SeasonChronology::pending(event))++remaining;
    return remaining;
}

int SimulationSaveManagerWindow::simulateSeasonEvents(int count,QProgressDialog *progress)
{
    auto *season=simulationSave->getActualSeason();
    if(quickSimulation || count<=0 || !season)return 0;
    int done=0;
    {
        QScopedValueRollback<bool> quick(quickSimulation,true);
        QScopedValueRollback<bool> batch(batchSimulation,true);
        QElapsedTimer sinceRefresh;sinceRefresh.start();
        while(done<count && !(progress && progress->wasCanceled())) {
            CompetitionInfo *next=nullptr;SeasonCalendar *owner=nullptr;
            for(auto *calendar:season->getCalendars())for(auto *event:calendar->getCompetitions())if(SeasonChronology::pending(event)) {
                if(!next || (season->getDatesEnabled() && event->getScheduledDate()<next->getScheduledDate())){next=event;owner=calendar;}break;
            }
            if(!next)break;
            if(season->getActualCalendar()!=owner)season->setActualCalendar(owner);
            simulationSave->updateNextCompetitionIndex();
            on_pushButton_competitionConfig_clicked();
            if(!next->getPlayed() && !next->getCancelled())break;
            ++done;
            // Keep the progress dialog and its cancel button responsive without repainting
            // the whole season view after every event.
            if(progress && sinceRefresh.elapsed()>=100){progress->setValue(done);QApplication::processEvents();sinceRefresh.restart();}
        }
    }
    finishSeasonEventsBatch();
    if(progress)progress->setValue(done);
    return done;
}

void SimulationSaveManagerWindow::fixAllSingleResultsJumps()
{
    for(auto &season:simulationSave->getSeasonsReference())
        for(auto *calendar:season.getCalendarsReference())if(calendar)
            for(auto *comp:calendar->getCompetitionsReference())if(comp)
                comp->getResultsReference().fixSingleResultsJumps();
}

void SimulationSaveManagerWindow::finishSeasonEventsBatch()
{
    fixAllSingleResultsJumps();
    refreshProfileDrafts();
    fillNextCompetitionInformations();
    updateArchive();
    emit actualCalendarChanged();
    if(simulationSave->getAutosaveEnabled() && hasUnsavedSeasonChanges()){
        if(autosaveTimer)autosaveTimer->stop();
        saveSeasonChanges();
    }
}

void SimulationSaveManagerWindow::updateArchive()
{
    if(!competitionsArchiveModel || !classificationsArchiveModel || ui->comboBox_archiveSeason->currentIndex()<0 || ui->comboBox_archiveSeason->currentIndex()>=simulationSave->getSeasonsReference().size())return;
    Season * season = &simulationSave->getSeasonsReference()[simulationSave->getSeasonsReference().count() - 1 - ui->comboBox_archiveSeason->currentIndex()];
    if(season->getCalendarsReference().count() > ui->comboBox_archiveCalendar->currentIndex() && ui->comboBox_archiveCalendar->currentIndex() > (-1)){
    SeasonCalendar * calendar = season->getCalendarsReference()[ui->comboBox_archiveCalendar->currentIndex()];

    competitionsArchiveModel->setSeasonCompetitions(&calendar->getCompetitionsReference());
    ui->listView_competitionsArchive->reset();
    classificationsArchiveModel->setSeasonClassifications(&calendar->getClassificationsReference());
    ui->listView_classificationsArchive->reset();
    if(archiveClassificationResults){if(!calendar->getClassificationsReference().contains(archiveClassificationResults->getClassification()))archiveClassificationResults->setClassification(nullptr);archiveClassificationResults->setHistoryCalendar(calendar);archiveClassificationResults->fillTable();}
    }
    else
    {
        emptyArchiveCompetitions.clear();
        emptyArchiveClassifications.clear();
        competitionsArchiveModel->setSeasonCompetitions(&emptyArchiveCompetitions);
        ui->listView_competitionsArchive->reset();
        classificationsArchiveModel->setSeasonClassifications(&emptyArchiveClassifications);
        ui->listView_classificationsArchive->reset();
        if(archiveClassificationResults){archiveClassificationResults->setClassification(nullptr);archiveClassificationResults->setHistoryCalendar(nullptr);archiveClassificationResults->fillTable();}
    }
}

void SimulationSaveManagerWindow::on_listView_competitionsArchive_doubleClicked(const QModelIndex &index)
{
    auto *competition=competitionsArchiveModel->competitionAt(index.row());if(!index.isValid() || !competition)return;
    auto *dialog=new QDialog(this);dialog->setAttribute(Qt::WA_DeleteOnClose);dialog->setObjectName("competitionResultsArchive");dialog->setWindowTitle(tr("Wyniki konkursu"));
    auto *layout=new QVBoxLayout(dialog);layout->addWidget(new ResultsHistoryWidget(competition,false,dialog));
    // Shown next to the round choice of the Quick archive page.
    auto *exportImage=new QPushButton(tr("Zapisz wyniki jako obraz…"),dialog);exportImage->setObjectName("archiveExportResultsImage");
    connect(exportImage,&QPushButton::clicked,dialog,[dialog,competition]{ResultsImage::exportCompetition(dialog,competition);});
    layout->addWidget(exportImage,0,Qt::AlignLeft);
    ResponsiveWindowUtils::fitToAvailableScreen(dialog,QSize(1200,720));dialog->show();
}


void SimulationSaveManagerWindow::on_listView_classificationsArchive_doubleClicked(const QModelIndex &index)
{
    if(!index.isValid() || index.row()<0 || index.row()>=classificationsArchiveModel->rowCount())return;
    Classification * classification = classificationsArchiveModel->getSeasonClassifications()->at(index.row());
    archiveClassificationResults->setClassification(classification);
    archiveClassificationResults->fillTable();
}

void SimulationSaveManagerWindow::on_pushButton_jumperStats_clicked()
{
    const auto selected=jumpersListView->getListView()->selectionModel()->selectedRows();
    if(selected.isEmpty()){QMessageBox::information(this,tr("Statystyki zawodnika"),tr("Wybierz zawodnika na liście."));return;}
    const int index=selected.first().row();
    if(index<0 || index>=simulationSave->getJumpersReference().size())return;
    auto *jumper=simulationSave->getJumpersReference()[index];
    JumperStatsWindow statsWindow(this);statsWindow.setSave(simulationSave);statsWindow.setJumper(jumper);
    statsWindow.getRangeComboBoxes()->setSeasonsList(&simulationSave->getSeasonsReference());
    statsWindow.getRangeComboBoxes()->setMergeCalendars(statsWindow.getMergeCalendarsCheckBox()->isChecked());
    QVector<Classification *> empty;
    auto *calendar=simulationSave->getActualSeason()->getActualCalendar();
    statsWindow.getClassificationsCheckBoxes()->setClassificationsList(calendar?&calendar->getClassificationsReference():&empty);
    statsWindow.setupComboBox();
    statsWindow.getRangeComboBoxes()->setupComboBoxes();statsWindow.getRangeComboBoxes()->setupConnections();
    statsWindow.getClassificationsCheckBoxes()->setupCheckBoxes();statsWindow.setupConnections();
    statsWindow.getShowFormCheckBox()->setChecked(simulationSave->getShowForm());
    if(calendar && statsWindow.getCalendarComboBox()->count()>0)
        statsWindow.getCalendarComboBox()->setCurrentIndex(simulationSave->getActualSeason()->getCalendarsReference().indexOf(calendar));
    statsWindow.fillWindow();statsWindow.exec();
}

void SimulationSaveManagerWindow::on_pushButton_clicked()
{
    bool condition = false;
    for(auto & cal : simulationSave->getSeasonsReference().first().getCalendarsReference())
    {
        for(auto & comp : cal->getCompetitionsReference())
            if(comp->getPlayed()){
                condition = true;
                break;
            }
    }
    if(simulationSave->getActualSeason()->getActualCalendar() != nullptr && condition)
    {
    SimulationRatingsWindow statsWindow(simulationSave, this);
    statsWindow.getClassificationsCheckBoxes()->setClassificationsList(&simulationSave->getActualSeason()->getActualCalendar()->getClassificationsReference());
    statsWindow.getClassificationsCheckBoxes()->setupCheckBoxes();
    statsWindow.setFilteredJumpers(simulationSave->getJumpersReference());
    statsWindow.setupComboBox();
    statsWindow.setupConnections();
    statsWindow.getRangeComboBoxes()->setSeasonsList(&simulationSave->getSeasonsReference());
    statsWindow.getRangeComboBoxes()->setMergeCalendars(statsWindow.getMergeCalendarsCheckBox()->isChecked());
    statsWindow.getRangeComboBoxes()->setupComboBoxes();
    statsWindow.getRangeComboBoxes()->setupConnections();
    statsWindow.getShowFormCheckBox()->setChecked(simulationSave->getShowForm());  
    if(statsWindow.getCalendarComboBox()->count() > 0){
        statsWindow.getCalendarComboBox()->setCurrentIndex(simulationSave->getActualSeason()->getCalendarsReference().indexOf(simulationSave->getActualSeason()->getActualCalendar()));
        emit statsWindow.getCalendarComboBox()->currentIndexChanged(statsWindow.getCalendarComboBox()->currentIndex());
    }
    else
        statsWindow.fillWindow();
    if(statsWindow.exec() == QDialog::Accepted)
    {

    }
    }
    else
    {
    QMessageBox * msgBox = new QMessageBox(this);
    msgBox->setText(tr("Statystyki zapisu"));
    msgBox->setText(tr("Tępy kretynie! Jakim cudem chcesz zobaczyć statystyki, jeśli nie rozegrałeś jeszcze żadnego konkursu?"));
    QPushButton *sorryButton = msgBox->addButton(tr("Przepraszam, to się więcej nie powtórzy"), QMessageBox::RejectRole);
    QPushButton *showButton = msgBox->addButton(tr("Pokaż statystyki mimo to"), QMessageBox::AcceptRole);
    msgBox->show();

    connect(msgBox, &QMessageBox::buttonClicked, this, [sorryButton, showButton, msgBox](QAbstractButton * btn){
        if(btn == showButton)
        {
            QDesktopServices::openUrl(QUrl("https://pl.wikipedia.org/wiki/Jaynagar_Majilpur"));
        }
        msgBox->accept();
    });
    }
}

void SimulationSaveManagerWindow::on_pushButton_formGenerator_clicked()
{
    if(simulationSave->formEngine().enabled && simulationSave->getActualSeason()->getDatesEnabled())return;
    JumpersFormGeneratorConfigWindow window(this);
    window.getTableModel()->setGeneratorsSettings(JumperFormGeneratorSettings::constructJumperFormGeneratorsSettingsVector(simulationSave->getJumpersReference()));
    window.setSave(simulationSave);
    window.updateTable();
    window.on_doubleSpinBox_formBonus_editingFinished();
    window.on_doubleSpinBox_minForm_editingFinished();
    window.on_doubleSpinBox_maxForm_editingFinished();
    if(window.exec() == QDialog::Accepted)
    {
        refreshProfileDrafts();
        markSeasonChanged();
    }
}

void SimulationSaveManagerWindow::manageSeasonProfile(bool hill,const QString &action,const QString &id)
{
    auto *save=simulationSave;
    auto *list=hill?hillsListView:jumpersListView;
    if(!save || !list || !list->getListModel())return;
    auto *model=list->getListModel();
    auto &hills=save->getHillsReference();
    auto &athletes=save->getJumpersReference();
    const auto idAt=[&](int i){return hill?hills[i]->getIDStr():athletes[i]->getIDStr();};
    int row=-1;
    for(int i=0;i<model->rowCount();++i)if(idAt(i)==id){row=i;break;}
    QString select=id;
    if(action=="add"){
        QString error;
        if(hill){
            auto profile=HillProfile::create();profile.name=tr("Nowa skocznia");
            auto item=std::make_unique<Hill>();
            if(!item->setSimulationProfile(profile,error)){QMessageBox::warning(this,tr("Skocznia"),error);return;}
            select=item->getIDStr();
            auto *rows=dynamic_cast<SeasonHillsListModel *>(model);
            if(!rows || !rows->insertItem(rows->rowCount(),item.get()))return;
            save->add(item.release());
        }else{
            auto profile=AthleteProfile::create();profile.name=tr("Nowy");profile.surname=tr("Zawodnik");
            auto item=std::make_unique<Jumper>();
            if(!item->setSimulationProfile(profile,error)){QMessageBox::warning(this,tr("Skoczek"),error);return;}
            select=item->getIDStr();
            auto *rows=dynamic_cast<SeasonJumpersListModel *>(model);
            if(!rows || !rows->insertItem(rows->rowCount(),item.get()))return;
            save->add(item.release());
        }
    }else if(row<0)return;
    else if(action=="restore")save->archivedProfiles.remove(id);
    else if(action=="archive" || action=="delete"){
        const bool archived=save->archivedProfiles.contains(id);
        if(!archived && (hill?save->availableHills().size():save->availableJumpers().size())<=1){
            QMessageBox::information(this,tr("Baza sezonu"),hill?tr("Zostaw przynajmniej jedną aktywną skocznię."):tr("Zostaw przynajmniej jednego aktywnego skoczka."));return;
        }
        if(action=="archive")save->archivedProfiles.insert(id);
        else{
            // The persisted graph includes every season, nested training, suspended events and lists.
            auto graph=SimulationSave::getJsonObject(*save);
            for(const auto *k:{"jumpers","hills","automatic-form","jumpers-form-instabilities","archived-profiles"})graph.remove(k);
            if(QJsonDocument(graph).toJson(QJsonDocument::Compact).contains(id.toUtf8())){
                QMessageBox::information(this,tr("Nie można usunąć"),tr("Ten wpis jest używany w sezonie, wynikach lub na liście. Możesz go zarchiwizować."));return;
            }
            const auto name=hill?hills[row]->getName()+" HS"+QString::number(hills[row]->getHSPoint()):athletes[row]->getNameAndSurname();
            if(QMessageBox::question(this,tr("Usuń na stałe"),tr("Usunąć „%1” z tej symulacji? Tej operacji nie można cofnąć.").arg(name),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
            if(row>=model->rowCount() || idAt(row)!=id)return;
            auto *h=hill?hills[row]:nullptr;
            auto *j=hill?nullptr:athletes[row];
            if(!model->removeRow(row))return;
            save->archivedProfiles.remove(id);
            if(h){save->remove(h->getID());save->retiredHills.append(h);}
            if(j){
                save->remove(j->getID());save->retiredJumpers.append(j);
                save->formEngine().states.remove(id);
                save->getJumpersFormInstabilitiesReference().remove(j);
            }
            select=idAt(qMin(row,model->rowCount()-1));
        }
    }else return;
    if(hill)selectableHills=save->availableHills();
    model=list->getListModel();
    emit model->dataChanged(model->index(0,0),model->index(model->rowCount()-1,0));
    selectSeasonProfile(select,hill);
    markSeasonChanged();
}

void SimulationSaveManagerWindow::selectSeasonProfile(const QString &id,bool hill)
{
    auto *list=hill?hillsListView:jumpersListView;if(!list || !list->getListModel())return;
    int row=-1;
    if(hill){const auto &values=simulationSave->getHillsReference();for(int i=0;i<values.size();++i)if(values[i] && values[i]->getIDStr()==id){row=i;break;}}
    else {const auto &values=simulationSave->getJumpersReference();for(int i=0;i<values.size();++i)if(values[i] && values[i]->getIDStr()==id){row=i;break;}}
    if(row<0)return;
    const auto index=list->getListModel()->index(row,0);auto *selection=list->getListView()->selectionModel();
    if(!selection)return;const bool unchanged=selection->currentIndex()==index;
    selection->setCurrentIndex(index,QItemSelectionModel::ClearAndSelect|QItemSelectionModel::Rows);
    if(unchanged)emit list->listViewDoubleClicked(index);
    emit seasonProfileSelectionChanged();
}
QString SimulationSaveManagerWindow::selectedSeasonProfileId(bool hill) const
{
    if(hill)return editedHill && simulationSave->getHillsReference().contains(editedHill)?editedHill->getIDStr():QString();
    return editedAthlete && simulationSave->getJumpersReference().contains(editedAthlete)?editedAthlete->getIDStr():QString();
}
QVariantMap SimulationSaveManagerWindow::seasonLibraryState(bool hill) const {return hill?hillLibraryState:athleteLibraryState;}
void SimulationSaveManagerWindow::rememberSeasonLibraryState(bool hill,const QVariantMap &state)
{
    if(profileLibraryPage!=(hill?1:0))return;
    (hill?hillLibraryState:athleteLibraryState)=state;
}

void SimulationSaveManagerWindow::refreshProfileDrafts()
{
    QScopedValueRollback<bool> loading(loadingProfileDraft,true);
    if(simulationSave->getJumpersReference().contains(editedAthlete) && editedAthlete->getSimulationProfile()){
        athleteDraft->load(*editedAthlete,editedAthlete->getSimulationAssetDirectory());
        auto diagnostic=simulationSave->formEngine().diagnostic(*editedAthlete);
        diagnostic["automatic"]=simulationSave->formEngine().enabled && simulationSave->getActualSeason()->getDatesEnabled();
        diagnostic["hidden"]=!simulationSave->getShowForm();athleteDraft->setFormDiagnostic(diagnostic);
    }
    if(simulationSave->getHillsReference().contains(editedHill) && editedHill->getSimulationProfile())
        hillDraft->load(*editedHill);
}


void SimulationSaveManagerWindow::on_checkBox_showForm_stateChanged(int arg1)
{
    const bool showForm = arg1 == Qt::Checked;
    simulationSave->setShowForm(showForm);
    jumperEditor->setShowForm(showForm);
    saveSimulationSettings();
}


void SimulationSaveManagerWindow::on_checkBox_compactSaveFile_stateChanged(int arg1)
{
    simulationSave->setSaveFileSizeReduce(arg1 == Qt::Checked);
    saveSimulationSettings();
}

void SimulationSaveManagerWindow::on_lineEdit_calendarName_editingFinished()
{
    if(!editingCalendar)return;const auto name=ui->lineEdit_calendarName->text().trimmed();if(name.isEmpty())return;
    if(name==editingCalendar->getName())return;
    editingCalendar->setName(name);const int row=simulationSave->getActualSeason()->getCalendarsReference().indexOf(editingCalendar);
    emit calendarsListView->getListModel()->dataChanged(calendarsListView->getListModel()->index(row,0),calendarsListView->getListModel()->index(row,0));
    if(editingCalendar==simulationSave->getActualSeason()->getActualCalendar())ui->label_calendarName->setText(name);
    markSeasonChanged();
}

void SimulationSaveManagerWindow::on_checkBox_showInstability_stateChanged(int arg1)
{
    simulationSave->setShowInstability(arg1 == Qt::Checked);
    saveSimulationSettings();
}

void SimulationSaveManagerWindow::saveSimulationSettings()
{
    markSeasonChanged();
}


QVariantMap SimulationSaveManagerWindow::rosterBoard() const
{
    QVariantList athletes;
    for (auto *athlete : simulationSave->getJumpers()) if (athlete)
        athletes.append(QVariantMap{{"athleteId", athlete->getIDStr()}, {"athleteName", athlete->getNameAndSurname()}, {"countryCode", athlete->getCountryCode()}, {"flagSource", AppPaths::flagUrl(athlete->getCountryCode())}});
    return {{"athletes", athletes}, {"members", boardDraft}};
}

void SimulationSaveManagerWindow::beginRosterBoard()
{
    if (rosterBoardDirty()) return;
    boardBaseline.clear();
    for (const auto &list : simulationSave->getJumpersLists()) {
        QStringList ids;
        for (auto *athlete : list.getJumpers()) if (athlete) ids.append(athlete->getIDStr());
        boardBaseline.insert(list.getId(), ids);
    }
    boardDraft = boardBaseline;
    emit rosterBoardChanged();
}

bool SimulationSaveManagerWindow::editRosterBoard(const QString &athleteId, const QString &destination, const QStringList &selected, bool exclusive)
{
    bool exists = false;
    for (auto *athlete : simulationSave->getJumpers()) if (athlete && athlete->getIDStr() == athleteId) exists = true;
    if (!exists || (!destination.isEmpty() && (!selected.contains(destination) || !boardDraft.contains(destination)))) return false;
    for (const auto &id : selected) {
        if (!boardDraft.contains(id)) continue;
        auto members = boardDraft.value(id).toStringList();
        if (id == destination) {
            if (!members.contains(athleteId)) members.append(athleteId);
        } else if (exclusive || destination.isEmpty()) members.removeAll(athleteId);
        boardDraft.insert(id, members);
    }
    emit rosterBoardChanged();
    return true;
}

bool SimulationSaveManagerWindow::applyRosterBoard()
{
    QHash<QString, Jumper *> athletes;
    for (auto *athlete : simulationSave->getJumpers()) if (athlete) athletes.insert(athlete->getIDStr(), athlete);
    QMap<QString, QVector<Jumper *>> replacements;
    const auto lists = simulationSave->getJumpersLists();
    for (auto it = boardDraft.cbegin(); it != boardDraft.cend(); ++it) {
        if (it.value() == boardBaseline.value(it.key())) continue;
        const SaveJumpersList *current = nullptr;
        for (const auto &list : lists) if (list.getId() == it.key()) current = &list;
        QStringList currentIds;
        if (current) for (auto *athlete : current->getJumpers()) if (athlete) currentIds.append(athlete->getIDStr());
        if (!current || currentIds != boardBaseline.value(it.key()).toStringList()) {
            rosterNoticeText = tr("Lista zmieniła się poza edytorem. Odrzuć wersję roboczą i otwórz ją ponownie.");
            emit rosterChoicesChanged(); return false;
        }
        QVector<Jumper *> members;
        for (const auto &id : it.value().toStringList()) {
            if (!athletes.contains(id)) {
                rosterNoticeText = tr("Jeden ze skoczków został usunięty. Odrzuć wersję roboczą i otwórz ją ponownie.");
                emit rosterChoicesChanged(); return false;
            }
            if (!members.contains(athletes.value(id))) members.append(athletes.value(id));
        }
        replacements.insert(it.key(), members);
    }
    for (auto &list : simulationSave->getJumpersListsReference()) if (replacements.contains(list.getId())) list.setJumpers(replacements.value(list.getId()));
    if (!replacements.isEmpty()) {
        if (seasonRosterEditor) { seasonRosterEditor->setSeasonRoster(QString()); seasonRosterEditor->setSeasonRoster(editedRosterId); }
        markSeasonChanged(); publishRosters();
    }
    boardBaseline = boardDraft;
    rosterNoticeText.clear();
    emit rosterBoardChanged();
    return true;
}

void SimulationSaveManagerWindow::discardRosterBoard()
{
    boardDraft = boardBaseline;
    rosterNoticeText.clear();
    emit rosterChoicesChanged();
    beginRosterBoard();
}

void SimulationSaveManagerWindow::reject()
{
    if (rosterBoardDirty()) {
        QMessageBox question(QMessageBox::Question, tr("Niezastosowane zmiany"),
            tr("Opuścić sezon i odrzucić zmiany we wspólnym edytorze list?"), QMessageBox::NoButton, this);
        auto *discard = question.addButton(tr("Odrzuć zmiany"), QMessageBox::DestructiveRole);
        auto *cancel = question.addButton(tr("Wróć do edycji"), QMessageBox::RejectRole);
        question.setDefaultButton(cancel); question.exec();
        if (question.clickedButton() != discard) return;
    }
    if(simulationSave->getAutosaveEnabled() && hasUnsavedSeasonChanges() && !saveSeasonChanges())return;
    QDialog::reject();
}

void SimulationSaveManagerWindow::setRosterBoardOpen(bool open)
{
    if (boardIsOpen == open) return;
    boardIsOpen = open;
    emit rosterBoardOpenChanged();
    if (open) openRosterWorkspace();
}

bool SimulationSaveManagerWindow::saveSeasonChanges()
{
    const auto revision=seasonRevision;
    if(!simulationSave->saveToFile(UserDataPaths::path("Saves/"))){
        if(autosaveTimer && simulationSave->getAutosaveEnabled())autosaveTimer->start();
        return false;
    }
    savedSeasonRevision=revision;
    if(autosaveTimer){autosaveTimer->stop();if(hasUnsavedSeasonChanges() && simulationSave->getAutosaveEnabled())autosaveTimer->start();}
    return true;
}

void SimulationSaveManagerWindow::cancelNextEvent()
{
    auto *next=simulationSave->getNextCompetition();
    if(next)cancelSeasonEvents({next->getIDStr()});
}

bool SimulationSaveManagerWindow::cancelSeasonEvents(const QStringList &ids)
{
    QVector<CompetitionInfo *> targets;
    for(auto &season:simulationSave->getSeasonsReference())for(auto *calendar:season.getCalendars())for(auto *event:calendar->getCompetitions())
        if(event && ids.contains(event->getIDStr()) && !targets.contains(event)){
            if(event->getPlayed() || event->getCancelled() || !event->getResultsReference().getResultsReference().isEmpty())return false;
            targets.append(event);
        }
    if(targets.isEmpty() || targets.size()!=QSet<QString>(ids.begin(),ids.end()).size())return false;
    if(simulationSave->getActualSeason()->getDatesEnabled()) {
        QSet<CompetitionInfo *> selected;
        QDate latest;
        for(auto *event:targets) {
            selected.insert(event);for(auto *training:event->getTrainings())selected.insert(training);
            if(event->getTrialRound())selected.insert(event->getTrialRound());
        }
        for(auto *event:selected)if(SeasonChronology::pending(event) && event->getScheduledDate().isValid())latest=qMax(latest,event->getScheduledDate());
        SeasonChronology::Block blocked;
        for(auto *calendar:simulationSave->getActualSeason()->getCalendars()) {
            bool preceding=false;CompetitionInfo *first=nullptr;
            for(auto *event:calendar->getCompetitions())if(SeasonChronology::pending(event)) {
                if(!selected.contains(event)) {
                    if(!first)first=event;
                    if(!event->getScheduledDate().isValid() || (latest.isValid() && event->getScheduledDate()<latest)){
                        if(!blocked.event || event->getScheduledDate()<blocked.event->getScheduledDate()){blocked.event=event;blocked.calendar=calendar;blocked.invalidDate=!event->getScheduledDate().isValid();}
                    }
                } else if(first && !preceding) {blocked.event=first;blocked.calendar=calendar;preceding=true;}
            }
        }
        if(blocked.blocked()) {
            QMessageBox::warning(this,tr("Zachowaj kolejność wydarzeń"),SeasonChronology::description(blocked));return false;
        }
    }
    QMessageBox question(QMessageBox::Question,tr("Odwołanie wydarzenia"),
        tr("Odwołać wybrane wydarzenia (%1)? Ich nierozegrane treningi i serie próbne także zostaną odwołane. Po odwołanych kwalifikacjach awansują wszyscy zawodnicy.").arg(targets.size()),QMessageBox::NoButton,this);
    auto *cancel=question.addButton(tr("Odwołaj wydarzenia"),QMessageBox::DestructiveRole);
    question.addButton(tr("Wróć"),QMessageBox::RejectRole);question.exec();
    if(question.clickedButton()!=cancel)return false;
    QVector<CompetitionInfo *> affected;
    for(auto *event:targets){
        auto block=event->getTrainings();if(event->getTrialRound())block.append(event->getTrialRound());block.append(event);
        for(auto *part:block)if(part && !part->getPlayed() && !affected.contains(part))affected.append(part);
    }
    std::stable_sort(affected.begin(),affected.end(),[](const CompetitionInfo *a,const CompetitionInfo *b){return a->getScheduledDate()<b->getScheduledDate();});
    AutoForm::Checkpoint checkpoint(simulationSave->formEngine(),simulationSave->getJumpersReference());
    QString error;
    for(auto *part:affected)if(part->getScheduledDate().isValid() && !simulationSave->formEngine().update(part->getScheduledDate(),simulationSave->getJumpersReference(),simulationSave->getActualSeason()->getDatesEnabled(),error)){
        QMessageBox::warning(this,tr("Automatyczna forma"),error);return false;
    }
    for(auto *part:affected){
        part->setCancelled(true);part->setPlayed(true);part->getResultsReference().getResultsReference().clear();
    }
    checkpoint.commit();refreshProfileDrafts();
    simulationSave->updateNextCompetitionIndex();refreshCalendarState();fillNextCompetitionInformations();updateArchive();
    markSeasonChanged();if(simulationSave->getAutosaveEnabled())saveSeasonChanges();
    return true;
}

QVariantMap SimulationSaveManagerWindow::chronology() const {
    const auto block=SeasonChronology::inspect(simulationSave->getActualSeason(),simulationSave->getNextCompetition());
    QDate earliest;
    for(auto *calendar:simulationSave->getActualSeason()->getCalendars())if(calendar)for(auto *event:calendar->getCompetitions())
        if(SeasonChronology::pending(event) && event->getScheduledDate().isValid() && (!earliest.isValid() || event->getScheduledDate()<earliest))earliest=event->getScheduledDate();
    const auto date=block.stale || !earliest.isValid()?block.lastDate:earliest;
    return {{"blocked",block.blocked()},{"stale",block.stale},{"date",date.toString(Qt::ISODate)},{"message",SeasonChronology::description(block)}};
}
void SimulationSaveManagerWindow::goToChronologyBlocker() {
    const auto block=SeasonChronology::inspect(simulationSave->getActualSeason(),simulationSave->getNextCompetition());
    if(!block.blocked() || !block.calendar)return;
    if(simulationSave->getActualSeason()->getActualCalendar()!=block.calendar) {
        simulationSave->getActualSeason()->setActualCalendar(block.calendar);
        simulationSave->updateNextCompetitionIndex();emit actualCalendarChanged();markSeasonChanged();
    }
    setEditingCalendar(block.calendar);
    if(auto *selection=calendarsListView->getListView()->selectionModel()){
        const int row=simulationSave->getActualSeason()->getCalendarsReference().indexOf(block.calendar);
        if(row>=0)selection->setCurrentIndex(calendarsListView->getListModel()->index(row),QItemSelectionModel::ClearAndSelect);
    }
    fillNextCompetitionInformations();updateCompetitionConfigButton();emit chronologyChanged();
    if(block.stale || block.invalidDate || block.invalidOrder)focusCalendarTab(false,false);
    else ui->toolBox->setCurrentIndex(0);
}
