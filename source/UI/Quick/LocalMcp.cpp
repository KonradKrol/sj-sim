#include "LocalMcp.h"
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
    auto add=[&](QString name,QString description,Object properties={}){
        list.append(Object{{"name",name},{"description",description},{"inputSchema",Object{
            {"type","object"},{"properties",properties},{"additionalProperties",false},
            {"required",Array::fromStringList(properties.keys())}}}});
    };
    Object revision{{"type","string"}};
    add("calendar_read","Read open calendar events and selection. sortMode: 0 default standings, 1 qualifying source, 2 specific event, 3 specific standings.");
    add("calendar_check","Check date and order conflicts in the open calendar.");
    add("calendar_sort_preview","Propose the start order source for selected events. Player confirms in game.",
        {{"revision",revision},{"source",Object{{"type","string"},{"enum",Array{"default","qualification"}}}}});
    add("start_list_read","Read open individual non-KO start list. Positions are 1-based.");
    add("start_list_preview","Propose ordering selected slots by original position. Include every selected position once, or all if none selected. Player confirms in game.",
        {{"revision",revision},{"positions",Object{{"type","array"},{"items",Object{{"type","integer"},{"minimum",1}}}}}});
    return list;
}
Object callGame(Object params){
    QLocalSocket socket;
    socket.connectToServer(endpoint());
    if(!socket.waitForConnected(1500))return failure("Włącz MCP w ustawieniach Sj.Sima.");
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

QObject *visibleEditor(QString name){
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
Object snapshot(QObject *editor){
    Object data;
    if(auto *calendar=qobject_cast<QuickCalendar *>(editor)){
        calendar->sync();
        Array events;
        for(const auto &row:calendar->events()){
            const auto map=row.toMap();Object event;
            for(auto key:{"id","number","title","date","team","type","selected","played","locked","sortMode","trainings","trial"})
                event[key]=QJsonValue::fromVariant(map.value(key));
            events.append(event);
        }
        data["events"]=events;
        data["hasSource"]=calendar->selection().value("hasQualificationSource").toBool();
    }else if(auto *list=qobject_cast<QuickRoster *>(editor)){
        data["rows"]=Array::fromVariantList(list->mcpRows());
    }
    data["revision"]=QString::fromLatin1(QCryptographicHash::hash(json(data),QCryptographicHash::Sha256).toHex());
    return data;
}
Object handle(Object params){
    const QString name=params["name"].toString();
    const auto args=params["arguments"].toObject();
    const bool calendar=name.startsWith("calendar_");
    const QString panel=calendar?"calendarWorkspace":"rosterWorkspace";
    auto *editor=visibleEditor(panel);
    if(!editor)return failure(calendar?"Otwórz edytor kalendarza.":"Otwórz indywidualną listę startową.");
    const auto data=snapshot(editor);
    if(!calendar && data["rows"].toArray().isEmpty())return failure("Potrzebna jest edytowalna lista indywidualna bez KO.");
    if(name=="calendar_read" || name=="start_list_read")return data;
    if(name=="calendar_check"){
        auto *c=qobject_cast<QuickCalendar *>(editor);
        if(!c)return failure("Brak kalendarza.");
        return {{"warnings",Array::fromVariantList(c->dateWarnings())}};
    }
    if(pending || QApplication::activeModalWidget())return failure("Zamknij bieżące okno dialogowe.");
    if(args["revision"]!=data["revision"])return failure("Odczytaj ponownie dane i zaznaczenie.");
    QStringList preview;
    std::function<void()> apply;
    if(name=="calendar_sort_preview"){
        auto *c=qobject_cast<QuickCalendar *>(editor);
        const auto source=args["source"].toString();
        const int mode=source=="qualification"?1:0;
        if(!c || (!mode && source!="default") || (mode && !data["hasSource"].toBool()))
            return failure("Niedostępne źródło sortowania.");
        for(auto v:data["events"].toArray()){
            auto e=v.toObject();
            if(!e["selected"].toBool())continue;
            if(e["locked"].toBool())return failure("Wybrano zablokowane wydarzenie.");
            if(e["sortMode"].toInt()!=mode)preview<<QString("%1. %2  %3  →  %4").arg(e["number"].toInt())
                .arg(e["title"].toString(),e["date"].toString(),mode?"Źródło kwalifikacji":"Pierwsza pasująca klasyfikacja");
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
            if(src!=dest)preview<<QString("%1. %2  →  %3").arg(dest+1).arg(rows[dest].toObject()["name"].toString(),rows[src].toObject()["name"].toString());
        }
        apply=[r,order]{r->mcpOrder(order);};
    }else return failure("Nieznane narzędzie.");
    if(preview.isEmpty())return failure("Brak zmian. Sprawdź zaznaczenie.");
    auto *dlg=new QDialog(QApplication::activeWindow());pending=dlg;
    dlg->setAttribute(Qt::WA_DeleteOnClose);dlg->setWindowTitle("Sj.Sim · Propozycja AI");
    auto *layout=new QVBoxLayout(dlg);
    layout->addWidget(new QLabel(calendar?"Sortowanie list startowych":"Kolejność startowa",dlg));
    auto *details=new QPlainTextEdit(dlg);details->setReadOnly(true);details->setPlainText(preview.join("\n"));layout->addWidget(details);
    auto *buttons=new QDialogButtonBox(dlg);layout->addWidget(buttons);
    auto *accept=buttons->addButton("Zastosuj",QDialogButtonBox::AcceptRole);
    auto *cancel=buttons->addButton("Odrzuć",QDialogButtonBox::RejectRole);cancel->setDefault(true);
    QObject::connect(cancel,&QPushButton::clicked,dlg,&QDialog::reject);
    QObject::connect(editor,&QObject::destroyed,dlg,&QDialog::reject);
    QObject::connect(accept,&QPushButton::clicked,dlg,[=]{
        dlg->accept();
        if(visibleEditor(panel)!=editor || snapshot(editor)!=data){
            QMessageBox::information(nullptr,"Sj.Sim","Dane zmieniły się. Poproś o nowy podgląd.");return;
        }
        apply();
    });
    dlg->resize(520,360);dlg->open();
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
    auto *dlg=new QDialog(parent);
    dlg->setAttribute(Qt::WA_DeleteOnClose);dlg->setWindowTitle("Sj.Sim · MCP");
    auto *layout=new QVBoxLayout(dlg);
    auto *allow=new QCheckBox("Udostępniaj otwarty edytor do zamknięcia gry",dlg);
    allow->setChecked(server);layout->addWidget(allow);
    auto *note=new QLabel("Lokalne aplikacje mogą odczytać kalendarz i listę startową. Klient AI może wysłać te dane do swojego dostawcy. Każdą zmianę zatwierdzasz w grze.",dlg);
    note->setWordWrap(true);layout->addWidget(note);
    auto *row=new QHBoxLayout;layout->addLayout(row);
    auto *status=new QLabel("Wybierz zainstalowany program. Połączenie dodajesz raz.",dlg);
    status->setTextFormat(Qt::PlainText);status->setWordWrap(true);layout->addWidget(status);
    QObject::connect(allow,&QCheckBox::toggled,dlg,[=](bool on){
        if(!on){if(pending)pending->reject();delete server;server=nullptr;}
        else if(!start()){allow->setChecked(false);status->setText("Nie udało się uruchomić MCP. Sprawdź, czy działa druga kopia gry.");}
    });
    const auto exe=QCoreApplication::applicationFilePath();
    for(bool codex:{true,false}){
        auto *button=new QPushButton(codex?"Dodaj do Codexa":"Dodaj do Claude Code",dlg);row->addWidget(button);
        QObject::connect(button,&QPushButton::clicked,dlg,[=]{
            allow->setChecked(true);if(!server)return;
            auto *proc=new QProcess(dlg);
            QStringList args{"mcp","add"};
            if(!codex)args<<"--scope"<<"user"<<"--transport"<<"stdio";
            args<<"sj-sim"<<"--"<<exe<<"--mcp";
            button->setEnabled(false);status->setText("Łączenie…");
            QObject::connect(proc,&QProcess::errorOccurred,dlg,[=](QProcess::ProcessError){
                button->setEnabled(true);status->setText("Nie udało się uruchomić klienta. Skopiuj konfigurację MCP.");
            });
            QObject::connect(proc,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),dlg,[=](int code,QProcess::ExitStatus){
                button->setEnabled(true);
                status->setText(code==0?"Gotowe. Uruchom klienta ponownie i otwórz kalendarz lub listę startową.":QString::fromUtf8(proc->readAllStandardError()).left(240));
                proc->deleteLater();
            });
            proc->start(codex?"codex":"claude",args);
        });
    }
    auto *copy=new QPushButton("Kopiuj konfigurację MCP (JSON)",dlg);layout->addWidget(copy);
    QObject::connect(copy,&QPushButton::clicked,dlg,[=]{
        QApplication::clipboard()->setText(QString::fromUtf8(json({{"mcpServers",Object{{"sj-sim",Object{{"command",exe},{"args",Array{"--mcp"}}}}}}})));
        status->setText("Skopiowano. Wklej wpis w konfiguracji klienta MCP i włącz udostępnianie.");
    });
    dlg->resize(480,220);dlg->open();
}
}
