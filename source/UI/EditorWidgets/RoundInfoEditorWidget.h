#ifndef ROUNDINFOEDITORWIDGET_H
#define ROUNDINFOEDITORWIDGET_H

#include <QWidget>
#include "../../competitions/RoundInfo.h"

namespace Ui {
class RoundInfoEditorWidget;
}
class QCheckBox;
class QDoubleSpinBox;
class QFormLayout;

class RoundInfoEditorWidget : public QWidget
{
    Q_OBJECT

public:
    explicit RoundInfoEditorWidget(bool hideGroupsInfo = true, int competitiorsCount = 1, bool sortStartList = true, short sortGroups = 0, bool KO = false, int KOCount = 0, int KOAdvance = 0, int selection = 0, QWidget *parent = nullptr);
    ~RoundInfoEditorWidget();

    void fillRoundInfoInput();
    void resetRoundInfoInput();
    int getCountFromInput();
    bool getSortStartListFromInput();
    QCheckBox *reverseBibs, *renewBibs;
    int getSortAfterGroupsFromInput();
    bool getKORoundFromInput();
    int getKOGroupCountFromInput();
    int getAdvancingFromKOGroup();
    int getKOGroupsSelectionTypeFromInputs();
    void setRoundIndex(int index);
    bool getResetPointsFromInput() const;
    bool getKoWaitTogetherFromInput() const;
    QVector<double> getPreviousRoundsWeightsFromInput() const;

    void hideGroupsInfo();
    void showGroupsInfo();
    //---------------------//
    void hideKOCheckBox();
    void showKOCheckBox();

    void setKO(bool ok);

private:
    Ui::RoundInfoEditorWidget *ui;

    RoundInfo * roundInfo;
    QCheckBox *resetPoints;
    QCheckBox *koWaitTogether;
    QCheckBox *customWeights;
    QWidget *weightsPanel;
    QFormLayout *weightsLayout;
    QVector<QDoubleSpinBox *> weightInputs;
public:
    RoundInfo *getRoundInfo() const;
    void setRoundInfo(RoundInfo *newRoundInfo);
private slots:
    void on_comboBox_KOGroupsSelectionType_activated(int index);
};

#endif // ROUNDINFOEDITORWIDGET_H
