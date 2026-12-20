#include "../global/AppPaths.h"
#include "../global/ResourceBundle.h"
#include "../UI/Library/ResourceLibraryWindow.h"
#include "HillStudioController.h"
#include "../simulation-v2/ProfilePackRepository.h"
#include "../simulation-v2/SimulationCatalog.h"
#include "../global/GlobalDatabase.h"
#include "../global/CountryCodes.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QFileDialog>
#include <QWidget>
#include <QUuid>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <algorithm>
#include <utility>

namespace {
QString uuid(){return QUuid::createUuid().toString(QUuid::WithoutBraces);}
QJsonObject emptyPack(const QString &name){return {{"format","sj-sim-hill-pack"},{"version",1},{"id",uuid()},{"name",name},{"profiles",QJsonArray()}};}
bool writeJson(const QString &file,const QJsonObject &pack){QSaveFile out(file);const auto bytes=QJsonDocument(pack).toJson(QJsonDocument::Indented);return bytes.size()<=20*1024*1024 && out.open(QIODevice::WriteOnly) && out.write(bytes)==bytes.size() && out.commit();}
QString title(const QJsonObject &p){return p["name"].toString().trimmed().isEmpty()?QObject::tr("Nowa skocznia"):p["name"].toString();}
}
HillStudioController::HillStudioController(QObject *parent,const QString &root)
    : HillStudioController(parent,root,SimulationV2::ProfilePackRepository(SimulationV2::ProfilePackKind::Hills,
        root.isEmpty()?SimulationV2::CatalogPaths::defaults().hills:root).load())
{}

HillStudioController::HillStudioController(QObject *parent,const QString &root,const SimulationV2::ProfilePackListing &loaded)
    : QObject(parent),m_root(root.isEmpty()?SimulationV2::CatalogPaths::defaults().hills:root)
{
    connect(this,&HillStudioController::changed,this,&HillStudioController::perksChanged);
    connect(this,&HillStudioController::changed,this,&HillStudioController::historyChanged);
    connect(this,&HillStudioController::changed,this,&HillStudioController::statusChanged);
    m_packs=loaded.packs;m_message=loaded.issues.join('\n');
    if(m_packs.isEmpty())m_packs.append(emptyPack(tr("Moje skocznie")));
    if(!currentPack()["profiles"].toArray().isEmpty())m_selected=0;
}
QJsonObject HillStudioController::currentPack()const{return m_packs.value(m_pack);}
QString HillStudioController::packName()const{return currentPack()["name"].toString();}
QVariantList HillStudioController::selectedPerks()const {const auto entries=currentPack()["profiles"].toArray();return m_selected>=0 && m_selected<entries.size()?entries[m_selected].toObject()["perks"].toArray().toVariantList():QVariantList();}
double HillStudioController::realHs()const {const auto entries=currentPack()["profiles"].toArray();HillProfile hill;QString error;return m_selected>=0 && m_selected<entries.size() && HillProfile::fromJson(entries[m_selected].toObject(),hill,error)?hill.realHs():0;}
void HillStudioController::status(const QString &value){m_message=value;notifyChanged(false);}
QString HillStudioController::message() const
{
    const auto writeError=m_writeQueue?m_writeQueue->error(SimulationV2::ProfilePackKind::Hills):QString();
    if(!writeError.isEmpty())return writeError;
    if(m_writeQueue && m_writeQueue->saving(SimulationV2::ProfilePackKind::Hills))return tr("Zapisywanie paczki…");
    return m_message;
}
void HillStudioController::setWriteQueue(SimulationV2::ProfilePackWriteQueue *queue)
{
    m_writeQueue=queue;
    connect(queue,&SimulationV2::ProfilePackWriteQueue::statusChanged,this,&HillStudioController::statusChanged);
}
bool HillStudioController::validatePack(const QJsonObject &pack,QString &error)const{
    return SimulationV2::ProfilePackRepository(SimulationV2::ProfilePackKind::Hills,m_root).validate(pack,error);
}
bool HillStudioController::persist(const QJsonObject &pack,QString &error,bool validate,bool immediate)const{
    const SimulationV2::ProfilePackRepository repository(SimulationV2::ProfilePackKind::Hills,m_root);
    return m_writeQueue && !immediate?m_writeQueue->enqueue(repository,pack,error,validate):repository.save(pack,error,validate);
}
bool HillStudioController::commit(const QJsonObject &pack,int selection,const QString &message,bool perksOnly){
    if(pack==currentPack()){m_selected=selection;return true;}
    QString error;if(!persist(pack,error,!perksOnly)){status(error);return false;}
    m_undo.append(QJsonObject{{"pack",currentPack()},{"selection",m_selected}});if(m_undo.size()>100)m_undo.removeFirst();m_redo.clear();m_packs[m_pack]=pack;m_selected=selection;m_message=message.isEmpty()?tr("Zapisano"):message;if(perksOnly){m_listView.reset();m_profileView.reset();emit perksChanged();emit historyChanged();emit statusChanged();}else notifyChanged();return true;
}
QVariantList HillStudioController::packs()const{QVariantList rows;for(const auto &p:m_packs)rows.append(QVariantMap{{"name",p["name"].toString()},{"count",p["profiles"].toArray().size()}});return rows;}
QVariantList HillStudioController::profiles()const
{
    if(m_listView)return *m_listView;
    QVariantList rows;
    QHash<QString,QString> flags;
    const auto values=currentPack()["profiles"].toArray();
    rows.reserve(values.size());
    for(int i=0;i<values.size();++i){
        const auto object=values[i].toObject();
        auto profile=object.toVariantMap();
        const auto country=profile["country"].toString();
        auto flag=flags.constFind(country);
        if(flag==flags.cend())flag=flags.insert(country,AppPaths::flagUrl(country));
        profile["label"]=title(object);
        profile["index"]=i;
        profile["flag"]=flag.value();
        rows.append(profile);
    }
    m_listView=std::move(rows);
    return *m_listView;
}
QVariantMap HillStudioController::profile()const
{
    if(m_profileView)return *m_profileView;
    const auto values=currentPack()["profiles"].toArray();
    if(m_selected<0 || m_selected>=values.size())return {};
    const auto object=values[m_selected].toObject();
    HillProfile hill;
    QString error;
    if(!HillProfile::fromJson(object,hill,error))return {};
    auto profile=object.toVariantMap();
    profile["tailwindPoints"]=hill.tailwindPoints;
    profile["label"]=title(object);
    profile["realHs"]=hill.realHs();
    profile["takeoffBias"]=hill.takeoffBias();
    profile["windVariability"]=hill.windVariability();
    profile["flag"]=AppPaths::flagUrl(hill.country);
    m_profileView=std::move(profile);
    return *m_profileView;
}
QVariantList HillStudioController::countries()const{if(!m_countryOptions.isEmpty())return m_countryOptions;QVariantList rows;QSet<QString> seen;for(const auto &c:GlobalDatabase::get()->getCountries()){const auto code=CountryCodes::toFis(c.getAlpha3());if(code.size()!=3 || seen.contains(code))continue;seen.insert(code);rows.append(QVariantMap{{"code",code},{"name",c.getName()+" · "+code},{"flag",AppPaths::flagUrl(code)}});}m_countryOptions=rows;return m_countryOptions;}
QVariantList HillStudioController::legacyHills()const{QVariantList rows;const auto &values=GlobalDatabase::get()->getEditableGlobalHills();for(int i=0;i<values.size();++i)rows.append(QVariantMap{{"name",values[i].getName()+" HS"+QString::number(values[i].getHSPoint())},{"index",i}});return rows;}
void HillStudioController::selectPack(int i){if(i<0 || i>=m_packs.size() || i==m_pack)return;m_pack=i;m_selected=currentPack()["profiles"].toArray().isEmpty()?-1:0;m_undo.clear();m_redo.clear();m_message.clear();notifyChanged();}
void HillStudioController::createPack(){auto pack=emptyPack(tr("Nowa paczka %1").arg(m_packs.size()+1));QString error;if(!persist(pack,error,true,true)){status(error);return;}m_packs.append(pack);m_pack=m_packs.size()-1;m_selected=-1;m_undo.clear();m_redo.clear();m_message.clear();notifyChanged();}
void HillStudioController::renamePack(const QString &name){auto p=currentPack();p["name"]=name.trimmed();commit(p,m_selected);}
void HillStudioController::select(int i){if(i<0 || i>=currentPack()["profiles"].toArray().size() || i==m_selected)return;m_selected=i;m_message.clear();notifyChanged(false);}
void HillStudioController::sortByCountry(){
    auto next=currentPack();const auto entries=next["profiles"].toArray();if(entries.size()<2)return;
    const auto selectedId=m_selected>=0 && m_selected<entries.size()?entries[m_selected].toObject()["id"].toString():QString();
    QVector<QJsonObject> sorted;sorted.reserve(entries.size());for(const auto &entry:entries)sorted.append(entry.toObject());
    std::stable_sort(sorted.begin(),sorted.end(),[](const QJsonObject &a,const QJsonObject &b){return a["country"].toString()<b["country"].toString();});
    QJsonArray result;int selection=-1;for(const auto &entry:sorted){if(!selectedId.isEmpty() && entry["id"].toString()==selectedId)selection=result.size();result.append(entry);}
    next["profiles"]=result;commit(next,selection);
}
void HillStudioController::add(){auto p=currentPack();auto entries=p["profiles"].toArray();entries.append(HillProfile::create().toJson());p["profiles"]=entries;commit(p,entries.size()-1,tr("Dodano skocznię"));}
void HillStudioController::duplicate(){if(m_selected<0)return;auto p=currentPack();auto entries=p["profiles"].toArray();auto copy=entries[m_selected].toObject();copy["id"]=uuid();copy["name"]=(title(copy).left(85)+tr(" — kopia")).left(100);entries.append(copy);p["profiles"]=entries;commit(p,entries.size()-1);}
void HillStudioController::move(int from,int to){
    auto next=currentPack();auto entries=next["profiles"].toArray();
    if(from<0 || to<0 || from>=entries.size() || to>=entries.size() || from==to)return;
    const auto moved=entries.takeAt(from);entries.insert(to,moved);next["profiles"]=entries;
    int selected=m_selected;
    if(selected==from)selected=to;
    else if(from<selected && selected<=to)--selected;
    else if(to<=selected && selected<from)++selected;
    commit(next,selected);
}
void HillStudioController::remove(){if(m_selected<0)return;auto p=currentPack();auto entries=p["profiles"].toArray();entries.removeAt(m_selected);p["profiles"]=entries;commit(p,qMin(m_selected,entries.size()-1),tr("Usunięto skocznię · możesz cofnąć"));}
void HillStudioController::setValue(const QString &key,const QVariant &value){if(m_selected<0)return;const QSet<QString> keys{"name","country","k","hs","record","gatePoints","headwindPoints","geometry","location"};if(!keys.contains(key))return;auto p=currentPack();auto entries=p["profiles"].toArray();auto next=entries[m_selected].toObject();next[key]=QJsonValue::fromVariant(value);
    // A cleared place stays as an empty "location", so the built-in place is not put back on reading.
    if(key=="geometry"){
        const auto shape=next["geometry"].toObject();
        if(shape.isEmpty())next.remove("geometry");
        else if(shape["mode"]=="custom"){
            const auto parameters=shape["certificate"].toObject()["parameters"].toObject();
            next["k"]=parameters["K"];
            next["hs"]=parameters["HS"];
        }
    }
    if(key=="headwindPoints")next["tailwindPoints"]=HillProfile::automaticTailwindPoints(value.toDouble());entries[m_selected]=next;p["profiles"]=entries;commit(p,m_selected);}
void HillStudioController::setPerk(int pair,int side,int level,bool toggle){if(m_selected<0 || pair<0 || pair>=5 || (side!=1 && side!=-1) || level<1 || level>4)return;auto p=currentPack();auto entries=p["profiles"].toArray();auto next=entries[m_selected].toObject();auto values=next["perks"].toArray();while(values.size()<5)values.append(0);values[pair]=toggle && values[pair].toInt()*side>0?0:side*level;next["perks"]=values;entries[m_selected]=next;p["profiles"]=entries;commit(p,m_selected,{},true);}
void HillStudioController::copyLegacy(int index){const auto &values=GlobalDatabase::get()->getEditableGlobalHills();if(index<0 || index>=values.size())return;const auto &old=values[index];auto hill=HillProfile::create();hill.name=old.getName();hill.country=CountryCodes::toFis(old.getCountryCode());hill.sourceId=old.getIDStr();hill.k=old.getKPoint();hill.hs=old.getHSPoint();hill.record=old.getRecord();hill.pointsAtK=old.getPointsForKPoint();hill.pointsPerMetre=old.getPointsForMeter();hill.gatePoints=old.getPointsForGate();hill.headwindPoints=old.getPointsForFrontWind();hill.tailwindPoints=old.getPointsForBackWind();auto p=currentPack();auto entries=p["profiles"].toArray();entries.append(hill.toJson());p["profiles"]=entries;commit(p,entries.size()-1,tr("Skopiowano skocznię. Perki dobierz od zera."));}
void HillStudioController::undo(){if(m_undo.isEmpty())return;const auto state=m_undo.last();QString error;if(!persist(state["pack"].toObject(),error)){status(error);return;}m_redo.append(QJsonObject{{"pack",currentPack()},{"selection",m_selected}});m_packs[m_pack]=state["pack"].toObject();m_selected=state["selection"].toInt();m_undo.removeLast();m_message=tr("Cofnięto");notifyChanged();}
void HillStudioController::redo(){if(m_redo.isEmpty())return;const auto state=m_redo.last();QString error;if(!persist(state["pack"].toObject(),error)){status(error);return;}m_undo.append(QJsonObject{{"pack",currentPack()},{"selection",m_selected}});m_packs[m_pack]=state["pack"].toObject();m_selected=state["selection"].toInt();m_redo.removeLast();m_message=tr("Ponowiono");notifyChanged();}
bool HillStudioController::exportTo(const QString &file){QString error;if(!validatePack(currentPack(),error) || !writeJson(file,currentPack())){status(tr("Nie udało się wyeksportować paczki."));return false;}status(tr("Wyeksportowano paczkę do %1.").arg(QDir::toNativeSeparators(file)));return true;}
bool HillStudioController::importFrom(const QString &file){QString error;QJsonObject pack;if(!SimulationV2::ProfilePackRepository(SimulationV2::ProfilePackKind::Hills,m_root).read(file,pack,error)){status(error);return false;}pack["id"]=uuid();auto entries=pack["profiles"].toArray();for(int i=0;i<entries.size();++i){auto p=entries[i].toObject();p["id"]=uuid();entries[i]=p;}pack["profiles"]=entries;if(!persist(pack,error,true,true)){status(error);return false;}m_packs.append(pack);m_pack=m_packs.size()-1;m_selected=entries.isEmpty()?-1:0;m_undo.clear();m_redo.clear();m_message=tr("Wczytano kopię paczki");notifyChanged();return true;}
void HillStudioController::exportPack(){const auto file=QFileDialog::getSaveFileName(qobject_cast<QWidget *>(parent()),tr("Udostępnij paczkę"),packName()+".sjsim-pack",tr("Paczka Sj.Sim (*.sjsim-pack)"));if(file.isEmpty())return;QString error;status(ResourceBundle::exportPack(file,currentPack(),{},error)?tr("Zapisano paczkę do udostępnienia."):error);}
void HillStudioController::importPack(){const auto file=QFileDialog::getOpenFileName(qobject_cast<QWidget *>(parent()),tr("Wczytaj paczkę"),{},tr("Paczka Sj.Sim (*.sjsim-pack)"));if(file.isEmpty())return;QStringList installed;QString error;if(!ResourceLibraryWindow::installPackage(qobject_cast<QWidget *>(parent()),file,installed,error)){status(error);return;}reloadPacks();for(const auto &key:installed)if(key.startsWith("Hills/")){const auto id=QFileInfo(key.section('/',1)).completeBaseName();for(int i=0;i<m_packs.size();++i)if(m_packs[i]["id"]==id){selectPack(i);break;}break;}status(tr("Wczytano paczkę."));}

void HillStudioController::notifyChanged(bool rowsChanged)
{
    m_profileView.reset();
    if(rowsChanged){
        m_listView.reset();
        m_rowsChanged=true;
    }
    // Synchronize domain observers now; refresh QML after its input callback.
    if(!m_changePending) {
        m_changePending=true;
        QTimer::singleShot(0,this,[this]{
            m_changePending=false;
            if(std::exchange(m_rowsChanged,false))emit profilesChanged();
            emit uiChanged();
        });
    }
    emit changed();
}

void HillStudioController::reloadPacks(){const auto id=currentPack()["id"].toString();const auto loaded=SimulationV2::ProfilePackRepository(SimulationV2::ProfilePackKind::Hills,m_root).load();m_packs=loaded.packs;if(m_packs.isEmpty())m_packs.append(emptyPack(tr("Nowa paczka")));m_pack=0;for(int i=0;i<m_packs.size();++i)if(m_packs[i]["id"]==id)m_pack=i;m_selected=currentPack()["profiles"].toArray().isEmpty()?-1:0;m_undo.clear();m_redo.clear();notifyChanged();}
