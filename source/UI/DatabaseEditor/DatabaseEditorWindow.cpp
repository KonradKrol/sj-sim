#include "../../global/ResourceBundle.h"
#include "../Library/ResourceLibraryWindow.h"
#include "../../global/UserDataPaths.h"
#include <QTimer>
#include "DatabaseEditorWindow.h"
#include "../../athletes/AthleteStudioController.h"
#include "../../hills/HillStudioController.h"
#include "../../simulation-v2/SimulationCatalog.h"
#include "../../simulation-v2/ProfilePackRepository.h"
#include "ui_DatabaseEditorWindow.h"

#include "../../global/GlobalDatabase.h"
#include "../../global/CountryFlagsManager.h"
#include "../../simulator/Hill.h"
#include "../EditorWidgets/JumperEditorWidget.h"
#include "../EditorWidgets/HillEditorWidget.h"
#include "../EditorWidgets/CompetitionRulesEditorWidget.h"
#include "../EditorWidgets/PointsForPlacesPresetEditorWidget.h"
#include "ListModels/JumpersListModel.h"
#include "ListModels/HillsListModel.h"
#include "ListModels/CompetitionRulesListModel.h"
#include "ListModels/PointsForPlacesPresetsListModel.h"
#include "DatabaseItemsListView.h"
#include "../ResponsiveWindowUtils.h"
#include <QFont>
#include <QScrollArea>
#include <QCloseEvent>
#include <QMessageBox>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QLabel>
#include <QInputDialog>
#include <QFileDialog>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include "../../global/JsonImportError.h"
#include <QSignalBlocker>
#include <QFormLayout>
#include <QStandardPaths>
#include <QEventLoop>
#include <QFutureWatcher>
#include <QProgressDialog>
#include <QtConcurrentRun>
#include <type_traits>

namespace
{
// Keep detail inputs comfortable to scan on ultrawide displays. The surrounding
// scroll area still shrinks normally on smaller windows.
constexpr int editorMaximumWidth = 900;

struct PackPaths {
    SimulationV2::CatalogPaths catalog=SimulationV2::CatalogPaths::defaults();
    QString rules=UserDataPaths::path("Packs/Rules");
    QString points=UserDataPaths::path("Packs/Points");
};

QStringList packFiles(const PackPaths &locations)
{
    QStringList paths;
    const QDir athletes(locations.catalog.athletes);
    for(const auto &folder:athletes.entryList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks)){
        const QFileInfo file(athletes.filePath(folder+"/pack.json"));
        if(file.isFile() && !file.isSymLink())paths.append(file.absoluteFilePath());
    }
    for(const auto &folder:{locations.catalog.hills,locations.rules,locations.points}){
        const QDir directory(folder);
        for(const auto &file:directory.entryList({"*.json"},QDir::Files|QDir::NoSymLinks))
            paths.append(directory.absoluteFilePath(file));
    }
    if(QFileInfo::exists(locations.catalog.selection))paths.append(locations.catalog.selection);
    return paths;
}

template<typename Operation>
auto waitForFiles(QWidget *owner,const QString &description,Operation operation)
{
    QFutureWatcher<std::invoke_result_t<Operation>> watcher;
    QEventLoop wait;
    QProgressDialog progress(description,QString(),0,0,owner);
    progress.setCancelButton(nullptr);
    progress.setWindowFlag(Qt::WindowCloseButtonHint,false);
    progress.setWindowModality(Qt::WindowModal);
    QObject::connect(&watcher,&QFutureWatcherBase::finished,&wait,&QEventLoop::quit);
    QTimer::singleShot(200,&progress,[&]{if(!watcher.isFinished())progress.show();});
    watcher.setFuture(QtConcurrent::run(std::move(operation)));
    if(!watcher.isFinished())wait.exec(QEventLoop::ExcludeUserInputEvents);
    return watcher.result();
}
}

struct DatabaseEditorWindow::Preparation {
    QString athleteRoot,hillRoot;
    SimulationV2::ProfilePackListing athletes,hills;
    QMap<QString,QByteArray> files;
    bool captured=false;
    static Preparation read(const PackPaths &paths={});
};

DatabaseEditorWindow::Preparation DatabaseEditorWindow::Preparation::read(const PackPaths &paths)
{
    using namespace SimulationV2;
    Preparation result;
    result.athleteRoot=paths.catalog.athletes;
    result.hillRoot=paths.catalog.hills;
    result.athletes=ProfilePackRepository(ProfilePackKind::Athletes,result.athleteRoot).load(true);
    result.hills=ProfilePackRepository(ProfilePackKind::Hills,result.hillRoot).load(true);
    for(const auto &path:packFiles(paths)){
        const auto athlete=result.athletes.manifests.constFind(path);
        if(athlete!=result.athletes.manifests.cend()){result.files.insert(path,athlete.value());continue;}
        const auto hill=result.hills.manifests.constFind(path);
        if(hill!=result.hills.manifests.cend()){result.files.insert(path,hill.value());continue;}
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly))return result;
        const auto data=file.readAll();
        if(file.error()!=QFile::NoError)return result;
        result.files.insert(path,data);
    }
    result.captured=true;
    return result;
}

void DatabaseEditorWindow::openModal(QWidget *owner)
{
    const PackPaths paths;
    const auto preparation=waitForFiles(owner,tr("Wczytywanie paczek…"),[paths]{
        return Preparation::read(paths);
    });
    DatabaseEditorWindow editor(preparation,nullptr,true);
    editor.exec();
}

DatabaseEditorWindow::DatabaseEditorWindow(QWidget *parent) :
    DatabaseEditorWindow(Preparation::read(),parent)
{}

DatabaseEditorWindow::DatabaseEditorWindow(const Preparation &preparation,QWidget *parent,bool backgroundWrites) :
    QDialog(parent),
    ui(new Ui::DatabaseEditorWindow),
    packChoice(nullptr),
    jumperEditor(nullptr),
    hillEditor(nullptr),
    competitionRulesEditor(nullptr),
    actualElementType(0),
    actualElementIndex(0)
{
    ui->setupUi(this);
    setWindowFlags(Qt::Window);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    ui->tabWidget_main->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);

    auto *athletes=new AthleteStudioController(this,preparation.athleteRoot,preparation.athletes);
    auto *hills=new HillStudioController(this,preparation.hillRoot,preparation.hills);
    if(backgroundWrites){
        profileWrites=new SimulationV2::ProfilePackWriteQueue(this);
        athletes->setWriteQueue(profileWrites);
        hills->setWriteQueue(profileWrites);
    }
    setProperty("athleteStudio",QVariant::fromValue(static_cast<QObject *>(athletes)));
    setProperty("hillStudio",QVariant::fromValue(static_cast<QObject *>(hills)));
    originalPacks = GlobalDatabase::get()->packState();
    originalPackFiles=preparation.files;
    packFilesCaptured=preparation.captured;
    tempGlobalJumpers = GlobalDatabase::get()->getGlobalJumpers();
    tempGlobalHills = GlobalDatabase::get()->getGlobalHills();
    tempGlobalCompetitionRules = GlobalDatabase::get()->getGlobalCompetitionsRules();
    tempGlobalPointsForPlacesPresets = GlobalDatabase::get()->getGlobalPointsForPlacesPresets();

    jumperEditor = new JumperEditorWidget;
    jumperEditor->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    jumperEditor->setMaximumWidth(editorMaximumWidth);
    jumperEditor->hide();
    ui->verticalLayout_jumperEditor->addWidget(jumperEditor, 0, Qt::AlignHCenter | Qt::AlignTop);

    hillEditor = new HillEditorWidget();
    hillEditor->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    hillEditor->setMaximumWidth(editorMaximumWidth);
    hillEditor->hide();
    ui->verticalLayout_hillEditor->addWidget(hillEditor, 0, Qt::AlignHCenter | Qt::AlignTop);

    competitionRulesEditor = new CompetitionRulesEditorWidget();
    competitionRulesEditor->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    competitionRulesEditor->setMaximumWidth(editorMaximumWidth);
    competitionRulesEditor->hide();
    ui->verticalLayout_rulesEditor->addWidget(competitionRulesEditor, 0, Qt::AlignHCenter | Qt::AlignTop);

    pointsForPlacesPresetEditor = new PointsForPlacesPresetEditorWidget();
    pointsForPlacesPresetEditor->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    pointsForPlacesPresetEditor->setMaximumWidth(editorMaximumWidth);
    pointsForPlacesPresetEditor->hide();
    ui->verticalLayout_pointsForPlacesEditor->addWidget(pointsForPlacesPresetEditor, 0, Qt::AlignHCenter | Qt::AlignTop);

    jumpersListView = new DatabaseItemsListView(DatabaseItemsListView::JumperItems, true, true, true, this);
    jumpersListView->setJumpers(&GlobalDatabase::get()->getEditableGlobalJumpers());
    jumpersListView->setupListModel();
    jumpersListView->selectOnlyFirstRow();
    ui->verticalLayout_jumpersList->addWidget(jumpersListView);

    hillsListView = new DatabaseItemsListView(DatabaseItemsListView::HillItems, true, true, true, this);
    hillsListView->setHills(&GlobalDatabase::get()->getEditableGlobalHills());
    hillsListView->setupListModel();
    hillsListView->selectOnlyFirstRow();
    ui->verticalLayout_hillsList->addWidget(hillsListView);

    competitionRulesListView = new DatabaseItemsListView(DatabaseItemsListView::CompetitionRulesItems, true, true, true, this);
    competitionRulesListView->setCompetitionRules(&GlobalDatabase::get()->getEditableCompetitionRules());
    competitionRulesListView->setupListModel();
    competitionRulesListView->selectOnlyFirstRow();
    ui->verticalLayout_competitionRulesList->addWidget(competitionRulesListView);

    pointsForPlacesPresetsListView = new DatabaseItemsListView(DatabaseItemsListView::PointsForPlacesPresetsItems, true, true, true, this);
    pointsForPlacesPresetsListView->setPointsForPlacesPresets(&GlobalDatabase::get()->getEditableGlobalPointsForPlacesPresets());
    pointsForPlacesPresetsListView->setupListModel();
    pointsForPlacesPresetsListView->selectOnlyFirstRow();
    ui->verticalLayout_pointsForPlacesPresetsList->addWidget(pointsForPlacesPresetsListView);

    connect(ui->tabWidget_main, &QTabWidget::currentChanged, this, [this](){
        if (!saveOpenEditors()) {
            const QSignalBlocker block(ui->tabWidget_main);
            ui->tabWidget_main->setCurrentIndex(actualElementType);
            return;
        }
        setActualElementType(ui->tabWidget_main->currentIndex());
        refreshPackControls();
    });
    connect(this->jumperEditor, &JumperEditorWidget::submitted, this, &DatabaseEditorWindow::replaceJumperByJumperEditor);
    connect(this->hillEditor, &HillEditorWidget::submitted, this, &DatabaseEditorWindow::replaceHillByHillEditor);
    connect(this->competitionRulesEditor, &CompetitionRulesEditorWidget::submitted, this, &DatabaseEditorWindow::replaceCompetitionRuleByCompetitionRulesEditor);
    connect(this->pointsForPlacesPresetEditor, &PointsForPlacesPresetEditorWidget::submitted, this, &DatabaseEditorWindow::replacePointsForPlacesPresetByEditorObject);

    connect(this->jumpersListView, &DatabaseItemsListView::listViewDoubleClicked, this, &DatabaseEditorWindow::onJumpersListViewDoubleClicked);
    connect(this->hillsListView, &DatabaseItemsListView::listViewDoubleClicked, this, &DatabaseEditorWindow::onHillsListViewDoubleClicked);
    connect(this->competitionRulesListView, &DatabaseItemsListView::listViewDoubleClicked, this, &DatabaseEditorWindow::onCompetitionRulesListViewDoubleClicked);
    connect(this->pointsForPlacesPresetsListView, &DatabaseItemsListView::listViewDoubleClicked, this, &DatabaseEditorWindow::onPointsForPlacesPresetsListViewDoubleClicked);

    connect(this->jumpersListView, &DatabaseItemsListView::up, this, [this](){
        actualElementIndex--;
    });
    connect(this->hillsListView, &DatabaseItemsListView::up, this, [this](){
        actualElementIndex--;
    });
    connect(this->competitionRulesListView, &DatabaseItemsListView::up, this, [this](){
        actualElementIndex--;
    });
    connect(this->pointsForPlacesPresetsListView, &DatabaseItemsListView::up, this, [this](){
        actualElementIndex--;
    });
    connect(this->jumpersListView, &DatabaseItemsListView::down, this, [this](){
        actualElementIndex++;
    });
    connect(this->hillsListView, &DatabaseItemsListView::down, this, [this](){
        actualElementIndex++;
    });
    connect(this->competitionRulesListView, &DatabaseItemsListView::down, this, [this](){
        actualElementIndex++;
    });
    connect(this->pointsForPlacesPresetsListView, &DatabaseItemsListView::down, this, [this](){
        actualElementIndex++;
    });
    setupPackControls();
    for (auto *list : {jumpersListView, hillsListView, competitionRulesListView, pointsForPlacesPresetsListView}) {
        const bool live=list==competitionRulesListView || list==pointsForPlacesPresetsListView;
        if(live)connect(list,&DatabaseItemsListView::aboutToChange,this,[this,list]{saveOpenEditors();setProperty("changingRuleCatalog",true);list->setProperty("previousRow",list->getListView()->currentIndex().row());resetPackEditors();});
        const auto after=[this,list,live]{
            if(!live){resetPackEditors();return;}
            setProperty("changingRuleCatalog",false);
            const int count=list->getListModel()->rowCount();if(!count)return;
            const int row=qBound(0,list->getListView()->currentIndex().isValid()?list->getListView()->currentIndex().row():list->property("previousRow").toInt(),count-1);
            list->getListView()->setCurrentIndex(list->getListModel()->index(row));
            if(list==competitionRulesListView)onCompetitionRulesListViewDoubleClicked(list->getListModel()->index(row));else onPointsForPlacesPresetsListViewDoubleClicked(list->getListModel()->index(row));
        };
        connect(list,&DatabaseItemsListView::reordered,this,after);connect(list,&DatabaseItemsListView::remove,this,after);connect(list,&DatabaseItemsListView::insert,this,after);connect(list,&DatabaseItemsListView::up,this,after);connect(list,&DatabaseItemsListView::down,this,after);
    }
    competitionRulesEditor->removeSubmitButton();
    connect(competitionRulesListView,&DatabaseItemsListView::listViewClicked,this,[this](const QModelIndex &index){if(!property("changingRuleCatalog").toBool() && index.isValid() && (competitionRulesEditor->isHidden() || competitionRulesEditor->property("packRow").toInt()!=index.row()))onCompetitionRulesListViewDoubleClicked(index);});
    connect(pointsForPlacesPresetsListView,&DatabaseItemsListView::listViewClicked,this,[this](const QModelIndex &index){if(!property("changingRuleCatalog").toBool() && index.isValid() && (pointsForPlacesPresetEditor->isHidden() || pointsForPlacesPresetEditor->property("packRow").toInt()!=index.row()))onPointsForPlacesPresetsListViewDoubleClicked(index);});
    const auto autosave=[this](bool points){if(property("loadingPackEditor").toBool() || property("changingRuleCatalog").toBool())return;QTimer::singleShot(0,this,[this,points]{if(property("loadingPackEditor").toBool() || property("changingRuleCatalog").toBool())return;if(points && !pointsForPlacesPresetEditor->isHidden())replacePointsForPlacesPresetByEditorObject();if(!points && !competitionRulesEditor->isHidden())replaceCompetitionRuleByCompetitionRulesEditor();});};
    connect(competitionRulesEditor,&CompetitionRulesEditorWidget::configurationChanged,this,[autosave]{autosave(false);});
    connect(pointsForPlacesPresetEditor,&PointsForPlacesPresetEditorWidget::configurationChanged,this,[autosave]{autosave(true);});
    ResponsiveWindowUtils::relaxTextConstraints(this);
}

DatabaseEditorWindow::~DatabaseEditorWindow()
{
    delete ui;
}

void DatabaseEditorWindow::replaceJumperByJumperEditor()
{
    const int actualElementIndex = jumperEditor->property("packRow").toInt();
    if (actualElementIndex < 0) return;
    if(actualElementIndex < GlobalDatabase::get()->getEditableGlobalJumpers().count()){
        GlobalDatabase::get()->getEditableGlobalJumpers().replace(actualElementIndex, jumperEditor->getJumperFromWidgetInput());
        jumperEditor->setJumper(&GlobalDatabase::get()->getEditableGlobalJumpers()[actualElementIndex]);
        JumpersListModel * jumpersListModel = dynamic_cast<JumpersListModel *>(jumpersListView->getListModel());
        emit jumpersListModel->dataChanged(jumpersListModel->index(actualElementIndex), jumpersListModel->index(actualElementIndex));
    }
}

void DatabaseEditorWindow::replaceHillByHillEditor()
{
    const int actualElementIndex = hillEditor->property("packRow").toInt();
    if (actualElementIndex < 0) return;
    if(actualElementIndex < GlobalDatabase::get()->getEditableGlobalHills().count()){
        GlobalDatabase::get()->getEditableGlobalHills().replace(actualElementIndex, hillEditor->getHillFromWidgetInput());
        hillEditor->setHill(&GlobalDatabase::get()->getEditableGlobalHills()[actualElementIndex]);
        HillsListModel * hillsListModel = dynamic_cast<HillsListModel *>(hillsListView->getListModel());
        emit hillsListModel->dataChanged(hillsListModel->index(actualElementIndex), hillsListModel->index(actualElementIndex));
    }
}

void DatabaseEditorWindow::replaceCompetitionRuleByCompetitionRulesEditor()
{
    const int actualElementIndex = competitionRulesEditor->property("packRow").toInt();
    if (actualElementIndex < 0) return;
    if(actualElementIndex < GlobalDatabase::get()->getEditableCompetitionRules().count()){
        auto value=competitionRulesEditor->getCompetitionRulesFromWidgetInputs();value.setID(GlobalDatabase::get()->getEditableCompetitionRules()[actualElementIndex].getID());
        GlobalDatabase::get()->getEditableCompetitionRules().replace(actualElementIndex,value);
        competitionRulesEditor->setCompetitionRules(&GlobalDatabase::get()->getEditableCompetitionRules()[actualElementIndex]);
        CompetitionRulesListModel * competitionRulesListModel = dynamic_cast<CompetitionRulesListModel *>(competitionRulesListView->getListModel());
        emit competitionRulesListModel->dataChanged(competitionRulesListModel->index(actualElementIndex), competitionRulesListModel->index(actualElementIndex));
    }
}

void DatabaseEditorWindow::replacePointsForPlacesPresetByEditorObject()
{
    const int actualElementIndex = pointsForPlacesPresetEditor->property("packRow").toInt();
    if (actualElementIndex < 0) return;
    if(actualElementIndex < GlobalDatabase::get()->getEditableGlobalPointsForPlacesPresets().count()){
        GlobalDatabase::get()->getEditableGlobalPointsForPlacesPresets().replace(actualElementIndex, pointsForPlacesPresetEditor->constructPresetFromInputs());
        pointsForPlacesPresetEditor->setPreset(&GlobalDatabase::get()->getEditableGlobalPointsForPlacesPresets()[actualElementIndex]);
        PointsForPlacesPresetsListModel * pointsForPlacesPresetsListModel = dynamic_cast<PointsForPlacesPresetsListModel *>(pointsForPlacesPresetsListView->getListModel());
        emit pointsForPlacesPresetsListModel->dataChanged(pointsForPlacesPresetsListModel->index(actualElementIndex), pointsForPlacesPresetsListModel->index(actualElementIndex));
    }
}

void DatabaseEditorWindow::closeEvent(QCloseEvent *event)
{
    QMessageBox message;
    message.setStyleSheet("background-color: white; color: black;");
    QMessageBox::StandardButton button;
    button = message.question(this, tr("Wyjście z edytora bazy danych"), tr("Czy zapisać zmiany w bazie danych?"), QMessageBox::StandardButton::No | QMessageBox::StandardButton::Cancel | QMessageBox::StandardButton::Yes, QMessageBox::StandardButton::Yes);
    if(button == QMessageBox::Yes)
    {
        if (!saveOpenEditors() || !savePendingProfileEdits()) { event->ignore(); return; }
        if (!GlobalDatabase::get()->writePacks()) {
            QMessageBox::critical(this, tr("Paczki"), tr("Nie udało się zapisać paczek. Zmiany pozostają w edytorze."));
            event->ignore(); return;
        }
        const auto points=GlobalDatabase::get()->getGlobalPointsForPlacesPresets();
        const bool samePoints=std::equal(points.cbegin(),points.cend(),
            tempGlobalPointsForPlacesPresets.cbegin(),tempGlobalPointsForPlacesPresets.cend(),
            [](const PointsForPlacesPreset &left,const PointsForPlacesPreset &right){
                return left.getName()==right.getName() && left.getPointsForPlaces()==right.getPointsForPlaces();
            });
        if(!samePoints && !GlobalDatabase::get()->writePointsForPlacesPresets()) {
            event->ignore();return;
        }
        event->accept();
    }
    else if(button == QMessageBox::Cancel)
    {
        event->ignore();
    }
    else if(button == QMessageBox::No)
    {
        if(!packFilesCaptured || !finishProfileWrites(false) || !restorePackFiles()) {
            QMessageBox::critical(this,tr("Paczki"),tr("Nie udało się przywrócić plików paczek. Edytor pozostanie otwarty."));
            event->ignore();return;
        }
        setProperty("loadingPackEditor",true);
        resetPackEditors();
        GlobalDatabase::get()->restorePackState(originalPacks);
        GlobalDatabase::get()->setGlobalJumpers(tempGlobalJumpers);
        GlobalDatabase::get()->setGlobalHills(tempGlobalHills);
        GlobalDatabase::get()->setGlobalCompetitionsRules(tempGlobalCompetitionRules);
        GlobalDatabase::get()->setGlobalPointsForPlacesPresets(tempGlobalPointsForPlacesPresets);
        event->accept();
    }
    else
        qDebug()<<"invalid button in database editor close event";
}

void DatabaseEditorWindow::reject(){close();}

bool DatabaseEditorWindow::savePendingProfileEdits()
{
    return finishProfileWrites(true);
}

bool DatabaseEditorWindow::finishProfileWrites(bool save)
{
    if(!profileWrites)return true;
    if(save)profileWrites->retryFailed();
    if(profileWrites->busy()){
        QEventLoop wait;
        QProgressDialog progress(tr("Zapisywanie paczek…"),QString(),0,0,this);
        progress.setCancelButton(nullptr);
        progress.setWindowFlag(Qt::WindowCloseButtonHint,false);
        progress.setWindowModality(Qt::WindowModal);
        connect(profileWrites,&SimulationV2::ProfilePackWriteQueue::idle,&wait,&QEventLoop::quit);
        QTimer::singleShot(200,&progress,[&]{if(profileWrites->busy())progress.show();});
        wait.exec(QEventLoop::ExcludeUserInputEvents);
        if(profileWrites->busy())return false;
    }
    const auto error=profileWrites->error();
    if(!save || error.isEmpty())return true;
    QMessageBox::warning(this,tr("Zapis paczek"),error);
    return false;
}

bool DatabaseEditorWindow::restorePackFiles()
{
    const PackPaths paths;
    return waitForFiles(this,tr("Przywracanie paczek…"),[paths,originals=originalPackFiles]{
        for(auto it=originals.cbegin();it!=originals.cend();++it) {
            QFile existing(it.key());
            if(existing.open(QIODevice::ReadOnly) && existing.size()==it.value().size()){
                const auto bytes=existing.readAll();
                if(existing.error()==QFile::NoError && bytes==it.value())continue;
            }
            existing.close();
            if(!QDir().mkpath(QFileInfo(it.key()).absolutePath()))return false;
            QSaveFile file(it.key());
            if(!file.open(QIODevice::WriteOnly) || file.write(it.value())!=it.value().size() || !file.commit())return false;
        }
        for(const auto &path:packFiles(paths))if(!originals.contains(path) && !QFile::remove(path))return false;
        return true;
    });
}

void DatabaseEditorWindow::onJumpersListViewDoubleClicked(const QModelIndex &index)
{
    int row = index.row();
    actualElementIndex = row;
    jumperEditor->setProperty("packRow", row);
    if(jumperEditor->isHidden()){
        jumperEditor->show();
    }
    jumperEditor->setJumper(const_cast<Jumper *>(&GlobalDatabase::get()->getEditableGlobalJumpers().at(row)));
    jumperEditor->fillJumperInputs();
}

void DatabaseEditorWindow::onHillsListViewDoubleClicked(const QModelIndex &index)
{
    int row = index.row();
    actualElementIndex = row;
    hillEditor->setProperty("packRow", row);
    if(hillEditor->isHidden()){
        hillEditor->show();
    }
    hillEditor->setHill(const_cast<Hill *>(&GlobalDatabase::get()->getEditableGlobalHills().at(row)));
    hillEditor->fillHillInputs();
}

void DatabaseEditorWindow::onCompetitionRulesListViewDoubleClicked(const QModelIndex &index)
{
    if(!index.isValid() || index.row()<0 || index.row()>=GlobalDatabase::get()->getEditableCompetitionRules().size())return;
    if(!property("loadingPackEditor").toBool())saveOpenEditors();
    setProperty("loadingPackEditor",true);
    int row = index.row();
    actualElementIndex = row;
    competitionRulesEditor->setProperty("packRow", row);
    if(competitionRulesEditor->isHidden()){
        competitionRulesEditor->show();
    }
    competitionRulesEditor->setCompetitionRules(const_cast<CompetitionRules *>(&GlobalDatabase::get()->getEditableCompetitionRules().at(row)));
    competitionRulesEditor->fillCompetitionRulesInputs();
    setProperty("loadingPackEditor",false);
}

void DatabaseEditorWindow::onPointsForPlacesPresetsListViewDoubleClicked(const QModelIndex &index)
{
    if(!index.isValid() || index.row()<0 || index.row()>=GlobalDatabase::get()->getEditableGlobalPointsForPlacesPresets().size())return;
    if(!property("loadingPackEditor").toBool())saveOpenEditors();
    setProperty("loadingPackEditor",true);
    int row = index.row();
    actualElementIndex = row;
    pointsForPlacesPresetEditor->setProperty("packRow", row);
    if(pointsForPlacesPresetEditor->isHidden()){
        pointsForPlacesPresetEditor->show();
    }
    pointsForPlacesPresetEditor->reset();
    pointsForPlacesPresetEditor->setPreset(const_cast<PointsForPlacesPreset *>(&GlobalDatabase::get()->getEditableGlobalPointsForPlacesPresets().at(row)));
    pointsForPlacesPresetEditor->fill();
    setProperty("loadingPackEditor",false);
}

short DatabaseEditorWindow::getActualElementType() const
{
    return actualElementType;
}

void DatabaseEditorWindow::setActualElementType(short newActualElementType)
{
    actualElementType = newActualElementType;
}

QVector<CompetitionRules> DatabaseEditorWindow::getTempGlobalCompetitionRules() const
{
    return tempGlobalCompetitionRules;
}

void DatabaseEditorWindow::setTempGlobalCompetitionRules(const QVector<CompetitionRules> &newTempGlobalCompetitionRules)
{
    tempGlobalCompetitionRules = newTempGlobalCompetitionRules;
}

QVector<Hill> DatabaseEditorWindow::getTempGlobalHills() const
{
    return tempGlobalHills;
}

void DatabaseEditorWindow::setTempGlobalHills(const QVector<Hill> &newTempGlobalHills)
{
    tempGlobalHills = newTempGlobalHills;
}

QVector<Jumper> DatabaseEditorWindow::getTempGlobalJumpers() const
{
    return tempGlobalJumpers;
}

void DatabaseEditorWindow::setTempGlobalJumpers(const QVector<Jumper> &newTempGlobalJumpers)
{
    tempGlobalJumpers = newTempGlobalJumpers;
}

HillsListModel *DatabaseEditorWindow::getHillsListModel() const
{
    return hillsListModel;
}

void DatabaseEditorWindow::setHillsListModel(HillsListModel *newHillsListModel)
{
    hillsListModel = newHillsListModel;
}

int DatabaseEditorWindow::getActualElementIndex() const
{
    return actualElementIndex;
}

void DatabaseEditorWindow::setActualElementIndex(int newActualElementIndex)
{
    actualElementIndex = newActualElementIndex;
}

JumpersListModel *DatabaseEditorWindow::getJumpersListModel() const
{
    return jumpersListModel;
}

void DatabaseEditorWindow::setJumpersListModel(JumpersListModel *newJumpersListModel)
{
    jumpersListModel = newJumpersListModel;
}

void DatabaseEditorWindow::on_pushButton_sortByCountries_clicked()
{
    if(QMessageBox::question(this,tr("Sortowanie według krajów"),
        tr("Posortować paczkę według krajów? Zmieni to obecną kolejność elementów."),
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    if (!saveOpenEditors()) return;
    if(ui->tabWidget_main->currentWidget() == ui->tab_jumpers)
    {
        QVector<Jumper> temp;
        QVector<QString> countries;
        for(auto & jumper : GlobalDatabase::get()->getEditableGlobalJumpers())
            if(countries.contains(jumper.getCountryCode()) == false)
                countries.push_back(jumper.getCountryCode());
        for(auto & country : countries)
        {
            for(auto & jumper : Team::getJumpersFilteredByCountryCode(GlobalDatabase::get()->getEditableGlobalJumpers(), country))
                temp.push_back(*jumper);
        }
        resetPackEditors();
        GlobalDatabase::get()->setGlobalJumpers(temp);
        jumpersListView->setJumpers(&GlobalDatabase::get()->getEditableGlobalJumpers());
        jumpersListView->setupListModel();
    }
    else if(ui->tabWidget_main->currentWidget() == ui->tab_hills)
    {
        QVector<Hill> temp;
        QVector<QString> countries;
        for(auto & hill : GlobalDatabase::get()->getEditableGlobalHills())
            if(countries.contains(hill.getCountryCode()) == false)
                countries.push_back(hill.getCountryCode());
        for(auto & country : countries)
        {
            for(auto & hill : Hill::getHillsListByCountryCode(GlobalDatabase::get()->getEditableGlobalHills(), country))
                temp.push_back(*hill);
        }
        resetPackEditors();
        GlobalDatabase::get()->setGlobalHills(temp);
        hillsListView->setHills(&GlobalDatabase::get()->getEditableGlobalHills());
        hillsListView->setupListModel();
    }
}

int DatabaseEditorWindow::packKind() const
{
    return ui->tabWidget_main->currentIndex() == 0 ? 0 : ui->tabWidget_main->currentIndex() == 1 ? 1 : 2;
}

void DatabaseEditorWindow::setupPackControls()
{
    auto *panel = new QWidget(this);
    panel->setObjectName("dataPackPanel");
    auto *layout = new QVBoxLayout(panel);
    auto *form = new QFormLayout;
    packChoice = new QComboBox(panel); packChoice->setObjectName("dataPackChoice");
    packName = new QLineEdit(panel); packName->setObjectName("dataPackName");
    form->addRow(tr("Aktywna paczka"), packChoice);
    form->addRow(tr("Nazwa paczki"), packName);
    const QStringList titles{tr("Konkurs"),tr("Kwalifikacje"),tr("Seria próbna"),tr("Trening"),tr("Konkurs drużynowy"),tr("Próbna drużynowa")};
    const auto roles=DataPack::ruleRoles();
    for(int i=0;i<roles.size();++i){auto *choice=new QComboBox(panel);choice->setObjectName("packDefault-"+roles[i]);choice->setAccessibleName(titles[i]);auto *label=new QLabel(titles[i],panel);label->setObjectName(choice->objectName()+"Label");form->addRow(label,choice);
        connect(choice,qOverload<int>(&QComboBox::currentIndexChanged),this,[this,choice,role=roles[i]](int index){if(index>=0)if(auto *pack=GlobalDatabase::get()->activePack(DataPack::Rules))pack->defaultRules[role]=choice->itemData(index).toString();});
    }
    layout->addLayout(form);
    ageSettings = new QWidget(panel);
    auto *ageLayout = new QFormLayout(ageSettings);
    ageFormat = new QComboBox(ageSettings); ageFormat->setObjectName("dataPackAgeFormat");
    ageFormat->addItems({tr("Data urodzenia"), tr("Wiek rocznikowy")});
    referenceYear = new QSpinBox(ageSettings); referenceYear->setObjectName("dataPackReferenceYear"); referenceYear->setRange(1, 9999);
    ageLayout->addRow(tr("Dane urodzenia w paczce"), ageFormat);
    ageLayout->addRow(tr("Rok odniesienia dla wieku"), referenceYear);
    layout->addWidget(ageSettings);
    auto *buttons = new QHBoxLayout;
    auto *create = new QPushButton(tr("Nowa paczka"), panel); create->setObjectName("createDataPack");
    auto *import = new QPushButton(tr("Importuj paczkę…"), panel); import->setObjectName("importDataPack");
    auto *exportPack = new QPushButton(tr("Eksportuj / udostępnij…"), panel); exportPack->setObjectName("exportDataPack");
    buttons->addWidget(create); buttons->addWidget(import); buttons->addWidget(exportPack);
    layout->addLayout(buttons);
    auto *hint = new QLabel(tr("Wybrana paczka jest używana w grze. Eksport tworzy jeden plik do udostępnienia; zasady i presety punktów są w tej samej paczce."), panel);
    hint->setWordWrap(true); layout->addWidget(hint);
    ui->verticalLayout->insertWidget(1, panel);
    connect(packChoice, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](int index) {
        if (index < 0) return;
        if (!saveOpenEditors()) { refreshPackControls(); return; }
        resetPackEditors();
        GlobalDatabase::get()->selectPack(packChoice->itemData(index).toString());
        for (auto *list : {jumpersListView, hillsListView, competitionRulesListView, pointsForPlacesPresetsListView}) list->setupListModel();
        refreshPackControls();
    });
    connect(packName, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (text.trimmed().isEmpty()) return;
        auto *p = GlobalDatabase::get()->activePack(DataPack::Kind(packKind()));
        if(!p)return;
        p->name = text.trimmed();
        packChoice->setItemText(packChoice->currentIndex(), p->name);
    });
    connect(packName, &QLineEdit::editingFinished, this, [this] {
        if (packName->text().trimmed().isEmpty()) {
            const QSignalBlocker block(packName);
            if(auto *pack=GlobalDatabase::get()->activePack(DataPack::Kind(packKind())))packName->setText(pack->name);
        }
    });
    auto formatChanged = [this] {
        if (!saveOpenEditors()) { refreshPackControls(); return; }
        auto *p = GlobalDatabase::get()->activePack(DataPack::Jumpers);
        p->ageMode = ageFormat->currentIndex() == 1;
        p->referenceYear = referenceYear->value();
        jumperEditor->setAgeFormat(p->ageMode, p->referenceYear);
    };
    connect(ageFormat, qOverload<int>(&QComboBox::currentIndexChanged), this, formatChanged);
    connect(referenceYear, qOverload<int>(&QSpinBox::valueChanged), this, formatChanged);
    connect(create, &QPushButton::clicked, this, [this] {
        if (!saveOpenEditors()) return;
        bool ok;
        const auto name = QInputDialog::getText(this, tr("Nowa paczka"), tr("Nazwa paczki"), QLineEdit::Normal, {}, &ok).trimmed();
        if (!ok || name.isEmpty()) return;
        resetPackEditors();
        DataPack p; p.name = name; p.kind = DataPack::Kind(packKind());
        GlobalDatabase::get()->addPack(p);
        for (auto *list : {jumpersListView, hillsListView, competitionRulesListView, pointsForPlacesPresetsListView}) list->setupListModel();
        refreshPackControls();
    });
    connect(import,&QPushButton::clicked,this,[this]{const auto file=QFileDialog::getOpenFileName(this,tr("Wczytaj paczkę"),{},tr("Paczka Sj.Sim (*.sjsim-pack)"));if(file.isEmpty())return;QStringList installed;QString error;if(!ResourceLibraryWindow::installPackage(this,file,installed,error))QMessageBox::warning(this,tr("Paczka"),error);});
    connect(exportPack, &QPushButton::clicked, this, [this] {
        if (!saveOpenEditors()) return;
        auto *db = GlobalDatabase::get(); db->syncActivePacks();
        const auto *pack=db->activePack(DataPack::Kind(packKind()));if(!pack)return;
        const auto object = pack->toJson();
        const auto path=QFileDialog::getSaveFileName(this,tr("Udostępnij paczkę"),"SjSim.sjsim-pack",tr("Paczka Sj.Sim (*.sjsim-pack)"));
        if(path.isEmpty())return;QString error;
        if(!ResourceBundle::exportPack(path,object,{},error))QMessageBox::warning(this,tr("Eksport paczki"),error);
    });
    resetPackEditors();
    refreshPackControls();
}

void DatabaseEditorWindow::refreshPackControls()
{
    if (!packChoice) return;
    auto *db = GlobalDatabase::get();db->syncActivePacks();
    const auto kind = DataPack::Kind(packKind());
    const QSignalBlocker choiceBlock(packChoice), nameBlock(packName), formatBlock(ageFormat), yearBlock(referenceYear);
    packChoice->clear();
    for (const auto &p : db->getPacks()) if (p.kind == kind) packChoice->addItem(p.name, p.id);
    packChoice->setCurrentIndex(packChoice->findData(db->activePackId(kind)));
    auto *p = db->activePack(kind);
    for(const auto &role:DataPack::ruleRoles())if(auto *choice=findChild<QComboBox *>("packDefault-"+role)){
        QSignalBlocker block(choice);choice->clear();const auto *pack=db->activePack(DataPack::Rules);const int type=role.startsWith("team")?CompetitionRules::Team:CompetitionRules::Individual;
        if(pack)for(const auto &rule:pack->rules)if(rule.getCompetitionType()==type)choice->addItem(rule.getName(),rule.getIDStr());
        choice->setEnabled(choice->count()>0);if(choice->count()==0)choice->addItem(tr("Brak zasad tego typu"));
        const int selected=pack?pack->defaultRule(role):-1;if(selected>=0)choice->setCurrentIndex(choice->findData(pack->rules[selected].getIDStr()));
        choice->setVisible(kind==DataPack::Rules);if(auto *label=findChild<QLabel *>(choice->objectName()+"Label"))label->setVisible(kind==DataPack::Rules);
    }

    packName->setEnabled(p!=nullptr);packName->setText(p?p->name:QString());
    ageSettings->setVisible(p && kind == DataPack::Jumpers);
    if (p && kind == DataPack::Jumpers) {
        ageFormat->setCurrentIndex(p->ageMode ? 1 : 0);
        referenceYear->setValue(p->referenceYear);
        jumperEditor->setAgeFormat(p->ageMode, p->referenceYear);
    }
}

void DatabaseEditorWindow::resetPackEditors()
{
    for (QWidget *editor : QVector<QWidget *>{jumperEditor, hillEditor, competitionRulesEditor, pointsForPlacesPresetEditor}) {
        editor->hide(); editor->setProperty("packRow", -1);
    }
    jumperEditor->setJumper(nullptr); hillEditor->setHill(nullptr);
    competitionRulesEditor->setCompetitionRules(nullptr); pointsForPlacesPresetEditor->setPreset(nullptr);
    actualElementIndex = -1;
}

bool DatabaseEditorWindow::saveOpenEditors()
{
    if (!jumperEditor->isHidden()) {
        if (!jumperEditor->validateBirthInput()) return false;
        replaceJumperByJumperEditor();
    }
    if (!hillEditor->isHidden()) replaceHillByHillEditor();
    if (!competitionRulesEditor->isHidden()) replaceCompetitionRuleByCompetitionRulesEditor();
    if (!pointsForPlacesPresetEditor->isHidden()) replacePointsForPlacesPresetByEditorObject();
    return true;
}

bool DatabaseEditorWindow::prepareResourceImport(){if(!saveOpenEditors() || !savePendingProfileEdits())return false;resetPackEditors();return GlobalDatabase::get()->writePacks()&&GlobalDatabase::get()->writePointsForPlacesPresets();}
void DatabaseEditorWindow::finishResourceRemoval(const QStringList &removed){
    QSet<QString> deletedIds,deletedPoints;
    for(const auto &key:removed){
        const auto kind=key.section('/',0,0),file=key.section('/',1);
        if(kind=="Athletes" || kind=="Hills" || kind=="Rules")deletedIds.insert(kind=="Athletes"?file:QFileInfo(file).completeBaseName());
        const auto relative=(kind=="Calendars" || kind=="Saves"?kind+"/":"Packs/"+kind+"/")+file;
        const auto full=QDir::cleanPath(UserDataPaths::path(relative));
        if(kind=="Points")deletedPoints.insert(QJsonDocument::fromJson(originalPackFiles.value(full)).object()["points-for-places-preset"].toObject()["name"].toString());
        for(auto it=originalPackFiles.begin();it!=originalPackFiles.end();){
            if(it.key()==full || (kind=="Athletes" && it.key().startsWith(full+"/")))it=originalPackFiles.erase(it);else ++it;
        }
    }
    auto &retained=originalPacks.packs;
    retained.erase(std::remove_if(retained.begin(),retained.end(),[&](const DataPack &pack){return deletedIds.contains(pack.id);}),retained.end());
    auto &active=originalPacks.active;
    for(int kind=0;kind<3;++kind)if(deletedIds.contains(active[kind])){
        DataPack replacement;replacement.kind=DataPack::Kind(kind);replacement.id.clear();
        for(const auto &candidate:retained)if(int(candidate.kind)==kind){replacement=candidate;break;}
        active[kind]=replacement.id;
        if(kind==0)tempGlobalJumpers=replacement.jumpers;
        else if(kind==1)tempGlobalHills=replacement.hills;
        else tempGlobalCompetitionRules=replacement.rules;
    }
    tempGlobalPointsForPlacesPresets.erase(std::remove_if(tempGlobalPointsForPlacesPresets.begin(),tempGlobalPointsForPlacesPresets.end(),[&](const PointsForPlacesPreset &preset){return deletedPoints.contains(preset.getName());}),tempGlobalPointsForPlacesPresets.end());
    const auto selection=SimulationV2::CatalogPaths::defaults().selection;
    if(originalPackFiles.contains(selection)){
        auto catalog=QJsonDocument::fromJson(originalPackFiles.value(selection)).object();QJsonArray order;
        for(const auto &entry:catalog["order"].toArray())if(!deletedIds.contains(entry.toString().section('/',1)))order.append(entry);
        QJsonArray activeIds;for(const auto &id:active)activeIds.append(id);
        catalog["order"]=order;catalog["active"]=activeIds;originalPackFiles[selection]=QJsonDocument(catalog).toJson();
    }
    finishResourceImport({});
}

void DatabaseEditorWindow::finishResourceImport(const QStringList &installed){
    auto *db=GlobalDatabase::get();db->loadPacks();db->loadPointsForPlacesPresets();
    db->getEditableGlobalCalendarPresets().clear();db->loadCalendarPresets();db->setLoadedSimulationSaves(false);
    // Imports are explicit library actions. Discarding subsequent editor changes
    // must not delete the freshly installed resources.
    QSet<QString> newIds;
    for(const auto &key:installed){const auto kind=key.section('/',0,0);const auto file=key.section('/',1);
        if(kind=="Athletes")newIds.insert(file);else if(kind=="Hills"||kind=="Rules")newIds.insert(QFileInfo(file).completeBaseName());
        const auto relative=(kind=="Calendars"||kind=="Saves"?kind+"/":"Packs/"+kind+"/")+file;
        QStringList paths;const auto full=UserDataPaths::path(relative);
        if(kind=="Athletes")paths.append(full+"/pack.json");else paths.append(full);
        for(const auto &path:paths)if(!originalPackFiles.contains(path)){QFile input(path);if(input.open(QIODevice::ReadOnly))originalPackFiles.insert(path,input.readAll());}
        if(kind=="Points")for(const auto &preset:db->getGlobalPointsForPlacesPresets())if(preset.getName()==QFileInfo(file).completeBaseName())tempGlobalPointsForPlacesPresets.append(preset);
    }
    for(const auto &pack:db->getPacks())if(newIds.contains(pack.id)){
        originalPacks.packs.append(pack);
        if(originalPacks.active[int(pack.kind)].isEmpty()){
            originalPacks.active[int(pack.kind)]=pack.id;
            if(pack.kind==DataPack::Jumpers)tempGlobalJumpers=pack.jumpers;
            else if(pack.kind==DataPack::Hills)tempGlobalHills=pack.hills;
            else tempGlobalCompetitionRules=pack.rules;
        }
    }
    for(auto *list:{jumpersListView,hillsListView,competitionRulesListView,pointsForPlacesPresetsListView})list->setupListModel();refreshPackControls();
    for(const auto *name:{"athleteStudio","hillStudio"})if(auto *studio=property(name).value<QObject *>())QMetaObject::invokeMethod(studio,"reloadPacks");
}
