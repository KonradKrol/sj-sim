#include "LocalMcp.h"
#include "McpClients.h"
#include "McpSeason.h"
#include "McpCalendar.h"
#include "QuickUi.h"
#include "../EditorWidgets/KOSystem/KOGroupsListView.h"
#include "QuickView.h"
#include <QQmlContext>
#include <QQmlEngine>
#include "QuickRoster.h"
#include "QuickCalendar.h"
#include <QtWidgets>
#include <QQuickWidget>
#include <QQuickItem>
#include <QLocalServer>
#include <QLocalSocket>
#include <QJSValue>
#include <iostream>

namespace LocalMcp {
namespace {
using Object=QJsonObject;
using Array=QJsonArray;
constexpr int limit=1024*1024;
QString endpoint(){
    return "sj-sim-"+QString::fromLatin1(QCryptographicHash::hash(QDir::homePath().toUtf8(),QCryptographicHash::Sha256).toHex().left(16));
}
QByteArray json(Object obj){return QJsonDocument(obj).toJson(QJsonDocument::Compact);}
Object failure(QString message){return {{"error",message}};}
Array tools(){
    Array list;
    auto add=[&](QString name,QString description,Object properties={},QStringList optional={}){
        auto required=properties.keys();for(const auto &key:optional)required.removeAll(key);
        list.append(Object{{"name",name},{"description",description},{"inputSchema",Object{
            {"type","object"},{"properties",properties},{"additionalProperties",false},
            {"required",Array::fromStringList(required)}}}});
    };
    Object revision{{"type","string"}};
    add("calendar_read","Read open calendar events and selection. sortMode: 0 default standings, 1 qualifying source, 2 specific event, 3 specific standings.");
    add("calendar_check","Check date and order conflicts in the open calendar.");
    add("calendar_sort_preview","Propose the start order source for selected events. Player confirms in game.",
        {{"revision",revision},{"source",Object{{"type","string"},{"enum",Array{"default","qualification"}}}}});
    add("start_list_read","Read open individual non-KO start list. Positions are 1-based.");
    add("start_list_preview","Propose ordering selected slots by original position. Include every selected position once, or all if none selected. Player confirms in game.",
        {{"revision",revision},{"positions",Object{{"type","array"},{"items",Object{{"type","integer"},{"minimum",1}}}}}});
    const Object text{{"type","string"}},number{{"type","number"}},integer{{"type","integer"}};
    const Object ids{{"type","array"},{"items",text}};
    const Object boolean{{"type","boolean"}};
    Object fields{{"op",Object{{"type","string"},{"enum",Array{"add","edit","move","remove","rename","roster","defaultRule","bib","priority"}}}},
        {"id",text},{"before",text},{"name",text},{"color",text},{"classes",ids},{"hill",integer},{"rules",integer},{"type",text},
        {"date",text},{"trainings",integer},{"trainingDates",ids},{"trial",boolean},{"trialDate",text},{"trainingRules",integer},
        {"trialRules",integer},{"source",text},{"sortMode",integer},{"sortId",text}};
    add("edit_calendar","Preview one undoable batch for the open calendar. Use calendar_read revision and IDs. "
        "add: unique id starting new, zero-based hill, 1-based rules, ISO date, optional before event ID (else append). "
        "edit by id. type competition/qualification. trainings 0..30, trial boolean. source is earlier event or classification ID (empty clears). "
        "sortMode 0 default, 1 qualification source, 2 event, 3 classification (2/3 need sortId). classes replaces linked classification IDs. "
        "move id before another ID or to end. remove by id. rename calendar (omit id) or class (id). roster id or empty. "
        "priority: classes in priority order. bib: classification id and color #RRGGBB or empty. "
        "defaultRule: id competition, teamCompetition, qualifications, trial, training or teamTrial and rules index (0 reset).",
        {{"revision",revision},{"operations",Object{{"type","array"},{"items",Object{{"type","object"},{"properties",fields},
          {"required",Array{"op"}},{"additionalProperties",false}}}}}});
    add("season_read","Read the open season, next date, athlete IDs, visible forms and scheduled changes.");
    add("form_plan_preview","Schedule one action per athlete per day. Use date YYYY-MM-DD or days from next event. Same date replaces the existing entry. exact needs value 1..100. Use remove to cancel.",
        {{"revision",revision},{"changes",Object{{"type","array"},{"items",Object{{"type","object"},
            {"properties",Object{{"id",text},{"date",text},{"days",integer},{"value",integer},
             {"action",Object{{"type","string"},{"enum",Array{"rise","fall","crisis","peak","exact","surge","slump","remove"}}}}}},
             {"required",Array{"id","action"}},{"additionalProperties",false}}}}}});
    add("athlete_compare","Compare individual results of 1-20 athletes from season_read. Defaults to competitions this season. type: competition, qualification, training, trial or all. Filter by calendar name or K. details adds results per event.",
        {{"ids",ids},{"season",integer},{"calendar",text},{"minK",number},{"maxK",number},{"type",text},{"details",Object{{"type","boolean"}}}},
        {"season","calendar","minK","maxK","type","details"});
    add("ko_read","Read the open KO editor, group membership and countries.");
    add("ko_preview","Replace the order in open KO groups. Send nested arrays of athlete IDs, preserving group sizes and all entrants exactly once.",
        {{"revision",revision},{"groups",Object{{"type","array"},{"items",ids}}}});
    return list;
}
Object callGame(Object params){
    QLocalSocket socket;
    socket.connectToServer(endpoint());
    if(!socket.waitForConnected(1500))return failure("W ustawieniach Sj.Sima otwórz „Połączenia z aplikacjami” i udostępnij edytor.");
    socket.write(json(params)+"\n");
    if(!socket.waitForBytesWritten(2000))return failure(socket.errorString());
    while(!socket.canReadLine()){
        if(!socket.waitForReadyRead(5000))return failure("Brak odpowiedzi gry.");
    }
    return QJsonDocument::fromJson(socket.readLine()).object();
}
Object respond(Object request){
    const QString method=request["method"].toString();
    Object response{{"jsonrpc","2.0"},{"id",request["id"]}},result;
    if(method=="initialize"){
        auto version=request["params"].toObject()["protocolVersion"].toString();
        if(!QStringList{"2024-11-05","2025-03-26","2025-06-18","2025-11-25"}.contains(version))version="2025-11-25";
        result={{"protocolVersion",version},{"capabilities",Object{{"tools",Object{}}}},
            {"serverInfo",Object{{"name","sj-sim"},{"version","1.0"}}}};
    }else if(method=="tools/list")result={{"tools",tools()}};
    else if(method=="tools/call"){
        auto data=callGame(request["params"].toObject());
        result={{"isError",data.contains("error")},{"content",Array{Object{{"type","text"},{"text",QString::fromUtf8(json(data))}}}}};
    }else if(method!="ping"){
        response["error"]=Object{{"code",-32601},{"message","Method not found"}};
        return response;
    }
    response["result"]=result;
    return response;
}

QuickBridge *activePage(){
    for(auto *w:QApplication::topLevelWidgets())if(w->isVisible())
        if(auto *nav=w->findChild<QuickUi *>())return nav->current();
    return nullptr;
}
QObject *visibleEditor(QString name){
    if(name=="season"){
        auto *page=activePage();
        auto *window=page?qobject_cast<SimulationSaveManagerWindow *>(page->parent()):nullptr;
        return window && window->getSimulationSave() && window->getSimulationSave()->getActualSeason()?window:nullptr;
    }
    QObject *found=nullptr;
    for(QWidget *widget:QApplication::allWidgets()){
        auto *view=qobject_cast<QQuickWidget *>(widget);
        if(!view || !view->isVisible() || !view->rootObject())continue;
        for(auto *item:view->rootObject()->findChildren<QQuickItem *>(name)){
            if(!item->isVisible())continue;
            const auto v=item->property("backend");
            auto *obj=v.value<QObject *>();
            if(!obj)obj=v.value<QJSValue>().toQObject();
            if(found && found!=obj)return nullptr;
            found=obj;
        }
    }
    return found;
}
QLocalServer *server=nullptr;
QPointer<QDialog> pending;
bool start();

class McpDialog final : public QDialog {
    Q_OBJECT
public:
    explicit McpDialog(QWidget *parent):QDialog(parent){
        setProperty("sjQuickUtility",true);
        setAttribute(Qt::WA_DeleteOnClose);
        setWindowTitle("Sj.Sim");
    }
    bool present(const QString &file,const QVariantList &changes={},bool calendar=false,QString title={},QString column={}){
        for(auto *w:QApplication::allWidgets()){
            auto *page=qobject_cast<QQuickWidget *>(w);
            if(!page || !page->isVisible() || page->objectName()!="sjQuickView")continue;
            auto *view=new QQuickWidget(page->engine(),this);
            view->setResizeMode(QQuickWidget::SizeRootObjectToView);
            auto *context=new QQmlContext(page->engine()->rootContext(),view);
            context->setObjectName("quickViewContext");
            context->setContextProperty("mcpDialog",this);
            context->setContextProperty("changes",changes);
            context->setContextProperty("calendarChanges",calendar);
            context->setContextProperty("reviewTitle",!title.isEmpty()?title:calendar?tr("Sortowanie list startowych"):tr("Kolejność startowa"));
            context->setContextProperty("firstColumn",!column.isEmpty()?column:calendar?tr("Wydarzenie"):tr("Pozycja"));
            QuickView::load(view,QUrl("qrc:/ui/"+file+".qml"));
            auto *item=view->rootObject();
            if(!item)break;
            auto *layout=new QVBoxLayout(this);
            layout->setContentsMargins(0,0,0,0);
            layout->addWidget(view);
            const auto bounds=parentWidget()?parentWidget()->size():QSize(840,720);
            resize(QSize(qCeil(item->implicitWidth()),qCeil(item->implicitHeight())).boundedTo(bounds));
            open();
            return true;
        }
        deleteLater();
        return false;
    }
    Q_INVOKABLE bool sharing() const { return server!=nullptr; }
    Q_INVOKABLE bool share(bool on){
        if(on)return start();
        if(pending)pending->reject();
        delete server;server=nullptr;
        return false;
    }
    Q_INVOKABLE void copyConfig(){
        QApplication::clipboard()->setText(QString::fromUtf8(QJsonDocument(Clients::config()).toJson()));
    }
    Q_INVOKABLE bool installed(bool codex) const {
        return Clients::configure(codex?Clients::codexFolder():Clients::claudeFolder(),codex,false)==Clients::Ready;
    }
    Q_INVOKABLE void install(const QString &client){
        if(client=="desktop" || client=="codex"){
            const bool codex=client=="codex";
            const auto result=Clients::configure(codex?Clients::codexFolder():Clients::claudeFolder(),codex,true);
            if(result==Clients::Ready){emit configured(client,{});return;}
            if(result!=Clients::Missing || !codex || QStandardPaths::findExecutable("codex").isEmpty()){
                QString error;
                switch(result){
                case Clients::Missing:error=tr("Otwórz najpierw aplikację na tym komputerze i spróbuj ponownie.");break;
                case Clients::Conflict:error=tr("Wpis sj-sim już istnieje. Sprawdź jego ścieżkę w ustawieniach aplikacji.");break;
                case Clients::Invalid:error=tr("Nie można odczytać ustawień aplikacji. Plik pozostał bez zmian.");break;
                default:error=tr("Nie udało się zapisać ustawień. Sprawdź uprawnienia do pliku.");break;
                }
                emit configured(client,error);
                return;
            }
        }
        QStringList args{"mcp","add"};
        if(client=="code")args<<"--scope"<<"user"<<"--transport"<<"stdio";
        if(client=="gemini")args<<"--scope"<<"user"<<"sj-sim"<<Clients::command()<<"--"<<"--mcp";
        else args<<"sj-sim"<<"--"<<Clients::command()<<"--mcp";
        auto *proc=new QProcess(this);
        connect(proc,&QProcess::errorOccurred,this,[=](QProcess::ProcessError error){
            if(error==QProcess::FailedToStart){
                emit configured(client,tr("Nie znaleziono programu. Zainstaluj go lub skopiuj konfigurację ręczną."));
                proc->deleteLater();
            }
        });
        connect(proc,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[=](int code,QProcess::ExitStatus status){
            const auto detail=QString::fromUtf8(proc->readAllStandardError()).trimmed().left(200);
            emit configured(client,code==0 && status==QProcess::NormalExit?QString():
                (detail.isEmpty()?tr("Nie udało się dodać gry. Sprawdź ustawienia programu."):detail));
            proc->deleteLater();
        });
        proc->start(client=="gemini"?"gemini":client=="code"?"claude":"codex",args);
    }
signals:
    void configured(QString client,QString error);
};

Object snapshot(QObject *editor){
    Object data;
    if(auto *calendar=qobject_cast<QuickCalendar *>(editor)){
        calendar->sync();
        data=McpCalendar(*calendar).read();
    }else if(auto *list=qobject_cast<QuickRoster *>(editor)){
        data["rows"]=Array::fromVariantList(list->mcpRows());
    }
    else if(auto *season=qobject_cast<SimulationSaveManagerWindow *>(editor)){
        data=McpSeason::read(*season->getSimulationSave());
    }else if(auto *ko=qobject_cast<KOGroupsListView *>(editor)){
        if(!ko->isEnabled() || !ko->getKOGroups())return {};
        Array groups;
        for(const auto &g:*ko->getKOGroups()){
            Array group;
            for(auto *j:g.getJumpers()){
                if(!j)return {};
                group.append(Object{{"id",j->getIDStr()},{"name",j->getNameAndSurname()},{"country",j->getCountryCode()}});
            }
            groups.append(group);
        }
        data["groups"]=groups;
    }
    data["revision"]=QString::fromLatin1(QCryptographicHash::hash(json(data),QCryptographicHash::Sha256).toHex());
    return data;
}
Object handle(Object params){
    const QString name=params["name"].toString();
    const auto args=params["arguments"].toObject();
    const bool calendar=name.startsWith("calendar_") || name=="edit_calendar";
    const bool season=name=="season_read" || name=="form_plan_preview" || name=="athlete_compare";
    const bool ko=name.startsWith("ko_");
    const QString panel=calendar?"calendarWorkspace":season?"season":ko?"koGroupsWorkspace":"rosterWorkspace";
    auto *editor=visibleEditor(panel);
    if(!editor)return failure(calendar?"Otwórz edytor kalendarza.":season?"Otwórz przegląd sezonu.":ko?"Otwórz edytor grup KO.":"Otwórz indywidualną listę startową.");
    const auto data=snapshot(editor);
    if(ko && data["groups"].toArray().isEmpty())return failure("Brak edytowalnych grup KO.");
    if(!season && !ko && !calendar && data["rows"].toArray().isEmpty())return failure("Potrzebna jest edytowalna lista indywidualna bez KO.");
    if(name=="calendar_read" || name=="start_list_read" || name=="season_read" || name=="ko_read")return data;
    if(name=="athlete_compare")return McpSeason::compare(*static_cast<SimulationSaveManagerWindow *>(editor)->getSimulationSave(),args);
    if(name=="calendar_check"){
        auto *c=qobject_cast<QuickCalendar *>(editor);
        if(!c)return failure("Brak kalendarza.");
        return {{"warnings",Array::fromVariantList(c->dateWarnings())}};
    }
    if(pending || QApplication::activeModalWidget())return failure("Zamknij bieżące okno dialogowe.");
    if(args["revision"]!=data["revision"])return failure("Odczytaj ponownie dane i zaznaczenie.");
    QVariantList preview;
    std::function<void()> apply;
    QString title,column;
    if(name=="edit_calendar"){
        auto *c=static_cast<QuickCalendar *>(editor);
        auto draft=std::make_shared<McpCalendar>(*c);
        draft->read();
        const auto error=draft->stage(args["operations"].toArray(),preview);
        if(!error.isEmpty())return failure(error);
        title=McpDialog::tr("Zmiany w kalendarzu");column=McpDialog::tr("Ustawienie");
        apply=[draft]{draft->apply();};
    }else if(name=="form_plan_preview"){
        auto *manager=static_cast<SimulationSaveManagerWindow *>(editor);
        auto plans=manager->getSimulationSave()->formEngine().plans;
        const auto error=McpSeason::plan(data,args["changes"].toArray(),plans,preview);
        if(!error.isEmpty())return failure(error);
        title=McpDialog::tr("Plan zmian formy");column=McpDialog::tr("Skoczek i data");
        apply=[manager,plans]{manager->getSimulationSave()->formEngine().plans=plans;};
    }else if(name=="ko_preview"){
        auto *list=static_cast<KOGroupsListView *>(editor);
        auto &groups=*list->getKOGroups();
        const auto proposed=args["groups"].toArray();
        if(groups.size()!=proposed.size())return failure("Nieprawidłowa liczba grup.");
        QHash<QString,Jumper *> pool;
        for(const auto &g:groups)for(auto *j:g.getJumpers())pool.insert(j->getIDStr(),j);
        QVector<QVector<QString>> order;
        for(int i=0;i<groups.size();++i){
            const auto group=proposed.at(i).toArray();
            const auto current=groups[i].getJumpers();
            if(group.size()!=current.size())return failure("Nieprawidłowa wielkość grupy.");
            QVector<QString> ids;
            for(int j=0;j<current.size();++j){
                const auto id=group.at(j).toString();auto *athlete=pool.take(id);
                if(!athlete)return failure("Powtórzony lub nieznany zawodnik.");
                ids<<id;
                if(current[j]!=athlete)preview<<QVariantMap{{"label",McpDialog::tr("Grupa %1 · %2").arg(i+1).arg(j+1)},
                    {"before",current[j]->getNameAndSurname()},{"after",athlete->getNameAndSurname()}};
            }
            order<<ids;
        }
        title=McpDialog::tr("Grupy KO");column=McpDialog::tr("Miejsce");
        apply=[list,order]{
            auto &groups=*list->getKOGroups();
            QHash<QString,Jumper *> athletes;
            for(const auto &g:groups)for(auto *j:g.getJumpers())athletes.insert(j->getIDStr(),j);
            for(int i=0;i<order.size();++i)for(int j=0;j<order[i].size();++j)
                groups[i].getJumpersReference()[j]=athletes.value(order[i][j]);
            for(auto *card:list->findChildren<KOGroupInfoWidget *>())card->updateWidget();
            if(auto *page=activePage())page->refresh();
        };
    }else if(name=="calendar_sort_preview"){
        auto *c=qobject_cast<QuickCalendar *>(editor);
        const auto source=args["source"].toString();
        const int mode=source=="qualification"?1:0;
        if(!c || (!mode && source!="default") || (mode && !data["hasSource"].toBool()))
            return failure("Niedostępne źródło sortowania.");
        for(auto v:data["events"].toArray()){
            auto e=v.toObject();
            if(!e["selected"].toBool())continue;
            if(e["locked"].toBool())return failure("Wybrano zablokowane wydarzenie.");
            const QStringList sources{McpDialog::tr("Pierwsza pasująca klasyfikacja"),McpDialog::tr("Źródło kwalifikacji"),
                                      McpDialog::tr("Wybrany konkurs"),McpDialog::tr("Wybrana klasyfikacja")};
            const int previous=e["sortMode"].toInt();
            if(previous!=mode)preview<<QVariantMap{{"label",QString("%1. %2  %3").arg(e["number"].toInt()).arg(e["title"].toString(),e["date"].toString())},
                                                   {"before",sources.value(previous)},{"after",sources.at(mode)}};
        }
        apply=[c,mode]{c->update({{"sortMode",mode}});};
    }else if(name=="start_list_preview"){
        auto *r=qobject_cast<QuickRoster *>(editor);
        if(!r)return failure("Brak listy.");
        const Array rows=data["rows"].toArray(),positions=args["positions"].toArray();
        QVector<int> order,chosen;
        for(int i=0;i<rows.size();++i){order<<i;if(rows[i].toObject()["selected"].toBool())chosen<<i;}
        if(chosen.isEmpty())chosen=order;
        if(chosen.size()!=positions.size())return failure("Podaj wszystkie wybrane pozycje.");
        QSet<int> allowed(chosen.cbegin(),chosen.cend());
        for(int i=0;i<chosen.size();++i){
            const int dest=chosen[i],src=positions[i].toInt(0)>0?positions[i].toInt()-1:-1;
            if(!allowed.remove(src))return failure("Powtórzona lub niedostępna pozycja.");
            order[dest]=src;
            if(src!=dest)preview<<QVariantMap{{"label",QString::number(dest+1)+"."},
                {"before",rows[dest].toObject()["name"].toString()},{"after",rows[src].toObject()["name"].toString()}};
        }
        apply=[r,order]{r->mcpOrder(order);};
    }else return failure("Nieznane narzędzie.");
    if(preview.isEmpty())return failure("Brak zmian. Sprawdź zaznaczenie.");
    auto *dlg=new McpDialog(QApplication::activeWindow());
    if(!dlg->present("McpReview",preview,calendar || ko || season,title,column))return failure("Nie udało się otworzyć podglądu.");
    pending=dlg;
    QObject::connect(editor,&QObject::destroyed,dlg,&QDialog::reject);
    QObject::connect(dlg,&QDialog::accepted,editor,[=]{
        if(visibleEditor(panel)!=editor || snapshot(editor)!=data){
            QMessageBox::information(nullptr,"Sj.Sim","Dane zmieniły się. Poproś o nowy podgląd.");return;
        }
        apply();
    });

    return {{"status","pending_player_confirmation"},{"changes",preview.size()}};
}
bool start(){
    if(server)return true;
    auto *listener=new QLocalServer(qApp);
    listener->setSocketOptions(QLocalServer::UserAccessOption);
    if(!listener->listen(endpoint())){
        QLocalSocket probe;probe.connectToServer(endpoint());
        if(probe.waitForConnected(200) || probe.error()!=QLocalSocket::ConnectionRefusedError ||
            !QLocalServer::removeServer(endpoint()) || !listener->listen(endpoint())){
            delete listener;return false;
        }
    }
    server=listener;
    QObject::connect(listener,&QLocalServer::newConnection,listener,[listener]{
        while(auto *s=listener->nextPendingConnection()){
            s->setReadBufferSize(limit);
            QObject::connect(s,&QLocalSocket::disconnected,s,&QObject::deleteLater);
            QTimer::singleShot(5000,s,&QLocalSocket::abort);
            auto read=[s]{
                if(!s->canReadLine())return;
                const auto request=QJsonDocument::fromJson(s->readLine()).object();
                s->write(json(handle(request))+"\n");s->disconnectFromServer();
            };
            QObject::connect(s,&QLocalSocket::readyRead,s,read);read();
        }
    });
    return true;
}
}
int run(int argc,char **argv){
    QCoreApplication app(argc,argv);
    std::string line;
    while(std::getline(std::cin,line)){
        if(line.size()>limit)continue;
        const Object request=QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
        if(!request.contains("id"))continue;
        std::cout<<json(respond(request)).toStdString()<<std::endl;
    }
    return 0;
}
void setup(QWidget *parent){
    auto *dlg=new McpDialog(parent);
    if(!dlg->present("McpSetup"))QMessageBox::warning(parent,"Sj.Sim",McpDialog::tr("Nie można otworzyć ustawień połączenia."));
}
}

#include "LocalMcp.moc"
