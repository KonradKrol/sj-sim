#include "../../../global/AppPaths.h"
#include <QBuffer>
#include <QSaveFile>
#include <QFileDialog>
#include <QMessageBox>
#include "JumperStatsWindow.h"
#include <QLocale>
#include "ui_JumperStatsWindow.h"
#include "../../../global/CountryFlagsManager.h"
#include "../../../global/CountryCodes.h"
#include "../../../utilities/functions.h"
#include "../../ResponsiveWindowUtils.h"
#include <QInputDialog>
#include <QDir>
#include <QFile>
#include <QGridLayout>
#include <QScrollArea>
#include <QUrl>

namespace {
using FormSnapshot=CompetitionInfo::FormSnapshot;

FormSnapshot jumpForm(CompetitionSingleResult *result)
{
    if(result)for(const auto &jump:result->getJumpsReference()){
        if(jump.getDNS())continue;
        const auto &metadata=jump.getSimulationV2Data();
        const auto bonus=metadata.value("dailyFormBonus");
        const double form=jump.getJumperForm()-bonus.toDouble();
        if(!qIsFinite(form) || form<1 || form>100)continue;
        const int regime=metadata.value("formRegime").toInt(-1);
        return {qRound(form),regime>=0 && regime<AutoForm::regimeCount ? regime : -1,
                bonus.isDouble() ? std::optional<int>(qRound(bonus.toDouble())) : std::nullopt};
    }
    return {};
}

FormSnapshot eventForm(CompetitionInfo &event,Jumper *jumper)
{
    auto &results=event.getResultsReference();
    if(event.getRulesPointer()->getCompetitionType()==CompetitionRules::Team){
        for(auto &team:results.getResultsReference())
            if(auto *entry=team.getTeamJumperResult(jumper))return jumpForm(entry);
    }else{
        const auto form=jumpForm(results.getResultOfIndividualJumper(jumper));
        if(form.form>0)return form;
    }
    return event.nonStarterForms.value(jumper->getIDStr());
}

struct FormOnDay {
    FormSnapshot snapshot;
    bool consistent=true;

    void include(const FormSnapshot &sample)
    {
        if(snapshot.form==0){snapshot=sample;return;}
        if(snapshot.form!=sample.form
            || (snapshot.regime>=0 && sample.regime>=0 && snapshot.regime!=sample.regime)
            || (snapshot.bonus && sample.bonus && snapshot.bonus!=sample.bonus))consistent=false;
        if(snapshot.regime<0)snapshot.regime=sample.regime;
        if(!snapshot.bonus)snapshot.bonus=sample.bonus;
    }
};
}

JumperStatsWindow::JumperStatsWindow(QWidget *parent) :
    QDialog(parent),
    ui(new Ui::JumperStatsWindow)
{
    ui->setupUi(this);
    setMinimumSize(640, 480);

    QLayoutItem *headerItem = ui->verticalLayout_2->takeAt(0);
    QLayout *headerLayout = headerItem->layout();
    QWidget *identityPanel = new QWidget(this);
    QHBoxLayout *identityLayout = new QHBoxLayout(identityPanel);
    identityLayout->setContentsMargins(0, 0, 0, 0);
    QScrollArea *filtersArea = new QScrollArea(this);
    filtersArea->setObjectName("scrollArea_filters");
    filtersArea->setFrameShape(QFrame::NoFrame);
    filtersArea->setWidgetResizable(true);
    filtersArea->setMinimumHeight(95);
    filtersArea->setMaximumHeight(150);
    filtersArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    QWidget *filtersPanel = new QWidget(filtersArea);
    QGridLayout *filtersLayout = new QGridLayout(filtersPanel);
    filtersLayout->setContentsMargins(0, 0, 0, 0);

    const QList<QWidget *> headerWidgets = {
        ui->pushButton_csvExport, ui->label_img, ui->label_jumperNameAndSurname,
        ui->label_jumperFlag, ui->checkBox_mergeCalendars, ui->comboBox_calendar,
        ui->comboBox_hillFilter, ui->checkBox_withDSQ, ui->checkBox
    };
    for(QWidget *widget : headerWidgets)
        headerLayout->removeWidget(widget);
    const QList<QLayout *> filterGroups = {
        ui->verticalLayout_classificationsComboBoxes, ui->verticalLayout_rangeComboBoxes,
        ui->verticalLayout_hillTypesCheckBoxes, ui->verticalLayout_serieTypesCheckBoxes
    };
    for(QLayout *layout : filterGroups)
        headerLayout->removeItem(layout);
    while(QLayoutItem *item = headerLayout->takeAt(0))
        delete item;
    delete headerItem;

    identityLayout->addWidget(ui->pushButton_csvExport);
    identityLayout->addWidget(ui->label_img);
    identityLayout->addWidget(ui->label_jumperNameAndSurname, 1);
    identityLayout->addWidget(ui->label_jumperFlag);

    filtersLayout->addWidget(ui->checkBox_mergeCalendars, 0, 0);
    filtersLayout->addWidget(ui->comboBox_calendar, 0, 1);
    filtersLayout->addWidget(ui->comboBox_hillFilter, 0, 2);
    filtersLayout->addWidget(ui->checkBox_withDSQ, 0, 3);
    filtersLayout->addWidget(ui->checkBox, 0, 4);
    filtersLayout->addLayout(ui->verticalLayout_classificationsComboBoxes, 1, 0);
    filtersLayout->addLayout(ui->verticalLayout_rangeComboBoxes, 1, 1);
    filtersLayout->addLayout(ui->verticalLayout_hillTypesCheckBoxes, 1, 2);
    filtersLayout->addLayout(ui->verticalLayout_serieTypesCheckBoxes, 1, 3, 1, 2);
    filtersLayout->setColumnStretch(1, 1);
    filtersLayout->setColumnStretch(2, 1);
    filtersPanel->setMinimumWidth(720);
    ui->comboBox_calendar->setMinimumWidth(140);
    ui->comboBox_calendar->setMaximumWidth(240);
    ui->comboBox_hillFilter->setMinimumWidth(160);
    ui->comboBox_hillFilter->setMaximumWidth(300);

    filtersArea->setWidget(filtersPanel);
    ui->verticalLayout_2->insertWidget(0, filtersArea);
    ui->verticalLayout_2->insertWidget(0, identityPanel);
    ui->label_jumperNameAndSurname->setWordWrap(true);
    ui->label_jumperNameAndSurname->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    rangeComboBoxes = new CompetitionsRangeComboBoxesWidget(this);
    ui->verticalLayout_rangeComboBoxes->addWidget(rangeComboBoxes);

    serieTypesCheckBoxes = new SerieTypesComboBoxesWidget(this);
    ui->verticalLayout_serieTypesCheckBoxes->addWidget(serieTypesCheckBoxes);

    classificationsCheckBoxes = new ClassificationsCheckBoxesWidget(this);
    ui->verticalLayout_classificationsComboBoxes->addWidget(classificationsCheckBoxes);

    hillTypesCheckBoxes = new HillTypesCheckBoxesWidget(this);
    ui->verticalLayout_hillTypesCheckBoxes->addWidget(hillTypesCheckBoxes);

    /*layout_takeoffRatingChart = new QVBoxLayout();
    ui->verticalLayout_charts->addItem(layout_takeoffRatingChart);
    layout_flightRatingChart = new QVBoxLayout();
    ui->verticalLayout_charts->layout()->addItem(layout_flightRatingChart);*/

    ui->pushButton_csvExport->hide();
    setupCharts();
    emit ui->checkBox->stateChanged(0);
    ResponsiveWindowUtils::manageWindowGeometry(this, "JumperStatsWindow");
}

JumperStatsWindow::~JumperStatsWindow()
{
    delete ui;
}

void JumperStatsWindow::setupConnections()
{
    connect(rangeComboBoxes, &CompetitionsRangeComboBoxesWidget::changed, this, &JumperStatsWindow::fillWindow);
    connect(serieTypesCheckBoxes, &SerieTypesComboBoxesWidget::changed, this, &JumperStatsWindow::fillWindow);
    connect(classificationsCheckBoxes, &ClassificationsCheckBoxesWidget::changed, this, &JumperStatsWindow::fillWindow);
    connect(hillTypesCheckBoxes, &HillTypesCheckBoxesWidget::changed, this, &JumperStatsWindow::fillWindow);
}

void JumperStatsWindow::setupComboBox()
{
    disconnect(ui->comboBox_hillFilter, qOverload<int>(&QComboBox::currentIndexChanged), this, &JumperStatsWindow::fillWindow);
    ui->comboBox_hillFilter->clear();
    ui->comboBox_hillFilter->addItem(tr("Wszystkie skocznie"));
    for(auto & hill : save->getHillsReference())
    {
        ui->comboBox_hillFilter->addItem(QIcon(CountryFlagsManager::getFlagPixmap(hill->getCountryCode().toLower())), hill->getHillText());
    }
    connect(ui->comboBox_hillFilter, qOverload<int>(&QComboBox::currentIndexChanged), this, &JumperStatsWindow::fillWindow);

    disconnect(ui->comboBox_calendar, qOverload<int>(&QComboBox::currentIndexChanged), this, &JumperStatsWindow::fillWindow);
    disconnect(ui->comboBox_calendar, qOverload<int>(&QComboBox::currentIndexChanged), rangeComboBoxes, &CompetitionsRangeComboBoxesWidget::setupComboBoxes);
    for(auto & c : toDisconnect)
        disconnect(c);
    toDisconnect.clear();

    ui->comboBox_calendar->clear();
    if(!save->getActualSeason())return;
    for(auto & cal : save->getActualSeason()->getCalendarsReference())
    {
        ui->comboBox_calendar->addItem(cal->getName());
    }
    //ui->comboBox_calendar->setCurrentIndex(save->getActualSeason()->getCalendarsReference().indexOf(save->getActualSeason()->getActualCalendar()));
    auto c = connect(ui->comboBox_calendar, qOverload<int>(&QComboBox::currentIndexChanged), this, [this](){
        if(!save->getActualSeason())return;
        const auto calendars=save->getActualSeason()->getCalendars();
        const int index=ui->comboBox_calendar->currentIndex();
        if(index<0 || index>=calendars.size() || !calendars[index])return;
        rangeComboBoxes->setCalendarFilter(calendars[index]->getName());
        rangeComboBoxes->setupComboBoxes();
    });
    toDisconnect.push_back(c);

    connect(ui->comboBox_calendar, qOverload<int>(&QComboBox::currentIndexChanged), rangeComboBoxes, &CompetitionsRangeComboBoxesWidget::setupComboBoxes);
    connect(ui->comboBox_calendar, qOverload<int>(&QComboBox::currentIndexChanged), this, &JumperStatsWindow::fillWindow);
}

void JumperStatsWindow::fillWindow()
{
    if(!jumper || !save)return;
    ui->label_jumperNameAndSurname->setText(jumper->getNameAndSurname());
    ui->label_jumperNameAndSurname->setToolTip(jumper->getNameAndSurname());
    ui->label_jumperFlag->setPixmap(CountryFlagsManager::getFlagPixmap(jumper->getCountryCode().toLower()).scaled(ui->label_jumperFlag->size()));
    const auto photo=jumper->getImagePixmap();
    if(photo.isNull())ui->label_img->clear();else ui->label_img->setPixmap(photo.scaled(ui->label_img->size(),Qt::KeepAspectRatio,Qt::SmoothTransformation));

    Hill * specificHill = nullptr;
    if(ui->comboBox_hillFilter->currentIndex() > 0)
        specificHill = save->getHillsReference()[ui->comboBox_hillFilter->currentIndex() - 1];

    QVector<CompetitionInfo *> competitions = CompetitionInfo::getCompetitionsByStartAndEnd(CompetitionInfo::mergeSeasonsCompetitions(rangeComboBoxes->getSeasonsList(), rangeComboBoxes->getCalendarFilter(), ui->checkBox_mergeCalendars->isChecked()),
                                                                                            rangeComboBoxes->getCompetition(1), rangeComboBoxes->getCompetition(2));
    singleResults = CompetitionSingleResult::getFilteredSingleResults(competitions, jumper,
        serieTypesCheckBoxes->getSerieTypes(), hillTypesCheckBoxes->getHillTypesSet(), classificationsCheckBoxes->getClassifications(), classificationsCheckBoxes->allUnchecked(), specificHill);

    fillJumperApperancesChart();
    fillJudgesPointsChart();
    fillJumperFormChart();
    fillTakeoffRatingChart();
    fillFlightRatingChart();
    emit reportChanged();
}

void JumperStatsWindow::fillJumperApperancesChart()
{
    jumperApperancesLineSeries->clear();
    delete jumperApperancesLineSeries;
    jumperApperancesChart->removeAllSeries();
    jumperApperancesLineSeries = new QLineSeries(this);
    jumperApperancesLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(jumperApperancesLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForJumperApperances);

    int bestPosition = 100000000;
    int worstPosition = 1;
    double averagePosition = 0;
    QVector<int> positions;
    int i=1;
    for(auto & result : singleResults)
    {
        if(result->getJumpsReference().isEmpty())continue;
        if(result->getJumpsReference().first().getDSQ() && ui->checkBox_withDSQ->isChecked() == false)
            continue;
        jumperApperancesLineSeries->append(i, result->getPosition());

        if(result->getPosition() < bestPosition)
            bestPosition = result->getPosition();
        if(result->getPosition() > worstPosition)
            worstPosition = result->getPosition();
        averagePosition += result->getPosition();
        positions.push_back(result->getPosition());
        i++;
    }
    averagePosition = positions.isEmpty()?0:averagePosition/positions.count();
    double standardDev = positions.isEmpty()?0:MyFunctions::standardDeviation(positions, averagePosition);
    standardDev = roundDoubleToTwoPlaces(standardDev);
    averagePosition = roundDoubleToTwoPlaces(averagePosition);

    jumperApperancesChart->addSeries(jumperApperancesLineSeries);
    jumperApperancesChart->createDefaultAxes();
    if(!jumperApperancesChart->axes(Qt::Vertical).isEmpty())jumperApperancesChart->axes(Qt::Vertical).first()->setReverse(true);
    if(!jumperApperancesChart->axes(Qt::Vertical).isEmpty())jumperApperancesChart->axes(Qt::Vertical).first()->setRange(1, qMax(2,worstPosition));
    if(!jumperApperancesChart->axes(Qt::Horizontal).isEmpty())jumperApperancesChart->axes(Qt::Horizontal).first()->setLabelsVisible(false);
    jumperApperancesChart->zoom(1);
    jumperApperancesChart->setAnimationOptions(QChart::SeriesAnimations);
    jumperApperancesChartView->setChart(jumperApperancesChart);
    jumperApperancesChartView->setRenderHint(QPainter::Antialiasing);

    ui->label_bestPos->setText(positions.isEmpty()?QString::fromUtf8("—"):QString::number(bestPosition));
    ui->label_worstPos->setText(positions.isEmpty()?QString::fromUtf8("—"):QString::number(worstPosition));
    ui->label_averagePos->setText(positions.isEmpty()?QString::fromUtf8("—"):QString::number(averagePosition));
    ui->label_standardDeviation->setText(positions.isEmpty()?QString::fromUtf8("—"):QString::number(standardDev));
}

void JumperStatsWindow::fillJudgesPointsChart()
{
    judgesPointsLineSeries->clear();
    judgesPointsChart->removeAllSeries();
    judgesPointsLineSeries = new QLineSeries(this);
    judgesPointsLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(judgesPointsLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForJudges);

    QVector<double> judgesPoints;
    double worst = 60;
    int i = 1;
    for(auto & singleResult : singleResults)
    {
        for(auto & jump : singleResult->getJumpsReference())
        {
            if(jump.getDSQ() == false && singleResult->getCompetition()->getRulesPointer()->getHasJudgesPoints() == true){
                judgesPoints.push_back(jump.getJudgesPoints());
                judgesPointsLineSeries->append(i, jump.getJudgesPoints());
                i++;
                if(jump.getJudgesPoints() < worst)
                    worst = jump.getJudgesPoints();
            }
        }
    }  
    judgesPointsChart->addSeries(judgesPointsLineSeries);
    judgesPointsChart->createDefaultAxes();
    if(!judgesPointsChart->axes(Qt::Vertical).isEmpty())judgesPointsChart->axes(Qt::Vertical).first()->setRange(qMin(59.0,worst), 60);
    if(!judgesPointsChart->axes(Qt::Horizontal).isEmpty())judgesPointsChart->axes(Qt::Horizontal).first()->setLabelsVisible(false);
    judgesPointsChart->zoom(1);
    judgesPointsChart->setAnimationOptions(QChart::SeriesAnimations);
    judgesPointsChartView->setChart(judgesPointsChart);
    judgesPointsChartView->setRenderHint(QPainter::Antialiasing);
}

void JumperStatsWindow::fillJumperFormChart()
{
    jumperFormLineSeries->clear();
    jumperFormChart->removeAllSeries();
    jumperFormLineSeries = new QLineSeries(this);
    jumperFormLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(jumperFormLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForForm);

    QVector<double> forms;
    double worst;
    int i = 1;
    for(auto & singleResult : singleResults)
    {
        if(singleResult->getJumpsReference().count() > 0){
            forms.push_back(singleResult->getJumpsReference().first().getJumperForm());
            jumperFormLineSeries->append(i, singleResult->getJumpsReference().first().getJumperForm());
            i++;
        }
    }
    jumperFormChart->addSeries(jumperFormLineSeries);
    jumperFormChart->createDefaultAxes();
    if(!jumperFormChart->axes(Qt::Horizontal).isEmpty())jumperFormChart->axes(Qt::Horizontal).first()->setLabelsVisible(false);
    jumperFormChart->zoom(1);
    jumperFormChart->setAnimationOptions(QChart::SeriesAnimations);
    jumperFormChartView->setChart(jumperFormChart);
    jumperFormChartView->setRenderHint(QPainter::Antialiasing);
}

void JumperStatsWindow::fillTakeoffRatingChart()
{
    takeoffRatingLineSeries->clear();
    takeoffRatingChart->removeAllSeries();
    takeoffRatingLineSeries = new QLineSeries(this);
    takeoffRatingLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(takeoffRatingLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForTakeoffRating);
    QVector<double> ratings;
    int i = 1;
    for(auto & singleResult : singleResults)
    {
        for(auto & jump : singleResult->getJumpsReference())
        {
            if(jump.getDSQ() == false)
            {
                ratings.push_back(jump.getSimulationDataReference().getTakeoffRating());
                takeoffRatingLineSeries->append(i, ratings.last());
                i++;
            }
        }
    }
    takeoffRatingChart->addSeries(takeoffRatingLineSeries);
    takeoffRatingChart->createDefaultAxes();
    if(!takeoffRatingChart->axes(Qt::Horizontal).isEmpty())takeoffRatingChart->axes(Qt::Horizontal).first()->setLabelsVisible(false);
    takeoffRatingChart->zoom(1);
    takeoffRatingChart->setAnimationOptions(QChart::SeriesAnimations);
    takeoffRatingChartView->setChart(takeoffRatingChart);
    takeoffRatingChartView->setRenderHint(QPainter::Antialiasing);
}

void JumperStatsWindow::fillFlightRatingChart()
{
    flightRatingLineSeries->clear();
    flightRatingChart->removeAllSeries();
    flightRatingLineSeries = new QLineSeries(this);
    flightRatingLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(flightRatingLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForFlightRating);

    QVector<double> ratings;
    int i = 1;
    for(auto & singleResult : singleResults)
    {
        for(auto & jump : singleResult->getJumpsReference())
        {
            if(jump.getDSQ() == false)
            {
                ratings.push_back(jump.getSimulationDataReference().getFlightRating());
                flightRatingLineSeries->append(i, ratings.last());
                i++;
            }
        }
    }
    flightRatingChart->addSeries(flightRatingLineSeries);
    flightRatingChart->createDefaultAxes();
    if(!flightRatingChart->axes(Qt::Horizontal).isEmpty())flightRatingChart->axes(Qt::Horizontal).first()->setLabelsVisible(false);
    flightRatingChart->zoom(1);
    flightRatingChart->setAnimationOptions(QChart::SeriesAnimations);
    flightRatingChartView->setChart(flightRatingChart);
    flightRatingChartView->setRenderHint(QPainter::Antialiasing);
}

QCheckBox *JumperStatsWindow::getShowFormCheckBox()
{
    return ui->checkBox;
}

QCheckBox *JumperStatsWindow::getMergeCalendarsCheckBox()
{
    return ui->checkBox_mergeCalendars;
}

QComboBox *JumperStatsWindow::getCalendarComboBox()
{
    return ui->comboBox_calendar;
}

void JumperStatsWindow::updateChartCompetitionBySingleResult(const QPointF &point, bool state, int type)
{
    if(state)
    {
        if((point.x() + 0.3 > int(point.x()) && point.x() - 0.3 < int(point.x())) && (point.y() + 0.3 > point.y() && point.y() - 0.3 < point.y()))
        {
            QVector<CompetitionSingleResult *> tempSingleResults;
            for(auto *res:singleResults)if(!res->getJumpsReference().isEmpty()) {
                if(type==Positions && res->getJumpsReference().first().getDSQ() && !ui->checkBox_withDSQ->isChecked())continue;
                tempSingleResults.append(res);
            }
            const int row=qRound(point.x())-1;
            if(row<0 || row>=tempSingleResults.size())return;
            CompetitionSingleResult * result = tempSingleResults[row];
            Hill * hill = result->getCompetition()->getHill();

            Season * season = nullptr;
            SeasonCalendar * calendar = nullptr;
            for(auto & s : *rangeComboBoxes->getSeasonsList())
            {
                for(auto & c : s.getCalendarsReference())
                {
                    if(c->getCompetitionsReference().contains(result->getCompetition())){
                        season = &s;
                        calendar = c;
                    }
                }
            }

            if(!season || !calendar || !hill)return;
            QString string = QString::number(season->getSeasonNumber()) + "/" + QString::number(calendar->getCompetitionsReference().indexOf(result->getCompetition()) + 1)
                             + ": " + hill->getName() + " HS" + QString::number(hill->getHSPoint());
            switch(result->getCompetition()->getSerieType())
            {
            case CompetitionInfo::Competition:
                string += tr(" (Konkurs)");
                break;
            case CompetitionInfo::Qualifications:
                string += tr(" (Kwalifikacje)");
                break;
            case CompetitionInfo::TrialRound:
                string += tr(" (Seria próbna)");
                break;
            case CompetitionInfo::Training:
            {
                int trainingIndex = calendar->getTrainingNumber(result->getCompetition());
                if(trainingIndex < 0)
                    trainingIndex = 1;
                string += tr(" (Trening ") + QString::number(trainingIndex) + ")";
                break;
            }
            }
            ui->label_chartCompetition->setText(string);
            if(type == Positions)
                ui->label_chartStat->setText(QString::number(result->getPosition()) + tr(" miejsce"));
            else if(type == Form)
                ui->label_chartStat->setText(QString::number(result->getJumpsReference().first().getJumperForm()));

            QPixmap pixmap = CountryFlagsManager::getFlagPixmap(hill->getCountryCode().toLower()).scaled(ui->label_hillFlag->size());
            ui->label_hillFlag->setPixmap(pixmap);
        }
    }
}

void JumperStatsWindow::updateChartCompetitionByJumpData(const QPointF &point, bool state, int type)
{
    if(state)
    {
        if((point.x() + 0.2 > int(point.x()) && point.x() - 0.2 < int(point.x())) && (point.y() + 0.2 > point.y() && point.y() - 0.2 < point.y()))
        {
            int jumpDataIndex = point.x();
            int remaining = jumpDataIndex;
            JumpData * jumpData = nullptr;
            CompetitionSingleResult * result = nullptr;
            for(auto & res : singleResults)
            {
                for(auto & jump : res->getJumpsReference())
                {
                    bool ok = res->getCompetition()->getRulesPointer()->getHasJudgesPoints();
                    if(type != JudgesPoints)
                        ok = true;
                    if(jump.getDSQ() == false && ok){
                        remaining--;
                        if(remaining == 0)
                        {
                            jumpData = &jump;
                            result = res;
                            break;
                        }
                    }
                }
            }
            if(!result || !jumpData)return;
            int whichJump = MyFunctions::getIndexOfItemInVector(result->getJumpsReference(), jumpData) + 1;

            Hill * hill = result->getCompetition()->getHill();

            Season * season = nullptr;
            SeasonCalendar * calendar = nullptr;
            for(auto & s : *rangeComboBoxes->getSeasonsList())
            {
                for(auto & c : s.getCalendarsReference())
                {
                    if(c->getCompetitionsReference().contains(result->getCompetition())){
                        season = &s;
                        calendar = c;
                    }
                }
            }

            if(!season || !calendar || !hill)return;
            QString string = QString::number(season->getSeasonNumber()) + "/" + QString::number(calendar->getCompetitionsReference().indexOf(result->getCompetition()) + 1)
                             + ": " + hill->getName() + " HS" + QString::number(hill->getHSPoint());
            switch(result->getCompetition()->getSerieType())
            {
            case CompetitionInfo::Competition:
                string += tr(" (Konkurs)");
                break;
            case CompetitionInfo::Qualifications:
                string += tr(" (Kwalifikacje)");
                break;
            case CompetitionInfo::TrialRound:
                string += tr(" (Seria próbna)");
                    break;
            case CompetitionInfo::Training:
            {
                int trainingIndex = calendar->getTrainingNumber(result->getCompetition());
                if(trainingIndex < 0)
                    trainingIndex = 1;
                string += tr(" (Trening ") + QString::number(trainingIndex) + ")";
                break;
            }
            }
            string += tr(" (Skok ") + QString::number(whichJump) + ")";
            ui->label_chartCompetition->setText(string);
            if(type == JudgesPoints)
                ui->label_chartStat->setText(QString::number(jumpData->getJudgesPoints()) + tr(" pkt"));
            else if(type == TakeoffRating)
                ui->label_chartStat->setText(QString::number(jumpData->getSimulationDataReference().getTakeoffRating()));
            else if(type == FlightRating)
                ui->label_chartStat->setText(QString::number(jumpData->getSimulationDataReference().getFlightRating()));

            QPixmap pixmap = CountryFlagsManager::getFlagPixmap(hill->getCountryCode().toLower()).scaled(ui->label_hillFlag->size());
            ui->label_hillFlag->setPixmap(pixmap);
        }
    }
}

void JumperStatsWindow::updateChartCompetitionByJumpDataForJumperApperances(const QPointF &point, bool state)
{
    updateChartCompetitionBySingleResult(point, state, Positions);
}

void JumperStatsWindow::updateChartCompetitionByJumpDataForJudges(const QPointF &point, bool state)
{
    updateChartCompetitionByJumpData(point, state, JudgesPoints);
}

void JumperStatsWindow::updateChartCompetitionByJumpDataForForm(const QPointF &point, bool state)
{
    updateChartCompetitionBySingleResult(point, state, Form);
}

void JumperStatsWindow::updateChartCompetitionByJumpDataForTakeoffRating(const QPointF &point, bool state)
{
    updateChartCompetitionByJumpData(point, state, TakeoffRating);
}

void JumperStatsWindow::updateChartCompetitionByJumpDataForFlightRating(const QPointF &point, bool state)
{
    updateChartCompetitionByJumpData(point, state, FlightRating);
}

SimulationSave *JumperStatsWindow::getSave() const
{
    return save;
}

void JumperStatsWindow::setSave(SimulationSave *newSave)
{
    save = newSave;
}

HillTypesCheckBoxesWidget *JumperStatsWindow::getHillTypesCheckBoxes() const
{
    return hillTypesCheckBoxes;
}

void JumperStatsWindow::setHillTypesCheckBoxes(HillTypesCheckBoxesWidget *newHillTypesCheckBoxes)
{
    hillTypesCheckBoxes = newHillTypesCheckBoxes;
}

ClassificationsCheckBoxesWidget *JumperStatsWindow::getClassificationsCheckBoxes() const
{
    return classificationsCheckBoxes;
}

void JumperStatsWindow::setClassificationsCheckBoxes(ClassificationsCheckBoxesWidget *newClassificationsCheckBoxes)
{
    classificationsCheckBoxes = newClassificationsCheckBoxes;
}

void JumperStatsWindow::setupCharts()
{
    jumperApperancesChart = new QChart();
    jumperApperancesChart->legend()->hide();
    jumperApperancesChart->setTitle(tr("Występy zawodnika"));
    jumperApperancesChart->setTitleFont(QFont("Quicksand Medium", 15, 1, false));
    jumperApperancesChartView = new QChartView(this);
    jumperApperancesChartView->setRenderHint(QPainter::Antialiasing);
    jumperApperancesChartView->setRubberBand(QChartView::HorizontalRubberBand);
    ui->verticalLayout_jumperApperancesChart->addWidget(jumperApperancesChartView);
    jumperApperancesLineSeries = new QLineSeries(this);
    jumperApperancesLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(jumperApperancesLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForJumperApperances);

    judgesPointsChart = new QChart();
    judgesPointsChart->legend()->hide();
    judgesPointsChart->setTitle(tr("Punkty od sędziów"));
    judgesPointsChart->setTitleFont(QFont("Quicksand Medium", 15, 1, false));
    judgesPointsChartView = new QChartView(this);
    judgesPointsChartView->setRenderHint(QPainter::Antialiasing);
    judgesPointsChartView->setFixedHeight(450);
    judgesPointsChartView->setRubberBand(QChartView::HorizontalRubberBand);
    ui->verticalLayout_charts->addWidget(judgesPointsChartView);
    judgesPointsLineSeries = new QLineSeries(this);
    judgesPointsLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(judgesPointsLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForJudges);

    jumperFormChart = new QChart();
    jumperFormChart->legend()->hide();
    jumperFormChart->setTitle(tr("Forma zawodnika"));
    jumperFormChart->setTitleFont(QFont("Quicksand Medium", 15, 1, false));
    jumperFormChartView = new QChartView(this);
    jumperFormChartView->setRenderHint(QPainter::Antialiasing);
    jumperFormChartView->setFixedHeight(450);
    jumperFormChartView->setRubberBand(QChartView::HorizontalRubberBand);
    ui->verticalLayout_charts->addWidget(jumperFormChartView);
    jumperFormLineSeries = new QLineSeries(this);
    jumperFormLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(jumperFormLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForForm);

    takeoffRatingChart = new QChart();
    takeoffRatingChart->legend()->hide();
    takeoffRatingChart->setTitle(tr("Ocena wybicia"));
    takeoffRatingChart->setTitleFont(QFont("Quicksand Medium", 15, 1, false));
    takeoffRatingChartView = new QChartView(this);
    takeoffRatingChartView->setRenderHint(QPainter::Antialiasing);
    takeoffRatingChartView->setFixedHeight(450);
    takeoffRatingChartView->setRubberBand(QChartView::HorizontalRubberBand);
    ui->verticalLayout_charts->addWidget(takeoffRatingChartView);
    takeoffRatingLineSeries = new QLineSeries(this);
    takeoffRatingLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(takeoffRatingLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForTakeoffRating);

    flightRatingChart = new QChart();
    flightRatingChart->legend()->hide();
    flightRatingChart->setTitle(tr("Ocena lotu"));
    flightRatingChart->setTitleFont(QFont("Quicksand Medium", 15, 1, false));
    flightRatingChartView = new QChartView(this);
    flightRatingChartView->setRenderHint(QPainter::Antialiasing);
    flightRatingChartView->setFixedHeight(450);
    flightRatingChartView->setRubberBand(QChartView::HorizontalRubberBand);
    ui->verticalLayout_charts->addWidget(flightRatingChartView);
    flightRatingLineSeries = new QLineSeries(this);
    flightRatingLineSeries->setPen(QPen(QBrush(QColor(qRgb(77, 179, 230))), 3.5));
    connect(flightRatingLineSeries, &QLineSeries::hovered, this, &JumperStatsWindow::updateChartCompetitionByJumpDataForFlightRating);
}

Jumper *JumperStatsWindow::getJumper() const
{
    return jumper;
}

void JumperStatsWindow::setJumper(Jumper *newJumper)
{
    jumper = newJumper;
}

CompetitionsRangeComboBoxesWidget *JumperStatsWindow::getRangeComboBoxes() const
{
    return rangeComboBoxes;
}

void JumperStatsWindow::setRangeComboBoxes(CompetitionsRangeComboBoxesWidget *newRangeComboBoxes)
{
    rangeComboBoxes = newRangeComboBoxes;
}

void JumperStatsWindow::on_horizontalScrollBar_jumperStatsChartScrollBar_valueChanged(int value)
{
    jumperApperancesChart->scroll(-value * 0.7, 0);
}

void JumperStatsWindow::on_checkBox_stateChanged(int arg1)
{
    emit reportChanged();
    if(arg1 == Qt::Unchecked)
    {
        jumperFormChartView->hide();
        takeoffRatingChartView->hide();
        flightRatingChartView->hide();
    }
    else if(arg1 == Qt::Checked)
    {
        jumperFormChartView->show();
        takeoffRatingChartView->show();
        flightRatingChartView->show();
    }
}

void JumperStatsWindow::saveJumperChartCsv(QString fileName, short chartType)
{
    const auto plots=report().value("plots").toList();if(chartType<0 || chartType>=plots.size())return;
    const auto quote=[](QString value){value.replace("\"","\"\"");return "\""+value+"\"";};
    QByteArray bytes=QString(tr("Numer")+";"+tr("Wartość")+";"+tr("Konkurs")+"\n").toUtf8();
    for(const auto &entry:plots[chartType].toMap().value("points").toList()) {
        const auto point=entry.toMap();
        bytes+=(QString::number(point.value("x").toInt())+";"+QString::number(point.value("y").toDouble(),'f',3)+";"+quote(point.value("label").toString())+"\n").toUtf8();
    }
    QSaveFile file(fileName);
    if(!file.open(QIODevice::WriteOnly) || file.write(bytes)!=bytes.size() || !file.commit())
        QMessageBox::warning(this,tr("Eksport statystyk"),tr("Nie udało się zapisać pliku %1.").arg(fileName));
}
void JumperStatsWindow::on_pushButton_csvExport_clicked()
{
    const auto directory=QFileDialog::getExistingDirectory(this,tr("Eksport statystyk zawodnika"));
    if(directory.isEmpty())return;
    const QStringList files{"positions.csv","judges.csv","form.csv","quality-or-takeoff.csv","distance-or-flight.csv"};
    bool exists=false;for(const auto &name:files)if(QFile::exists(QDir(directory).filePath(name)))exists=true;
    if(exists && QMessageBox::question(this,tr("Eksport statystyk"),tr("Zastąpić istniejące pliki statystyk w tym folderze?"),QMessageBox::Yes|QMessageBox::No,QMessageBox::No)!=QMessageBox::Yes)return;
    for(int i=0;i<files.size();++i)saveJumperChartCsv(QDir(directory).filePath(files[i]),i);
}

void JumperStatsWindow::on_checkBox_mergeCalendars_stateChanged(int arg1)
{
    rangeComboBoxes->setMergeCalendars(arg1);
    rangeComboBoxes->setupComboBoxes();
    fillWindow();
}


void JumperStatsWindow::on_checkBox_withDSQ_stateChanged(int arg1)
{
    fillWindow();
}


QVariantMap JumperStatsWindow::report() const {
    QVariantList plots;bool modern=false;
    for(auto *result:singleResults)for(const auto &jump:result->getJumpsReference())if(!jump.getSimulationV2Data().isEmpty())modern=true;
    const auto context=[](CompetitionSingleResult *result) {
        auto *event=result->getCompetition();if(!event)return QString();
        auto *hill=event->getHill();
        return (hill?hill->getName()+" HS"+QString::number(hill->getHSPoint()):QString())+" · "+event->getScheduledDate().toString("dd.MM.yyyy");
    };
    const QList<QPair<QString,QLineSeries *>> series{
        {tr("Miejsca"),jumperApperancesLineSeries},{tr("Suma not sędziowskich"),judgesPointsLineSeries},
        {tr("Forma"),jumperFormLineSeries},{modern?tr("Jakość skoku"):tr("Ocena wybicia"),takeoffRatingLineSeries},
        {modern?tr("Odległość"):tr("Ocena lotu"),flightRatingLineSeries}};
    for(int metric=0;metric<series.size();++metric) {
        const auto &entry=series[metric];QVariantList points;
        if(modern && metric>=3) {
            for(auto *result:singleResults) {
                int round=0;
                for(const auto &jump:result->getJumpsReference()) {
                    ++round;if(jump.getDSQ() || jump.getDNS())continue;
                    double value=jump.getDistance();
                    if(metric==3) {
                        const auto quality=jump.getSimulationV2Data().value("quality").toObject();if(quality.isEmpty())continue;
                        value=quality.value("overallAndForm").toDouble()+quality.value("hill").toDouble()+quality.value("event").toDouble()+quality.value("random").toDouble()+quality.value("manipulation").toDouble();
                    }
                    points.append(QVariantMap{{"x",points.size()+1},{"y",value},{"label",context(result)+" · "+tr("Skok %1").arg(round)}});
                }
            }
        } else if(entry.second) {
            QStringList labels;
            for(auto *result:singleResults) {
                const auto &jumps=result->getJumpsReference();if(jumps.isEmpty())continue;
                if(metric==0){if(!jumps.first().getDSQ() || ui->checkBox_withDSQ->isChecked())labels.append(context(result));}
                else if(metric==2)labels.append(context(result));
                else {int round=0;for(const auto &jump:jumps){++round;if(!jump.getDSQ())labels.append(context(result)+" · "+tr("Skok %1").arg(round));}}
            }
            int i=0;for(const auto &point:entry.second->pointsVector())
                points.append(QVariantMap{{"x",point.x()},{"y",point.y()},{"label",labels.value(i++)}});
        }
        if(metric==2 && !ui->checkBox->isChecked())points.clear();
        plots.append(QVariantMap{{"name",entry.first},{"unit",metric==0?tr("Miejsce"):metric==1?tr("pkt"):metric==2?tr("Forma"):metric==4 && modern?tr("m"):tr("Ocena")},{"points",points}});
    }
    QVariantList positions, eventFilters;
    for(auto *result:singleResults) {
        if(result->getJumpsReference().isEmpty() || result->getPosition()<1)continue;
        if(result->getJumpsReference().first().getDSQ() && !ui->checkBox_withDSQ->isChecked())continue;
        auto *event=result->getCompetition();if(!event)continue;
        auto *hill=event->getHill();
        positions.append(QVariantMap{{"position",result->getPosition()},{"event",hill?hill->getName()+" HS"+QString::number(hill->getHSPoint()):QString()},
            {"date",event->getScheduledDate().toString("dd.MM.yyyy")},{"kind",event->getLongSerieTypeText()},
            {"points",QLocale().toString(result->getPointsSum(),'f',1)}});
    }
    const auto types=serieTypesCheckBoxes->getSerieTypes();
    for(int type:{CompetitionInfo::Training,CompetitionInfo::TrialRound,CompetitionInfo::Qualifications,CompetitionInfo::Competition})
        eventFilters.append(types.contains(type));

    QVariantList calendarTables;
    if(jumper && save) {
        const auto flag=[](const QString &country) {
            if(country.isEmpty())return QString();
            return AppPaths::flagUrl(country);
        };
        const auto numberText=[](double value) {
            return QLocale().toString(value,'f',value==qRound64(value) ? 0 : 1);
        };
        const QLocale polish(QLocale::Polish,QLocale::Poland);
        auto &seasons=save->getSeasonsReference();
        for(int seasonIndex=seasons.size()-1;seasonIndex>=0;--seasonIndex) {
            auto &season=seasons[seasonIndex];
            QHash<const CompetitionInfo *,FormSnapshot> recordedForms;
            QHash<QDate,FormOnDay> formsByDate;
            for(auto *calendar:season.getCalendarsReference())if(calendar)
                for(auto *event:calendar->getCompetitionsReference()){
                    if(!event || event->getCancelled())continue;
                    const auto snapshot=eventForm(*event,jumper);
                    if(snapshot.form==0)continue;
                    recordedForms.insert(event,snapshot);
                    const auto date=event->getScheduledDate();
                    if(event->getPlayed() && date.isValid())formsByDate[date].include(snapshot);
                }
            const int seasonNumber=season.getSeasonNumber();
            const QString seasonText=seasonNumber>=1000
                ? tr("Sezon %1/%2").arg(seasonNumber).arg(seasonNumber+1)
                : seasonNumber>0 ? tr("Sezon %1").arg(seasonNumber) : tr("Sezon");
            for(auto *calendar:season.getCalendarsReference()) {
                if(!calendar)continue;
                Classification *pointsClassification=nullptr;
                for(auto *classification:calendar->getClassificationsReference())
                    if(classification && classification->getClassificationType()==Classification::Individual) {
                        pointsClassification=classification;
                        break;
                    }
                QVariantList competitions;
                bool hasJumperResult=false, hasForm=false;
                for(auto *competition:calendar->getCompetitionsReference()) {
                    if(!competition || competition->getSerieType()!=CompetitionInfo::Competition || competition->getCancelled())continue;
                    if(competition->getRulesPointer()->getCompetitionType()==CompetitionRules::Team)continue;
                    auto &results=competition->getResultsReference().getResultsReference();
                    if(!competition->getPlayed() && results.isEmpty())continue;
                    CompetitionSingleResult *result=competition->getResultsReference().getResultOfIndividualJumper(jumper);
                    bool disqualified=false, didNotStart=false;
                    if(result) for(const auto &jump:result->getJumpsReference()) {
                        disqualified|=jump.getDSQ();
                        didNotStart|=jump.getDNS();
                    }
                    const bool hasResult=result && result->getPosition()>0 && !disqualified && !didNotStart;
                    if(hasResult || disqualified)hasJumperResult=true;
                    QString status, positionText=QString::fromUtf8("–"), background;
                    if(disqualified) {positionText=QStringLiteral("DSQ");status=tr("Dyskwalifikacja");}
                    else if(didNotStart) {positionText=QStringLiteral("DNS");status=tr("Nie wystartował");}
                    else if(hasResult) positionText=QString::number(result->getPosition());
                    else if(!result && competition->getPlayed()) {
                        CompetitionInfo *qualification=competition->getAdvancementCompetition();
                        if(qualification && qualification->getSerieType()==CompetitionInfo::Qualifications) {
                            CompetitionSingleResult *qualificationResult=qualification->getResultsReference().getResultOfIndividualJumper(jumper);
                            bool qualificationDisqualified=false, qualificationDidNotStart=false;
                            if(qualificationResult) for(const auto &jump:qualificationResult->getJumpsReference()) {
                                if(jump.getDSQ()){qualificationDisqualified=true;break;}
                                if(jump.getDNS())qualificationDidNotStart=true;
                            }
                            if(qualificationResult && !qualificationResult->getJumpsReference().isEmpty()) {
                                if(qualificationDisqualified) {positionText=QStringLiteral("q");status=tr("Dyskwalifikacja w kwalifikacjach");background=QStringLiteral("#FFCFCF");}
                                else if(!qualificationDidNotStart) {positionText=QStringLiteral("q");status=tr("Nie zakwalifikował się");background=QStringLiteral("#BFBFBF");}
                            }
                        }
                    }
                    double points=0;
                    if(hasResult && pointsClassification) {
                        for(const auto &contribution:pointsClassification->contributions(competition))
                            if(contribution.jumper==jumper){points+=contribution.points;break;}
                    }
                    auto *hill=competition->getHill();
                    const QDate date=competition->getScheduledDate();
                    auto snapshot=recordedForms.value(competition);
                    bool formFromOtherEvent=false;
                    if(snapshot.form==0 && date.isValid()){
                        const auto sameDay=formsByDate.constFind(date);
                        if(sameDay!=formsByDate.cend() && sameDay->consistent){
                            snapshot=sameDay->snapshot;
                            formFromOtherEvent=true;
                        }
                    }
                    hasForm|=snapshot.form>0;
                    competitions.append(QVariantMap{
                        {"number",competitions.size()+1},
                        {"position",hasResult && status.isEmpty() ? result->getPosition() : 0},
                        {"positionText",positionText},
                        {"background",background},
                        {"status",status},
                        {"form",snapshot.form>0 ? QVariant(snapshot.form) : QVariant()},
                        {"formRegime",snapshot.regime>=0 ? QVariant(snapshot.regime) : QVariant()},
                        {"formRegimeName",snapshot.regime>=0 ? AutoForm::regimeName(snapshot.regime) : QString()},
                        {"formBonus",snapshot.bonus ? QVariant(*snapshot.bonus) : QVariant()},
                        {"formFromOtherEvent",formFromOtherEvent},
                        {"points",points},
                        {"pointsText",points>0 ? numberText(points) : QString()},
                        {"hill",hill ? hill->getName() : QString()},
                        {"hs",hill ? hill->getHSPoint() : 0},
                        {"country",hill ? hill->getCountryCode() : QString()},
                        {"flag",hill ? flag(hill->getCountryCode()) : QString()},
                        {"date",date.isValid() ? date.toString("dd.MM.yyyy") : QString()},
                        {"weekday",date.isValid() ? polish.toString(date,"dddd") : QString()},
                    });
                }
                if(!hasJumperResult && !hasForm)continue;
                const QString calendarName=calendar->getName();
                const auto *classificationResult=pointsClassification ? pointsClassification->getResultOfIndividualJumper(jumper) : nullptr;
                const double totalPoints=classificationResult ? classificationResult->getPointsSum() : 0;
                calendarTables.append(QVariantMap{
                    {"key",season.getIDStr()+"|"+calendar->getIDStr()},
                    {"label",calendarName.isEmpty() ? seasonText : seasonText+" · "+calendarName},
                    {"season",seasonText},
                    {"calendar",calendarName},
                    {"hasJumperResult",hasJumperResult},
                    {"classification",pointsClassification ? pointsClassification->getName() : QString()},
                    {"totalPoints",totalPoints},
                    {"totalText",pointsClassification ? numberText(totalPoints) : QString()},
                    {"competitions",competitions},
                    {"count",competitions.size()},
                });
            }
        }
    }

    const auto picture=[](QPixmap pixmap) {
        if(pixmap.isNull())return QString();
        pixmap=pixmap.scaled(96,96,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        QByteArray bytes;QBuffer buffer(&bytes);buffer.open(QIODevice::WriteOnly);pixmap.save(&buffer,"PNG");
        return "data:image/png;base64,"+QString::fromLatin1(bytes.toBase64());
    };
    return {{"photo",jumper?picture(jumper->getImagePixmap()):QString()},{"flag",jumper?picture(CountryFlagsManager::getFlagPixmap(jumper->getCountryCode().toLower())):QString()},{"name",jumper?jumper->getNameAndSurname():QString()},{"country",jumper?jumper->getCountryCode():QString()},
        {"best",ui->label_bestPos->text()},{"worst",ui->label_worstPos->text()},{"mean",ui->label_averagePos->text()},
        {"deviation",ui->label_standardDeviation->text()},{"plots",plots},{"positions",positions},{"eventFilters",eventFilters},
        {"calendarTables",calendarTables}};
}

QString JumperStatsWindow::pointDescription() const {return ui->label_chartCompetition->text()+" · "+ui->label_chartStat->text();}
void JumperStatsWindow::previewPoint(int metric,int index) {
    const QList<QLineSeries *> plots{jumperApperancesLineSeries,judgesPointsLineSeries,jumperFormLineSeries,takeoffRatingLineSeries,flightRatingLineSeries};
    if(metric<0 || metric>=plots.size() || !plots[metric] || index<0 || index>=plots[metric]->count())return;
    const auto point=plots[metric]->at(index);
    if(metric==Positions)updateChartCompetitionByJumpDataForJumperApperances(point,true);
    else if(metric==JudgesPoints)updateChartCompetitionByJumpDataForJudges(point,true);
    else if(metric==Form)updateChartCompetitionByJumpDataForForm(point,true);
    else if(metric==TakeoffRating)updateChartCompetitionByJumpDataForTakeoffRating(point,true);
    else updateChartCompetitionByJumpDataForFlightRating(point,true);
    emit pointChanged();
}

void JumperStatsWindow::setEventFilter(int type,bool enabled) {
    const char *name=type==CompetitionInfo::Training?"checkBox_trainings":type==CompetitionInfo::TrialRound?"checkBox_trialRounds":type==CompetitionInfo::Qualifications?"checkBox_qualifications":type==CompetitionInfo::Competition?"checkBox_competitions":nullptr;
    if(name)if(auto *box=serieTypesCheckBoxes->findChild<QCheckBox *>(name))box->setChecked(enabled);
}
