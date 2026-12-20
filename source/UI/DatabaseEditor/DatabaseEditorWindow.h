#ifndef DATABASEEDITORWINDOW_H
#define DATABASEEDITORWINDOW_H

#include <QDialog>
#include <QVector>
#include <QEvent>
#include <QScrollArea>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include "../../global/GlobalDatabase.h"
class QComboBox;
class QLineEdit;
class QSpinBox;
class QWidget;
namespace SimulationV2 { class ProfilePackWriteQueue; }

class QCloseEvent;

class HillEditorWidget;
class JumperEditorWidget;
class CompetitionRulesEditorWidget;
class Jumper;
class Hill;
class DatabaseListItemWidget;
class CompetitionRules;
class JumpersListModel;
class HillsListModel;
class CompetitionRulesListModel;
class DatabaseItemsListView;
class PointsForPlacesPreset;
class PointsForPlacesPresetsListModel;
class PointsForPlacesPresetEditorWidget;

namespace Ui {
class DatabaseEditorWindow;
}

class DatabaseEditorWindow : public QDialog
{
    Q_OBJECT

public:
    Q_INVOKABLE bool prepareResourceImport();
    Q_INVOKABLE bool savePendingProfileEdits();
    Q_INVOKABLE void finishResourceImport(const QStringList &installed);
    Q_INVOKABLE void finishResourceRemoval(const QStringList &removed);

    explicit DatabaseEditorWindow(QWidget *parent = nullptr);
    static void openModal(QWidget *owner);
    ~DatabaseEditorWindow();
    void reject() override;

    void replaceJumperByJumperEditor();
    void replaceHillByHillEditor();
    void replaceCompetitionRuleByCompetitionRulesEditor();
    void replacePointsForPlacesPresetByEditorObject();

    enum ElementType{
        JumperElement,
        HillElement,
        CompetitionRulesElement,
        PointsForPlacesPresetElement
    };

protected:
    void closeEvent(QCloseEvent * event);

private slots:
    void onJumpersListViewDoubleClicked(const QModelIndex &index);
    void onHillsListViewDoubleClicked(const QModelIndex &index);
    void onCompetitionRulesListViewDoubleClicked(const QModelIndex &index);
    void onPointsForPlacesPresetsListViewDoubleClicked(const QModelIndex &index);

    void on_pushButton_sortByCountries_clicked();

private:
    struct Preparation;
    explicit DatabaseEditorWindow(const Preparation &preparation,QWidget *parent=nullptr,bool backgroundWrites=false);
    SimulationV2::ProfilePackWriteQueue *profileWrites=nullptr;
    bool finishProfileWrites(bool save);
    GlobalDatabase::PackState originalPacks;
    QMap<QString,QByteArray> originalPackFiles;
    bool packFilesCaptured=false;
    bool restorePackFiles();
    QComboBox *packChoice;
    QLineEdit *packName;
    QWidget *ageSettings;
    QComboBox *ageFormat;
    QSpinBox *referenceYear;
    int packKind() const;
    void setupPackControls();
    void refreshPackControls();
    void resetPackEditors();
    bool saveOpenEditors();
    QVector<Jumper> tempGlobalJumpers;
    QVector<Hill> tempGlobalHills;
    QVector<CompetitionRules> tempGlobalCompetitionRules;
    QVector<PointsForPlacesPreset> tempGlobalPointsForPlacesPresets;

    JumpersListModel * jumpersListModel;
    HillsListModel * hillsListModel;
    CompetitionRulesListModel * competitionRulesListModel;
    PointsForPlacesPresetsListModel * pointsForPlacesPresetsListModel;

    DatabaseItemsListView * jumpersListView;
    DatabaseItemsListView * hillsListView;
    DatabaseItemsListView * competitionRulesListView;
    DatabaseItemsListView * pointsForPlacesPresetsListView;

    Ui::DatabaseEditorWindow *ui;

    JumperEditorWidget * jumperEditor;
    HillEditorWidget * hillEditor;
    CompetitionRulesEditorWidget * competitionRulesEditor;
    PointsForPlacesPresetEditorWidget * pointsForPlacesPresetEditor;

    QScrollArea * jumperEditorScrollArea;
    QScrollArea * hillEditorScrollArea;
    QScrollArea * rulesEditorScrollArea;
    QScrollArea * pointsForPlacesEditorScrollArea;

    short actualElementType;
    int actualElementIndex;
public:
    short getActualElementType() const;
    void setActualElementType(short newActualElementType);
    int getSelectedItemIndex() const;
    void setSelectedItemIndex(int newSelectedItemIndex);
    QVector<Jumper> getTempGlobalJumpers() const;
    void setTempGlobalJumpers(const QVector<Jumper> &newTempGlobalJumpers);
    QVector<Hill> getTempGlobalHills() const;
    void setTempGlobalHills(const QVector<Hill> &newTempGlobalHills);
    QVector<CompetitionRules> getTempGlobalCompetitionRules() const;
    void setTempGlobalCompetitionRules(const QVector<CompetitionRules> &newTempGlobalCompetitionRules);
    JumpersListModel *getJumpersListModel() const;
    void setJumpersListModel(JumpersListModel *newJumpersListModel);
    int getActualElementIndex() const;
    void setActualElementIndex(int newActualElementIndex);
    HillsListModel *getHillsListModel() const;
    void setHillsListModel(HillsListModel *newHillsListModel);
    CompetitionRulesListModel *getCompetitionRulesEditor() const;
    void setCompetitionRulesEditor(CompetitionRulesListModel *newCompetitionRulesEditor);
    CompetitionRulesListModel *getCompetitionRulesListModel() const;
    void setCompetitionRulesListModel(CompetitionRulesListModel *newCompetitionRulesListModel);
};

#endif // DATABASEEDITORWINDOW_H
