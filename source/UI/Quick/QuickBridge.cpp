#include "../../competitions/PausedCompetition.h"
#include "../../global/AppPaths.h"
#include "../Library/ResourceLibraryWindow.h"
#include "../Seasons/Stats/JumperStatsWindow.h"
#include "../../balance/BalanceLabController.h"
#include "../../form-engine/FormLab.h"
#include "QuickUi.h"
#include "QuickWindProfile.h"
#include "QuickView.h"
#include "QuickCalendar.h"
#include "QuickRoster.h"
#include "QuickRaceStats.h"
#include "../../seasons/VirtualStandings.h"
#include "QuickBroadcast.h"
#include "../../jump3d/Scenery.h"
#include "../EditorWidgets/KOSystem/KOGroupsListView.h"
#include "../EditorWidgets/JumpersListEditorWindow.h"
#include "../EditorWidgets/TeamsEditing/TeamEditorWidget.h"
#include "../Seasons/CalendarEditor/CalendarEditorWidget.h"
#include "../Seasons/SimulationSaveManagerWindow.h"
#include "../mainwindow.h"
#include "../AuthorWindow.h"
#include "../Competition/CompetitionManagerWindow.h"
#include "../EditorWidgets/CompetitionRulesEditorWidget.h"
#include "../Competition/CompetitionConfigWindow.h"
#include "../ResultsShowing/JumpDataDetailedInfoWindow.h"
#include "../ResultsShowing/ResultsHistoryWidget.h"
#include "../EditorWidgets/HillEditorWidget.h"
#include "../EditorWidgets/CompetitionRulesEditorWidget.h"
#include "../EditorWidgets/ClassificationEditorWidget.h"
#include "../EditorWidgets/PointsForPlacesPresetEditorWidget.h"
#include "../EditorWidgets/WindsGeneratorSettingsEditorWidget.h"
#include "../EditorWidgets/WindsGeneratorSettingsWidgetInputItem.h"
#include "../DatabaseEditor/DatabaseItemsListView.h"
#include "../../competitions/CompetitionManagers/TeamCompetitionManager.h"
#include "../../competitions/CompetitionManagers/IndividualCompetitionManager.h"
#include "../../competitions/CompetitionManagers/KORoundManager.h"
#include "../../global/GlobalDatabase.h"
#include "../../global/GlobalAppSettings.h"
#include "../../global/DiscordWebhook.h"
#include "../../global/CountryFlagsManager.h"
#include "../../global/CountryCodes.h"
#include <QDir>
#include <QFileInfo>
#include <QLocale>
#include <QFile>
#include <QUrl>
#include <QApplication>
#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QFileDialog>
#include <QSaveFile>
#include <QJsonDocument>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QSlider>
#include <QLabel>
#include <QLineEdit>
#include <QTextBrowser>
#include <QPlainTextEdit>
#include <QGroupBox>
#include <QTabWidget>
#include <QToolBox>
#include <QStackedWidget>
#include <QScrollArea>
#include <QSplitter>
#include <QGridLayout>
#include <QFormLayout>
#include <QBoxLayout>
#include <QToolButton>
#include <QPushButton>
#include <QMenu>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QQuickItem>
#include <QSettings>
#include <QTimer>
#include <QChartView>
#include <QDialogButtonBox>
#include <QProgressBar>
#include <QDateTimeEdit>
#include <QInputDialog>
#include <QValidator>
#include <QShortcut>
#include <QMessageBox>
#include <QProgressDialog>
#include <QCheckBox>
#include <QRegularExpression>
#include <cmath>
#include <functional>
#include <algorithm>
QT_CHARTS_USE_NAMESPACE
#include "Jump3DScript.h"
#include "../../playground/PlaygroundModel.h"
#include "Jump3DView.h"
#include "QuickRaceStandings.h"

QString quickPicture(const QPixmap &pixmap);
QString quickDecoration(const QVariant &value);
namespace {
std::optional<Jump3D::HillCertificate> raceHillShape(const Hill *hill);
bool legacyWebhookControl(const QObject *object) {
    // The contest menu exposes this action even before a webhook has been set.
    if(!object || object->objectName()=="pushButton_configureDiscord")return false;
    if(object->objectName().contains("webhook",Qt::CaseInsensitive))return true;
    if(auto *button=qobject_cast<const QAbstractButton *>(object))return button->text().contains("webhook",Qt::CaseInsensitive);
    if(auto *action=qobject_cast<const QAction *>(object))return action->text().contains("webhook",Qt::CaseInsensitive);
    return false;
}
// The classifications of the season that this competition counts for.
QVector<Classification *> seasonClassifications(CompetitionManagerWindow &window) {
    QVector<Classification *> choices;auto *event=window.getManager()->getCompetitionInfo();
    if(window.getSingleCompetition() || !event || event->getSerieType()!=CompetitionInfo::Competition)return choices;
    for(auto *classification:event->getClassificationsReference())if(classification)choices.append(classification);
    return choices;
}
QString flagSource(const QString &country) {
    const auto path=AppPaths::flagFile(country);
    static QHash<QString,QString> cache;
    if(!cache.contains(path))cache.insert(path,QFile::exists(path)?QUrl::fromLocalFile(path).toString():QString());
    return cache.value(path);
}
QString standardCaption(int button) {
    switch(button) {
    case QMessageBox::Ok:return QuickBridge::tr("OK");
    case QMessageBox::Yes:return QuickBridge::tr("Tak");
    case QMessageBox::No:return QuickBridge::tr("Nie");
    case QMessageBox::Cancel:return QuickBridge::tr("Anuluj");
    case QMessageBox::Close:return QuickBridge::tr("Zamknij");
    case QMessageBox::Save:return QuickBridge::tr("Zapisz");
    case QMessageBox::SaveAll:return QuickBridge::tr("Zapisz wszystko");
    case QMessageBox::Discard:return QuickBridge::tr("Odrzuć");
    case QMessageBox::Apply:return QuickBridge::tr("Zastosuj");
    case QMessageBox::Reset:return QuickBridge::tr("Resetuj");
    case QMessageBox::RestoreDefaults:return QuickBridge::tr("Przywróć domyślne");
    case QMessageBox::Retry:return QuickBridge::tr("Ponów");
    case QMessageBox::Ignore:return QuickBridge::tr("Ignoruj");
    case QMessageBox::Abort:return QuickBridge::tr("Przerwij");
    case QMessageBox::YesToAll:return QuickBridge::tr("Tak dla wszystkich");
    case QMessageBox::NoToAll:return QuickBridge::tr("Nie dla wszystkich");
    case QMessageBox::Open:return QuickBridge::tr("Otwórz");
    case QMessageBox::Help:return QuickBridge::tr("Pomoc");
    default:return {};
    }
}
QString readableHtml(QString html) {
    html.remove(QRegularExpression("(?:color|background-color|font-family|font-size)\\s*:[^;\"]+;?",QRegularExpression::CaseInsensitiveOption));
    html.remove(QRegularExpression("color=[\"][^\"]*[\"]",QRegularExpression::CaseInsensitiveOption));
    return html;
}
}

void QuickNode::update(const QVariantMap &values,const QVariantList &children) {
    if(m_values!=values) { m_values=values; emit valuesChanged(); }
    if(m_children!=children) { m_children=children; emit childrenChanged(); }
}
// A certificate of the hill, or a profile from which its shape can be made.
static bool shownIn3D(const Hill &hill)
{
    const auto profile=hill.getSimulationProfile();
    return Jump3DView::certificates().find(hill.getName(),hill.getKPoint(),hill.getHSPoint()) || (profile && (profile->geometry["mode"]=="custom" || (profile->k>=10 && profile->k<=350 && profile->hs<=400)));
}

// The hill of a competition that is being prepared, when the 3D view can show it.
static bool preparedIn3D(CompetitionConfigWindow *configuration)
{
    if(!configuration)return false;
    if(configuration->getType()==CompetitionConfigWindow::SeasonCompetition) {
        const auto *event=configuration->getSeasonCompetition();const auto *hill=event?event->getHill():nullptr;return hill && shownIn3D(*hill);
    }
    const auto hill=configuration->configuredHill();return hill.getKPoint()>0 && hill.getHSPoint()>0 && shownIn3D(hill);
}

QuickAppearance::QuickAppearance(QObject *parent) : QObject(parent) {
    QSettings settings;
    m_windSectors=settings.value("quickUi/windSectors",true).toBool();
    m_windDiagnostics=settings.value("quickUi/windDiagnostics",false).toBool();
    m_teamResultsMode=qBound(0,settings.value("quickUi/teamResultsMode",0).toInt(),2);
    m_virtualStandings=settings.value("quickUi/virtualStandings",false).toBool();
    m_broadcastPreview=settings.value("quickUi/broadcast/preview",true).toBool();
    m_broadcastResults=settings.value("quickUi/broadcast/results",true).toBool();
    m_broadcastMode=qBound(0,settings.value("quickUi/broadcast/mode",0).toInt(),2);
    m_broadcastWhole=settings.value("quickUi/broadcast/wholeResults",false).toBool();
    m_playIn3D=settings.value("quickUi/playIn3D",true).toBool();
    m_broadcastJingle=settings.value("quickUi/broadcast/jingle",true).toBool();
    m_placeArrows=settings.value("quickUi/placeArrows",false).toBool();
    m_dark=settings.value("quickUi/dark",false).toBool();
    m_colorTheme=qBound(0,settings.value("quickUi/colorTheme",0).toInt(),2);
    m_compactUi=false; // The previous density preset is superseded by the continuous UI scale.
    m_uiScale=qBound(.5,settings.value("quickUi/uiScale",DefaultUiScale).toDouble(),1.5);
    m_reducedMotion=settings.value("quickUi/reducedMotion",false).toBool();
    m_textScale=qBound(.75,settings.value("quickUi/textScale",1.).toDouble(),2.);
}
void QuickAppearance::setVirtualStandings(bool shown){if(shown==m_virtualStandings)return;m_virtualStandings=shown;QSettings().setValue("quickUi/virtualStandings",shown);emit virtualStandingsChanged();emit changed();}
void QuickAppearance::setBroadcastPreview(bool shown){if(shown==m_broadcastPreview)return;m_broadcastPreview=shown;QSettings().setValue("quickUi/broadcast/preview",shown);emit changed();}
void QuickAppearance::setPlayIn3D(bool chosen){if(chosen==m_playIn3D)return;m_playIn3D=chosen;QSettings().setValue("quickUi/playIn3D",chosen);emit changed();}
void QuickAppearance::setBroadcastResults(bool shown){if(shown==m_broadcastResults)return;m_broadcastResults=shown;QSettings().setValue("quickUi/broadcast/results",shown);emit changed();}
void QuickAppearance::setBroadcastMode(int mode){mode=qBound(0,mode,2);if(mode==m_broadcastMode)return;m_broadcastMode=mode;QSettings().setValue("quickUi/broadcast/mode",mode);broadcastChanged();}
// The settings keep only what differs from the usual set of a style, so every style has its own choice.
static QString broadcastChangesKey(int style){return "quickUi/broadcast/cards"+QString::number(style);}
static const QStringList broadcastEvents{"contest","qualification","trial","training"},broadcastShots{"fans","forerunner","eyes","tricks"}; // the events in the order of Broadcast::Event::Kind
Broadcast::Plan QuickAppearance::programme() const
{
    QSettings settings;Broadcast::Plan plan(m_broadcastMode);
    for(const auto &key:settings.value(broadcastChangesKey(m_broadcastMode)).toStringList())if(!plan.cards.remove(key))plan.cards.insert(key);
    plan.tempo=QVector<double>{1.35,1.,.7}[qBound(0,settings.value("quickUi/broadcast/tempo",1).toInt(),2)];
    plan.curious=qBound(0,settings.value("quickUi/broadcast/curious",int(Broadcast::Plan::Usual)).toInt(),2);
    plan.prices=settings.value("quickUi/broadcast/prices",true).toBool();
    for(const auto &event:settings.value("quickUi/broadcast/silent").toStringList())if(const int kind=broadcastEvents.indexOf(event);kind>=0)plan.silent.insert(kind);
    return plan;
}
QVariantMap QuickAppearance::broadcastPlan() const
{
    if(!m_broadcastPlan.isEmpty())return m_broadcastPlan;
    QSettings settings;const auto plan=programme();const auto quiet=settings.value("quickUi/broadcast/shotsOff").toStringList();QVariantMap cards,events,shots;
    for(const auto &key:Broadcast::Plan::before()+Broadcast::Plan::between()+Broadcast::Plan::ending())cards[key]=plan.cards.contains(key);
    for(int i=0;i<broadcastEvents.size();++i)events[broadcastEvents[i]]=!plan.silent.contains(i);
    for(const auto &shot:broadcastShots)shots[shot]=!quiet.contains(shot);
    const int tempo=qBound(0,settings.value("quickUi/broadcast/tempo",1).toInt(),2),often=qBound(0,settings.value("quickUi/broadcast/shots",2).toInt(),3);
    m_broadcastPlan={{"cards",cards},{"events",events},{"shotKinds",shots},{"tempo",tempo},{"curious",plan.curious},{"prices",plan.prices},{"shots",often},
        {"own",plan.cards!=Broadcast::Plan::usual(m_broadcastMode) || tempo!=1 || plan.curious!=Broadcast::Plan::Usual || !plan.prices || often!=2 || !plan.silent.isEmpty() || !quiet.isEmpty()}};
    return m_broadcastPlan;
}
void QuickAppearance::setBroadcastPlan(const QString &key,const QVariant &value)
{
    if(!QStringList{"tempo","curious","prices","shots"}.contains(key) || broadcastPlan().value(key)==value)return;
    QSettings().setValue("quickUi/broadcast/"+key,value);broadcastChanged();
}
void QuickAppearance::switchBroadcast(const QString &list,const QString &key,bool shown)
{
    const auto known=broadcastPlan().value(list).toMap();if(!known.contains(key) || known.value(key).toBool()==shown)return;
    const QString name=list=="cards"?broadcastChangesKey(m_broadcastMode):list=="events"?QString("quickUi/broadcast/silent"):QString("quickUi/broadcast/shotsOff");
    QSettings settings;auto changes=settings.value(name).toStringList();if(!changes.removeAll(key))changes.append(key);
    settings.setValue(name,changes);broadcastChanged();
}
void QuickAppearance::resetBroadcast()
{
    QSettings settings;for(const auto &key:{broadcastChangesKey(m_broadcastMode),QString("quickUi/broadcast/silent"),QString("quickUi/broadcast/shotsOff"),QString("quickUi/broadcast/tempo"),QString("quickUi/broadcast/curious"),QString("quickUi/broadcast/prices"),QString("quickUi/broadcast/shots")})settings.remove(key);
    broadcastChanged();
}
void QuickAppearance::setBroadcastWhole(bool whole){if(whole==m_broadcastWhole)return;m_broadcastWhole=whole;QSettings().setValue("quickUi/broadcast/wholeResults",whole);emit changed();}
void QuickAppearance::setBroadcastJingle(bool played){if(played==m_broadcastJingle)return;m_broadcastJingle=played;QSettings().setValue("quickUi/broadcast/jingle",played);emit changed();}
void QuickAppearance::setPlaceArrows(bool shown){if(shown==m_placeArrows)return;m_placeArrows=shown;QSettings().setValue("quickUi/placeArrows",shown);emit changed();}
void QuickAppearance::setTeamResultsMode(int mode){mode=qBound(0,mode,2);if(mode==m_teamResultsMode)return;m_teamResultsMode=mode;QSettings().setValue("quickUi/teamResultsMode",mode);emit changed();}
void QuickAppearance::setColorTheme(int value) { value=qBound(0,value,2);if(value==m_colorTheme)return;m_colorTheme=value;QSettings().setValue("quickUi/colorTheme",value);emit changed(); }
void QuickAppearance::setDark(bool value) { if(value==m_dark) return; m_dark=value; QSettings().setValue("quickUi/dark",value); emit changed(); }
void QuickAppearance::setCompactUi(bool value) { if(value==m_compactUi)return; m_compactUi=value;QSettings().setValue("quickUi/compactUi",value);emit changed(); }
void QuickAppearance::setReducedMotion(bool value) { if(value==m_reducedMotion) return; m_reducedMotion=value; QSettings().setValue("quickUi/reducedMotion",value); emit changed(); }
void QuickAppearance::setUiScale(qreal value) { if(!qIsFinite(value))return;value=qBound(.5,value,1.5);if(qFuzzyCompare(value,m_uiScale))return;m_uiScale=value;QSettings().setValue("quickUi/uiScale",value);emit changed(); }
void QuickAppearance::setTextScale(qreal value) { value=qBound(.75,value,2.); if(qFuzzyCompare(value,m_textScale)) return; m_textScale=value; QSettings().setValue("quickUi/textScale",value); emit changed(); }

QuickBridge::QuickBridge(QWidget *window,QWidget *content,QuickAppearance *appearance,bool home)
    : QObject(window), m_window(window), m_content(content), m_appearance(appearance), m_root(new QuickNode(this)), m_home(home) {
    if(auto *season=qobject_cast<SimulationSaveManagerWindow *>(window))connect(season,&SimulationSaveManagerWindow::seasonProfileSelectionChanged,this,&QuickBridge::deferRefresh);
    if(qobject_cast<CompetitionManagerWindow *>(window))
        connect(appearance,&QuickAppearance::virtualStandingsChanged,this,&QuickBridge::deferRefresh);
    auto *timer=new QTimer(this); timer->setInterval(qobject_cast<SimulationSaveManagerWindow *>(window)?750:120);
    connect(timer,&QTimer::timeout,this,[this] { if(m_view && m_view->isVisible()) refresh(); });
    connect(window,&QWidget::windowTitleChanged,this,&QuickBridge::changed);
    if(auto *competition=qobject_cast<CompetitionManagerWindow *>(window))
        connect(competition,&CompetitionManagerWindow::liveStageChanged,this,[this,competition](int stage){
            for(auto *table:m_tables)table->setFrozen(stage>0);
            // Distance, marks and judge controls arrive in the same event loop turn.
            if(stage>=2 && competition->isJump3DOpen())deferRefresh();
            else refresh();
        });
    timer->start(); refresh();
}
void QuickBridge::setView(QQuickWidget *view) {
    m_view=view;
    connect(view->quickWindow(),&QQuickWindow::activeFocusItemChanged,this,&QuickBridge::focusChanged);
}
QQuickWidget *QuickBridge::view() const { return m_view; }
bool QuickBridge::editingText() const {
    auto *item=m_view?m_view->quickWindow()->activeFocusItem():nullptr;
    return item && (item->inherits("QQuickTextInput") || item->inherits("QQuickTextEdit"));
}
void QuickBridge::suspend() { if(m_view) m_view->setSource(QUrl()); }
void QuickBridge::resume() {
    if(m_view && m_view->source().isEmpty()) { refresh();QuickView::load(m_view,QUrl(m_view->property("quickSource").toString())); }
}
QuickBridge::~QuickBridge() {
    // Drop the scene while the context and table adapters are still valid.
    if(m_view) { m_view->setSource(QUrl()); delete m_view; }
}
QString QuickBridge::title() const {
    if(!m_window)return {};
    const CompetitionInfo *event=nullptr;
    if(auto *race=qobject_cast<CompetitionManagerWindow *>(m_window))if(race->getManager())event=race->getManager()->getCompetitionInfo();
    if(auto *configuration=qobject_cast<CompetitionConfigWindow *>(m_window))event=configuration->getSeasonCompetition();
    if(event)switch(event->getSerieType()) {
    case CompetitionInfo::Training:return tr("Trening");
    case CompetitionInfo::TrialRound:return tr("Seria próbna");
    case CompetitionInfo::Qualifications:return tr("Kwalifikacje");
    default:break;
    }
    const QHash<QString,QString> titles{{"JumpersFormGeneratorConfigWindow",tr("Generator formy")},{"JumpersListEditorWindow",tr("Lista zawodników")},{"CompetitionConfigWindow",tr("Konkurs")},{"CompetitionManagerWindow",tr("Konkurs")},{"SingleJumpsConfigWindow",tr("Pojedyncze skoki")},{"AppSettingsWindow",tr("Ustawienia")},{"DatabaseEditorWindow",tr("Baza danych")},{"SimulationSavesWindow",tr("Zapisy")},{"SimulationSaveManagerWindow",tr("Sezon")},{"NewSimulationSaveConfigurationWindow",tr("Nowy zapis")}};
    if(profile()=="AuthorWindow")return AuthorWindow::tr("O autorze");
    if(profile()=="KOGroupEditorWidget")return tr("Grupa KO");
    if(profile()=="QProgressDialog" && m_window->windowTitle().isEmpty())return tr("Postęp");
    return titles.value(profile(),m_window->windowTitle());
}
QString QuickBridge::profile() const { return m_home ? "home" : m_window ? QString::fromLatin1(m_window->metaObject()->className()) : QString(); }
QString QuickBridge::version() const { return appVersion; }
QVariantMap QuickBridge::library() const {
    return {{"jumpers",GlobalDatabase::get()->getEditableGlobalJumpers().size()},
            {"hills",GlobalDatabase::get()->getEditableGlobalHills().size()}};
}
int QuickBridge::idFor(QObject *object) {
    if(!object) return -1;
    if(m_ids.contains(object)) return m_ids.value(object);
    const int id=++m_nextId; m_ids.insert(object,id); m_objects.insert(id,object);
    auto *widget=qobject_cast<QWidget *>(object);
    if(auto *spin=qobject_cast<QSpinBox *>(object))connect(spin,QOverload<int>::of(&QSpinBox::valueChanged),this,&QuickBridge::deferRefresh);
    else if(auto *spin=qobject_cast<QDoubleSpinBox *>(object))connect(spin,QOverload<double>::of(&QDoubleSpinBox::valueChanged),this,&QuickBridge::deferRefresh);
    else if(auto *choice=qobject_cast<QComboBox *>(object))connect(choice,QOverload<int>::of(&QComboBox::currentIndexChanged),this,&QuickBridge::deferRefresh);
    else if(auto *input=qobject_cast<QLineEdit *>(object))connect(input,&QLineEdit::textChanged,this,&QuickBridge::deferRefresh);
    else if(auto *button=qobject_cast<QAbstractButton *>(object))connect(button,&QAbstractButton::toggled,this,&QuickBridge::deferRefresh);
    connect(object,&QObject::destroyed,this,[this,object,id,widget] {
        auto *entry=m_nodes.take(object);
        if(entry) entry->deleteLater();
        m_captions.remove(widget);m_windUndo.remove(object);
        m_ids.remove(object); m_objects.remove(id);
    });
    return id;
}
QuickNode *QuickBridge::identity(QObject *object) {
    idFor(object);
    if(!m_nodes.contains(object)) m_nodes.insert(object,new QuickNode(this));
    return m_nodes.value(object);
}
QVariantList QuickBridge::childNodes(QLayout *layout) {
    QVariantList children;
    if(!layout) return children;
    if(auto *form=qobject_cast<QFormLayout *>(layout)) {
        for(int row=0;row<form->rowCount();++row) {
            // Qt also returns a spanning item for FieldRole. Project it once,
            // before handling the separate label/field cells.
            if(auto *item=form->itemAt(row,QFormLayout::SpanningRole)) {
                auto *entry=item->widget()?node(item->widget()):layoutNode(item->layout());
                if(entry)children.append(QVariant::fromValue(entry));
                continue;
            }
            auto *labelItem=form->itemAt(row,QFormLayout::LabelRole);
            auto *fieldItem=form->itemAt(row,QFormLayout::FieldRole);
            if(labelItem && fieldItem && labelItem->widget() && (fieldItem->widget() || fieldItem->layout())) {
                auto *label=qobject_cast<QLabel *>(labelItem->widget());
                if(fieldItem->widget()) m_captions.insert(fieldItem->widget(),label ? label->text().remove('&') : QString());
                auto *field=fieldItem->widget()?node(fieldItem->widget()):layoutNode(fieldItem->layout());
                if(field) {
                    auto values=field->values();
                    values["label"]=label ? label->text().remove('&') : QString();
                    field->update(values,field->children()); children.append(QVariant::fromValue(field));
                }
            } else for(auto role:{QFormLayout::LabelRole,QFormLayout::FieldRole}) {
                if(auto *item=form->itemAt(row,role)) {
                    auto *entry=item->widget()?node(item->widget()):layoutNode(item->layout());
                    if(entry) children.append(QVariant::fromValue(entry));
                }
            }
        }
    } else if(auto *grid=qobject_cast<QGridLayout *>(layout)) {
        // Preserve each labelled row as a unit when a dense desktop grid stacks.
        for(int row=0;row<grid->rowCount();++row) {
            QVariantList entries;
            for(int i=0;i<grid->count();++i) {
                int r,c,rs,cs; grid->getItemPosition(i,&r,&c,&rs,&cs);
                if(r!=row) continue;
                auto *item=grid->itemAt(i);
                auto *entry=item->widget()?node(item->widget()):layoutNode(item->layout());
                if(entry) entries.append(QVariant::fromValue(entry));
            }
            if(entries.isEmpty()) continue;
            const QByteArray key=QByteArray("quickRow")+QByteArray::number(row);
            auto *rowObject=layout->property(key).value<QObject *>();
            if(!rowObject) { rowObject=new QObject(layout); layout->setProperty(key,rowObject?QVariant::fromValue(rowObject):QVariant()); }
            auto *entry=identity(rowObject);
            entry->update({{"id",idFor(rowObject)}, {"kind","row"}},entries);
            children.append(QVariant::fromValue(entry));
        }
    } else {
        for(int i=0;i<layout->count();++i) {
            auto *item=layout->itemAt(i);
            auto *entry=item->widget()?node(item->widget()):layoutNode(item->layout());
            if(entry) children.append(QVariant::fromValue(entry));
        }
    }
    return children;
}
QuickNode *QuickBridge::layoutNode(QLayout *layout) {
    if(!layout) return nullptr;
    auto *entry=identity(layout);
    const auto children=childNodes(layout);
    QString kind="column";
    if(qobject_cast<QFormLayout *>(layout)) kind="form";
    if(profile()=="SimulationSaveManagerWindow" && layout->objectName()=="formLayout") kind="row";
    if(auto *box=qobject_cast<QBoxLayout *>(layout);box && (box->direction()==QBoxLayout::LeftToRight || box->direction()==QBoxLayout::RightToLeft)) kind="row";
    entry->update({{"id",idFor(layout)}, {"kind",kind}},children);
    return entry;
}
QVariantList QuickBridge::widgetChildren(QWidget *widget) {
    if(widget->layout()) return {QVariant::fromValue(layoutNode(widget->layout()))};
    QVariantList children;
    for(auto *child:widget->findChildren<QWidget *>(QString(),Qt::FindDirectChildrenOnly))
        if(auto *entry=node(child)) children.append(QVariant::fromValue(entry));
    return children;
}
QuickNode *QuickBridge::node(QWidget *widget,bool force,bool includeTabPage) {
    if(legacyWebhookControl(widget))return nullptr;
    if(!widget || (widget->isHidden() && !force) || qobject_cast<QQuickWidget *>(widget)) return nullptr;
    if(!force && widget->property("quickMenuOnly").toBool()) return nullptr;
    if(widget->property("simulationDraft").isValid()) {
        auto *entry=identity(widget);
        entry->update({{"kind","simulationDraft"},{"backend",widget->property("simulationDraft")},
            {"hill",widget->property("simulationDraftHill")},{"season",widget->property("simulationDraftSeason")}});
        return entry;
    }
    // The dedicated KO workspace owns this node; never rebuild its hidden Widgets tree.
    if(qobject_cast<KOGroupsListView *>(widget)) return identity(widget);
    if(auto *history=qobject_cast<ResultsHistoryWidget *>(widget)) {
        auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);
        history->roundChoice()->setEnabled(!window || window->getLiveStage()==0);history->modeChoice()->setEnabled(!window || window->getLiveStage()==0);
        if(!window || window->getLiveStage()==0 || window->getLiveStage()>=5)history->refresh(window?qMax(0,window->getManager()->getActualRound()-((window->getManager()->checkRoundEnd() || window->getManager()->checkCompetitionEnd())?0:1)):-1);
        auto *entry=identity(widget);
        connect(history,&ResultsHistoryWidget::changed,this,&QuickBridge::deferRefresh,Qt::UniqueConnection);
        entry->update({{"kind","resultHistory"},{"active",history->active()},{"paused",history->paused()},{"individual",history->individualRanking()},{"team",history->modeChoice()->isVisibleTo(history) && !history->individualRanking()},
            {"roundField",QVariant::fromValue(node(history->roundChoice(),true))},{"modeField",QVariant::fromValue(node(history->modeChoice()))},{"tableField",QVariant::fromValue(node(history->tableView(),true))}});
        return entry;
    }
    if(auto *editor=qobject_cast<PointsForPlacesPresetEditorWidget *>(widget)) {
        QVariantMap controls;
        for(const auto &name:{"lineEdit_name","tableView_pointsForPlaces","classificationAddPlace","classificationRemovePlace","classificationClearPlaces"})controls[name]=QVariant::fromValue(node(editor->findChild<QWidget *>(name),true));
        auto *entry=identity(editor);entry->update({{"kind","pointsPresetEditor"},{"controls",controls},{"available",!editor->isHidden()}});return entry;
    }
    if(auto *editor=qobject_cast<ClassificationEditorWidget *>(widget)) {
        QVariantMap controls;
        const QStringList names{"lineEdit_name","comboBox_type","comboBox_points","classificationScoringMethod","classificationMethodName","classificationAddMethod","classificationRemoveMethod","tableView_pointsForPlaces","tableView_altPointsForPlaces","comboBox_presets","comboBox_altPreset","classificationAddPlace","classificationRemovePlace","classificationAltAddPlace","classificationAltRemovePlace","classificationAgeFilter","classificationMinimumAge","classificationMaximumAge","classificationReferenceYear","classificationUnknownAge","classificationCountrySelection","classificationCountryExclude","classificationCountryCount","classificationContextParameters"};
        for(const auto &name:names)controls[name]=QVariant::fromValue(node(editor->findChild<QWidget *>(name),true));
        auto *entry=identity(editor);
        entry->update({{"kind","classificationEditor"},{"controls",controls},{"classificationId",editor->getClassification()?editor->getClassification()->getIDStr():QString()},
            {"alternativeLabel",editor->findChild<QLabel *>("label_altPreset")->text()},
            {"alternativeHelp",editor->findChild<QPushButton *>("classificationAlternativeHelp")->toolTip()}});
        return entry;
    }
    if(auto *scroll=qobject_cast<QScrollArea *>(widget)) return node(scroll->widget(),true);
    auto *entry=identity(widget);
    QVariantMap data{{"id",idFor(widget)}, {"name",widget->objectName()}, {"kind","column"},
                     {"enabled",widget->isEnabled()}, {"available",!widget->isHidden() || widget->property("quickExposePage").toBool()}, {"tip",widget->toolTip()}, {"label",m_captions.value(widget,widget->accessibleName())}};
    if(!profile().startsWith("SingleJumps")) {
        const QString help = [&]() -> QString {
            const QString name = widget->objectName();
            if(name == "comboBox_competitionType") return tr("W konkursie indywidualnym punktuje skoczek, a w drużynowym — cały zespół.");
            if(name == "checkBox_windCompensation") return tr("Dodawaj punkty za wiatr w plecy i odejmuj za wiatr pod narty. Przeliczniki ustala skocznia.");
            if(name == "checkBox_gateCompensation") return tr("Wyrównuj punktami zmianę belki względem belki odniesienia. Niższa belka daje dodatkowe punkty.");
            if(name == "checkBox_judgesPoints") return tr("Doliczaj noty za styl do wyniku skoku. Po wyłączeniu liczą się odległość i włączone rekompensaty.");
            if(name == "checkBox_95HsRule") return tr("Po obniżeniu belki przez trenera przyznaj punkty za tę zmianę tylko za skok na co najmniej 95% HS.");
            if(name == "checkBox_dsq") return tr("Dopuszczaj losowe dyskwalifikacje. Częstość ustawisz przed konkursem.");
            if(name == "checkBox_hillRecordBreaking") return tr("Pozwól aktualizować rekord skoczni skokami z tego wydarzenia.");
            if(name == "checkBox_koWaitTogether") return tr("Dotyczy tej serii KO w parach i widoku 3D. Kto skoczy pierwszy, czeka na dole zeskoku na rywala. Po skoku drugiego witają się, a na ekranie pojawia się plansza pary. Wyniki się nie zmieniają.");
            if(name == "spinBox_jumpersInTeamCount") return tr("Tyle osób skacze w jednym zespole. Na przykład 2 oznacza duety, a 4 — czteroosobowe drużyny.");
            if(name == "spinBox_roundsCount") return tr("Liczba serii w konkursie. Uczestników i sposób awansu ustawisz osobno dla każdej serii.");
            if(name == "doubleSpinBox_formVariability") return tr("Większa zmienność pozwala wylosować większe zmiany formy. Nie zmienia OVR zawodników.");
            bool roundEditor = false;
            for(auto *parent = widget->parentWidget(); parent; parent = parent->parentWidget())
                if(parent->inherits("RoundInfoEditorWidget")) { roundEditor = true; break; }
            if(name == "spinBox_count" && roundEditor) return tr("Limit uczestników tej serii. Na przykład 30 w drugiej serii oznacza awans do finałowej trzydziestki; remisy mogą zwiększyć liczbę startujących.");
            if(name == "checkBox_sortStartList") return tr("Ustawiaj kolejność startową według dotychczasowych wyników. Wyłącz, aby zachować wcześniejszą kolejność.");
            if(name == "comboBox_sortingAfterGroups") return tr("W drużynówce wybierz, po której grupie zawodników przeliczyć kolejność startową zespołów.");
            if(name == "checkBox_KORound") return tr("Podziel zawodników na grupy KO. O awansie decydują wyniki w grupach i dostępne miejsca dla lucky loserów.");
            if(name == "spinBox_KOGroupCount") return tr("Liczba zawodników w jednej grupie KO. Wartość 2 oznacza pojedynki w parach.");
            if(name == "spinBox_AdvancingFromKOGroup") return tr("Tylu najlepszych zawodników każdej grupy uzyskuje bezpośredni awans. Pozostałe miejsca mogą przypaść lucky loserom.");
            if(name == "comboBox_KOGroupsSelectionType") return tr("Wybierz sposób tworzenia grup. Losowanie z koszyków rozdziela zawodników według ich pozycji na liście.");
            if(name == "spinBox_startGate") return tr("Wyższa belka zwykle wydłuża skoki. Automatyczny dobór jest punktem wyjścia; możesz zmienić numer ręcznie.");
            if(name == "spinBox_dsqProbability") return tr("Określa szansę dyskwalifikacji przy skoku. „Bardzo rzadkie” to średnio 1 na 400 skoków, „Bardzo częste” — 1 na 60. Wyłączone oznacza brak losowych DSQ.");
            if(name == "comboBox_classification") return tr("Wybierz klasyfikację, której kolejność ma posłużyć do ustawienia listy startowej.");
            if(name == "comboBox_competition") return tr("Wybierz wcześniejsze zawody, których wyniki mają posłużyć do przygotowania listy startowej.");
            if(name == "dataPackReferenceYear") return tr("Rok używany do przeliczenia wieku z paczki na rok urodzenia. Przykład: 20 lat w 2026 oznacza rocznik 2006.");
            if(name == "openBalanceLab") return tr("Rozbudowane laboratorium stworzone z pomocą AI, głównie dla autora do dostrajania silnika Sj.Sima. Pozwala porównywać warianty symulacji i analizować duże serie wyników. Jest skomplikowane, ale możesz korzystać z niego z ciekawości. Do zwykłej gry nie jest potrzebne.");
            return {};
        }();
        if(!help.isEmpty()) data["help"] = help;
    }
    QVariantList shortcuts;
    for(auto *action:widget->findChildren<QAction *>(QString(),Qt::FindDirectChildrenOnly)) {
        const QString sequence=action->shortcut().toString(QKeySequence::PortableText);
        if(sequence.isEmpty()) continue;
        QString text=action->text().remove('&');
        if(text.isEmpty()) text=sequence.contains("Up")?tr("W górę"):sequence.contains("Down")?tr("W dół"):sequence.endsWith("D")?tr("Usuń"):sequence.endsWith("A")?tr("Dodaj"):sequence.endsWith("E")?tr("Edytuj"):sequence.endsWith("F")?tr("Wypełnij wszystkie"):tr("Szczegóły");
        shortcuts.append(QVariantMap{{"id",idFor(action)},{"text",text},{"sequence",sequence},{"enabled",action->isEnabled()}});
    }
    data["shortcuts"]=shortcuts;
    data["menuActions"]=widget->property("quickMenuActions").toBool();
    if(widget->inherits("TeamsSquadsTreeView")) {
        widget->setProperty("quickTableActions",shortcuts);
        if(auto *view=widget->findChild<QTreeView *>()){
            if(auto *config=qobject_cast<CompetitionConfigWindow *>(m_window)){
                const auto rounds=config->getSeasonCompetition()?config->getSeasonCompetition()->getRules().getRounds():config->getCompetitionRulesEditor()->getRoundsFromInput();
                view->setProperty("reverseBibs",!rounds.isEmpty() && rounds.first().reverseBibs);
            }
            return node(view,true);
        }
    }
    if(auto *list=qobject_cast<DatabaseItemsListView *>(widget)) {
        QVariantList actions;
        for(const auto &value:shortcuts) {
            auto action=value.toMap();const auto sequence=action.value("sequence").toString();
            if((sequence.endsWith("A") && !list->getAllowInserting()) || (sequence.endsWith("D") && !list->getAllowRemoving()) || ((sequence.endsWith("Up") || sequence.endsWith("Down")) && !list->getAllowMoving()))continue;
            action["insert"]=sequence.endsWith("A");actions.append(action);
        }
        widget->setProperty("quickTableActions",actions);data["menuActions"]=true;
    }
    QVariantList children;
    if(qobject_cast<TeamEditorWidget *>(widget))return rosterNode(widget);
    if(auto *calendar=qobject_cast<CalendarEditorWidget *>(widget)) {
        auto *backend=m_calendars.value(calendar);
        if(!backend){backend=new QuickCalendar(calendar,this);m_calendars.insert(calendar,backend);connect(backend,&QuickCalendar::changed,this,&QuickBridge::deferRefresh);connect(calendar,&QObject::destroyed,this,[this,calendar,backend]{m_calendars.remove(calendar);backend->deleteLater();});}
        backend->sync();data["editRequest"]=calendar->property("quickEditRequest").toInt();data["kind"]="calendar";data["enabled"]=true;data["backend"]=QVariant::fromValue(static_cast<QObject *>(backend));
        data["rulesEditor"]=QVariant::fromValue(node(backend->rulesEditor(),true));
        data["classificationEditor"]=QVariant::fromValue(node(backend->classificationEditor(),true));
    } else if(auto *wind=qobject_cast<WindsGeneratorSettingsEditorWidget *>(widget)) {
        data["kind"]="wind";data["kPoint"]=wind->getKPoint();
        if(entry->values().value("kPoint").toDouble()!=wind->getKPoint()) { m_windUndo.remove(wind);wind->setProperty("quickWindSector",0); }
        data["selectedSector"]=wind->property("quickWindSector").toInt();
        data["canUndo"]=m_windUndo.contains(wind);
        if(auto *box=wind->findChild<QToolBox *>("toolBox"))for(int i=0;i<box->count();++i) {
            auto *page=box->widget(i);auto *sector=identity(page);
            QVariantMap values{{"number",i+1}};
            const auto range=WindsGenerator::getRangeOfWindSector(i+1,wind->getKPoint());
            values["range"]=range.second<0?QString("%1+ m").arg(range.first):QString("%1–%2 m").arg(range.first).arg(range.second);
            for(const auto &field:QList<QPair<QString,QString>>{{"strength","doubleSpinBox_baseWindStrength"},{"direction","doubleSpinBox_baseWindDirection"},{"strengthVariation","doubleSpinBox_windStrengthChange"},{"directionVariation","doubleSpinBox_windDirectionChange"}})
                if(auto *input=page->findChild<QDoubleSpinBox *>(field.second))values[field.first]=node(input,true)->values();
            if(auto *details=page->findChild<CharacteristicsEditor *>())values["details"]=QVariant::fromValue(node(details,true));
            sector->update(values);children.append(QVariant::fromValue(sector));
        }
        if(auto *submit=wind->findChild<QPushButton *>("pushButton_submit",Qt::FindDirectChildrenOnly))data["submit"]=QVariant::fromValue(node(submit,true));
    } else if(auto *tabs=qobject_cast<QTabWidget *>(widget)) {
        QStringList options; QVariantList enabled;
        for(int i=0;i<tabs->count();++i) { options<<tabs->tabText(i).remove('&'); enabled<<tabs->isTabEnabled(i); }
        data["kind"]="tabs"; data["options"]=options; data["optionEnabled"]=enabled; data["value"]=tabs->currentIndex();
        if(includeTabPage)if(auto *child=node(tabs->currentWidget(),true)) children.append(QVariant::fromValue(child));
    } else if(auto *box=qobject_cast<QToolBox *>(widget)) {
        QStringList options; QVariantList enabled;
        for(int i=0;i<box->count();++i) { options<<box->itemText(i).remove('&'); enabled<<box->isItemEnabled(i); }
        data["kind"]="tabs"; data["options"]=options; data["optionEnabled"]=enabled; data["value"]=box->currentIndex();
        if(auto *child=node(box->currentWidget(),true)) children.append(QVariant::fromValue(child));
    } else if(auto *stack=qobject_cast<QStackedWidget *>(widget)) {
        if(auto *child=node(stack->currentWidget(),true)) children.append(QVariant::fromValue(child));
    } else if(auto *split=qobject_cast<QSplitter *>(widget)) {
        data["kind"]="split";
        QVariantList weights;for(int value:split->sizes()) weights.append(qMax(120,value));data["weights"]=weights;
        for(int i=0;i<split->count();++i) if(auto *child=node(split->widget(i))) children.append(QVariant::fromValue(child));
    } else if(auto *view=qobject_cast<QAbstractItemView *>(widget)) {
        data["teamSetup"]=view->model() && view->model()->inherits("TeamsSquadsTreeModel");
        const auto sourceName=view->model()?QByteArray(view->model()->metaObject()->className()):QByteArray();
        const bool classificationTable=view->property("quickClassificationRanking").toBool();
        data["classificationRanking"]=classificationTable;
        data["showHeaders"]=!(classificationTable && profile()=="SimulationSaveManagerWindow");
        data["searchable"]=classificationTable || sourceName=="JumpersListModel" || sourceName=="HillsListModel" || sourceName=="SeasonJumpersListModel" || sourceName=="SeasonHillsListModel" || sourceName=="CompetitionsArchiveListModel" || sourceName=="SimulationSavesListModel";

        data["plainTable"]=view->property("quickPlainTable").toBool();
        data["kind"]="table";data["follow"]=widget->objectName()=="listView_startList";
        data["tableActions"]=view->parentWidget()?view->parentWidget()->property("quickTableActions"):QVariant();
        if(!m_tables.contains(view)) {
            auto *table=new QuickTableModel(view,this); m_tables.insert(view,table);
            connect(view,&QObject::destroyed,this,[this,view,table] { m_tables.remove(view); table->deleteLater(); });
        }
        m_tables.value(view)->sync();
        data["table"]=QVariant::fromValue(static_cast<QObject *>(m_tables.value(view)));
    } else if(auto *chart=qobject_cast<QChartView *>(widget)) {
        data["kind"]="chart"; data["chart"]=QVariant::fromValue(static_cast<QObject *>(chart->chart()));
    } else if(auto *button=qobject_cast<QAbstractButton *>(widget)) {
        data["kind"]=button->isCheckable()?"check":"button";
        data["text"]=button->text().remove('&'); data["value"]=button->isChecked();
        data["icon"]=quickDecoration(button->icon());
        if(data["text"].toString().isEmpty()) data["text"]=button->toolTip();
        if(data["text"].toString().isEmpty()) {
            const QString name=button->objectName().toLower();
            data["text"]=name.contains("add")?tr("Dodaj"):name.contains("remove")?tr("Usuń"):name.contains("up")?tr("W górę"):name.contains("down")?tr("W dół"):tr("Wybierz");
        }
        QMenu *menu=nullptr;
        if(auto *tool=qobject_cast<QToolButton *>(button)) menu=tool->menu();
        if(auto *push=qobject_cast<QPushButton *>(button)) { menu=push->menu();
            if(auto *box=qobject_cast<QDialogButtonBox *>(push->parentWidget())) { const auto role=box->buttonRole(push); data["primary"]=role==QDialogButtonBox::AcceptRole || role==QDialogButtonBox::YesRole; } }
        const auto name=widget->objectName().toLower();
        data["primary"]=data.value("primary").toBool() || name.contains("submit") || name=="pushbutton_generate" || name=="pushbutton_jump" || name=="pushbutton_gotonext" || name=="pushbutton_ok" || name=="pushbutton_competitionconfig";
        if(menu) {
            QVariantList actions;
            for(auto *action:menu->actions())if(!legacyWebhookControl(action)) actions.append(QVariantMap{{"id",idFor(action)},{"text",action->text().remove('&')},{"enabled",action->isEnabled()},{"separator",action->isSeparator()}});
            data["actions"]=actions;
        }
    } else if(auto *spin=qobject_cast<QSpinBox *>(widget)) {
        data["kind"]="number"; data["value"]=spin->value(); data["minimum"]=spin->minimum(); data["maximum"]=spin->maximum(); data["step"]=spin->singleStep(); data["decimals"]=0; data["specialText"]=spin->specialValueText(); data["suffix"]=spin->suffix(); data["prefix"]=spin->prefix(); data["enabled"]=spin->isEnabled()&&!spin->isReadOnly();
    } else if(auto *spin=qobject_cast<QDoubleSpinBox *>(widget)) {
        data["kind"]="number"; data["value"]=spin->value(); data["minimum"]=spin->minimum(); data["maximum"]=spin->maximum(); data["step"]=spin->singleStep(); data["decimals"]=spin->decimals(); data["suffix"]=spin->suffix(); data["prefix"]=spin->prefix(); data["enabled"]=spin->isEnabled()&&!spin->isReadOnly();
    } else if(auto *combo=qobject_cast<QComboBox *>(widget)) {
        QStringList options,images=combo->property("quickOptionImageSources").toStringList();
        const bool resolveIcons=images.size()!=combo->count();
        if(resolveIcons)images.clear();
        QVariantList enabled;
        for(int i=0;i<combo->count();++i){
            options.append(combo->itemText(i));
            if(resolveIcons)images.append(quickDecoration(QVariant::fromValue(combo->itemIcon(i))));
            enabled.append(bool(combo->model()->flags(combo->model()->index(i,combo->modelColumn(),combo->rootModelIndex()))&Qt::ItemIsEnabled));
        }
        data["optionEnabled"]=enabled;
        data["optionImages"]=images;
        const bool athleteOrHill = QStringList{"comboBox_existingHill","comboBox_existingJumper","comboBox_hill","comboBox_hillFilter"}.contains(widget->objectName());
        data["searchable"]=athleteOrHill || widget->property("quickSearchableChoice").toBool();
        data["kind"]="choice"; data["options"]=options; data["value"]=combo->currentIndex(); data["editable"]=combo->isEditable(); data["text"]=combo->currentText();
    } else if(auto *slider=qobject_cast<QSlider *>(widget)) {
        data["kind"]="slider"; data["value"]=slider->value(); data["minimum"]=slider->minimum(); data["maximum"]=slider->maximum(); data["step"]=slider->singleStep();
    } else if(auto *line=qobject_cast<QLineEdit *>(widget)) {
        data["kind"]="text"; data["value"]=line->text(); data["placeholder"]=line->placeholderText(); data["readOnly"]=line->isReadOnly(); data["password"]=line->echoMode()!=QLineEdit::Normal; data["maxLength"]=line->maxLength();
    } else if(auto *label=qobject_cast<QLabel *>(widget)) {
        data["kind"]="label"; data["text"]=readableHtml(label->text()); data["image"]=quickPicture(label->pixmap(Qt::ReturnByValue));
        data["heading"]=widget->objectName().contains("title",Qt::CaseInsensitive);
        if(label->text().isEmpty() && data["image"].toString().isEmpty()) return nullptr;
    } else if(auto *text=qobject_cast<QTextEdit *>(widget)) {
        data["kind"]=text->isReadOnly()?"richtext":"multiline"; data["text"]=text->isReadOnly()?readableHtml(text->toHtml()):text->toPlainText();
    } else if(auto *text=qobject_cast<QPlainTextEdit *>(widget)) {
        data["kind"]=text->isReadOnly()?"richtext":"multiline"; data["text"]=text->toPlainText();
    } else if(auto *group=qobject_cast<QGroupBox *>(widget)) {
        data["kind"]="panel"; data["text"]=group->title().remove('&'); data["checkable"]=group->isCheckable(); data["value"]=group->isChecked(); children=widgetChildren(widget);
    } else if(auto *progress=qobject_cast<QProgressBar *>(widget)) {
        data["kind"]="progress"; data["value"]=progress->value(); data["minimum"]=progress->minimum(); data["maximum"]=progress->maximum(); data["text"]=progress->text();
    } else if(auto *date=qobject_cast<QDateTimeEdit *>(widget)) {
        data["kind"]="date"; data["value"]=date->dateTime().toString(Qt::ISODate); data["text"]=date->text();
    } else children=widgetChildren(widget);
    const QHash<QString,QString> editors{
        {"JumperEditorWidget",tr("Profil zawodnika")},{"HillEditorWidget",tr("Parametry skoczni")},
        {"CompetitionRulesEditorWidget",tr("Zasady konkursu")},{"WindsGeneratorSettingsEditorWidget",tr("Warunki wietrzne")},
        {"InrunSnowGeneratorSettingsEditorWidget",tr("Śnieg na rozbiegu")},{"ClassificationEditorWidget",tr("Klasyfikacja")},
        {"PointsForPlacesPresetEditorWidget",tr("Punkty za miejsca")},{"CompetitionInfoEditorWidget",tr("Konkurs w kalendarzu")},
        {"RoundInfoEditorWidget",tr("Zasady serii")},{"TeamEditorWidget",tr("Skład drużyny")}};
    const QString editor=editors.value(QString::fromLatin1(widget->metaObject()->className()));
    if(!editor.isEmpty()) { if(data.value("kind")!="wind")data["kind"]="panel"; data["text"]=editor; }
    if(widget->inherits("JumperEditorWidget") || widget->inherits("HillEditorWidget")) {
        const bool jumper=widget->inherits("JumperEditorWidget");
        auto *form=widget->findChild<QFormLayout *>(jumper?"formLayout_jumperInfo":"formLayout_input");
        auto *characteristics=widget->findChild<QLayout *>("verticalLayout_characteristicsEditor");
        if(form && characteristics) {
            const auto fields=childNodes(form);QVariantList profile,skills,points;
            std::function<QString(QLayout *)> inputName=[&](QLayout *layout) -> QString {
                for(int i=0;i<layout->count();++i) {
                    auto *item=layout->itemAt(i);
                    if(auto *widget=item->widget();widget && !qobject_cast<QLabel *>(widget))return widget->objectName();
                    if(item->layout()) { const auto name=inputName(item->layout());if(!name.isEmpty())return name; }
                }
                return {};
            };
            for(const auto &value:fields)if(auto *field=value.value<QuickNode *>()) {
                auto *object=m_objects.value(field->values().value("id").toInt()).data();
                const QString name=qobject_cast<QLayout *>(object)?inputName(qobject_cast<QLayout *>(object)):object?object->objectName():QString();
                if(jumper) {
                    if(name=="lineEdit_name" || name=="lineEdit_surname" || name=="lineEdit_countryCode" || name=="lineEdit_img" || name=="doubleSpinBox_personalBest"
                        || name.startsWith("jumperBirth") || name=="jumperAge")profile.append(value);
                    else skills.append(value);
                } else {
                    if(name.contains("Points",Qt::CaseInsensitive) || name.contains("points",Qt::CaseInsensitive))points.append(value);
                    else if(name=="doubleSpinBox_balance" || name=="doubleSpinBox_distanceMultiplier")skills.append(value);
                    else profile.append(value);
                }
            }
            auto page=[&](const QString &key,const QVariantList &fields) {
                const QString id=QString("editor-fields-%1-%2").arg(idFor(widget)).arg(key);
                auto *entry=m_groups.value(id,nullptr);if(!entry){entry=new QuickNode(this);m_groups.insert(id,entry);}
                entry->update({{"kind","form"}},fields);return QVariant::fromValue(entry);
            };
            QVariantList pages{page("profile",profile)};QStringList labels{tr("Dane")};
            if(!points.isEmpty()){pages.append(page("points",points));labels.append(tr("Punktacja"));}
            if(!skills.isEmpty()){pages.append(page("skills",skills));labels.append(jumper?tr("Umiejętności"):tr("Parametry"));}
            pages.append(QVariant::fromValue(layoutNode(characteristics)));labels.append(tr("Cechy"));
            auto *tabs=sectionTabs(QString("editor-%1").arg(idFor(widget)),labels,pages);
            children={QVariant::fromValue(tabs)};
            if(auto *preview=widget->findChild<QWidget *>("label_imgPreview"))if(auto *entry=node(preview))children.append(QVariant::fromValue(entry));
            if(auto *submit=widget->findChild<QWidget *>("pushButton_submit"))if(auto *entry=node(submit))children.append(QVariant::fromValue(entry));
        }
    }
    if(widget->objectName()=="label_title" || widget->objectName()=="label_title_2") {
        if(data.value("text").toString().simplified()==(m_window?m_window->windowTitle().simplified():QString())) return nullptr;
    }
    if(widget->objectName()=="textEdit_shortcuts") return nullptr;
    if(data.value("kind")=="column" && children.isEmpty() && shortcuts.isEmpty()) return nullptr;
    entry->update(data,children); return entry;
}
namespace {
// The other athlete of the knockout pair of a jumper, when the rules let the athletes of a pair wait for each other.
Jumper *pairPartner(AbstractCompetitionManager *manager,const Jumper *jumper)
{
    auto *individual=dynamic_cast<IndividualCompetitionManager *>(manager);if(!individual || !jumper)return nullptr;
    const auto *rules=manager->getCompetitionRules();const int round=manager->getActualRound();
    if(!rules)return nullptr;
    const auto rounds=rules->getRounds();if(round<1 || round>rounds.size() || !rounds[round-1].getKO() || rounds[round-1].getCountInKOGroup()!=2 || !rounds[round-1].getKoWaitTogether())return nullptr;
    auto *ko=individual->getKOManager();if(!ko || !ko->getGroups())return nullptr;
    for(const auto &group:*ko->getGroups()) {
        const auto jumpers=group.getJumpers();
        if(jumpers.size()==2 && (jumpers[0]==jumper || jumpers[1]==jumper))return jumpers[0]==jumper?jumpers[1]:jumpers[0];
    }
    return nullptr;
}
// What makes the latest jump stand out, as television marks it: the longest of the competition so far.
QVariantMap latestJumpMark(AbstractCompetitionManager *manager)
{
    QVector<JumpData> jumps;
    for(const auto &result:manager->getResults()->getResultsReference()) {
        jumps+=result.getJumps();for(const auto &member:result.getTeamJumpersResults())jumps+=member.getJumps();
    }
    int latest=-1;double latestTime=-1;
    for(int i=0;i<jumps.size();++i){const double time=jumps[i].getSimulationV2Data().value("startSeconds").toDouble(-1);if(time>latestTime){latestTime=time;latest=i;}}
    if(latest<0 || !jumps[latest].getJumper())return {};
    double before=0;for(int i=0;i<jumps.size();++i)if(i!=latest)before=std::max(before,jumps[i].getDistance());
    const double distance=jumps[latest].getDistance();
    QVariantMap mark{{"name",jumps[latest].getJumper()->getNameAndSurname()}};
    if(jumps.size()>=4 && distance>before)mark["longest"]=true;
    return mark.size()>1?mark:QVariantMap();
}

const JumpData *roundJump(AbstractCompetitionManager *manager,Jumper *jumper)
{
    auto *result=jumper?manager->getResults()->getResultOfIndividualJumper(jumper):nullptr;const int round=manager->getActualRound();
    if(!result || round<1)return nullptr;
    // Read only: a write access would detach shared jumps and leave the jump on the screen pointing to freed memory.
    const QVector<JumpData> &jumps=result->getJumpsReference();
    return jumps.size()>=round?&jumps[round-1]:nullptr;
}

std::optional<Jump3DView::PairPartner> completedPairPartner(CompetitionManagerWindow &window, const Jumper *jumper,
                                                           const Hill &hill, const Jump3D::HillCertificate &certificate)
{
    auto *manager=window.getManager();
    auto *partner=pairPartner(manager,jumper);
    const auto *jump=roundJump(manager,partner);
    if(!jump || jump->getDNS() || jump->getDSQ() || jump->getDistance()<=0)return std::nullopt;
    auto script=Jump3DScript::from(*jump,hill.getKPoint(),hill.getHSPoint(),window.jump3DWeather(),window.jump3DModel());
    script.outfit["leaderBib"]=QuickBroadcast::leaderBib(window,partner);
    if(std::abs(certificate.k-script.k)>.04*certificate.k)script.k=certificate.k;
    return Jump3DView::PairPartner{std::move(script),QString::number(window.startNumber(partner))};
}
}

void QuickBridge::refresh() {
    if(!m_window || !m_content || m_refreshing) return;
    m_refreshing=true;
    // Once the live jump has started, the standings and configuration behind the
    // 3D window stay frozen. Publish the reveal and judge state together.
    if(auto *race=qobject_cast<CompetitionManagerWindow *>(m_window);race && race->isJump3DOpen()
        && race->getLiveStage()>=2 && race->getLiveStage()<5 && m_context.value("liveStage").toInt()>0){
        auto judge=m_context.value("judge").toMap();
        judge["seat"]=race->judgeSeat();judge["waiting"]=race->judgeAwaited();
        const bool dirty=m_context.value("liveStage").toInt()!=race->getLiveStage() || judge!=m_context.value("judge").toMap();
        m_context["liveStage"]=race->getLiveStage();m_context["judge"]=judge;
        if(refreshJumpSummary() || dirty)emit changed();
        m_refreshing=false;
        return;
    }
    if(auto *author=qobject_cast<AuthorWindow *>(m_window)) {
        const auto context=author->details();
        if(context!=m_context){m_context=context;emit changed();}
        m_refreshing=false;
        return;
    }
    if(m_home) {
        const QVariantMap context{{"exampleBusy",m_window->property("exampleSeasonPreparing").toBool()},{"showWelcome",!QSettings().value("onboarding/welcomeDismissed",false).toBool()}};
        if(context!=m_context){m_context=context;emit changed();}
    }
    if(auto *stats=qobject_cast<JumperStatsWindow *>(m_window.data())) {
        m_root->update({{"kind","athleteStats"},{"backend",QVariant::fromValue<QObject *>(stats)}});
    } else if(!m_home) {
        const bool customTabs=qobject_cast<SimulationSaveManagerWindow *>(m_window.data()) ||
            qobject_cast<CompetitionConfigWindow *>(m_window.data()) ||
            profile()=="DatabaseEditorWindow";
        auto *root=customTabs?nullptr:layoutNode(m_content->layout());
        compose(root);
    }
    for(auto named=m_named.cbegin();named!=m_named.cend();++named) if(named.value()) node(named.value(),true);
    QVariantList actions;
    for(auto *action:m_window->findChildren<QAction *>(QString(),Qt::FindDirectChildrenOnly)) {
        if(action->shortcut().isEmpty()) continue;
        if(profile()=="JumpersListEditorWindow")continue;
        auto *owner=qobject_cast<QWidget *>(action->parent());
        const int id=idFor(action);
        QString text=action->text().remove('&');
        const QString sequence=action->shortcut().toString(QKeySequence::PortableText);
        if(text.isEmpty()) text=sequence.contains("Up")?tr("W górę"):sequence.contains("Down")?tr("W dół"):sequence.endsWith("D")?tr("Usuń"):sequence.endsWith("A")?tr("Dodaj"):sequence.endsWith("E")?tr("Edytuj"):sequence.endsWith("F")?tr("Wypełnij wszystkie"):tr("Szczegóły");
        actions.append(QVariantMap{{"id",id},{"owner",owner?idFor(owner):-1},{"text",text},{"sequence",sequence},{"enabled",action->isEnabled() && (!owner || !owner->isHidden())}});
    }
    if(actions!=m_actions) { m_actions=actions; emit changed(); }
    if(profile()=="SingleJumpsConfigWindow") {
        QVariantMap context{{"suggestedGate",m_window->property("suggestedGate")}};
        if(auto *gate=m_content->findChild<QSpinBox *>("spinBox_gate"))context["startingGate"]=gate->value();
        if(context!=m_context){m_context=context;emit changed();}
    }
    if(auto *configuration=qobject_cast<CompetitionConfigWindow *>(m_window)) {
        QVariantMap context;context["in3D"]=preparedIn3D(configuration);context["suggestedGate"]=configuration->getWeatherSetup()?m_window->property("suggestedGate"):QVariant(configuration->suggestedGate());if(auto *gate=m_content->findChild<QSpinBox *>("spinBox_startGate"))context["startingGate"]=gate->value();
        if(context!=m_context){m_context=context;emit changed();}
    }
    if(auto *season=qobject_cast<SimulationSaveManagerWindow *>(m_window)) {
        QVariantMap context;
        if(auto *next=season->getSimulationSave()->getNextCompetition();next && next->getHill()) {
            context["nextFlag"]=quickPicture(CountryFlagsManager::getFlagPixmap(next->getHill()->getCountryCode().toLower()));context["nextHill"]=next->getHill()->getName();context["nextHS"]=next->getHill()->getHSPoint();context["nextTeam"]=next->getRules().getCompetitionType()==CompetitionRules::Team;
            if(auto *label=m_content->findChild<QLabel *>("label_serieTypeAndTrainingIndex"))context["nextType"]=label->text();
        }
        if(context!=m_context){m_context=context;emit changed();}
    }
    if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);window && window->getManager()) {
        if(auto *automaticGate=window->findChild<QCheckBox *>("checkBox_automaticRaceGate")){
            const QSignalBlocker blocker(automaticGate);automaticGate->setChecked(QSettings().value("quickUi/raceAutomaticGate",false).toBool());node(automaticGate,true);
        }
        auto *manager=window->getManager();
        QVariantMap context{{"complete",manager->checkCompetitionEnd()},{"roundComplete",manager->checkRoundEnd()},{"liveStage",window->getLiveStage()},{"round",manager->getActualRound()},{"roundCount",manager->effectiveRoundsCount()},{"qualifications",manager->getCompetitionInfo()->getSerieType()==CompetitionInfo::Qualifications},
                            {"athlete",qMin(manager->getActualStartListIndex()+1,manager->getStartListStatusesReference().size())},{"athleteCount",manager->getStartListStatusesReference().size()}};
        context["quickResults"]=window->getSingleCompetition();
        context["canPutAside"]=window->canPutAside();
        if(auto *team=dynamic_cast<TeamCompetitionManager *>(manager))context["group"]=team->getActualGroup();
        context["discordAvailable"]=DiscordWebhook::isValidUrl(GlobalAppSettings::get()->getDiscordWebhookUrl());
        context["liveDiscord"]=!window->property("liveDiscordUrl").toString().isEmpty();
        context["automaticPlayback"]=window->automaticPlayback();
        context["judge"]=QVariantMap{{"seat",window->judgeSeat()},{"waiting",window->judgeAwaited()},{"marked",manager->getCompetitionRules() && manager->getCompetitionRules()->getHasJudgesPoints()}};
        if(const auto last=window->lastReplay().jump;last && last->getJumper() && window->getLiveStage()==0)context["replayable"]=last->getJumper()->getNameAndSurname();
        context["liveWaitSeconds"]=QSettings().value("quickUi/liveWaitSeconds",5);
        context["liveFlightSeconds"]=QSettings().value("quickUi/liveFlightSeconds",7);
        context["manipulationPending"]=window->property("jumpManipulationPending");
        context["coachReduction"]=manager->getCoachGateForNextJumper()?manager->getActualGate()-manager->getActualCoachGate():0;
        if(auto *gate=m_content->findChild<QSpinBox *>("spinBox_actualGate"))context["canLowerCoachGate"]=gate->value()>gate->minimum();
        context["gateUndoAvailable"]=window->property("gateUndoAvailable");
        context["gateSuggestionDelta"]=window->property("gateSuggestionDelta");
        context["windPreview"]=window->property("simulationWindPreview");
        context["windPreviewTime"]=window->property("simulationWindPreviewTime");
        context["nextKoEditable"]=dynamic_cast<IndividualCompetitionManager *>(manager) && manager->checkRoundEnd() && !manager->checkCompetitionEnd() && manager->getActualRound()<manager->effectiveRoundsCount() && manager->getCompetitionRules()->getRoundsReference()[manager->getActualRound()].getKO();
        if(auto *hill=manager->getCompetitionInfo()->getHill()) {
            context["jump3DAvailable"]=shownIn3D(*hill);
            context["hillName"]=hill->getName();context["hillSize"]=hill->getHSPoint();
            context["ceremony"]=manager->getCompetitionInfo()->getSerieType()==CompetitionInfo::Competition && manager->checkCompetitionEnd();
        }
        if(auto *hill=manager->getCompetitionInfo()->getHill())context["hillFlag"]=quickPicture(CountryFlagsManager::getFlagPixmap(hill->getCountryCode().toLower()));
        double wind=0;if(auto *label=m_content->findChild<QLabel *>("label_actualAvgWind")){auto value=label->text();value.remove(QRegularExpression("[^0-9.,+−-]"));value.replace(',', '.');value.replace(QChar(0x2212),'-');wind=value.toDouble();}context["windValue"]=wind;
        if(window->getLiveStage()>0 && window->getLiveStage()<5) {
            if(m_context.value("round")==context.value("round"))context["biggestAdvancement"]=m_context.value("biggestAdvancement");
        } else context["biggestAdvancement"]=QuickRaceStats::biggestAdvancement(*manager->getResults(),manager->getActualRound(),dynamic_cast<TeamCompetitionManager *>(manager)?manager->getCompetitionRules()->getJumpersInTeamCount():1,StartListCompetitorStatus::remainingJumpers(manager->getStartListStatusesReference()));

        if(manager->getActualRound()>1 && !manager->checkRoundEnd() && !manager->checkCompetitionEnd()) {
            auto *team=dynamic_cast<TeamCompetitionManager *>(manager);
            auto *ranked=team?manager->getResults()->getResultOfTeam(team->getActualTeam()):manager->getResults()->getResultOfIndividualJumper(manager->getActualJumper());
            const int count=(manager->getActualRound()-1)*(team?manager->getCompetitionRules()->getJumpersInTeamCount():1);
            if(ranked) {
                const auto standing=QuickRaceStats::previousStanding(*manager->getResults(),*ranked,count);
                context["previousPosition"]=standing.value("position");
                QVector<const CompetitionSingleResult *> rivals;
                for(const auto &entry:manager->getResults()->getResultsReference())rivals.append(&entry);
                if(auto *individual=dynamic_cast<IndividualCompetitionManager *>(manager);individual && individual->getKOManager()) {
                    if(auto *group=individual->getKOManager()->getActualGroup();group && group->getJumpers().contains(manager->getActualJumper())) {
                        QVector<const CompetitionSingleResult *> groupResults;bool hasLeader=false;
                        for(auto *jumper:group->getJumpers())if(auto *result=manager->getResults()->getResultOfIndividualJumper(jumper)) {
                            groupResults.append(result);if(result->getJumps().size()>count)hasLeader=true;
                        }
                        if(hasLeader){rivals=groupResults;context["currentGapGroup"]=true;}
                    }
                }
                const auto gap=QuickRaceStats::currentLeaderPreviousGap(*ranked,rivals,manager->getActualRound());
                if(gap.contains("gap"))context["currentGap"]=gap.value("gap");
            }
        }
        if(auto *team=dynamic_cast<TeamCompetitionManager *>(manager);team && !manager->checkRoundEnd() && !manager->checkCompetitionEnd()) {
            context.remove("currentGap");
            const int count=(manager->getActualRound()-1)*manager->getCompetitionRules()->getJumpersInTeamCount()+qMax(0,team->getActualGroup()-1);
            auto *own=manager->getResults()->getResultOfTeam(team->getActualTeam());
            if(own && count>0 && own->getJumps().size()>=count && !own->isTeamDisqualified()) {
                const CompetitionSingleResult *leader=own;
                for(const auto &entry:manager->getResults()->getResultsReference())
                    if(!entry.isTeamDisqualified() && entry.getJumps().size()>=count && entry>*leader)leader=&entry;
                const auto gap=qRound64(leader->pointsForJumps(count,manager->getActualRound())*10.)
                    -qRound64(own->pointsForJumps(count,manager->getActualRound())*10.);
                if(gap!=0)context["currentGap"]=gap/10.;
            }
        }
        if(window->getLiveStage()>0 && window->getLiveStage()<5)
            for(const auto &key:{"currentGap","currentGapGroup"}) {if(m_context.contains(key))context[key]=m_context.value(key);else context.remove(key);}
        // The standings of the season with this competition in them, only for a competition of a season.
        if(const auto choices=seasonClassifications(*window);!choices.isEmpty()) {
            const auto chosen=m_content->property("virtualStandings").toString();auto *shown=choices.first();QStringList names;QVariantList ids;
            for(auto *choice:choices){names.append(choice->getName());ids.append(choice->getIDStr());if(choice->getIDStr()==chosen)shown=choice;}
            QVariantMap season{{"names",names},{"ids",ids},{"selected",ids.indexOf(shown->getIDStr())}};
            const int stage=window->getLiveStage();const auto known=m_context.value("seasonStandings").toMap();
            // The first stage change fires before simulation. Keep that snapshot available
            // if the viewer opens the table mid-flight, without leaking the pending result.
            const bool beforeJump=stage==1 && m_context.value("liveStage").toInt()==0;
            if(stage>0 && stage<5 && !beforeJump) { // not before the result is shown
                if(known.value("selected")==season.value("selected") && known.contains("rows"))season=known;else season["note"]=tr("Pojawi się po tym skoku.");
            }
            else if(m_appearance->virtualStandings() || beforeJump) {
                const auto latest=window->latestJumper();const auto *latestTeam=window->latestTeam();QVariantList rows;
                const bool teams=shown->getClassificationType()==Classification::Team;
                const QString latestCountry=latestTeam?latestTeam->getCountryCode():latest?latest->getCountryCode():QString();
                for(const auto &row:VirtualStandings::rows(*shown,*manager)) {
                    if(row.points<=0 && row.gained<=0)continue;
                    rows.append(QVariantMap{{"place",row.place},{"change",row.before?row.before-row.place:0},{"name",teams?CountryCodes::toFis(row.country):row.jumper?row.jumper->getNameAndSurname():QString()},{"flag",flagSource(row.country)},
                        {"points",classificationPointsText(row.points)},{"gained",row.gained>0?classificationPointsText(row.gained):QString()},{"waiting",row.waiting},{"latest",teams?row.country==latestCountry:row.jumper && row.jumper==latest}});
                }
                if(rows.isEmpty()) { // early in the first competition nobody's points are certain: the order so far
                    for(const auto *result:QuickRaceStandings::ranking(*manager)) {
                        const auto *jumper=result->getJumper();const auto *team=result->getTeam();
                        if(result->getPosition()<1 || (teams?!team:!jumper || team))continue;
                        const QString country=team?team->getCountryCode():jumper->getCountryCode();
                        rows.append(QVariantMap{{"place",result->getPosition()},{"change",0},{"name",teams?CountryCodes::toFis(country):jumper->getNameAndSurname()},{"flag",flagSource(country)},
                            {"points",classificationPointsText(0)},{"gained",QString()},{"waiting",false},{"latest",teams?country==latestCountry:jumper==latest}});
                    }
                    if(!rows.isEmpty())season["note"]=tr("Na razie kolejność w zawodach. Punkty dojdą, gdy czyjeś punktowane miejsce będzie już pewne.");
                    else if(manager->getActualStartListIndex()>0)season["note"]=tr("Punkty dojdą, gdy czyjeś punktowane miejsce będzie już pewne.");
                }
                season["rows"]=rows;
            }
            context["seasonStandings"]=season;
        }
        const auto bibs=QuickBroadcast::startBibs(*window);
        if(!bibs.isEmpty()) {
            QVariantMap colors;
            const auto &order=manager->getStartListStatusesReference();
            for(int i=0;i<order.size();++i) {
                const auto color=bibs.value(order[i].getJumper());
                if(!color.isEmpty())colors.insert(QString::number(i),color);
            }
            context["startBibs"]=colors;
        }
        if(window->isJump3DOpen()) {
            context["automaticSeconds"]=window->automaticSeconds();
            const int stage=window->getLiveStage();
            // The table must not know the result before the picture does.
            if(stage>0 && stage<5){for(const auto &key:{"standings","next","startList"})if(m_context.contains(key))context[key]=m_context.value(key);}
            else {
                const bool begun=manager->getActualStartListIndex()>0 || stage>0 || manager->checkRoundEnd() || manager->checkCompetitionEnd(); // the last jump belongs to this part of the round
                context["standings"]=QuickRaceStandings::current(*manager,begun?window->latestJumper():nullptr,begun?window->latestTeam():nullptr,1000,flagSource);
                if(begun)if(const auto mark=latestJumpMark(manager);!mark.isEmpty())context["jumpMark"]=mark;
                // Both athletes of a knockout pair have jumped: their duel for the picture.
                if(auto *latest=const_cast<Jumper *>(window->latestJumper());begun && latest)if(auto *other=pairPartner(manager,latest)) {
                    const auto *mine=roundJump(manager,latest),*theirs=roundJump(manager,other);auto *ko=dynamic_cast<IndividualCompetitionManager *>(manager)->getKOManager();
                    if(mine && theirs) {
                        QVariantList pair;
                        for(auto *athlete:{other,latest}) {
                            auto *result=manager->getResults()->getResultOfIndividualJumper(athlete);const auto *jump=athlete==latest?mine:theirs;
                            pair.append(QVariantMap{{"name",athlete->getNameAndSurname()},{"flag",flagSource(athlete->getCountryCode())},{"distance",jump->getDistance()},
                                {"points",result?qRound64(result->getPointsSum()*10)/10.:0.},{"winner",ko && ko->getStatuses().value(athlete,KORoundManager::Waiting)==KORoundManager::Winner}});
                        }
                        context["koPair"]=pair;
                    }
                }
                if(const auto next=window->jump3DNext();next.athlete) {
                    auto *team=dynamic_cast<TeamCompetitionManager *>(manager);
                    QVariantMap shown{{"name",next.athlete->getNameAndSurname()},{"flag",flagSource(next.athlete->getCountryCode())},{"number",next.number},{"gate",next.gate}};
                    auto *result=team?manager->getResults()->getResultOfTeam(team->getActualTeam()):manager->getResults()->getResultOfIndividualJumper(next.athlete);
                    if(result && !result->getJumps().isEmpty()) {
                        shown["points"]=qRound64(result->getPointsSum()*10)/10.;
                        if(!team)shown["distance"]=result->getJumps().last().getDistance();
                        if(context.contains("previousPosition"))shown["place"]=context.value("previousPosition");
                    }
                    if(team)shown["team"]=team->getActualTeam()->getCountryCode();
                    context["next"]=shown;
                }
                // The rest of the start list from the athlete on the beam on, with the places after the round before.
                {
                    auto *team=dynamic_cast<TeamCompetitionManager *>(manager);const int round=manager->getActualRound();
                    const int count=(round-1)*(team?manager->getCompetitionRules()->getJumpersInTeamCount():1);
                    const auto &statuses=manager->getStartListStatusesReference();QVariantList rows;int remaining=0;
                    for(int i=qMax(0,manager->getActualStartListIndex());i<statuses.size();++i) {
                        const auto *athlete=statuses[i].getJumper();
                        if(statuses[i].getJumpStatus()!=StartListCompetitorStatus::Unfinished || !athlete)continue;
                        ++remaining;
                        QVariantMap row{{"bib",bibs.value(athlete)},{"number",window->startNumber(athlete)},{"name",athlete->getNameAndSurname()},{"flag",flagSource(athlete->getCountryCode())}};
                        if(round>1 && !team)if(auto *ranked=manager->getResults()->getResultOfIndividualJumper(const_cast<Jumper *>(athlete)))row["place"]=QuickRaceStats::previousStanding(*manager->getResults(),*ranked,count).value("position");
                        rows.append(row);
                    }
                    context["startList"]=QVariantMap{{"rows",rows},{"remaining",remaining}};
                }
            }
        }
        if(context!=m_context) { m_context=context;emit changed(); }
    }
    if(refreshJumpSummary())emit changed();
    m_refreshing=false;
}
bool QuickBridge::refreshJumpSummary() {
    if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);window || m_content->findChild<ResultsHistoryWidget *>()) {
        const int stage=window?window->getLiveStage():0;
        auto *history=m_content->findChild<ResultsHistoryWidget *>();
        QVariantMap summary;
        const JumpData *displayedJump=nullptr;
        QWidget *selected=nullptr;
        for(auto *child:m_content->findChildren<QWidget *>())if(child->inherits("JumperCompetitionResultsWidget")) { selected=child;break; }
        if(history && history->active() && (stage==0 || stage>=5))selected=history->previewWidget();
        if(selected && selected->isVisibleTo(m_content)) {
            for(const auto &field:QList<QPair<QString,QString>>{
                {"name","label_nameAndSurname"},{"distance","label_distance"},{"points","label_points"},{"wind","label_averageWind"},
                {"gate","label_gate"},{"gatePoints","label_gatePoints"},{"windPoints","label_windPoints"},{"compensation","label_totalCompensation"},
                {"judgesText","label_judges"},{"judgesPoints","label_judgesPoints"},{"landing","label_landingType"},
                {"position","label_actualPosition"},{"totalPoints","label_pointsSum"},{"roundPosition","label_positionInRound"},{"groupPosition","label_positionInGroup"},{"competitionPosition","label_positionInCompetition"},
                {"takeoff","label_takeoffRating"},{"flight","label_flightRating"},{"random","label_random"},{"snow","label_snowRain"},
                {"dsq","label_DSQ"},{"hs95","label_beats95HSPercents"}}) {
                for(auto *label:selected->findChildren<QLabel *>(field.second))if(label->isVisibleTo(m_content)) { summary[field.first]=label->text();break; }
            }
            if(auto *flag=selected->findChild<QLabel *>("label_flag");flag && flag->isVisibleTo(m_content))if(auto *entry=node(flag))summary["flag"]=entry->values().value("image");
            if(auto *preview=qobject_cast<JumperCompetitionResultsWidget *>(selected);preview && preview->getJumperResult() && (stage==0 || stage>=5)){
                auto *result=preview->getJumperResult();const int round=preview->selectedRound()+1;
                QStringList choices;for(int r=1;r<=preview->roundsCount();++r)choices.append(tr("Seria %1").arg(r));
                summary["roundChoices"]=choices;summary["selectedRound"]=round-1;
                summary["weightedTotal"]=result->pointsForJumps(round,round);
                summary["totalPoints"]=QString::number(result->pointsForJumps(round,round),'f',1)+tr(" pkt");
                const auto weights=result->getCompetition()->getRulesPointer()->getRoundPointWeights(round);QVariantList terms;bool weighted=false;
                for(int r=0;r<round && r<result->getJumpsReference().size();++r){const double weight=weights.value(r,1.),points=std::as_const(result->getJumpsReference())[r].getPoints();weighted=weighted || std::abs(weight-1.)>1e-9;terms.append(QVariantMap{{"round",r+1},{"points",points},{"weight",weight},{"contribution",points*weight}});}
                const auto &rounds=result->getCompetition()->getRulesPointer()->getRoundsReference();
                const bool reset=round>1 && round<=rounds.size() && rounds[round-1].getResetPoints();
                summary["resetPoints"]=reset;summary["weighted"]=weighted && !reset;summary["weightTerms"]=terms;
                if(history && history->active()){
                    int position=result->getPosition();
                    if(!history->individualRanking() && result->getType()==CompetitionSingleResult::IndividualResult && result->getCompetition()->getRules().getCompetitionType()==CompetitionRules::Team){for(auto &team:history->snapshot.getResultsReference())if(team.getTeamJumperResult(result->getJumper())){position=team.getPosition();break;}}
                    summary["position"]=QString::number(position);summary["positionNumber"]=position;
                    const bool teamCompetition=result->getCompetition()->getRules().getCompetitionType()==CompetitionRules::Team;
                    summary["competitionPosition"]=QString::number(teamCompetition?history->snapshot.individualPosition(result->getJumper()):position);
                    if(history->individualRanking()){double sum=0;for(int i=0;i<round && i<result->getJumpsReference().size();++i)sum+=std::as_const(result->getJumpsReference())[i].getPoints();summary["totalPoints"]=QString::number(sum,'f',1)+tr(" pkt");summary["weighted"]=false;summary["resetPoints"]=false;}
                }
            }
            const auto rank=selected->property("quickRankSummary").toMap();
            if(summary.contains("position") && !(history && history->active())) {
                summary["positionNumber"]=rank.value("positionNumber");
                if(rank.contains("leaderGap"))summary["leaderGap"]=rank.value("leaderGap");
            }
            for(auto *info:selected->findChildren<JumpDataDetailedInfoWindow *>())if(info->isVisibleTo(m_content) && info->getJumpData()) {
                auto *jump=info->getJumpData();
                displayedJump=jump;
                if(!window && history && jump->getDistance()>0 && !jump->getDNS() && !jump->getDSQ()
                    && jump->getJumper() && history->eventInfo() && history->eventInfo()->getHill())
                    summary["archiveReplay"]=shownIn3D(*history->eventInfo()->getHill());
                if(summary.contains("landing"))summary["landingType"]=jump->getLanding().getType();
                if((stage==0 || stage>=5) && !jump->getDNS() && !jump->getDSQ()) {
                    const auto profile=QuickWindProfile::fromMetadata(jump->getSimulationV2Data(),jump->getHill()?jump->getHill()->getKPoint():0);
                    if(!profile.isEmpty()) {
                        auto recorded=profile;recorded["measuredWind"]=jump->getAveragedWind();
                        summary["windProfile"]=recorded;
                        summary["windProfileKey"]=jump->getSimulationV2Data()["seed"].toString()+":"+QString::number(jump->getSimulationV2Data()["startSeconds"].toDouble());
                    }
                }
                if(jump->getDNS()){summary["dns"]=true;summary["dsq"]="DNS";summary["distance"]="DNS";}else if(jump->getDSQ()){summary["dsq"]="DSQ";summary["distance"]="DSQ";}
                if(jump->getCompetition() && (stage==0 || stage>=5)) {
                    const int position=jump->getCompetition()->getRules().getCompetitionType()==CompetitionRules::Team ? jump->getPositionInRoundForTeamCompetition() : jump->getPositionInRound();
                    if(position>0) { summary["roundPositionNumber"]=position; summary["roundPosition"]=QString::number(position); }
                } else summary.remove("roundPosition");
                if(summary.contains("wind"))summary["windValue"]=qRound64(jump->getAveragedWind()*100)/100.;
                if(summary.contains("compensation")){
                    summary["compensationValue"]=qRound64(jump->getTotalCompensation()*10)/10.;
                    summary["windPoints"]=QString::number(jump->getWindCompensation(),'f',1)+tr(" pkt");
                    summary["gatePoints"]=QString::number(jump->getGateCompensation(),'f',1)+tr(" pkt");
                }

                break;
            }
        }
        if(displayedJump) {
            const auto &choice=GlobalAppSettings::get()->getJumpDataInfoChoiceReference();
            auto *competition=displayedJump->getCompetition();
            const auto *rules=competition?competition->getRulesPointer():nullptr;
            const bool judges=(!rules || rules->getHasJudgesPoints()) && !displayedJump->getDNS() && !displayedJump->getDSQ();
            const bool windComp=(!rules || rules->getHasWindCompensations()) && !displayedJump->getDSQ() && !displayedJump->getDNS();
            const bool gateComp=(!rules || rules->getHasGateCompensations()) && !displayedJump->getDSQ() && !displayedJump->getDNS();
            const QSettings settings;
            QVariantMap visibility{
                {"distance",choice.getDistance() || displayedJump->getDNS() || displayedJump->getDSQ()},
                {"points",choice.getPoints()},{"position",choice.getPositionAfterJump()},
                {"roundPosition",choice.getJumpPositionInRound()},{"groupPosition",choice.getJumpPositionInRound()},
                {"competitionPosition",choice.getJumpPositionInRound()},{"wind",choice.getAveragedWind() && !displayedJump->getDSQ() && !displayedJump->getDNS()},
                {"gate",choice.getGate()},{"landing",choice.getLandingType() && !displayedJump->getDSQ() && !displayedJump->getDNS()},
                {"judges",judges && choice.getJudges()},{"judgesPoints",judges && choice.getJudgesPoints()},
                {"windPoints",windComp && choice.getWindCompensation()},
                {"gatePoints",gateComp && choice.getGateCompensation()},
                {"compensation",(windComp || gateComp) && choice.getTotalCompensation()}
            };
            for(const auto *key:{"totalPoints","leaderGap","weights","quality","precipitation","dailyFormBonus"})
                visibility[key]=settings.value(QString("quickUi/jumpDetails/%1").arg(key),QString(key)!="quality" && QString(key)!="precipitation" && QString(key)!="dailyFormBonus").toBool();
            visibility["leaderGap"]=visibility.value("leaderGap").toBool() && choice.getPositionAfterJump();
            if(qApp->property("seasonFormHidden").toBool())visibility["dailyFormBonus"]=false;
            const auto format=[](double value,int decimals){return QLocale().toString(value,'f',decimals);};
            const bool final=stage==0 || stage>=5;
            if(stage==0 || stage>=2)summary["distance"]=displayedJump->getDNS()?QString("DNS"):displayedJump->getDSQ()?QString("DSQ"):format(displayedJump->getDistance(),1)+" m";
            else summary.remove("distance");
            summary["gate"]=QString::number(displayedJump->getGate());
            if(stage==0 || stage>=2) {
                summary["wind"]=format(displayedJump->getAveragedWind(),2)+" m/s";
                summary["windValue"]=qRound64(displayedJump->getAveragedWind()*100)/100.;
                summary["landing"]=displayedJump->getLanding().getTextLandingType();
                summary["landingType"]=displayedJump->getLanding().getType();
                summary["windPoints"]=format(displayedJump->getWindCompensation(),1)+tr(" pkt");
                summary["gatePoints"]=format(displayedJump->getGateCompensation(),1)+tr(" pkt");
                summary["compensation"]=format(displayedJump->getTotalCompensation(),1)+tr(" pkt");
                summary["compensationValue"]=qRound64(displayedJump->getTotalCompensation()*10)/10.;
            } else summary.remove("landing");
            if(final) {
                summary["points"]=format(displayedJump->getPoints(),1)+tr(" pkt");
                summary["judgesPoints"]=format(displayedJump->getJudgesPoints(),1)+tr(" pkt");
                if(!(history && history->active())) {
                    const auto rank=selected->property("quickRankSummary").toMap();
                    summary["positionNumber"]=rank.value("positionNumber");
                    if(rank.contains("leaderGap"))summary["leaderGap"]=rank.value("leaderGap");
                }
            } else {summary.remove("points");summary.remove("judgesPoints");}
            if(judges) {
                const auto values=displayedJump->getJudges().mid(0,5);
                const int mask=final?((1<<values.size())-1):stage>=4 && window?window->property("liveJudgeMask").toInt():0;
                const bool allRevealed=mask==((1<<values.size())-1);
                int lowest=-1,highest=-1;
                for(int i=0;i<values.size();++i)if(lowest<0 || values[i]<values[lowest])lowest=i;
                for(int i=0;i<values.size();++i)if(i!=lowest && (highest<0 || values[i]>values[highest]))highest=i;
                QVariantList marks;for(int i=0;i<values.size();++i)marks.append(QVariantMap{{"text",(mask & (1<<i))?format(values[i],1):QString::fromUtf8("—")},{"revealed",bool(mask & (1<<i))},{"discarded",(final || (window && window->property("liveWindFinal").toBool())) && allRevealed && (i==lowest || i==highest)}});
                summary["judges"]=marks;
            }
            summary["visibility"]=visibility;
            for(auto it=visibility.cbegin();it!=visibility.cend();++it)if(!it.value().toBool())summary.remove(it.key());
            if(!visibility.value("position").toBool())summary.remove("positionNumber");
            if(!visibility.value("roundPosition").toBool())summary.remove("roundPositionNumber");
            if(!final && window) {
                const bool windVisible=window->property("liveWindVisible").toBool();
                const bool windFinal=window->property("liveWindFinal").toBool();
                if(windVisible && visibility.value("wind").toBool()) {
                    const double value=windFinal?displayedJump->getAveragedWind():window->property("liveIntermediateWind").toDouble();
                    summary["wind"]=format(value,2)+" m/s";summary["windValue"]=qRound64(value*100)/100.;
                } else {summary.remove("wind");summary.remove("windValue");}
                if(!windFinal)for(const auto *key:{"windPoints","gatePoints","compensation","compensationValue"})summary.remove(key);
                else if(visibility.value("judgesPoints").toBool())summary["judgesPoints"]=format(displayedJump->getJudgesPoints(),1)+tr(" pkt");
            }
            if(stage>0 && stage<5)for(const auto *key:{"totalPoints","leaderGap"})summary.remove(key);
            const auto metadata=displayedJump->getSimulationV2Data();
            summary["jumpKey"]=metadata.value("seed").toString()+":"+QString::number(metadata.value("startSeconds").toDouble())+":"+summary.value("name").toString();
            if((stage==0 || stage>=5) && !displayedJump->getDNS() && !displayedJump->getDSQ()) {
                if(visibility.value("dailyFormBonus").toBool() && metadata.value("dailyFormBonus").isDouble())summary["dailyFormBonus"]=metadata.value("dailyFormBonus").toDouble();
                const auto quality=metadata.value("quality").toObject();
                if(visibility.value("quality").toBool() && !quality.isEmpty()) {
                    double value=0;for(const auto *key:{"overallAndForm","hill","event","random","manipulation"})value+=quality.value(key).toDouble();
                    summary["quality"]=QLocale().toString(value,'f',1);
                }
                if(SimulationV2::precipitationEnabled && visibility.value("precipitation").toBool() && metadata.contains("precipitation"))
                    summary["precipitation"]=(metadata.value("precipitationKind").toInt()==1?tr("Deszcz"):tr("Śnieg"))+" "+QLocale().toString(metadata.value("precipitation").toDouble(),'f',1)+" / 10";
            }
            for(const auto *key:{"takeoff","flight","random","snow"})summary.remove(key);
            if((rules && !rules->getHas95HSRule()) || !(stage==0 || stage>=2))summary.remove("hs95");
        }
        // The place after the rounds before stays beside the athlete during the whole jump.
        if(auto *manager=window?window->getManager():nullptr;manager && displayedJump && displayedJump->getJumper() && !(history && history->active())) {
            auto *team=dynamic_cast<TeamCompetitionManager *>(manager);auto *preview=qobject_cast<JumperCompetitionResultsWidget *>(selected);
            const int jumps=team?qMax(1,manager->getCompetitionRules()->getJumpersInTeamCount()):1; // of one round
            auto *ranked=!team?manager->getResults()->getResultOfIndividualJumper(displayedJump->getJumper())
                :displayedJump->getJumper()==window->latestJumper() && window->latestTeam()?manager->getResults()->getResultOfTeam(const_cast<Team *>(window->latestTeam())):nullptr;
            if((stage==0 || stage>=5) && window->isJump3DOpen() && ranked
                && !displayedJump->getDNS() && !displayedJump->getDSQ()) {
                const bool intoContest=manager->getCompetitionInfo()->getSerieType()==CompetitionInfo::Qualifications
                    && (team?manager->qualificationStatus(ranked->getTeam()):manager->qualificationStatus(displayedJump->getJumper()))
                        ==StartListCompetitorStatus::SureAdvanced;
                bool intoRound=false;
                if(manager->getActualRound()<manager->effectiveRoundsCount() && ranked->getScoringRound()==manager->getActualRound()) {
                    if(team)intoRound=team->getAdvanceStatusOfTeam(ranked->getTeam())==StartListCompetitorStatus::SureAdvanced;
                    else if(const auto *status=StartListCompetitorStatus::getStatusOfJumper(displayedJump->getJumper(),manager->getStartListStatusesReference()))
                        intoRound=status->getAdvanceStatus()==StartListCompetitorStatus::SureAdvanced;
                }
                summary["qualified"]=intoContest || intoRound;
                summary["roundQualified"]=intoRound && !intoContest;
            }
            const int round=!ranked?1:team?(int(ranked->getJumps().size())-1)/jumps+1:preview && preview->getJumperResult()?preview->selectedRound()+1:1;
            if(stage>=2 && stage<5 && window->isJump3DOpen() && summary.value("jumpKey")==m_jumpSummary.value("jumpKey")){
                for(auto key:{"placeBefore","roundBefore","teamBefore"})if(m_jumpSummary.contains(key))summary[key]=m_jumpSummary.value(key);
            }else if(round>1)if(const auto standing=QuickRaceStats::previousStanding(*manager->getResults(),*ranked,(round-1)*jumps);!standing.isEmpty()) {
                summary["placeBefore"]=standing.value("position");summary["roundBefore"]=round-1;summary["teamBefore"]=team!=nullptr;
            }
        }
        if(summary!=m_jumpSummary) { m_jumpSummary=summary;return true; }
    }
    return false;
}
void QuickBridge::deferRefresh() {
    if(m_pending) return;
    m_pending=true;
    QTimer::singleShot(0,this,[this]{ m_pending=false; refresh(); });
}
void QuickBridge::edit(int id,const QVariant &value) {
    if(auto *page=qobject_cast<QuickNode *>(m_objects.value(id))) {
        if(page==m_groups.value("season-pages") && value.toInt()>0)
            if(auto *tabs=m_content->findChild<QTabWidget *>("toolBox")){const auto mapping=page->property("quickSourceIndexes").toList();tabs->setCurrentIndex(mapping.isEmpty()?value.toInt()-1:mapping.value(value.toInt()).toInt());}
        page->setProperty("quickTabIndex",value.toInt());deferRefresh();return;
    }
    auto *widget=qobject_cast<QWidget *>(m_objects.value(id)); if(!widget || !widget->isEnabled()) return;
    if(auto *spin=qobject_cast<QSpinBox *>(widget)) { spin->setValue(value.toInt()); QMetaObject::invokeMethod(spin,"editingFinished"); }
    else if(auto *spin=qobject_cast<QDoubleSpinBox *>(widget)) { spin->setValue(value.toDouble()); QMetaObject::invokeMethod(spin,"editingFinished"); }
    else if(auto *combo=qobject_cast<QComboBox *>(widget)) {
        if(value.type()==QVariant::String && combo->isEditable()) combo->setEditText(value.toString());
        else { const int index=value.toInt();if(index<0 || index>=combo->count() || !(combo->model()->flags(combo->model()->index(index,combo->modelColumn(),combo->rootModelIndex()))&Qt::ItemIsEnabled))return;combo->setCurrentIndex(index); QMetaObject::invokeMethod(combo,"activated",Q_ARG(int,index)); }
    } else if(auto *tabs=qobject_cast<QTabWidget *>(widget)) {
        tabs->setCurrentIndex(value.toInt());
        if(profile()=="SimulationSaveManagerWindow" && tabs->objectName()=="toolBox")
            if(auto *pages=m_groups.value("season-pages")){const auto mapping=pages->property("quickSourceIndexes").toList();pages->setProperty("quickTabIndex",value.toInt()==4?4:mapping.indexOf(value.toInt()));}
    }
    else if(auto *box=qobject_cast<QToolBox *>(widget)) box->setCurrentIndex(value.toInt());
    else if(auto *line=qobject_cast<QLineEdit *>(widget)) {
        if(line->isReadOnly()) return;
        QString input=value.toString(); int position=0;
        if(line->validator() && line->validator()->validate(input,position)!=QValidator::Acceptable) return;
        line->setText(input); QMetaObject::invokeMethod(line,"textEdited",Q_ARG(QString,input)); QMetaObject::invokeMethod(line,"editingFinished");
    } else if(auto *text=qobject_cast<QTextEdit *>(widget)) { if(!text->isReadOnly()) text->setPlainText(value.toString()); }
    else if(auto *text=qobject_cast<QPlainTextEdit *>(widget)) { if(!text->isReadOnly()) text->setPlainText(value.toString()); }
    else if(auto *slider=qobject_cast<QSlider *>(widget)) slider->setValue(value.toInt());
    else if(auto *group=qobject_cast<QGroupBox *>(widget)) group->setChecked(value.toBool());
    else if(auto *date=qobject_cast<QDateTimeEdit *>(widget)) date->setDateTime(QDateTime::fromString(value.toString(),Qt::ISODate));
    deferRefresh();
}
void QuickBridge::activate(int id,int entry) {
    if(m_window && m_window->property("resultHistoryPaused").toBool())return;
    QPointer<QAbstractButton> button=qobject_cast<QAbstractButton *>(m_objects.value(id));
    if(!button || !button->isEnabled()) return;
    QTimer::singleShot(0,this,[this,button,entry] {
        if(!button) return;
        QMenu *menu=nullptr;
        if(auto *tool=qobject_cast<QToolButton *>(button)) menu=tool->menu();
        if(auto *push=qobject_cast<QPushButton *>(button)) menu=push->menu();
        if(entry>=0 && menu && entry<menu->actions().size()) menu->actions()[entry]->trigger();
        else button->click();
        deferRefresh();
    });
}
void QuickBridge::startCompetition(int id) {
    QPointer<QAbstractButton> button=qobject_cast<QAbstractButton *>(m_objects.value(id));
    if(!button || !button->isEnabled())return;
    const bool scene=m_appearance->playIn3D() && preparedIn3D(qobject_cast<CompetitionConfigWindow *>(m_window));const QVariant look=m_window->property("look3D");
    QPointer<QuickBridge> self(this);QPointer<QWidget> settings=m_window;
    QTimer::singleShot(0,this,[self,settings,button,scene,look] {
        if(!button)return;
        // Both wait for the window of the competition, which opens when this one has closed.
        qApp->setProperty("playIn3D",scene?QVariant(true):QVariant());qApp->setProperty("look3D",look);button->click();
        // Something has to be corrected first.
        if(settings && settings->isVisible()){qApp->setProperty("playIn3D",QVariant());qApp->setProperty("look3D",QVariant());}
        if(self)self->deferRefresh();
    });
}
void QuickBridge::prepareLook(const QString &key,const QVariant &value) {
    if(key=="scenery"){
        QSettings().remove("quickUi/jump3d/clockMinute");
        QSettings().setValue("quickUi/jump3d/scenery",Jump3D::Scenery::byId(value.toString()).id);
    }else if(key=="clockMinute")QSettings().setValue("quickUi/jump3d/clockMinute",qBound(0,value.toInt(),1439));
    else if(key=="weather")m_window->setProperty("look3D",qBound(0,value.toInt(),int(Jump3D::Environment::WeatherCount)-1));
    deferRefresh();
}
bool QuickBridge::takePlayIn3D() {
    // The chosen weather belongs to this competition only.
    if(qobject_cast<CompetitionManagerWindow *>(m_window))connect(m_window,&QObject::destroyed,qApp,[]{qApp->setProperty("look3D",QVariant());});
    const bool wanted=qApp->property("playIn3D").toBool();if(wanted)qApp->setProperty("playIn3D",QVariant());return wanted;
}
void QuickBridge::triggerAction(int id) {
    if(m_window && m_window->property("resultHistoryPaused").toBool())return;
    QPointer<QObject> object=m_objects.value(id);
    auto *action=qobject_cast<QAction *>(object);
    auto *shortcut=qobject_cast<QShortcut *>(object);
    if((!action || !action->isEnabled()) && (!shortcut || !shortcut->isEnabled())) return;
    QTimer::singleShot(0,this,[this,object] {
        if(auto *action=qobject_cast<QAction *>(object)) action->trigger();
        else if(auto *shortcut=qobject_cast<QShortcut *>(object)) QMetaObject::invokeMethod(shortcut,"activated");
        deferRefresh();
    });
}
bool QuickBridge::shortcut(int owner,const QString &sequence) {
    auto *widget=qobject_cast<QWidget *>(m_objects.value(owner));
    const QKeySequence key(sequence);
    for(QWidget *parent=widget;parent;parent=parent->parentWidget()) {
        if(auto *list=qobject_cast<DatabaseItemsListView *>(parent);list && (sequence=="Insert" || sequence=="Del")) {
            if((sequence=="Insert" && !list->getAllowInserting()) || (sequence=="Del" && !list->getAllowRemoving()))return false;
            for(auto *action:list->findChildren<QAction *>(QString(),Qt::FindDirectChildrenOnly))
                if(action->isEnabled() && action->shortcut().toString(QKeySequence::PortableText).endsWith(sequence=="Insert"?"A":"D")) { triggerAction(idFor(action));return true; }
        }
        for(auto *action:parent->findChildren<QAction *>(QString(),Qt::FindDirectChildrenOnly))
            if(action->shortcut()==key && action->isEnabled()) { triggerAction(idFor(action)); return true; }
        for(auto *shortcut:parent->findChildren<QShortcut *>(QString(),Qt::FindDirectChildrenOnly))
            if(shortcut->key()==key && shortcut->isEnabled()) { triggerAction(idFor(shortcut)); return true; }
        if(parent==m_window) break;
    }
    for(auto *action:m_window->findChildren<QAction *>(QString(),Qt::FindDirectChildrenOnly))
        if(action->shortcut()==key && action->isEnabled()) { triggerAction(idFor(action)); return true; }
    return false;
}
void QuickBridge::openResourceLibrary(){importResourcePackage({});}
void QuickBridge::importResourcePackage(const QString &path){auto *library=new ResourceLibraryWindow(m_window);library->setAttribute(Qt::WA_DeleteOnClose);library->show();QTimer::singleShot(0,library,[library,path]{if(!path.isEmpty())library->importFile(path);});}
void QuickBridge::launch(const QString &destination) {
    if(m_home && destination=="dismissWelcome"){QSettings().setValue("onboarding/welcomeDismissed",true);refresh();return;}
    if(m_home && destination=="balanceLab"){QTimer::singleShot(0,this,[this]{if(m_window){auto *window=new BalanceLabWindow(m_window);window->setAttribute(Qt::WA_DeleteOnClose);window->show();}});return;}
    static const QHash<QString,const char *> destinations{{"competition","on_pushButton_singleCompetition_clicked"},{"jumps","on_pushButton_singleJumps_clicked"},
        {"library","showResourceLibrary"},{"example","startExampleSeason"},{"seasons","on_pushButton_season_clicked"},{"database","on_pushButton_databaseEdit_clicked"},{"settings","on_pushButton_settings_clicked"},
        {"author","showAuthor"},{"help","on_pushButton_help_clicked"},{"credits","on_pushButton_thanks_clicked"},{"issue","on_pushButton_reportIssue_clicked"}};
    const auto slot=destinations.value(destination,nullptr);
    if(!m_home || !slot) return;
    QTimer::singleShot(0,this,[this,slot] { if(m_window) QMetaObject::invokeMethod(m_window,slot); refresh(); emit changed(); });
}
void QuickBridge::showAuthorCredits() {
    if(auto *author=qobject_cast<AuthorWindow *>(m_window))QTimer::singleShot(0,author,&AuthorWindow::showCredits);
}
void QuickBridge::close() { QTimer::singleShot(0,this,[this] { if(m_window) m_window->close(); }); }
QObject *QuickBridge::find(const QString &name) {
    if(m_groups.contains(name))return m_groups.value(name);
    QWidget *widget=nullptr;
    if((name=="automaticFormEnabled" || name=="checkBox_automaticRaceGate" || name=="developerAdvanceForm" || name=="developerSimulateContests" || name=="pushButton_exportResultsImage" || name=="pushButton_publishResultsDiscord" || name=="pushButton_publishJumpDiscord" || name=="pushButton_configureDiscord") && m_window)widget=m_window->findChild<QWidget *>(name);
    if(name=="quickSelectedName" && m_content) {
        for(auto *child:m_content->findChildren<QWidget *>())if(child->inherits("JumperCompetitionResultsWidget")) {
            widget=child->findChild<QWidget *>("label_nameAndSurname");break;
        }
    }
    if(m_content && !widget && profile()=="CompetitionManagerWindow" && (name=="label_nameAndSurname" || name=="label_flag")) {
        for(auto *candidate:m_content->findChildren<QWidget *>(name)) {
            bool preview=false;for(auto *parent=candidate->parentWidget();parent;parent=parent->parentWidget())if(qobject_cast<JumperCompetitionResultsWidget *>(parent)){preview=true;break;}
            if(!preview){widget=candidate;break;}
        }
    }
    if(m_content && !widget) {
        const auto matches=m_content->findChildren<QWidget *>(name);
        for(auto *candidate:matches) if(candidate->isVisibleTo(m_content)) { widget=candidate;break; }
        if(!widget && !matches.isEmpty()) widget=matches.first();
    }
    if(!widget && m_content) {
        const QString className=name=="quickRaceDetails"?"JumperCompetitionResultsWidget":name=="quickTeamResults"?"QTreeView":name=="quickVirtualResults"?"ClassificationResultsTableView":"";
        if(!className.isEmpty()) for(auto *child:m_content->findChildren<QWidget *>())
            if(child->inherits(qPrintable(className))) { widget=child; break; }
    }
    if(widget) m_named.insert(name,widget);
    return widget?node(widget,true):nullptr;
}

void QuickBridge::inputText(int id,const QString &value) {
    auto *line=qobject_cast<QLineEdit *>(m_objects.value(id));
    if(!line || !line->isEnabled() || line->isReadOnly()) return;
    QString input=value; int position=input.size();
    if(line->validator() && line->validator()->validate(input,position)==QValidator::Invalid) return;
    line->setText(input);
    QMetaObject::invokeMethod(line,"textEdited",Q_ARG(QString,input));
    deferRefresh();
}
void QuickBridge::finishText(int id) {
    if(auto *line=qobject_cast<QLineEdit *>(m_objects.value(id));line && line->hasAcceptableInput())
        QMetaObject::invokeMethod(line,"editingFinished");
    deferRefresh();
}

QuickNode *QuickBridge::rosterNode(QWidget *source) {
    auto *backend=m_rosters.value(source);
    if(!backend){backend=new QuickRoster(source,this);m_rosters.insert(source,backend);connect(source,&QObject::destroyed,this,[this,source,backend]{m_rosters.remove(source);backend->deleteLater();});}
    backend->sync();
    auto *entry=identity(source);
    QVariantMap values{{"kind","roster"},{"available",true},{"enabled",true},{"backend",QVariant::fromValue(static_cast<QObject *>(backend))}};
    if(entry->values().contains("externalActions"))values["externalActions"]=entry->values().value("externalActions");
    if(entry->values().contains("orderChoices"))values["orderChoices"]=entry->values().value("orderChoices");
    if(qobject_cast<JumpersListEditorWindow *>(source)) {
        values["nameField"]=QVariant::fromValue(node(source->findChild<QLineEdit *>("lineEdit"),true));
        values["defaultField"]=QVariant::fromValue(node(source->findChild<QCheckBox *>("checkBox_default"),true));
    }
    if(!qobject_cast<CompetitionConfigWindow *>(source))
        if(auto *submit=source->findChild<QPushButton *>("pushButton_submit"))values["submit"]=QVariant::fromValue(node(submit,true));
    entry->update(values);return entry;
}

QuickNode *QuickBridge::sectionTabs(const QString &key,const QStringList &labels,const QVariantList &pages) {
    auto *entry=m_groups.value(key,nullptr);
    if(!entry) { entry=new QuickNode(this);m_groups.insert(key,entry); }
    const int selected=qBound(0,entry->property("quickTabIndex").toInt(),qMax(0,pages.size()-1));
    entry->update({{"kind","tabs"},{"id",idFor(entry)},{"name",key},{"options",labels},{"value",selected}},pages.isEmpty()?QVariantList():QVariantList{pages[selected]});
    return entry;
}

QuickNode *QuickBridge::koGroupsNode(KOGroupsListView *koList) {
    QVariantList groups,athletes;QStringList names,flags;QHash<Jumper *,int> options;
    const auto *pool=koList->getJumpersList();
    if(pool)for(auto *jumper:*pool)if(jumper && !options.contains(jumper)){options.insert(jumper,names.size());const auto flag=flagSource(jumper->getCountryCode());athletes.append(QVariantMap{{"id",QuickRoster::key(jumper)}});names.append(jumper->getNameAndSurname());flags.append(flag);}
    int largest=1;
    if(koList->getKOGroups())for(const auto &group:*koList->getKOGroups()){
        QVariantList members;
        for(auto *jumper:group.getJumpers())if(jumper)members.append(QVariantMap{{"index",options.value(jumper,-1)},{"id",QuickRoster::key(jumper)}});
        largest=qMax(largest,int(members.size()));groups.append(QVariantMap{{"id",group.getIDStr()},{"number",group.getNumber()},{"members",members}});
    }
    auto *choice=m_content->findChild<QComboBox *>("comboBox_groupsSelectionType");QStringList methods;
    QVariantList methodChoices;
    int methodIndex=-1;
    if(choice)for(int index=1;index<choice->count();++index){
        if(index-1==CompetitionRules::Manual)continue;
        if(index==choice->currentIndex())methodIndex=methods.size();
        methods.append(choice->itemText(index));
        methodChoices.append(index);
    }
    auto *ko=identity(koList);ko->update({{"kind","koGroups"},{"backend",QVariant::fromValue(static_cast<QObject *>(koList))},{"locked",!koList->isEnabled()},{"id",idFor(koList)},{"groups",groups},{"athletes",athletes},{"names",names},{"flags",flags},{"largest",largest},{"methods",methods},{"methodId",choice?idFor(choice):-1},{"methodIndex",methodIndex},{"methodChoices",methodChoices}});
    return ko;
}

void QuickBridge::compose(QuickNode *base) {
    auto group=[this](const QString &key,const QString &title,const QVariantList &children,const QString &kind=QString("panel")) {
        auto *entry=m_groups.value(key,nullptr);
        if(!entry) { entry=new QuickNode(this);m_groups.insert(key,entry); }
        entry->update({{"kind",kind},{"text",title},{"fillTableHeight",key=="season-standings"}},children);
        return QVariant::fromValue(entry);
    };
    auto field=[this](const QString &name,const QString &label=QString()) -> QVariant {
        auto *widget=m_content->findChild<QWidget *>(name);
        if(!widget || widget->isHidden()) return {};
        if(!label.isEmpty()) m_captions.insert(widget,label);
        auto *entry=node(widget);
        return entry?QVariant::fromValue(entry):QVariant();
    };
    auto fields=[&](std::initializer_list<QPair<QString,QString>> schema) {
        QVariantList children;
        for(const auto &item:schema) { auto entry=field(item.first,item.second);if(entry.isValid())children.append(entry); }
        return children;
    };
    auto catalog=[this](QWidget *page,const QVariant &toolbar=QVariant()) -> QuickNode * {
        auto *container=page->findChild<DatabaseItemsListView *>();
        if(!container)return nullptr;
        if(auto *season=qobject_cast<SimulationSaveManagerWindow *>(m_window);season && container->getType()==DatabaseItemsListView::JumpersListsItems){
            auto *entry=m_groups.value("season-rosters");if(!entry){entry=new QuickNode(this);m_groups.insert("season-rosters",entry);}
            entry->update({{"kind","seasonRosters"},{"backend",QVariant::fromValue(static_cast<QObject *>(season))}});return entry;
        }
        node(container,true);
        auto *view=container->findChild<QAbstractItemView *>("listView");if(!view)return nullptr;
        const auto key="catalog-"+QString::number(idFor(container));auto *entry=m_groups.value(key);
        if(!entry){entry=new QuickNode(this);m_groups.insert(key,entry);}
        if(!view->property("quickCatalogConnected").toBool()){
            view->setProperty("quickCatalogConnected",true);
            connect(view,&QAbstractItemView::doubleClicked,this,[this,entry]{entry->setProperty("editRequest",entry->property("editRequest").toInt()+1);deferRefresh();});
        }
        QuickNode *editor=nullptr;QWidget *nativeEditor=nullptr;
        const QStringList editorTypes{"JumperEditorWidget","HillEditorWidget","CompetitionRulesEditorWidget","ClassificationEditorWidget","PointsForPlacesPresetEditorWidget","JumpersListsListItemWidget"};
        for(auto *widget:page->findChildren<QWidget *>())if((widget->property("simulationDraft").isValid() || editorTypes.contains(QString::fromLatin1(widget->metaObject()->className())))&&widget->isVisibleTo(page)){editor=node(widget,true);nativeEditor=widget;break;}
        QVariantList actions;
        for(auto *button:page->findChildren<QPushButton *>())if(button->isVisibleTo(page)&&!container->isAncestorOf(button)&&(!nativeEditor||!nativeEditor->isAncestorOf(button)))actions.append(QVariant::fromValue(node(button,true)));
        auto *season=qobject_cast<SimulationSaveManagerWindow *>(m_window);
        const QVariant rosterBackend=SimulationSave::activeRosterFeatureEnabled() && season && container->getType()==DatabaseItemsListView::JumpersListsItems ? QVariant::fromValue(static_cast<QObject *>(season)) : QVariant();
        SeasonProfileRows seasonProfiles;
        const bool seasonLibrary=season && (container->getType()==DatabaseItemsListView::SeasonJumpersItems || container->getType()==DatabaseItemsListView::SeasonHillsItems);
        if(auto *model=view->model();seasonLibrary && model) {
            if(!m_seasonProfileRows.contains(model)){
                const auto invalidate=[this,model]{m_seasonProfileRows[model].revision=0;};
                connect(model,&QAbstractItemModel::dataChanged,this,invalidate);
                connect(model,&QAbstractItemModel::modelReset,this,invalidate);
                connect(model,&QAbstractItemModel::layoutChanged,this,invalidate);
                connect(model,&QAbstractItemModel::rowsInserted,this,invalidate);
                connect(model,&QAbstractItemModel::rowsRemoved,this,invalidate);
                connect(model,&QAbstractItemModel::rowsMoved,this,invalidate);
                connect(model,&QObject::destroyed,this,[this,model]{m_seasonProfileRows.remove(model);});
            }
            auto &cached=m_seasonProfileRows[model];
            if(!cached.revision){
                cached.rows.clear();
                QHash<QString,QString> flags;
                const auto flag=[&flags](const QString &country) {
                    if(!flags.contains(country))flags.insert(country,AppPaths::flagUrl(country));
                    return flags.value(country);
                };
                auto *save=season->getSimulationSave();
                int index=0;
                if(container->getType()==DatabaseItemsListView::SeasonJumpersItems){
                    for(auto *actor:save->getJumpersReference()){
                        const auto profile=actor->getSimulationProfile();
                        cached.rows.append(QVariantMap{{"id",actor->getIDStr()},{"index",index++},{"archived",save->archivedProfiles.contains(actor->getIDStr())},{"label",actor->getNameAndSurname()},{"country",actor->getCountryCode()},{"flag",flag(actor->getCountryCode())},{"overall",profile?profile->overall:0}});
                    }
                }else{
                    for(auto *hill:save->getHillsReference())cached.rows.append(QVariantMap{{"id",hill->getIDStr()},{"index",index++},{"archived",save->archivedProfiles.contains(hill->getIDStr())},{"label",hill->getName()},{"country",hill->getCountryCode()},{"flag",flag(hill->getCountryCode())},{"hs",hill->getHSPoint()}});
                }
                cached.revision=++m_seasonProfileRevision;
            }
            seasonProfiles=cached;
        }
        entry->update({{"kind","catalog"},{"seasonLibrary",seasonLibrary},{"seasonHill",container->getType()==DatabaseItemsListView::SeasonHillsItems},{"seasonBackend",QVariant::fromValue<QObject *>(season)},{"seasonSelectedId",seasonLibrary?season->selectedSeasonProfileId(container->getType()==DatabaseItemsListView::SeasonHillsItems):QString()},{"seasonProfiles",seasonProfiles.rows},{"seasonProfileRevision",seasonProfiles.revision},{"rosterBackend",rosterBackend},{"singleClickEdit",view->property("quickSingleClickEdit").toBool() || (profile()=="DatabaseEditorWindow" && view->model() && QList<QByteArray>{"JumpersListModel","CompetitionRulesListModel","PointsForPlacesPresetsListModel"}.contains(view->model()->metaObject()->className()))},{"actionsRow",actions},{"list",seasonLibrary?QVariant():QVariant::fromValue(node(view,true))},{"editor",QVariant::fromValue(editor)},{"toolbar",toolbar},{"editRequest",entry->property("editRequest").toInt()}});
        return entry;
    };
    if(m_window->property("jumpDraft").isValid()) {
        m_root->update({{"kind","jumpManipulation"},{"backend",m_window->property("jumpDraft")},
            {"athlete",m_window->property("manipulationAthlete")},{"flag",quickPicture(CountryFlagsManager::getFlagPixmap(m_window->property("manipulationCountry").toString().toLower()))},
            {"submitId",idFor(m_content->findChild<QPushButton *>("pushButton_submit_2"))}});return;
    }
    if(m_window->property("formLabController").isValid()){m_root->update({{"kind","formLab"},{"backend",m_window->property("formLabController")}});return;}
    if(m_window->property("countriesController").isValid()){m_root->update({{"kind","countriesEditor"},{"backend",m_window->property("countriesController")}});return;}
    if(m_window->property("balanceLabController").isValid()){m_root->update({{"kind","balanceLab"},{"backend",m_window->property("balanceLabController")}});return;}
    if(m_window->property("playgroundController").isValid()){m_root->update({{"kind","playground"},{"backend",m_window->property("playgroundController")}});return;}
    if(m_window->objectName()=="classificationContributionDetails"){
        auto *table=m_content->findChild<QTableView *>("classificationContributionTable");
        m_root->update({{"kind","classificationContributions"},{"country",m_window->property("contributionCountry")},{"name",m_window->property("contributionName")},{"total",classificationPointsText(m_window->property("contributionTotal").toDouble())},{"flag",AppPaths::flagUrl(m_window->property("contributionCountry").toString())},{"tableField",QVariant::fromValue(node(table,true))},
            {"historyField",[&]{auto *history=m_content->findChild<QTableView *>("classificationPlaceHistoryTable");return history?QVariant::fromValue(node(history,true)):QVariant();}()}});return;
    }
    if(auto *library=qobject_cast<ResourceLibraryWindow *>(m_window.data())){m_root->update({{"kind","resourceLibrary"},{"backend",QVariant::fromValue<QObject *>(library)}});return;}
    if(m_window->objectName()=="competitionResultsArchive")if(auto *history=m_content->findChild<ResultsHistoryWidget *>()) {
        auto *entry=node(history,true);auto values=entry->values();
        if(auto *exportImage=m_window->findChild<QPushButton *>("archiveExportResultsImage"))values["actionsField"]=QVariant::fromValue(node(exportImage,true));
        m_root->update(values);return;
    }
    if(m_window->objectName()=="manualKoGroupsDialog") {
        if(auto *list=m_content->findChild<KOGroupsListView *>()) {
            auto *ko=koGroupsNode(list);auto values=ko->values();
            if(auto *button=m_content->findChild<QPushButton *>("confirmKoGroups"))values["submitId"]=idFor(button);
            m_root->update(values);return;
        }
    }
    if(profile()=="SimulationSavesWindow") {
        if(auto *view=m_content->findChild<QAbstractItemView *>("listView_simulationSaves")){
            QVariantList actions;
            for(const auto &item:QList<QPair<QString,QString>>{{"pushButton_add",tr("Nowa symulacja")},{"pushButton_OK",tr("Otwórz")},{"pushButton_remove",tr("Usuń")}})if(auto *button=m_content->findChild<QPushButton *>(item.first)){
                auto *entry=m_groups.value(item.first);if(!entry){entry=new QuickNode(this);m_groups.insert(item.first,entry);}
                entry->update({{"kind","button"},{"name",item.first},{"id",idFor(button)},{"text",item.first=="pushButton_remove" ? button->text() : item.second},{"enabled",button->isEnabled()},{"primary",item.first=="pushButton_OK"}});actions.append(QVariant::fromValue(entry));
            }
            m_root->update({{"kind","catalog"},{"list",QVariant::fromValue(node(view,true))},{"actionsRow",actions}});return;
        }
    }
    if(profile()=="DatabaseEditorWindow") {
        auto *source=m_content->findChild<QTabWidget *>("tabWidget_main");
        if(source && source->currentWidget()){
            const auto page=source->currentWidget()->objectName();
            const auto studioKey=page=="tab_jumpers"?"athleteStudio":page=="tab_hills"?"hillStudio":nullptr;
            const auto studio=studioKey?m_window->property(studioKey):QVariant();
            QuickNode *content=nullptr;
            if(studio.value<QObject *>()){
                // The Quick studios supply their own list and editor. The hidden
                // widget counterparts do not need to be traversed or adapted.
                content=identity(source->currentWidget());
                content->update({{"kind","catalog"},{studioKey,studio}});
            }else{
                content=catalog(source->currentWidget(),source->currentIndex()<2?field("pushButton_sortByCountries"):QVariant());
            }
            if(content){
                auto *tabs=node(source,true,false);
                m_root->update(tabs->values(),{QVariant::fromValue(content)});return;
            }
        }
    }
    if(qobject_cast<QInputDialog *>(m_window) || qobject_cast<QProgressDialog *>(m_window)) {
        QVariantList content,buttons;
        const auto append=[&](QWidget *widget,QVariantList &list){auto *entry=node(widget,true);if(!entry)return;auto values=entry->values();values["available"]=true;
            if(auto *input=qobject_cast<QInputDialog *>(m_window);input&&!qobject_cast<QLabel *>(widget)&&!qobject_cast<QAbstractButton *>(widget)){values["label"]=QString();values["accessibleName"]=input->labelText();}
            entry->update(values);list.append(QVariant::fromValue(entry));};
        for(auto *child:m_content->findChildren<QWidget *>(QString(),Qt::FindDirectChildrenOnly)) {
            if(child->isHidden())continue;
            if(auto *box=qobject_cast<QDialogButtonBox *>(child)){for(auto *button:box->buttons()){const auto caption=standardCaption(int(box->standardButton(button)));if(!caption.isEmpty() && button->text()!=caption)button->setText(caption);append(button,buttons);}}
            else if(qobject_cast<QPushButton *>(child))append(child,buttons);
            else if(qobject_cast<QLabel *>(child)||qobject_cast<QProgressBar *>(child)||qobject_cast<QLineEdit *>(child)||qobject_cast<QComboBox *>(child)||qobject_cast<QSpinBox *>(child)||qobject_cast<QDoubleSpinBox *>(child)||qobject_cast<QPlainTextEdit *>(child))append(child,content);
        }
        m_root->update({{"kind","column"},{"buttons",buttons}},content);return;
    }
    if(auto *message=qobject_cast<QMessageBox *>(m_window)) {
        QVariantList content;
        content.append(group("message",readableHtml(message->text()),{},"richtext"));
        if(!message->informativeText().isEmpty()) content.append(group("information",readableHtml(message->informativeText()),{},"richtext"));
        if(!message->detailedText().isEmpty()) content.append(group("details",message->detailedText(),{},"richtext"));
        if(auto *check=message->checkBox()) {
            check->setProperty("quickExposePage",true);
            auto *entry=node(check,true);auto values=entry->values();values["available"]=true;entry->update(values);content.append(QVariant::fromValue(entry));
        }
        QVariantList buttons;
        for(auto *button:message->buttons()) {
            const auto caption=standardCaption(int(message->standardButton(button)));if(!caption.isEmpty() && button->text()!=caption)button->setText(caption);
            button->setProperty("quickExposePage",true);
            auto *entry=node(button,true);auto values=entry->values();values["available"]=true;
            const auto role=message->buttonRole(button);values["primary"]=role==QMessageBox::AcceptRole || role==QMessageBox::YesRole;
            entry->update(values);buttons.append(QVariant::fromValue(entry));
        }
        QVariantList messages;for(const auto &value:content)if(auto *entry=value.value<QuickNode *>();entry && entry->values().value("kind")=="richtext")messages.append(entry->values().value("text"));
        m_root->update({{"kind","column"},{"buttons",buttons},{"messages",messages}},content);return;
    }
    if(profile()=="SingleJumpsResultsWindow") {
        auto *box=m_content->findChild<QToolBox *>("toolBox");
        QVariantList content;
        if(box && box->currentIndex()==0) {
            if(auto *info=m_content->findChild<JumpDataDetailedInfoWindow *>()) {
                for(const auto &section:QList<QPair<QString,QString>>{
                        {"formLayout_mainInformations",tr("Informacje o skoku")},
                        {"formLayout_simulationRating",tr("Silnik symulacji")},
                        {"verticalLayout_windsInfo",tr("Wiatr")}}) {
                    auto children=childNodes(info->findChild<QLayout *>(section.first));
                    if(section.first=="formLayout_mainInformations")
                        for(int i=children.size()-1;i>=0;--i)
                            if(auto *entry=children[i].value<QuickNode *>();entry && entry->values().value("name").toString().startsWith("label_position"))children.removeAt(i);
                    if(!children.isEmpty())content.append(group("single-"+section.first,section.second,children));
                }
                for(const auto *name:{"label_DSQ","label_beats95HSPercents","pushButton"})
                    if(auto *widget=info->findChild<QWidget *>(name);widget && !widget->isHidden())content.append(QVariant::fromValue(node(widget,true)));
            }
        } else if(box)content=childNodes(box->currentWidget()->layout());
        const auto details=group("single-jump-details",QString(),content,"column").value<QuickNode *>();
        m_root->update(details->values(),details->children());return;
    }
    if(profile()=="JumpDataDetailedInfoWindow") {
        auto layout=[this](const QString &name) { return m_content->findChild<QLayout *>(name); };
        QVariantList information=childNodes(layout("horizontalLayout_jumperInfoTitle"));
        QVariantList primary=childNodes(layout("formLayout_mainInformations"));
        for(const auto &name:{QString("label_DSQ"),QString("label_beats95HSPercents")}) {
            auto value=field(name);if(value.isValid())primary.append(value);
        }
        information.append(group("jump-summary",title(),{group("jump-fields",QString(),primary,"row")}));
        const auto simulation=childNodes(layout("formLayout_simulationRating"));
        if(!simulation.isEmpty())information.append(group("jump-simulation",tr("Silnik symulacji"),{group("simulation-fields",QString(),simulation,"row")}));
        const auto winds=childNodes(layout("verticalLayout_windsInfo"));
        if(!winds.isEmpty())information.append(group("jump-wind",tr("Wiatr"),winds));
        const auto share=field("pushButton");if(share.isValid())information.append(share);
        m_root->update({{"kind","column"}},information);return;
    }
    if(auto *list=qobject_cast<JumpersListEditorWindow *>(m_window)){auto *entry=rosterNode(list);m_root->update(entry->values(),entry->children());return;}
    if(profile()=="QDialog")if(auto *team=m_content->findChild<TeamEditorWidget *>()){auto *entry=rosterNode(team);m_root->update(entry->values(),entry->children());return;}
    if(profile()=="JumpersFormGeneratorConfigWindow") {
        m_window->setProperty("quickExplicitFormEdits",true);
        const auto parameters=fields({{"doubleSpinBox_formVariability",tr("Zmienność formy")},{"doubleSpinBox_formBonus",tr("Bonus formy")},{"doubleSpinBox_minForm",tr("Minimalna forma")},{"doubleSpinBox_maxForm",tr("Maksymalna forma")}});
        const auto *table=m_content->findChild<QAbstractItemView *>("tableView");
        m_root->update({{"kind","formGenerator"},{"participantCount",table && table->model() ? table->model()->rowCount() : 0},{"controller",QVariant::fromValue(static_cast<QObject *>(m_window.data()))},{"pending",m_window->property("quickFormDraftPending")},{"parameters",parameters},{"presets",fields({{"pushButton_loadPreset",""},{"pushButton_saveAsPreset",""}})},{"table",field("tableView")},{"lists",field("pushButton_jumpersLists")},{"submit",field("pushButton_generate")}});return;
    }
    if(profile()=="AppSettingsWindow") {
        QVariantList sections;
        const auto preferences=group("simple-simulation",QString(),fields({{"simpleSimulation_spread",tr("Losowość skoków")},{"simpleSimulation_distanceSpread",tr("Różnice w odległościach")},{"simpleSimulation_form",tr("Znaczenie formy")},{"simpleSimulation_seasonFormVariability",tr("Zmienność formy w sezonach")},{"simpleSimulation_landing",tr("Trudność lądowania")},{"simpleSimulation_perks",tr("Siła perków zawodników")},{"simpleSimulation_differences",tr("Różnice między zawodnikami")}}),"simulationPreferences");
        sections.append(group("simulation-page",QString(),{
            preferences,
            group("simulation",tr("Silnik symulacji"),{group("simulation-settings-fields",QString(),fields({
                {"pushButton_jumpInfoChoice",""},
                {"openFormEngineLab",""},{"openBalanceLab",""},{"openSimulationPlayground",""},
                {"checkBox_globalDatabaseRecords",""}
            }),"form")})
        }));
        sections.append(group("tools",tr("Baza danych i narzędzia"),{group("database-settings-fields",QString(),fields({
            {"openResourceLibrary",""},{"openMcp",""},{"showWelcomeAgain",""},{"pushButton_countriesEditor",""},
            {"pushButton_defaultSettings",""}}),"form")}));
        sections.append(group("discord",tr("Publikowanie na Discordzie"),{group("discord-settings-fields",QString(),fields({
            {"discordPublishHelp",""},{"discordPublishAddress",tr("Adres webhooka")},{"discordPublishStatus",""},{"discordPublishTest",""}}),"form")}));
        auto *tabs=sectionTabs("settings-pages",{tr("Symulacja"),tr("Baza danych i narzędzia"),tr("Discord")},sections);
        m_root->update(tabs->values(),tabs->children());return;
    }
    if(profile()=="SimulationSaveManagerWindow") {
        auto *source=m_content->findChild<QTabWidget *>("toolBox");
        if(source) {
            QStringList labels{tr("Przegląd")};
            QVariantList sourceIndexes{-1},pages{QVariant()};
            for(int i=0;i<source->count();++i) {
                if(i==4 && source->widget(i)->findChild<ClassificationEditorWidget *>())continue;
                sourceIndexes.append(i);
                labels.append(source->tabText(i).remove('&'));
                pages.append(QVariant());
            }
            auto *existing=m_groups.value("season-pages");
            const int index=existing?qBound(0,existing->property("quickTabIndex").toInt(),int(pages.size())-1):0;
            if(index>0) {
                auto *page=source->widget(sourceIndexes[index].toInt());
                page->setProperty("quickExposePage",true);
                auto *calendar=sourceIndexes[index].toInt()==3?page->findChild<CalendarEditorWidget *>():nullptr;
                if(calendar){
                    if(m_root->values().value("value").toInt()!=index)
                        if(auto *backend=m_calendars.value(calendar))backend->invalidateHillChoices();
                    pages[index]=QVariant::fromValue(node(calendar,true));
                }
                else if(auto *content=catalog(page))pages[index]=QVariant::fromValue(content);
                else pages[index]=QVariant::fromValue(node(page,true));
                auto *tabs=sectionTabs("season-pages",labels,pages);tabs->setProperty("quickSourceIndexes",sourceIndexes);
                m_root->update(tabs->values(),tabs->children());return;
            }
            QVariantList tools;
            for(const auto &name:{"pushButton","pushButton_saveAsCopy","pushButton_repairDatabase","pushButton_cancelNextCompetition"})
                if(auto *button=m_content->findChild<QPushButton *>(name))
                    tools.append(QVariantMap{{"id",idFor(button)},{"text",button->text().remove('&')},{"enabled",button->isEnabled()},{"button",true}});
            auto *menuNode=m_groups.value("quickSeasonTools");
            if(!menuNode){menuNode=new QuickNode(this);m_groups.insert("quickSeasonTools",menuNode);}
            menuNode->update({{"kind","button"},{"name","quickSeasonTools"},{"text",tr("Narzędzia")},{"actions",tools}});
            if(auto *automaticForm=m_window->findChild<QCheckBox *>("automaticFormEnabled"))node(automaticForm,true);
            QVariantList overview=fields({{"label_nextCompetitionIndexAndHill",""}});
            if(auto *flag=m_content->findChild<QLabel *>("label_hillFlag");flag && !flag->pixmap(Qt::ReturnByValue).isNull())
                overview.append(QVariant::fromValue(node(flag)));
            const auto type=field("label_serieTypeAndTrainingIndex");if(type.isValid())overview.append(type);
            const auto start=field("pushButton_competitionConfig");if(start.isValid())overview.append(start);
            QVariantList standings;
            if(auto *layout=m_content->findChild<QLayout *>("verticalLayout_classificationResults"))standings=childNodes(layout);
            auto empty=[this](const QString &key,const QString &title,const QString &description,QPushButton *action=nullptr) {
                auto *entry=m_groups.value(key);if(!entry){entry=new QuickNode(this);m_groups.insert(key,entry);}
                entry->update({{"kind","empty"},{"title",title},{"description",description},{"actionText",action?action->text():QString()},{"actionId",action?idFor(action):-1}});return QVariant::fromValue(entry);
            };
            auto *season=qobject_cast<SimulationSaveManagerWindow *>(m_window);
            auto *dateNode=m_groups.value("quickSeasonDate");if(!dateNode){dateNode=new QuickNode(this);m_groups.insert("quickSeasonDate",dateNode);}
            auto *nextEvent=season->getSimulationSave()->getNextCompetition();
            const QDate chronologicalDate=QDate::fromString(season->chronology().value("date").toString(),Qt::ISODate);
            const bool showDate=season->getSimulationSave()->getActualSeason()->getDatesEnabled() && chronologicalDate.isValid();
            dateNode->update({{"kind","label"},{"name","quickSeasonDate"},{"available",showDate},{"text",showDate?chronologicalDate.toString("dd.MM.yyyy"):QString()}});
            if(season->getSimulationSave()->getActualSeason()->getCalendarsReference().isEmpty())
                overview={empty("season-no-calendar",tr("Zacznij od kalendarza"),tr("Utwórz kalendarz, a następnie dodaj konkursy lub wczytaj preset."),m_content->findChild<QPushButton *>("pushButton_competitionConfig"))};
            else if(!season->getSimulationSave()->getActualSeason()->getActualCalendar())
                overview={empty("season-no-active-calendar",tr("Wybierz aktywny kalendarz"),tr("W sekcji Kalendarz wybierz kalendarz i użyj przycisku Ustaw jako aktywny."),m_content->findChild<QPushButton *>("pushButton_competitionConfig"))};
            else if(season->getSimulationSave()->getActualSeason()->getActualCalendar()->getCompetitionsReference().isEmpty())
                overview={empty("season-empty-calendar",tr("Dodaj pierwszy konkurs"),tr("Kalendarz jest gotowy. Dodaj konkursy lub wczytaj preset, aby rozpocząć sezon."),m_content->findChild<QPushButton *>("pushButton_competitionConfig"))};
            auto *activeCalendar=season->getSimulationSave()->getActualSeason()->getActualCalendar();
            auto *standingsCalendar=season->overviewStandingsCalendar();
            if(standings.isEmpty() || !standingsCalendar || standingsCalendar->getClassificationsReference().isEmpty())standings={empty("season-no-standings",tr("Brak wyników klasyfikacji"),tr("Dodaj klasyfikację w kalendarzu i przypisz do niej konkursy. Wyniki pojawią się po ich rozegraniu."))};
            const QString standingsTitle=standingsCalendar && standingsCalendar!=activeCalendar
                ? tr("Klasyfikacja · %1").arg(standingsCalendar->getName()) : tr("Klasyfikacja");
            if(activeCalendar) {
                QVariantList upcoming;int total=0,played=0,remainingCompetitions=0;CompetitionInfo *lastPlayed=nullptr;const bool datesEnabled=season->getSimulationSave()->getActualSeason()->getDatesEnabled();
                for(auto *event:activeCalendar->getCompetitionsReference()) {
                    if(!event || event->getSerieType()==CompetitionInfo::Training || event->getSerieType()==CompetitionInfo::TrialRound)continue;
                    ++total;if(event->getPlayed()){++played;lastPlayed=event;continue;}
                    if(event->getCancelled())continue;
                    if(event->getSerieType()!=CompetitionInfo::Qualifications)++remainingCompetitions;
                    auto *hill=event->getHill();
                    if(upcoming.size()>=7)continue;
                    const auto trainings=event->getTrainings();int completedTrainings=0;for(auto *training:trainings)if(training && training->getPlayed())++completedTrainings;
                    auto *trial=event->getTrialRound();
                    const auto date=event->getScheduledDate();QVariantList preparations;int trainingNumber=0;
                    for(auto *training:trainings)if(training){++trainingNumber;const auto when=training->getScheduledDate();preparations.append(QVariantMap{{"training",true},{"number",trainingNumber},{"total",trainings.size()},{"played",training->getPlayed()},{"cancelled",training->getCancelled()},{"current",training==nextEvent},{"date",datesEnabled && when.isValid()?when.toString("dd.MM.yyyy"):QString()}});}
                    if(trial){const auto when=trial->getScheduledDate();preparations.append(QVariantMap{{"training",false},{"played",trial->getPlayed()},{"cancelled",trial->getCancelled()},{"current",trial==nextEvent},{"date",datesEnabled && when.isValid()?when.toString("dd.MM.yyyy"):QString()}});}
                    upcoming.append(QVariantMap{{"hill",hill?hill->getName():tr("Wybierz skocznię")},{"hs",hill?QString::number(hill->getHSPoint(),'f',0):QString()},
                        {"country",hill?hill->getCountryCode():QString()},{"flag",hill?AppPaths::flagUrl(hill->getCountryCode()):QString()},
                        {"date",datesEnabled && date.isValid()?date.toString("dd.MM.yyyy"):QString()},
                        {"type",event->getRules().getCompetitionType()==CompetitionRules::Team?tr("Drużynowy"):tr("Indywidualny")},
                        {"qualification",event->getSerieType()==CompetitionInfo::Qualifications},{"trainingCount",trainings.size()},{"trainingPlayed",completedTrainings},
                        {"in3D",hill && shownIn3D(*hill)},{"trial",bool(trial)},{"trialPlayed",trial && trial->getPlayed()},{"preparations",preparations},{"current",event==nextEvent},{"paused",event==nextEvent?PausedCompetition::rounds(event->paused):0}});
                }
                QVariantMap latest;
                if(lastPlayed) {
                    auto *hill=lastPlayed->getHill();QVariantList podium;
                    const auto &results=lastPlayed->getResultsReference().getResultsReference();
                    for(const auto &result:results){
                        const int position=result.getPosition();if(position<1 || position>3)continue;
                        const auto *jumper=result.getJumper();const auto *team=result.getTeam();if(!jumper && !team)continue;
                        const auto country=jumper?jumper->getCountryCode():team->getCountryCode();
                        const auto photo=jumper?jumper->getImageFilePath():QString();
                        podium.append(QVariantMap{{"position",position},{"name",jumper?jumper->getNameAndSurname():country},{"country",country},{"flag",AppPaths::flagUrl(country)},{"photo",!photo.isEmpty() && QFileInfo::exists(photo)?QUrl::fromLocalFile(QFileInfo(photo).absoluteFilePath()).toString():QString()},{"points",QLocale().toString(result.getPointsSum(),'f',1)}});
                    }
                    std::stable_sort(podium.begin(),podium.end(),[](const QVariant &a,const QVariant &b){return a.toMap().value("position").toInt()<b.toMap().value("position").toInt();});
                    latest={{"hill",hill?hill->getName():QString()},{"hs",hill?QString::number(hill->getHSPoint(),'f',0):QString()},{"type",lastPlayed->getLongSerieTypeText()},{"cancelled",lastPlayed->getCancelled()},{"date",datesEnabled && lastPlayed->getScheduledDate().isValid()?lastPlayed->getScheduledDate().toString("dd.MM.yyyy"):QString()},{"results",podium}};
                }
                bool seasonEnded=true,hasEvents=false;
                for(auto *calendar:season->getSimulationSave()->getActualSeason()->getCalendars())for(auto *event:calendar->getCompetitions())if(event){hasEvents=true;if(!event->getPlayed() && !event->getCancelled())seasonEnded=false;}
                seasonEnded=seasonEnded && hasEvents;
                if(seasonEnded || !upcoming.isEmpty() || !latest.isEmpty() || m_window->property("chronology").toMap().value("blocked").toBool()) {
                    auto *preview=m_groups.value("quickSeasonOverview");if(!preview){preview=new QuickNode(this);m_groups.insert("quickSeasonOverview",preview);}
                    preview->update({{"kind","seasonOverview"},{"seasonEnded",seasonEnded},{"chronologyBackend",QVariant::fromValue<QObject *>(m_window)},{"events",upcoming},{"latest",latest},{"total",total},{"played",played},{"remainingCompetitions",remainingCompetitions},
                        {"quickAction",QVariant::fromValue(node(m_window->findChild<QPushButton *>("quickSimulateNextCompetition"),true))},{"cancelAction",QVariant::fromValue(node(m_window->findChild<QPushButton *>("pushButton_cancelNextCompetition"),true))},{"restartAction",QVariant::fromValue(node(m_window->findChild<QPushButton *>("restartPausedCompetition"),true))},{"nextEvent",nextEvent?nextEvent->getLongSerieTypeText():QString()},{"action",QVariant::fromValue(node(m_content->findChild<QPushButton *>("pushButton_competitionConfig")))}});
                    overview={QVariant::fromValue(preview)};
                }
            }
            auto *autosave=m_groups.value("quickSeasonAutosave");if(!autosave){autosave=new QuickNode(this);m_groups.insert("quickSeasonAutosave",autosave);}
            autosave->update({{"kind","seasonAutosave"},{"backend",QVariant::fromValue(static_cast<QObject *>(season))}});
            auto *rosterChoice=m_groups.value("quickSeasonRosterChoice");if(!rosterChoice){rosterChoice=new QuickNode(this);m_groups.insert("quickSeasonRosterChoice",rosterChoice);}
            rosterChoice->update({{"kind","seasonRosterChoice"},{"backend",QVariant::fromValue(static_cast<QObject *>(season))},{"navigateOnSelection",true}});
            if(SimulationSave::activeRosterFeatureEnabled())overview.prepend(QVariant::fromValue(rosterChoice));
            overview.append(QVariant::fromValue(autosave));
            pages[0]=group("season-overview",QString(),{
                group("season-next",QString(),overview),group("season-standings",standingsTitle,standings)},"sections");
            auto *tabs=sectionTabs("season-pages",labels,pages);tabs->setProperty("quickSourceIndexes",sourceIndexes);
            if(!source->property("quickSeasonConnected").toBool()) {
                source->setProperty("quickSeasonConnected",true);
                connect(season,&SimulationSaveManagerWindow::rosterWorkspaceRequested,this,[this,tabs](int index){tabs->setProperty("quickTabIndex",tabs->property("quickSourceIndexes").toList().indexOf(index));deferRefresh();});
                connect(season,&SimulationSaveManagerWindow::calendarRequested,this,[this,tabs,source](bool create,bool addCompetition){
                    tabs->setProperty("quickTabIndex",tabs->property("quickSourceIndexes").toList().indexOf(3));
                    if(create || addCompetition)if(auto *page=source->widget(3))if(auto *calendar=page->findChild<CalendarEditorWidget *>()){
                        node(calendar,true);
                        if(auto *backend=m_calendars.value(calendar)){
                            if(create)backend->catalogAction("add");
                            if(addCompetition){
                                const int before=backend->events().size();backend->add();
                                if(backend->events().size()>before)calendar->setProperty("quickEditRequest",calendar->property("quickEditRequest").toInt()+1);
                            }
                        }
                    }
                    deferRefresh();
                });
                connect(source,&QTabWidget::currentChanged,this,[this,tabs](int index){const auto mapping=tabs->property("quickSourceIndexes").toList();tabs->setProperty("quickTabIndex",index==4?4:mapping.indexOf(index));deferRefresh();});
            }
            m_root->update(tabs->values(),tabs->children());return;
        }
    }
    if(auto *configuration=qobject_cast<CompetitionConfigWindow *>(m_window)) {
        const bool season=configuration->getType()==CompetitionConfigWindow::SeasonCompetition;
        QVariantList plan;
        QVariant packs;
        if(configuration->usesCanonicalCatalog()) {
            plan.append(group("competition-catalog-status",QString(),fields({{"label_catalogStatus",""},{"pushButton_catalogDetails",""}})));
            auto *packNode=m_groups.value("competition-packs");if(!packNode){packNode=new QuickNode(this);m_groups.insert("competition-packs",packNode);}
            packNode->update({{"kind","disclosure"},{"name","competition-packs"},{"text",tr("Paczki danych")}},
                {group("competition-pack-fields",QString(),fields({{"comboBox_athletePack",tr("Zawodnicy")},{"comboBox_hillPack",tr("Skocznie")},{"comboBox_rulesPack",tr("Zasady")}}),"form")});
            packs=QVariant::fromValue(packNode);
        }
        if(season && configuration->getSeasonCompetition()) {
            auto *event=configuration->getSeasonCompetition();auto *hill=event->getHill();
            plan.append(group("season-event",hill?hill->getName()+" HS"+QString::number(hill->getHSPoint()):tr("Brak skoczni"),{},"label"));
            plan.append(group("season-rules",event->getShortSerieTypeText()+" · "+event->getRules().getName(),{},"label"));
        }
        if(!season){if(auto *hillChoice=m_content->findChild<QComboBox *>("comboBox_existingHill"))hillChoice->setProperty("quickSearchableChoice",true);const auto hill=field("comboBox_existingHill",tr("Skocznia"));if(hill.isValid())plan.append(hill);}
        const auto rulesChoice=field("comboBox_existingCompetitionRules",tr("Zasady konkursu"));if(!season && rulesChoice.isValid())plan.append(rulesChoice);
        auto *box=m_content->findChild<QToolBox *>("toolBox");
        if(box && !season) for(int i=0;i<box->count();++i) {
            auto *page=box->widget(i);
            if(page->findChild<CompetitionRulesEditorWidget *>()) {
                for(auto *combo:page->findChildren<QComboBox *>()) if(combo->objectName().isEmpty()) {
                    m_captions.insert(combo,tr("Zasady konkursu"));plan.append(QVariant::fromValue(node(combo,true)));break;
                }
            }
        }
        if(auto *options=m_content->findChild<QWidget *>("panel_competitionOptions");options && !season) {
            for(auto *check:options->findChildren<QCheckBox *>())if(auto *entry=node(check))plan.append(QVariant::fromValue(entry));
        }
        const auto parameters=fields({{"checkBox_dailyForm",""},{"spinBox_startGate",tr("Belka startowa")},{"pushButton_autoGate",""},
            {"spinBox_dsqProbability",tr("Częstość dyskwalifikacji")}});
        plan.append(group("competition-parameters",QString(),parameters,"form"));
        QVariantList top{group("plan",tr("Plan symulacji"),plan)};
        QVariant teamCard;
        QuickNode *preparationRoster=nullptr;
        if(auto *list=m_content->findChild<QWidget *>("scrollArea_startList")) {
            for(auto *combo:list->findChildren<QComboBox *>())combo->setProperty("quickMenuOnly",true);
            for(auto *label:list->findChildren<QLabel *>())if(label->objectName()=="label_3" || label->objectName().contains("classification",Qt::CaseInsensitive))label->hide();
            if(auto *load=list->findChild<QPushButton *>("pushButton_loadJumpers"))load->hide();
            QVariantList actions;
            for(const auto &name:{"pushButton_defaultStartListOrder","pushButton_sortStartListRandomly","pushButton_sortStartListByCountries","pushButton_orderByJumpersList","pushButton_jumpersLists","pushButton_byOtherComp","pushButton_loadJumpers"}) {
                if(auto *button=list->findChild<QPushButton *>(name)) {
                    button->setProperty("quickMenuOnly",true);
                    if(!button->isHidden())actions.append(QVariantMap{{"id",idFor(button)},{"text",button->text().remove('&')},{"enabled",button->isEnabled()},{"button",true}});
                }
            }
            QVariantList content;
            QVariantList toolbar;
            if(auto *complete=m_content->findChild<QPushButton *>("autoCompleteTeams");complete && !complete->isHidden()) {
                complete->setProperty("quickMenuOnly",true);
                toolbar.append(QVariant::fromValue(node(complete,true)));
            }
            for(auto *action:list->findChildren<QAction *>()) {
                auto *owner=qobject_cast<QWidget *>(action->parent());
                if(!owner || !owner->isVisibleTo(m_content) || action->shortcut().isEmpty())continue;
                owner->setProperty("quickMenuActions",true);
                auto *ownerNode=node(owner,true);
                if(!ownerNode)continue;
                for(const auto &value:ownerNode->values().value("shortcuts").toList()) {
                    const auto shortcut=value.toMap();
                    if(shortcut.value("id").toInt()!=idFor(action))continue;
                    actions.append(QVariantMap{{"id",idFor(action)},{"text",shortcut.value("text").toString()+"  ("+shortcut.value("sequence").toString()+")"},{"enabled",action->isEnabled()}});
                }
            }
            auto *tools=m_groups.value("start-list-actions");
            if(!tools){tools=new QuickNode(this);m_groups.insert("start-list-actions",tools);}
            preparationRoster=rosterNode(configuration);
            tools->update({{"kind","rosterTools"},{"backend",preparationRoster->values().value("backend")}});
            if(m_rosters.value(configuration)->teams())toolbar.append(QVariant::fromValue(tools));
            if(!toolbar.isEmpty())content.append(group("start-list-toolbar",QString(),toolbar,"row"));
            if(auto *note=m_content->findChild<QLabel *>("teamSquadPolicy");note && !note->isHidden())content.prepend(QVariant::fromValue(node(note,true)));
            if(!m_rosters.value(configuration)->active()){content.append(QVariant::fromValue(node(list,true)));teamCard=group("start-list",tr("Lista startowa"),content);top.append(teamCard);}
            else {
                auto *summary=m_groups.value("roster-summary");if(!summary){summary=new QuickNode(this);m_groups.insert("roster-summary",summary);}
                summary->update({{"kind","rosterSummary"},{"backend",preparationRoster->values().value("backend")}});
                top.append(QVariant::fromValue(summary));
            }
        }
        QVariantList detail;
        QStringList labels{tr("Przygotowanie")};
        if(preparationRoster && m_rosters.value(configuration)->teams() && teamCard.isValid()) {
            auto *page=m_groups.value("team-roster-workspace");if(!page){page=new QuickNode(this);m_groups.insert("team-roster-workspace",page);}
            page->update({{"kind","teamRoster"},{"backend",preparationRoster->values().value("backend")},{"card",teamCard},{"locked",configuration->teamSquadsLocked()}});
            detail.append(QVariant::fromValue(page));labels.append(tr("Składy"));
        }
        if(preparationRoster && m_rosters.value(configuration)->active()) {
            detail.append(QVariant::fromValue(preparationRoster));labels.append(tr("Lista startowa"));
            QVariantList advanced;
            if(auto *list=m_content->findChild<QWidget *>("scrollArea_startList")) {
                for(const auto &name:{"pushButton_loadJumpers","pushButton_byOtherComp","pushButton_defaultStartListOrder","pushButton_sortStartListByCountries","pushButton_orderByJumpersList"})if(auto *button=list->findChild<QPushButton *>(name);button&&!button->isHidden())advanced.append(QVariant::fromValue(node(button,true)));
                for(auto *combo:list->findChildren<QComboBox *>())if(!combo->isHidden())advanced.append(QVariant::fromValue(node(combo,true)));

            }
            auto *entry=identity(configuration);auto values=entry->values();QVariantList external;
            for(const auto &value:advanced)if(auto *entry=value.value<QuickNode *>();entry&&entry->values().value("kind")=="button") {const auto fields=entry->values();const auto text=fields.value("name")=="pushButton_sortStartListByCountries"?tr("Grupuj kraje · obecna kolejność"):fields.value("text").toString();external.append(QVariantMap{{"id",fields.value("id")},{"text",text},{"enabled",fields.value("enabled")},{"button",true}});}
            values["externalActions"]=external;entry->update(values);
            QVariantList selectors;
            KOGroupsListView *koList=nullptr;
            if(auto *list=m_content->findChild<QWidget *>("scrollArea_startList"))for(auto *groups:list->findChildren<KOGroupsListView *>())if(!groups->isHidden()){koList=groups;break;}
            if(koList){
                auto updated=identity(configuration)->values();updated["orderChoices"]=QVariantList();identity(configuration)->update(updated);
                auto *ko=koGroupsNode(koList);
                detail.append(QVariant::fromValue(ko));labels.append(tr("Grupy KO"));
            }else{
                for(const auto &value:advanced)if(auto *entry=value.value<QuickNode *>();entry&&entry->values().value("kind")=="choice")selectors.append(value);
                auto updated=identity(configuration)->values();updated["orderChoices"]=selectors;identity(configuration)->update(updated);
            }
        }
        if(configuration->usesCanonicalCatalog()) {
            auto *draft=identity(m_window->property("hillDraft").value<QObject *>());
            draft->update({{"kind","simulationDraft"},{"hill",true},{"backend",m_window->property("hillDraft")}});
            detail.append(QVariant::fromValue(draft));labels.append(tr("Skocznia"));
        } else if(auto *hill=configuration->getHillEditor();hill && !season) { hill->setProperty("quickExposePage",true);detail.append(QVariant::fromValue(node(hill,true)));labels.append(tr("Skocznia")); }
        if(auto *rules=configuration->getCompetitionRulesEditor();rules && !season) { rules->setProperty("quickExposePage",true);detail.append(QVariant::fromValue(node(rules,true)));labels.append(tr("Zasady konkursu")); }
        if(configuration->getWeatherSetup()) {
            auto *weather=identity(m_window->property("weatherSetup").value<QObject *>());
            weather->update({{"kind","weatherSetup"},{"backend",m_window->property("weatherSetup")}});
            detail.append(QVariant::fromValue(weather));labels.append(tr("Warunki"));
        } else if(box)for(int i=0;i<box->count();++i) {
            auto *page=box->widget(i);
            if(page->inherits("WindsGeneratorSettingsEditorWidget") || page->inherits("InrunSnowGeneratorSettingsEditorWidget")) {
                page->setProperty("quickExposePage",true);detail.append(QVariant::fromValue(node(page,true)));labels.append(page->inherits("WindsGeneratorSettingsEditorWidget")?tr("Wiatr"):tr("Śnieg"));
            }
        }
        QVariantList overview{group("overview-sections",QString(),top,"sections")};
        // First how it is played and in what weather; the plan and the start list are usually ready.
        {
            auto *start=m_groups.value("competition-start");if(!start){start=new QuickNode(this);m_groups.insert("competition-start",start);}
            const QSettings settings;auto *event=season?configuration->getSeasonCompetition():nullptr;const QDate date=event?event->getScheduledDate():QDate();
            const auto stored=settings.value("quickUi/jump3d/environment").toStringList();
            int look=stored.size()==4?stored[1].toInt():int(Jump3D::Environment().weather);
            if(settings.value("quickUi/jump3d/environmentByDate",true).toBool() && date.isValid()){
                const auto site=raceHillShape(event->getHill());
                look=Jump3D::Environment::at(date,site?&*site:nullptr).weather;
            }
            if(const auto chosen=m_window->property("look3D");chosen.isValid())look=chosen.toInt();
            int place=-1;for(const auto &name:{tr("Warunki"),tr("Wiatr")})if(place<0)place=labels.indexOf(name);
            start->update({{"kind","competitionStart"},{"in3D",preparedIn3D(configuration)},{"weather",configuration->getWeatherSetup()?m_window->property("weatherSetup"):QVariant()},{"weatherTab",place},
                {"clockMinute",settings.value("quickUi/jump3d/clockMinute",-1).toInt()},{"sceneries",Jump3D::Scenery::ofTheDay()},{"scenery",Jump3D::Scenery::byId(settings.value("quickUi/jump3d/scenery","night").toString()).id},{"look",look},
                {"saved",configuration->savedCompetition()},{"savedRounds",configuration->savedRounds()},
                {"resume",QVariant::fromValue(node(m_window->findChild<QPushButton *>("resumeSavedCompetition"),true))},{"forget",QVariant::fromValue(node(m_window->findChild<QPushButton *>("deleteSavedCompetition"),true))}});
            overview.prepend(QVariant::fromValue(start));
        }
        if(packs.isValid())overview.append(packs);
        detail.prepend(group("overview",QString(),overview,"column"));
        auto *tabs=sectionTabs("competition-pages",labels,detail);
        m_root->update(tabs->values(),tabs->children());return;
    }
    if(m_window->objectName()=="continuousWeatherEditor") {
        m_root->update({{"kind","weatherSetup"},{"backend",m_window->property("weatherSetup")}});return;
    }
    if(profile()=="SingleJumpsConfigWindow") {
        QVariantList pages;
        pages.append(group("parameters",QString(),{
            group("catalog-status",QString(),fields({{"label_catalogStatus",""},{"pushButton_catalogDetails",""}})),
            group("jump-sources",QString(),{
                group("jump-athlete",tr("Zawodnik"),fields({{"comboBox_athletePack",tr("Paczka zawodników")},{"comboBox_existingJumper",tr("Zawodnik")}}),"panel"),
                group("jump-hill",tr("Skocznia"),fields({{"comboBox_hillPack",tr("Paczka skoczni")},{"comboBox_existingHill",tr("Skocznia")}}),"panel")},"sections"),
            group("jump-plan",tr("Symulacja"),{group("jump-run-fields",QString(),fields({
                {"comboBox_simulationEvent",tr("Rodzaj skoku")},{"spinBox_jumpsCount",tr("Liczba skoków")},
                {"spinBox_gate",tr("Belka startowa")},{"pushButton_autoGate",""}}),"form")},"panel")},"column"));
        QStringList labels{tr("Konfiguracja")};
        for(const auto &entry:QList<QPair<QString,QString>>{{"athleteDraft",tr("Zawodnik")},{"hillDraft",tr("Skocznia")}}) {
            auto *draft=identity(m_window->property(entry.first.toLatin1().constData()).value<QObject *>());
            draft->update({{"kind","simulationDraft"},{"hill",entry.first=="hillDraft"},{"backend",m_window->property(entry.first.toLatin1().constData())}});
            pages.append(QVariant::fromValue(draft));labels.append(entry.second);
        }
        auto *weather=identity(m_window->property("weatherSetup").value<QObject *>());
        weather->update({{"kind","weatherSetup"},{"backend",m_window->property("weatherSetup")}});
        pages.append(QVariant::fromValue(weather));labels.append(tr("Warunki"));
        pages.append(group("jump-options",tr("Opcje"),{group("jump-option-fields",QString(),fields({
            {"spinBox_dsqProbability",tr("Częstość dyskwalifikacji")},
            {"checkBox_hasJudges",""},{"checkBox_hasWindCompensation",""},
            {"comboBox_windMeasurementType",tr("Pomiar wiatru")},
            {"comboBox_windAverageCalculatingType",tr("Obliczanie średniego wiatru")},
            {"comboBox_windCompensationDistanceEffect",tr("Wpływ odległości na rekompensatę")}}),"form")}));
        labels.append(tr("Opcje"));
        auto *tabs=sectionTabs("single-jump-pages",labels,pages);
        m_root->update(tabs->values(),tabs->children());return;
    }
    m_root->update(base?base->values():QVariantMap{{"kind","column"}},base?base->children():QVariantList());
}

namespace {
const QList<QPair<QString,QString>> windInputs{{"strength","doubleSpinBox_baseWindStrength"},{"direction","doubleSpinBox_baseWindDirection"},{"strengthVariation","doubleSpinBox_windStrengthChange"},{"directionVariation","doubleSpinBox_windDirectionChange"}};
QVector<WindGenerationSettings> windSnapshot(QToolBox *box) {
    QVector<WindGenerationSettings> result;
    for(int row=0;row<box->count();++row)if(auto *input=qobject_cast<WindsGeneratorSettingsWidgetInputItem *>(box->widget(row)))result.append(input->getWindGenerationSettingsFromInputs());
    return result;
}
void writeWind(QWidget *page,const QVariantMap &values) {
    for(const auto &field:windInputs)if(values.contains(field.first))if(auto *input=page->findChild<QDoubleSpinBox *>(field.second)) {
        input->setValue(values.value(field.first).toDouble());QMetaObject::invokeMethod(input,"editingFinished");
    }
}
}
namespace {
QStringList startingCountries(AbstractCompetitionManager *manager) // of everybody who started in the competition
{
    QStringList codes;
    if(auto *teams=dynamic_cast<TeamCompetitionManager *>(manager)) {
        if(!teams->getRoundsTeamsReference().isEmpty())for(auto *team:teams->getRoundsTeamsReference().first())if(team)codes.append(team->getCountryCode());
    } else if(auto *single=dynamic_cast<IndividualCompetitionManager *>(manager)) {
        if(!single->getRoundsJumpersReference().isEmpty())for(auto *jumper:single->getRoundsJumpersReference().first())if(jumper)codes.append(jumper->getCountryCode());
    }
    return codes;
}
}
namespace {
std::optional<Jump3D::HillCertificate> raceHillShape(const Hill *hill)
{
    if(!hill)return std::nullopt;
    const auto &library=Jump3DView::certificates();
    if(const auto profile=hill->getSimulationProfile())return library.geometry(*profile);
    if(const auto *certificate=library.find(hill->getName(),hill->getKPoint(),hill->getHSPoint()))return *certificate;
    return std::nullopt;
}
}

QVariantMap QuickBridge::hillShape(const QVariantMap &values) const
{
    HillProfile profile;
    QString error;
    if(!HillProfile::fromJson(QJsonObject::fromVariantMap(values),profile,error))return {{"error",error}};
    const auto &library=Jump3DView::certificates();
    const auto *reference=library.find(profile.name,profile.k,profile.hs);
    const auto certificate=library.geometry(profile);
    if(!certificate)return {{"error",tr("Podgląd 3D jest dostępny dla skoczni od K10 do K350 i do HS400.")}};
    auto baseline=certificate;
    if(reference)baseline=*reference;
    else if(!profile.geometry.isEmpty()){
        auto neutral=profile;neutral.geometry={};
        baseline=library.geometry(neutral);
    }
    const Jump3D::HillGeometry geometry(*certificate);
    const auto point=[](double x,double y){return QVariantMap{{"x",x},{"y",y}};};
    QVariantList inrun,landing;
    for(int i=0;i<=80;++i){
        const auto at=geometry.inrun(certificate->e1*(1-i/80.));
        inrun.append(point(at.x(),at.y()));
    }
    for(int i=0;i<=160;++i){
        const double x=geometry.xEnd()*i/160.;
        landing.append(point(x,geometry.landingY(x)));
    }
    const double kX=geometry.xAt(certificate->k),hsX=geometry.xAt(certificate->hs);
    const auto certified=[](const Jump3D::HillCertificate *value){
        return value && (!value->number.isEmpty() || !value->document.isEmpty());
    };
    return {{"inrun",inrun},{"landing",landing},{"k",point(kX,geometry.landingY(kX))},
        {"hs",point(hsX,geometry.landingY(hsX))},{"end",geometry.xU()},
        {"certificate",certificate->toJson().toVariantMap()},
        {"baseline",baseline?baseline->toJson().toVariantMap():QVariantMap{}},
        {"reference",reference!=nullptr},{"certifiedReference",certified(reference)},
        {"certified",profile.geometry.isEmpty() && certified(reference)},
        {"angleAtK",geometry.landingAngle(kX)*57.29577951308232}};
}

QVariantMap QuickBridge::importHillShape() const
{
    const auto path=QFileDialog::getOpenFileName(m_window,tr("Wczytaj profil skoczni 3D"),{},tr("Profile JSON (*.json)"));
    if(path.isEmpty())return {};
    QFile file(path);
    if(!file.open(QIODevice::ReadOnly) || file.size()>128*1024)return {{"error",tr("Nie można wczytać pliku profilu.")}};
    const auto document=QJsonDocument::fromJson(file.readAll());
    Jump3D::HillCertificate certificate;
    QString error;
    if(!Jump3D::HillCertificate::fromJson(document.object(),certificate,error))
        return {{"error",tr("Nieprawidłowy plik profilu. %1").arg(error)}};
    return {{"certificate",certificate.toJson().toVariantMap()}};
}

bool QuickBridge::exportHillShape(const QVariantMap &values) const
{
    const auto path=QFileDialog::getSaveFileName(m_window,tr("Zapisz profil skoczni 3D"),"profil-skoczni.json",tr("Profile JSON (*.json)"));
    if(path.isEmpty())return true;
    const QByteArray bytes=QJsonDocument(QJsonObject::fromVariantMap(values)).toJson();
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes)==bytes.size() && file.commit();
}

// The last jump of the competition as an animation, exactly as it was simulated.
// Use the athlete's slot rather than the bib or playback count so reruns see the same surface.
static int snowAge(CompetitionManagerWindow &window,const Jumper *jumper)
{
    const auto &order=window.getManager()->getStartListStatusesReference();
    const int count=int(order.size());
    int slot=0;
    for(const auto &entry:order){
        if(entry.getJumper()==jumper)break;
        ++slot;
    }
    if(slot==count)return 0;
    if(count<=24)return slot;
    const int interval=count<=35?count-10:count<=60?count-20:40;
    return slot%interval;
}

static bool playJump3D(CompetitionManagerWindow &window,Jump3DView &view)
{
    const auto &last=window.lastReplay();auto *info=window.getManager()?window.getManager()->getCompetitionInfo():nullptr;auto *hill=info?info->getHill():nullptr;
    const auto c=raceHillShape(hill);if(!last.jump || !hill || !c)return false;
    view.setAudience(startingCountries(window.getManager()),hill->getCountryCode());
    if(last.jump->getJumper())view.setFavourite(last.jump->getJumper()->getCountryCode());
    auto script=Jump3DScript::from(*last.jump,hill->getKPoint(),hill->getHSPoint(),last.field,window.jump3DModel());
    script.jumpsSinceGrooming=snowAge(window,last.jump->getJumper());
    script.outfit["leaderBib"]=QuickBroadcast::leaderBib(window,last.jump->getJumper());
    const auto series=info->getSerieType();script.practice=series==CompetitionInfo::Training || series==CompetitionInfo::TrialRound;
    if(std::abs(c->k-script.k)>.04*c->k)script.k=c->k; // the shape of the hill decides what it looks like, also when its point K was entered differently
    view.play(script,*c,QString::number(last.number),last.toBeat,last.toAdvance,last.wind,last.forecast,completedPairPartner(window,last.jump->getJumper(),*hill,*c));
    return true;
}

void QuickBridge::openJump3D(QObject *object)
{
    auto *view=qobject_cast<Jump3DView *>(object);auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);
    if(!view || !window || !window->getManager())return;
    disconnect(window,&CompetitionManagerWindow::jump3DStarted,view,nullptr);disconnect(window,&CompetitionManagerWindow::jump3DNotice,this,nullptr);disconnect(view,nullptr,window,nullptr);
    m_jump3DView=view;
    auto *eventInfo=window->getManager()->getCompetitionInfo();
    const auto site=raceHillShape(eventInfo->getHill());
    view->setDate(eventInfo->getScheduledDate(),site?&*site:nullptr);
    const int event=window->getManager()->getCompetitionInfo()->getSerieType(); // trainings are watched by few
    view->setImportance(event==CompetitionInfo::Competition?1:event==CompetitionInfo::Qualifications?.72:event==CompetitionInfo::TrialRound?.62:.36);
    connect(window,&CompetitionManagerWindow::jump3DNotice,this,&QuickBridge::raceNotice);
    const auto certificate=[window]{return raceHillShape(window->getManager()->getCompetitionInfo()->getHill());};
    connect(window,&CompetitionManagerWindow::jump3DStarted,view,[window,view,certificate](const JumpData &jump,double,double,int number){
        // DSQ and DNS have a result but no replay. Leave the beam and show the result card.
        if(jump.getDSQ() || jump.getDNS()) {
            if(const auto hill=certificate()) {
                Jump3D::JumpScript noJump{};
                noJump.distance=0;
                view->play(noJump,*hill,QString::number(number),0,0);
                return;
            }
        } else if(playJump3D(*window,*view))return;
        window->setJump3DOpen(false);
    });
    connect(window,&CompetitionManagerWindow::judgeChanged,this,&QuickBridge::deferRefresh,Qt::UniqueConnection);
    connect(view,&Jump3DView::cueReached,window,[window](int cue,bool replay){if(!replay)window->setJump3DCue(cue);});
    connect(view,&QObject::destroyed,window,[window]{window->setJump3DOpen(false);});
    if(auto *hill=window->getManager()->getCompetitionInfo()->getHill())view->setAudience(startingCountries(window->getManager()),hill->getCountryCode());
    if(const auto c=certificate())view->showHill(*c);
    window->setJump3DOpen(true);refresh();
}
bool QuickBridge::awaitJump3D()
{
    auto *view=qobject_cast<Jump3DView *>(m_jump3DView.data());auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);
    if(!view || !window || !window->getManager() || view->playing())return false;
    const auto next=window->jump3DNext();auto *hill=window->getManager()->getCompetitionInfo()->getHill();
    const auto certificate=raceHillShape(hill);
    if(!next.athlete || !certificate)return false;
    const bool arrives=!view->waiting();
    Jump3D::JumpScript script;script.k=std::abs(certificate->k-hill->getKPoint())>.04*certificate->k?certificate->k:hill->getKPoint();script.hs=hill->getHSPoint();script.distance=script.k;script.gate=next.gate;script.seed=qHash(next.athlete->getIDStr())+1;
    Jump3DScript::applyAppearance(script,next.athlete);
    script.jumpsSinceGrooming=snowAge(*window,next.athlete);
    script.outfit["leaderBib"]=QuickBroadcast::leaderBib(*window,next.athlete);
    const auto field=window->raceWeather();const double seconds=window->raceSeconds();
    if(field)script.wind=[field,seconds](double distance,double){const auto w=field->wind(std::max(0.,distance),seconds);return Jump3D::WindSample{w.head,w.cross};};
    const auto forecast=window->getManager()->property("predictedMeasuredWind");
    view->setFavourite(next.athlete->getCountryCode());
    view->await(script,*certificate,QString::number(next.number),next.toBeat,next.toAdvance,window->property("simulationWindPreview").toList(),forecast.toDouble(),
                completedPairPartner(*window,next.athlete,*hill,*certificate));
    // For a fan and a judge the whole pause passes with the athlete on the beam, not partly during the last result.
    if(arrives && view->role()!=Jump3DView::Viewer)window->scheduleAutomaticJump();
    return true;
}
QVariantList QuickBridge::broadcast(const QString &part) const
{
    auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);
    return window?QuickBroadcast::cards(*window,part,m_appearance->programme()):QVariantList();
}
QVariantList QuickBridge::broadcastSample(const QString &part) const {return QuickBroadcast::sample(part,m_appearance->programme());}
bool QuickBridge::celebrateJump3D()
{
    auto *view=qobject_cast<Jump3DView *>(m_jump3DView.data());auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);
    auto *manager=window?window->getManager():nullptr;
    if(!view || !manager || view->playing() || !manager->checkCompetitionEnd() || manager->getCompetitionInfo()->getSerieType()!=CompetitionInfo::Competition)return false;
    const auto order=QuickRaceStandings::ranking(*manager);QVector<Jump3DView::Winner> winners;
    for(int i=0;i<order.size();++i) {
        const auto &result=*order[i];const int place=result.getPosition()>0?result.getPosition():i+1;
        if(place>3 || result.isTeamDisqualified())break;
        Jump3DView::Winner winner;winner.place=place;
        const auto addAthlete=[&](const Jumper *jumper) {
            const QString bib=QString::number(window->startNumber(jumper));
            winner.numbers.append(bib);
            Jump3D::JumpScript script;Jump3DScript::applyAppearance(script,jumper);
            script.outfit["leaderBib"]=QuickBroadcast::leaderBib(*window,jumper);
            winner.outfits.insert(bib,script.outfit);
        };
        if(result.getType()==CompetitionSingleResult::TeamResult) {
            if(!result.getTeam())continue;
            winner.country=result.getTeam()->getCountryCode();QVector<const Jumper *> members;
            for(const auto &jump:result.getJumps())if(const auto *jumper=jump.getJumper();jumper && !members.contains(jumper))members.append(jumper);
            for(const auto *jumper:std::as_const(members))addAthlete(jumper);
        } else if(const auto *jumper=result.getJumper()) {
            winner.country=jumper->getCountryCode();addAthlete(jumper);
        }
        if(!winner.numbers.isEmpty())winners.append(winner);
    }
    if(winners.isEmpty())return false;
    view->celebrate(winners);return true;
}
void QuickBridge::publishJump3D(const QVariant &picture)
{
    if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window))window->publishLatestJump(picture.value<QImage>());
}
bool QuickBridge::replayJump3D(QObject *object)
{
    auto *view=qobject_cast<Jump3DView *>(object);auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);
    if(view && !window && m_content && m_jumpSummary.value("archiveReplay").toBool()){
        auto *history=m_content->findChild<ResultsHistoryWidget *>();
        auto *event=history?history->eventInfo():nullptr;
        auto *hill=event?event->getHill():nullptr;
        const auto site=hill?raceHillShape(hill):std::nullopt;
        auto *preview=history?history->previewWidget():nullptr;
        auto *result=preview && preview->isVisibleTo(m_content)?preview->getJumperResult():nullptr;
        const int round=preview?preview->selectedRound():-1;
        if(!site || !result || round<0 || round>=result->getJumpsReference().size())return false;
        const auto &jump=result->getJumpsReference().at(round);
        if(!jump.getJumper() || jump.getDNS() || jump.getDSQ() || !(jump.getDistance()>0))return false;
        // Reconstruct from the stored result and sector measurements, without running the simulator.
        const auto model=Playground::engineParameters(event->simulationBalance.value_or(QJsonObject{}));
        auto script=Jump3DScript::from(jump,hill->getKPoint(),hill->getHSPoint(),nullptr,model);
        script.practice=event->getSerieType()==CompetitionInfo::Training || event->getSerieType()==CompetitionInfo::TrialRound;
        if(std::abs(site->k-script.k)>.04*site->k)script.k=site->k;
        view->setDate(event->getScheduledDate(),&*site);
        view->setImportance(script.practice?.4:1.);
        const int number=jump.getSimulationV2Data()["replay"].toObject()["number"].toInt();
        view->play(script,*site,number>0?QString::number(number):QString(),0,0);
        return true;
    }
    if(!view || !window || !window->getManager() || window->getLiveStage()>0)return false;
    auto *eventInfo=window->getManager()->getCompetitionInfo();
    const auto site=raceHillShape(eventInfo->getHill());
    view->setDate(eventInfo->getScheduledDate(),site?&*site:nullptr);view->setImportance(1);
    return playJump3D(*window,*view);
}
void QuickBridge::setJudgeSeat(int seat) {if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window)){window->setJudgeSeat(seat);deferRefresh();}}
bool QuickBridge::giveStyleMark(double mark) {auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);return window && window->giveStyleMark(mark);}
void QuickBridge::closeJump3D() {if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window))window->setJump3DOpen(false);}
void QuickBridge::jumpIn3D() {QTimer::singleShot(0,this,[this]{if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);window)window->jumpIn3D();});}
#include "QuickResults.h"
#include <QInputDialog>
void QuickBridge::saveQuickResults()
{
    auto *w=qobject_cast<CompetitionManagerWindow *>(m_window);
    if(!w || !w->getSingleCompetition())return;
    auto *m=w->getManager();
    if(!m || !m->checkCompetitionEnd() || !m->getResults())return;
    auto *hill=m->getCompetitionInfo()->getHill();
    if(!hill)return;
    auto *teams=dynamic_cast<TeamCompetitionManager *>(m);
    QJsonArray order;
    QJsonObject results;
    if(teams && !teams->getRoundsTeamsReference().isEmpty()){
        for(auto *t:teams->getRoundsTeamsReference().first())if(t)order.append(t->getCountryCode());
    }else if(auto *single=dynamic_cast<IndividualCompetitionManager *>(m);single && !single->getRoundsJumpersReference().isEmpty()){
        for(auto *j:single->getRoundsJumpersReference().first())if(j)order.append(QuickResults::key(j));
    }
    for(const auto &r:qAsConst(m->getResults()->getResultsReference())){
        const auto id=teams?(r.getTeam()?r.getTeam()->getCountryCode():QString()):QuickResults::key(r.getJumper());
        if(!id.isEmpty())results[id]=QJsonObject{{"position",r.getPosition()},{"points",r.getPointsSum()}};
    }
    const auto title=QDate::currentDate().toString("dd.MM.yyyy")+" · "+hill->getName()+" HS"+QString::number(hill->getHSPoint())+" · "+
        (teams?tr("Drużynowy"):tr("Indywidualny"))+(m->getCompetitionInfo()->getSerieType()==CompetitionInfo::Qualifications?" Q":"");
    bool ok=false;
    const auto name=QInputDialog::getText(w,tr("Zapisz wyniki"),tr("Nazwa konkursu na liście źródeł"),QLineEdit::Normal,title,&ok).trimmed();
    if(ok && !QuickResults::save(teams,name.isEmpty()?title:name,order,results))
        QMessageBox::warning(w,tr("Zapisz wyniki"),tr("Nie udało się zapisać wyników konkursu."));
}

void QuickBridge::putCompetitionAside(int sky)
{
    QPointer<CompetitionManagerWindow> window=qobject_cast<CompetitionManagerWindow *>(m_window);
    if(!window || !window->canPutAside())return;
    if(sky>=0)window->setProperty("sky3D",sky);
    QTimer::singleShot(0,window,[window]{window->putAside();});
}
void QuickBridge::simulateIn3D(const QString &part,int count)
{
    QTimer::singleShot(60,this,[this,part,count]{ // the word about it is seen first
        if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);window)window->simulateIn3D(part,count);
        refresh();emit simulatedIn3D();
    });
}
void QuickBridge::skipCurrentJump() {QTimer::singleShot(0,this,[this]{if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window))window->skipCurrentJump();});}

void QuickBridge::editNextKoGroups() {QTimer::singleShot(0,this,[this]{if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window))window->editNextKoGroups();});}

void QuickBridge::selectPreviewRound(int round)
{
    auto *window=qobject_cast<CompetitionManagerWindow *>(m_window);
    if(window && window->getLiveStage()>0)return;
    if(auto *history=m_content->findChild<ResultsHistoryWidget *>();history && history->active()){history->previewWidget()->selectRound(round);deferRefresh();return;}
    if(auto *preview=m_content->findChild<JumperCompetitionResultsWidget *>();preview && preview->isVisibleTo(m_content)){preview->selectRound(round);deferRefresh();}
}

void QuickBridge::assignKoMember(int editorId,const QString &groupId,int slot,const QString &athleteId)
{
    auto *editor=qobject_cast<KOGroupsListView *>(m_objects.value(editorId));
    if(!editor || !editor->isEnabled() || !editor->getKOGroups())return;
    auto &groups=*editor->getKOGroups();KOGroup *target=nullptr,*source=nullptr;int sourceSlot=-1;
    for(auto &group:groups){if(group.getIDStr()==groupId)target=&group;for(int i=0;i<group.getJumpersReference().size();++i)if(auto *jumper=group.getJumpersReference()[i];jumper && QuickRoster::key(jumper)==athleteId){source=&group;sourceSlot=i;}}
    if(!target || !source || slot<0 || slot>=target->getJumpersReference().size())return;
    qSwap(target->getJumpersReference()[slot],source->getJumpersReference()[sourceSlot]);
    for(auto *card:editor->findChildren<KOGroupInfoWidget *>())card->updateWidget();
    deferRefresh();
}

void QuickBridge::setWind(int editorId,int sector,const QVariantMap &values,bool all) {
    auto *editor=qobject_cast<WindsGeneratorSettingsEditorWidget *>(m_objects.value(editorId));
    auto *box=editor?editor->findChild<QToolBox *>("toolBox"):nullptr;
    if(!box || sector<0 || sector>=box->count())return;
    m_windUndo[editor]=windSnapshot(box);
    for(int row=0;row<box->count();++row)if(all || row==sector)writeWind(box->widget(row),values);
    deferRefresh();
}
void QuickBridge::randomizeWind(int editorId,double direction,double variability) {
    auto *editor=qobject_cast<WindsGeneratorSettingsEditorWidget *>(m_objects.value(editorId));
    auto *box=editor?editor->findChild<QToolBox *>("toolBox"):nullptr;
    if(!box || box->count()==0 || !std::isfinite(direction) || !std::isfinite(variability))return;
    m_windUndo[editor]=windSnapshot(box);
    QVector<WindGenerationSettings> settings=m_windUndo.value(editor);
    WindGenerationSettings::randomizeSettings(&settings,variability<0?-1:qBound(0.,variability,10.),direction<0?-1:qBound(0.,direction,360.));
    for(int row=0;row<box->count();++row)writeWind(box->widget(row),{{"strength",settings[row].getBaseWindStrength()},{"direction",settings[row].getBaseDirection()},{"strengthVariation",settings[row].getWindStrengthInstability()},{"directionVariation",settings[row].getWindDirectionInstability()}});
    deferRefresh();
}
void QuickBridge::undoWind(int editorId) {
    auto *editor=qobject_cast<WindsGeneratorSettingsEditorWidget *>(m_objects.value(editorId));
    auto *box=editor?editor->findChild<QToolBox *>("toolBox"):nullptr;
    if(!box || !m_windUndo.contains(editor))return;
    const auto previous=m_windUndo.take(editor);
    for(int row=0;row<qMin(box->count(),previous.size());++row)if(auto *input=qobject_cast<WindsGeneratorSettingsWidgetInputItem *>(box->widget(row)))input->applyInputSettings(previous[row]);
    deferRefresh();
}

void QuickBridge::copyWindSector(int editorId,int sector) {
    auto *editor=qobject_cast<WindsGeneratorSettingsEditorWidget *>(m_objects.value(editorId));
    auto *box=editor?editor->findChild<QToolBox *>("toolBox"):nullptr;
    if(!box || sector<0 || sector>=box->count())return;
    const auto settings=windSnapshot(box);if(settings.size()!=box->count())return;
    m_windUndo[editor]=settings;
    for(int row=0;row<box->count();++row)if(auto *input=qobject_cast<WindsGeneratorSettingsWidgetInputItem *>(box->widget(row)))input->applyInputSettings(settings[sector]);
    deferRefresh();
}

void QuickBridge::selectWindSector(int editorId,int sector) {
    auto *editor=qobject_cast<WindsGeneratorSettingsEditorWidget *>(m_objects.value(editorId));
    auto *box=editor?editor->findChild<QToolBox *>("toolBox"):nullptr;
    if(box && sector>=0 && sector<box->count()) { editor->setProperty("quickWindSector",sector);deferRefresh(); }
}

void QuickAppearance::setWindSectors(bool value){if(value==m_windSectors)return;m_windSectors=value;QSettings().setValue("quickUi/windSectors",value);emit changed();}
void QuickAppearance::setWindDiagnostics(bool value){if(value==m_windDiagnostics)return;m_windDiagnostics=value;QSettings().setValue("quickUi/windDiagnostics",value);emit changed();}
void QuickAppearance::setFormDiagnostics(bool value)
{
    if(value==m_formDiagnostics)return;
    m_formDiagnostics=value;
    emit formDiagnosticsChanged();
}

void QuickBridge::suggestRaceGate(bool undo){if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window.data())){try{window->suggestCurrentGate(undo);}catch(const std::exception &error){QMessageBox::warning(m_window,tr("Belka"),tr("Nie udało się dobrać belki: %1").arg(QString::fromUtf8(error.what())));}refresh();}}

void QuickBridge::lowerCoachGate(){if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window.data())){window->lowerCoachGateOne();refresh();}}

void QuickBridge::setLivePreference(const QString &name,int value) {
    if(name=="waitSeconds")QSettings().setValue("quickUi/liveWaitSeconds",qBound(1,value,3600));
    else if(name=="flightSeconds")QSettings().setValue("quickUi/liveFlightSeconds",qBound(3,value,3600));
    else return;
    if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window))window->scheduleAutomaticJump();
    deferRefresh();
}
void QuickBridge::chooseVirtualStandings(const QString &classification) {m_content->setProperty("virtualStandings",classification);deferRefresh();}
void QuickBridge::setLiveDiscord(bool enabled) {
    if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window)){
        const auto url=GlobalAppSettings::get()->getDiscordWebhookUrl();
        window->setProperty("liveDiscordUrl",enabled && DiscordWebhook::isValidUrl(url)?url:QString());
        deferRefresh();
    }
}
void QuickBridge::setAutomaticPlayback(bool enabled) {
    if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window))window->setAutomaticPlayback(enabled);
    deferRefresh();
}

void QuickBridge::setLiveConfigurationOpen(bool open) {
    if(m_window)m_window->setProperty("liveConfigurationOpen",open);
    if(!open)if(auto *window=qobject_cast<CompetitionManagerWindow *>(m_window))window->scheduleAutomaticJump();
}
