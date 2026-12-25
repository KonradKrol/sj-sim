#pragma once

#include <QObject>
#include <QPointer>
#include <QVariantMap>
#include <QHash>
#include <QAbstractListModel>
#include <QPersistentModelIndex>
#include "../../simulator/wind-generation/WindGenerationSettings.h"
#include "../../broadcast/Plan.h"

class QWidget;
class QDialog;
class QLayout;
class QQuickWidget;
class QAbstractItemView;
class QStackedWidget;
class QuickCalendar;
class QuickRoster;
class KOGroupsListView;
class MainWindow;
class QuickBridge;

class QuickAppearance : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool windSectors READ windSectors WRITE setWindSectors NOTIFY changed)
    Q_PROPERTY(bool windDiagnostics READ windDiagnostics WRITE setWindDiagnostics NOTIFY changed)
    Q_PROPERTY(bool formDiagnostics READ formDiagnostics WRITE setFormDiagnostics NOTIFY formDiagnosticsChanged)
    Q_PROPERTY(bool dark READ dark WRITE setDark NOTIFY changed)
    Q_PROPERTY(int colorTheme READ colorTheme WRITE setColorTheme NOTIFY changed)
    Q_PROPERTY(bool compactUi READ compactUi WRITE setCompactUi NOTIFY changed)
    Q_PROPERTY(bool reducedMotion READ reducedMotion WRITE setReducedMotion NOTIFY changed)
    Q_PROPERTY(int teamResultsMode READ teamResultsMode WRITE setTeamResultsMode NOTIFY changed)
    Q_PROPERTY(bool virtualStandings READ virtualStandings WRITE setVirtualStandings NOTIFY changed)
    // The television programme of the 3D view: which parts are shown, how much they say, long lists by ten or at once.
    Q_PROPERTY(bool broadcastPreview READ broadcastPreview WRITE setBroadcastPreview NOTIFY changed)
    Q_PROPERTY(bool broadcastResults READ broadcastResults WRITE setBroadcastResults NOTIFY changed)
    Q_PROPERTY(int broadcastMode READ broadcastMode WRITE setBroadcastMode NOTIFY changed)
    Q_PROPERTY(bool playIn3D READ playIn3D WRITE setPlayIn3D NOTIFY changed) // how competitions are played, chosen before each
    Q_PROPERTY(bool broadcastJingle READ broadcastJingle WRITE setBroadcastJingle NOTIFY changed)
    Q_PROPERTY(bool broadcastWhole READ broadcastWhole WRITE setBroadcastWhole NOTIFY changed)
    // Everything else that can be chosen about it: style, tempo, curious, cards, events, shots, shotKinds, prices.
    Q_PROPERTY(QVariantMap broadcastPlan READ broadcastPlan NOTIFY changed)
    Q_PROPERTY(bool placeArrows READ placeArrows WRITE setPlaceArrows NOTIFY changed) // of the ordinary tables of results
    Q_PROPERTY(qreal uiScale READ uiScale WRITE setUiScale NOTIFY changed)
    Q_PROPERTY(qreal textScale READ textScale WRITE setTextScale NOTIFY changed)
public:
    static constexpr qreal DefaultUiScale = .70;
    explicit QuickAppearance(QObject *parent = nullptr);
    bool windSectors() const { return m_windSectors; }
    bool windDiagnostics() const { return m_windDiagnostics; }
    bool formDiagnostics() const { return m_formDiagnostics; }
    void setWindSectors(bool value);
    void setWindDiagnostics(bool value);
    void setFormDiagnostics(bool value);
    bool dark() const { return m_dark; }
    int colorTheme() const { return m_colorTheme; }
    void setColorTheme(int value);
    bool compactUi() const { return m_compactUi; }
    bool reducedMotion() const { return m_reducedMotion; }
    int teamResultsMode() const { return m_teamResultsMode; }
    bool virtualStandings() const { return m_virtualStandings; }
    void setVirtualStandings(bool shown);
    bool broadcastPreview() const { return m_broadcastPreview; }
    void setBroadcastPreview(bool shown);
    bool broadcastResults() const { return m_broadcastResults; }
    void setBroadcastResults(bool shown);
    int broadcastMode() const { return m_broadcastMode; }
    void setBroadcastMode(int mode);
    bool playIn3D() const { return m_playIn3D; }
    void setPlayIn3D(bool chosen);
    bool broadcastJingle() const { return m_broadcastJingle; }
    void setBroadcastJingle(bool played);
    bool broadcastWhole() const { return m_broadcastWhole; }
    void setBroadcastWhole(bool whole);
    QVariantMap broadcastPlan() const;
    Broadcast::Plan programme() const;                            // the same for the one who makes the cards
    Q_INVOKABLE void setBroadcastPlan(const QString &key,const QVariant &value); // tempo, curious, prices, shots
    Q_INVOKABLE void switchBroadcast(const QString &list,const QString &key,bool shown); // list: cards, events or shotKinds
    Q_INVOKABLE void resetBroadcast();                            // the usual cards and tempo of the chosen style
    bool placeArrows() const { return m_placeArrows; }
    void setPlaceArrows(bool shown);
    void setTeamResultsMode(int mode);
    qreal uiScale() const { return m_uiScale; }
    qreal textScale() const { return m_textScale; }
    void setDark(bool value);
    void setReducedMotion(bool value);
    void setCompactUi(bool value);
    void setUiScale(qreal value);
    void setTextScale(qreal value);
signals:
    void changed();
    void virtualStandingsChanged();
    void formDiagnosticsChanged();
private:
    bool m_windSectors=true,m_windDiagnostics=false;
    bool m_formDiagnostics=false;
    bool m_dark, m_reducedMotion, m_compactUi;
    qreal m_textScale,m_uiScale;
    int m_teamResultsMode=0;
    bool m_virtualStandings=false;
    bool m_broadcastPreview=true,m_broadcastResults=true,m_broadcastWhole=false,m_broadcastJingle=true,m_playIn3D=true,m_placeArrows=false;
    int m_broadcastMode=0;
    void broadcastChanged() {m_broadcastPlan.clear();emit changed();}
    mutable QVariantMap m_broadcastPlan;                          // read from the settings when it is needed
    int m_colorTheme=0;
};

// Each projected control keeps its identity when values or the layout change.
// The original widget still owns validation, signal handlers and persistence.
class QuickNode : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)
    Q_PROPERTY(QVariantList children READ children NOTIFY childrenChanged)
public:
    explicit QuickNode(QObject *parent = nullptr) : QObject(parent) {}
    QVariantMap values() const { return m_values; }
    QVariantList children() const { return m_children; }
    void update(const QVariantMap &values, const QVariantList &children = {});
signals:
    void valuesChanged();
    void childrenChanged();
private:
    QVariantMap m_values;
    QVariantList m_children;
};

class QuickTableModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(QStringList headers READ headers NOTIFY structureChanged)
    Q_PROPERTY(int gapColumn READ gapColumn NOTIFY structureChanged)
    Q_PROPERTY(int count READ count NOTIFY structureChanged)
    Q_PROPERTY(bool multiple READ multiple NOTIFY structureChanged)
    Q_PROPERTY(int selectedCount READ selectedCount NOTIFY cursorChanged)
    Q_PROPERTY(QString filter READ filter WRITE setFilter NOTIFY structureChanged)
    Q_PROPERTY(int currentRow READ currentRow NOTIFY cursorChanged)
    Q_PROPERTY(int currentColumn READ currentColumn NOTIFY cursorChanged)
    Q_PROPERTY(bool reorderable READ reorderable NOTIFY structureChanged)
    Q_PROPERTY(bool frozen READ frozen NOTIFY frozenChanged)
public:
    explicit QuickTableModel(QAbstractItemView *view, QObject *parent);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int,QByteArray> roleNames() const override;
    QStringList headers() const;
    int gapColumn() const;
    int count() const { return m_rows.size(); }
    bool multiple() const;
    int selectedCount() const;
    QString filter() const { return m_filter; }
    void setFilter(const QString &value);
    int currentRow() const;
    int currentColumn() const;
    void sync();
    void invalidateText();
    void setFrozen(bool frozen);
    bool frozen() const { return m_frozen; }
    Q_INVOKABLE void select(int row, int column, int modifiers, bool open = false);
    Q_INVOKABLE void edit(int row, int column, const QVariant &value);
    Q_INVOKABLE void toggle(int row);
    bool reorderable() const;
    Q_INVOKABLE bool reorder(int from,int to);
    Q_INVOKABLE void setTeamMode(int mode);
    Q_INVOKABLE void sort(int column, bool descending);
    Q_INVOKABLE void moveCurrent(int delta, int modifiers);
    Q_INVOKABLE void moveColumn(int delta);
    Q_INVOKABLE void toggleCurrent();
    Q_INVOKABLE void selectAll();
    Q_INVOKABLE void clearSelection();
    Q_INVOKABLE void openCurrent();
signals:
    void structureChanged();
    void cursorChanged();
    void frozenChanged();
private:
    void rebuild();
    QModelIndex cell(int row, int column) const;
    QPointer<QAbstractItemView> m_view;
    QPointer<QAbstractItemModel> m_source;
    QPointer<QObject> m_selection;
    QVector<QPersistentModelIndex> m_rows;
    QList<QMetaObject::Connection> m_connections;
    int m_teamMode=-1;
    int m_anchor = -1;
    bool m_frozen=false;
    bool m_integralScores=false;
    double m_leaderScore=0;
    bool m_hasLeaderScore=false;
    void updateScoreFormat();
    QVector<QHash<int,QVariant>> m_snapshot;
    QString m_filter;
};

class QuickBridge : public QObject {
    Q_OBJECT
    Q_PROPERTY(QuickNode *root READ root CONSTANT)
    Q_PROPERTY(QString title READ title NOTIFY changed)
    Q_PROPERTY(QString profile READ profile CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QVariantMap library READ library NOTIFY changed)
    Q_PROPERTY(QVariantList actions READ actions NOTIFY changed)
    Q_PROPERTY(QVariantMap context READ context NOTIFY changed)
    Q_PROPERTY(QVariantMap jumpSummary READ jumpSummary NOTIFY changed)
    Q_PROPERTY(bool editingText READ editingText NOTIFY focusChanged)
public:
    QuickBridge(QWidget *window, QWidget *content, QuickAppearance *appearance, bool home = false);
    ~QuickBridge() override;
    QuickNode *root() const { return m_root; }
    QString title() const;
    QString profile() const;
    QString version() const;
    QVariantMap library() const;
    QVariantList actions() const { return m_actions; }
    QVariantMap context() const { return m_context; }
    QVariantMap jumpSummary() const { return m_jumpSummary; }
    Q_INVOKABLE void edit(int id, const QVariant &value);
    Q_INVOKABLE void inputText(int id, const QString &value);
    Q_INVOKABLE void finishText(int id);
    Q_INVOKABLE void selectPreviewRound(int round);
    Q_INVOKABLE void editNextKoGroups();
    Q_INVOKABLE void suggestRaceGate(bool undo=false);
    Q_INVOKABLE void lowerCoachGate();
    Q_INVOKABLE void skipCurrentJump();
    // 3D preview of the race: connects a view, then plays the current athlete's real jump.
    Q_INVOKABLE void openJump3D(QObject *view);
    Q_INVOKABLE QVariantMap hillShape(const QVariantMap &profile) const;
    Q_INVOKABLE QVariantMap importHillShape() const;
    Q_INVOKABLE bool exportHillShape(const QVariantMap &certificate) const;
    Q_INVOKABLE void closeJump3D();
    // The last jump in a view that takes no part in the competition; false when there is none.
    Q_INVOKABLE bool replayJump3D(QObject *view);
    // The viewer as one of the five judges: 0..4, -1 leaves the tower. The result waits for the mark.
    Q_INVOKABLE void setJudgeSeat(int seat);
    Q_INVOKABLE bool giveStyleMark(double mark);
    Q_INVOKABLE void jumpIn3D();
    Q_INVOKABLE void simulateIn3D(const QString &part,int count); // ends with simulatedIn3D()
    Q_INVOKABLE void saveQuickResults();
    Q_INVOKABLE void putCompetitionAside(int sky=-1); // after a round; sky: the weather of the 3D view
    Q_INVOKABLE bool awaitJump3D(); // the next athlete takes a seat on the beam
    Q_INVOKABLE QVariantList broadcastSample(const QString &part) const; // the same cards of a made-up season, for the settings
    Q_INVOKABLE QVariantList broadcast(const QString &part) const; // cards for television: "before", "between" the rounds or "ending"
    Q_INVOKABLE bool celebrateJump3D(); // the best of the finished competition on the podium
    Q_INVOKABLE void publishJump3D(const QVariant &picture); // the latest jump with a picture of the 3D view, to Discord
    Q_INVOKABLE void setLivePreference(const QString &name,int value);
    Q_INVOKABLE void setLiveDiscord(bool enabled);
    Q_INVOKABLE void setAutomaticPlayback(bool enabled);
    Q_INVOKABLE void chooseVirtualStandings(const QString &classification); // which classification of the season is shown
    Q_INVOKABLE void setLiveConfigurationOpen(bool open);
    Q_INVOKABLE void openResultViewOptions(int field=-1,qreal x=-1,qreal y=-1,qreal width=0) {emit resultViewOptionsRequested(field,x,y,width);}
    Q_INVOKABLE void assignKoMember(int editorId,const QString &groupId,int slot,const QString &athleteId);
    Q_INVOKABLE void setWind(int editorId,int sector,const QVariantMap &values,bool all);
    Q_INVOKABLE void randomizeWind(int editorId,double direction,double variability);
    Q_INVOKABLE void undoWind(int editorId);
    Q_INVOKABLE void copyWindSector(int editorId,int sector);
    Q_INVOKABLE void selectWindSector(int editorId,int sector);
    Q_INVOKABLE void activate(int id, int entry = -1);
    // The button that begins the competition, in the 3D view or in the tables, with the weather of the picture chosen before.
    Q_INVOKABLE void startCompetition(int id);
    Q_INVOKABLE void prepareLook(const QString &key,const QVariant &value); // "scenery" or "weather" of the 3D view
    Q_INVOKABLE bool takePlayIn3D();    // asked once by the window of the competition
    Q_INVOKABLE void triggerAction(int id);
    Q_INVOKABLE bool shortcut(int owner, const QString &sequence);
    Q_INVOKABLE void launch(const QString &destination);
    Q_INVOKABLE void importResourcePackage(const QString &path);
    Q_INVOKABLE void openResourceLibrary();
    Q_INVOKABLE void close();
    Q_INVOKABLE void showAuthorCredits();
    Q_INVOKABLE QObject *find(const QString &name);
    Q_INVOKABLE void refresh();
    void setView(QQuickWidget *view);
    QQuickWidget *view() const;
    bool editingText() const;
    void suspend();
    void resume();
signals:
    void changed();
    void focusChanged();
    void resultViewOptionsRequested(int field,qreal x,qreal y,qreal width);
    void raceNotice(const QString &title,const QString &text);
    void simulatedIn3D();
private:
    QuickNode *node(QWidget *widget, bool force = false, bool includeTabPage = true);
    QuickNode *layoutNode(QLayout *layout);
    QuickNode *identity(QObject *object);
    QVariantList childNodes(QLayout *layout);
    QVariantList widgetChildren(QWidget *widget);
    int idFor(QObject *object);
    void deferRefresh();
    void compose(QuickNode *base);
    QuickNode *rosterNode(QWidget *source);
    QuickNode *koGroupsNode(KOGroupsListView *list);
    QuickNode *sectionTabs(const QString &key, const QStringList &labels, const QVariantList &pages);
    QPointer<QWidget> m_window;
    QPointer<QWidget> m_content;
    QPointer<QQuickWidget> m_view;
    QPointer<QObject> m_jump3DView;
    QuickAppearance *m_appearance;
    QuickNode *m_root;
    QHash<QObject *, QuickNode *> m_nodes;
    QHash<int, QPointer<QObject>> m_objects;
    QHash<QObject *, int> m_ids;
    QHash<QAbstractItemView *, QuickTableModel *> m_tables;
    QHash<QString, QPointer<QWidget>> m_named;
    QHash<QWidget *, QString> m_captions;
    QHash<QString, QuickNode *> m_groups;
    QHash<QObject *,QVector<WindGenerationSettings>> m_windUndo;
    QHash<QObject *,QuickCalendar *> m_calendars;
    QHash<QWidget *,QuickRoster *> m_rosters;
    struct SeasonProfileRows {
        QVariantList rows;
        quint64 revision=0;
    };
    QHash<QAbstractItemModel *,SeasonProfileRows> m_seasonProfileRows;
    quint64 m_seasonProfileRevision=0;
    QVariantList m_actions;
    QVariantMap m_context;
    QVariantMap m_jumpSummary;
    int m_nextId = 0;
    bool refreshJumpSummary();
    bool m_home, m_pending = false, m_refreshing = false;
};

class QuickUi : public QObject {
    Q_OBJECT
    Q_PROPERTY(QuickBridge *current READ current NOTIFY navigationChanged)
    Q_PROPERTY(QStringList path READ path NOTIFY navigationChanged)
    Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY navigationChanged)
    Q_PROPERTY(QString localeName READ localeName NOTIFY navigationChanged)
    Q_PROPERTY(int languageIndex READ languageIndex NOTIFY navigationChanged)
public:
    explicit QuickUi(MainWindow *window);
    ~QuickUi() override;
    static bool enabled();
    QuickBridge *current() const;
    QStringList path() const;
    bool canGoBack() const;
    QString localeName() const;
    int languageIndex() const;
    Q_INVOKABLE bool setLanguage(int language);
    Q_INVOKABLE void back();
    Q_INVOKABLE void setChoiceIndex(QObject *control, int index) {
        if (control && index >= 0 && index < control->property("count").toInt())
            control->setProperty("currentIndex", index);
    }
    Q_INVOKABLE void showAppearance();
    Q_INVOKABLE void closeAppearance();
signals:
    void navigationChanged();
protected:
    bool eventFilter(QObject *object, QEvent *event) override;
private:
    void attach(QWidget *dialog);
    void fitTransient(QWidget *dialog);
    void requestTransientFit(QWidget *dialog);
    void push(QWidget *controller,QuickBridge *bridge);
    void removePage(QWidget *controller);
    void showCurrent();
    struct Page { QPointer<QWidget> controller; QPointer<QuickBridge> bridge; };
    QVector<Page> m_pages;
    QStackedWidget *m_stack;
    QPointer<QWidget> m_appearancePopup;
    MainWindow *m_main;
    QuickAppearance *m_appearance;
    bool m_translationPending = false;
    bool m_navigating = false, m_closeRequested = false;
};
