#include "../source/UI/Quick/QuickUi.h"
#include "../source/UI/Seasons/Stats/JumperStatsWindow.h"
#include "../source/UI/mainwindow.h"
#include "../source/global/UserDataPaths.h"
#include "../source/seasons/SimulationSave.h"

#include <QApplication>
#include <QDebug>
#include <QEventLoop>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPointer>
#include <QQuickItem>
#include <QQuickWidget>
#include <QQuickWindow>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <cstdlib>

static void check(bool ok,const char *message)
{
    if(!ok){qCritical()<<message;std::exit(1);}
}

static void wait(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds,&loop,&QEventLoop::quit);
    loop.exec();
}

static QQuickItem *findItem(QQuickItem *parent,const QString &name)
{
    if(parent->objectName()==name)return parent;
    for(auto *child:parent->childItems())
        if(auto *match=findItem(child,name))return match;
    return nullptr;
}

static void click(QQuickWidget *view,QQuickItem *item)
{
    const auto point=item->mapToScene(item->boundingRect().center());
    check(view->rect().contains(point.toPoint()),"clicked control fits in the window");
    QMouseEvent press(QEvent::MouseButtonPress,point,Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
    QMouseEvent release(QEvent::MouseButtonRelease,point,Qt::LeftButton,Qt::NoButton,Qt::NoModifier);
    QApplication::sendEvent(view,&press);
    QApplication::sendEvent(view,&release);
}

static void toggleDiagnostics(QQuickWidget *view)
{
    view->window()->activateWindow();
    view->setFocus();
    wait(40);
    const auto modifiers=Qt::ControlModifier|Qt::AltModifier;
    QKeyEvent press(QEvent::KeyPress,Qt::Key_BracketLeft,modifiers);
    QKeyEvent release(QEvent::KeyRelease,Qt::Key_BracketLeft,modifiers);
    QApplication::sendEvent(view,&press);
    QApplication::sendEvent(view,&release);
    wait(60);
}

int main(int argc,char **argv)
{
    QApplication app(argc,argv);
    app.setOrganizationName("SJ-Sim-Athlete-Statistics-Test");
    app.setApplicationName("Isolated");
    QTemporaryDir directory;
    check(directory.isValid(),"temporary library");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat,QSettings::UserScope,directory.path()+"/settings");
    app.setProperty("sjSimDataRoot",directory.path());
    app.setProperty("sjSimDefaultsRoot",QString::fromLocal8Bit(argv[1])+"/data/defaults");
    QString error;
    check(UserDataPaths::initialize(error),qPrintable(error));

    MainWindow main;
    main.setParentApplication(&app);
    new QuickUi(&main);
    main.resize(820,530);
    main.show();

    SimulationSave save;
    auto *athlete=new Jumper("A","Jumper","POL");
    auto *hill=new Hill;
    save.setJumpers({athlete});
    save.setHills({hill});
    QVector<Season> seasons;
    for(int year : {2026,2027}){
        auto *calendar=new SeasonCalendar("Zima");
        auto *event=new CompetitionInfo(hill);
        CompetitionRules rules;
        rules.setRounds({RoundInfo(1,true)});
        event->setRules(rules);
        event->setPlayed(true);
        JumpData jump(athlete,hill);
        jump.setCompetition(event);
        jump.setDistance(100);
        jump.setPoints(100);
        if(year==2027) {
            jump.setJumperForm(85);
            jump.setSimulationV2Data({{"dailyFormBonus",-15},{"formRegime",0}});
        } else {
            jump.setJumperForm(67);
        }
        event->getResultsReference().addJump(athlete,jump);
        event->getResultsReference().sortInDescendingOrder();
        calendar->setCompetitions({event});
        Season season;
        season.setSeasonNumber(year);
        season.setCalendars({calendar});
        season.setActualCalendar(calendar);
        seasons.append(season);
    }
    save.setSeasons(seasons);
    save.setActualSeason(&save.getSeasonsReference().last());
    JumperStatsWindow stats(&main);
    stats.setSave(&save);
    stats.setJumper(athlete);
    stats.setupComboBox();
    stats.show();
    wait(250);

    auto *bridge=stats.findChild<QuickBridge *>();
    check(bridge && bridge->view() && bridge->view()->rootObject(),"full statistics workspace loads");
    auto *view=bridge->view();
    QPointer<QQuickItem> picker=findItem(view->rootObject(),"athleteStatisticsSeason");
    check(picker && picker->isVisible() && picker->property("count").toInt()==2,"both season choices exist");
    auto *table=findItem(view->rootObject(),"athleteResultsTable");
    check(table,"statistics table exists");
    const auto columnWidth=table->property("cellWidth");
    const auto tableWidth=table->property("tableWidth");
    check(!findItem(table,"athleteDiagnostic-form-0"),"diagnostics are hidden by default");
    toggleDiagnostics(view);
    auto *form=findItem(table,"athleteDiagnostic-form-0");
    auto *regime=findItem(table,"athleteDiagnostic-formRegime-0");
    auto *bonus=findItem(table,"athleteDiagnostic-formBonus-0");
    check(form && form->property("text").toString()=="MX","base form uses the saved correction and abbreviates 100");
    check(regime && regime->property("text").toString()=="0","zero is a valid saved regime");
    check(bonus && bonus->property("text").toString()=="-15","daily bonus retains the sign");
    check(table->property("cellWidth")==columnWidth && table->property("tableWidth")==tableWidth,
          "revealing diagnostics preserves the column widths");
    toggleDiagnostics(view);
    check(!findItem(table,"athleteDiagnostic-form-0") && !findItem(table,"athleteDiagnostic-formRegime-0")
          && !findItem(table,"athleteDiagnostic-formBonus-0"),"turning diagnostics off removes all three rows");
    click(view,picker);
    wait(450);
    check(picker && picker==findItem(view->rootObject(),"athleteStatisticsSeason"),"periodic refresh keeps the selector alive");
    auto *popup=picker->property("popup").value<QObject *>();
    check(popup && popup->property("visible").toBool(),"the popup stays open across refreshes");

    auto *option=findItem(view->quickWindow()->contentItem(),"choiceOption-1");
    check(option && option->isVisible(),"previous season is visible");
    click(view,option);
    wait(450);
    check(picker && picker->property("currentIndex").toInt()==1,"the selected season survives periodic refresh");
    check(!popup->property("visible").toBool(),"the popup closes after selecting a season");
    toggleDiagnostics(view);
    form=findItem(table,"athleteDiagnostic-form-0");
    regime=findItem(table,"athleteDiagnostic-formRegime-0");
    bonus=findItem(table,"athleteDiagnostic-formBonus-0");
    check(form && form->property("text").toString()=="67","older jumps display the form recorded in the result");
    check(regime && regime->property("text").toString()==QString::fromUtf8("–")
          && bonus && bonus->property("text").toString()==QString::fromUtf8("–"),
          "older jumps without metadata have no inferred regime or bonus");
    qInfo()<<"PASS: statistics season selection, diagnostic shortcuts, compact cells and historical form";
}
