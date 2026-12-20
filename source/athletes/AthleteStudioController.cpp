#include "../global/AppPaths.h"
#include "../global/ResourceBundle.h"
#include "../UI/Library/ResourceLibraryWindow.h"
#include "AthleteStudioController.h"
#include "../simulation-v2/ProfilePackRepository.h"
#include "../simulation-v2/SimulationCatalog.h"
#include "../global/GlobalDatabase.h"
#include "../global/GlobalSimulationSettings.h"
#include "../global/CountryCodes.h"
#include <QStandardPaths>
#include <QSaveFile>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSet>
#include <QUrl>
#include <QUuid>
#include <QTimer>
#include <QDesktopServices>
#include <QFileDialog>
#include <QMessageBox>
#include <QRegularExpression>
#include <QWidget>
#include <QFutureWatcher>
#include <QtConcurrentRun>
#include <cmath>
#include <algorithm>

namespace {
QString uuid(){return QUuid::createUuid().toString(QUuid::WithoutBraces);}
QJsonObject emptyPack(const QString &name){return {{"format","sj-sim-athlete-pack"},{"version",1},{"id",uuid()},{"name",name},{"profiles",QJsonArray()}};}
bool writeJson(const QString &file,const QJsonObject &object){QSaveFile output(file);const auto data=QJsonDocument(object).toJson(QJsonDocument::Indented);return output.open(QIODevice::WriteOnly) && output.write(data)==data.size() && output.commit();}
QString title(const QJsonObject &p){const QString name=(p["name"].toString()+" "+p["surname"].toString()).trimmed();return name.isEmpty()?QObject::tr("Nowy skoczek"):name;}
bool insidePack(const QString &file,const QString &folder){
    const auto base=QFileInfo(folder).canonicalFilePath();if(base.isEmpty())return false;
#ifdef Q_OS_WIN
    return QFileInfo(file).canonicalFilePath().startsWith(base+"/",Qt::CaseInsensitive);
#else
    return QFileInfo(file).canonicalFilePath().startsWith(base+"/",Qt::CaseSensitive);
#endif
}
QString photoReference(const QJsonObject &profile){const auto path=profile["photoPath"].toString();return path.isEmpty()?profile["portrait"].toString():path;}
QString availablePhoto(const QString &path,const QString &directory)
{
    if(path.isEmpty() || !QFileInfo(path).isFile() || !insidePack(path,directory))return {};
    return QUrl::fromLocalFile(path).toString();
}
int missingPhotos(const QJsonObject &pack,const QString &folder) {
    QSet<QString> missing;
    for(const auto &entry:pack["profiles"].toArray()) {
        const auto path=photoReference(entry.toObject());
        if(!path.isEmpty() && !QFileInfo::exists(QDir(folder).filePath(path)))missing.insert(path);
    }
    return missing.size();
}
bool copyReferencedPhotos(const QJsonObject &pack,const QString &source,const QString &target,QString &error){
    QSet<QString> copied;
    for(const auto &entry:pack["profiles"].toArray()){
        const auto relative=photoReference(entry.toObject());if(relative.isEmpty() || copied.contains(relative))continue;copied.insert(relative);
        const auto origin=source+"/"+relative;const QFileInfo file(origin);if(!file.exists())continue;
        if(!file.isFile() || !insidePack(origin,source)){error=QObject::tr("Zdjęcie musi znajdować się w folderze paczki.");return false;}
        const auto destination=target+"/"+relative;
        if(!QDir().mkpath(QFileInfo(destination).absolutePath()) || !QFile::copy(origin,destination)){error=QObject::tr("Nie udało się przenieść zdjęć razem z paczką.");return false;}
    }
    return true;
}

}
AthleteStudioController::AthleteStudioController(QObject *parent,const QString &root)
    : AthleteStudioController(parent,root,SimulationV2::ProfilePackRepository(SimulationV2::ProfilePackKind::Athletes,
        root.isEmpty()?SimulationV2::CatalogPaths::defaults().athletes:root).load(),false)
{}

AthleteStudioController::AthleteStudioController(QObject *parent,const QString &root,
    const SimulationV2::ProfilePackListing &loaded,bool resolvePhotosInBackground)
    : QObject(parent),m_root(root.isEmpty()?SimulationV2::CatalogPaths::defaults().athletes:root)
{
    connect(this,&AthleteStudioController::changed,this,&AthleteStudioController::perksChanged);
    connect(this,&AthleteStudioController::changed,this,&AthleteStudioController::historyChanged);
    connect(this,&AthleteStudioController::changed,this,&AthleteStudioController::statusChanged);
    m_packs=loaded.packs;m_message=loaded.issues.join('\n');
    if(m_packs.isEmpty())m_packs.append(emptyPack(tr("Moi skoczkowie")));
    if(!currentPack()["profiles"].toArray().isEmpty())m_selected=0;
    if(resolvePhotosInBackground){
        m_photoWatcher=new QFutureWatcher<QString>(this);
        connect(m_photoWatcher,&QFutureWatcherBase::finished,this,[this]{
            const auto checked=m_photoInFlight;
            m_photoInFlight.clear();
            if(checked!=m_photoRequested){refreshPhoto(true);return;}
            const auto photo=m_photoWatcher->result();
            if(photo==m_lastPhoto)return;
            m_lastPhoto=photo;
            notifyChanged();
        });
        refreshPhoto(false);
    }else m_lastPhoto=photoUrl();
    auto *photoWatch=new QTimer(this);photoWatch->setInterval(1000);
    connect(photoWatch,&QTimer::timeout,this,[this]{refreshPhoto(true);});
    photoWatch->start();
}
QString AthleteStudioController::directory(const QJsonObject &pack)const{return m_root+"/"+pack["id"].toString();}
QJsonObject AthleteStudioController::currentPack()const{return m_packs.value(m_pack);}
QString AthleteStudioController::packName()const{return currentPack()["name"].toString();}
QVariantList AthleteStudioController::selectedPerks()const {const auto entries=currentPack()["profiles"].toArray();return m_selected>=0 && m_selected<entries.size()?entries[m_selected].toObject()["perks"].toArray().toVariantList():QVariantList();}
void AthleteStudioController::status(const QString &message){if(m_message==message)return;m_message=message;emit statusChanged();}
QString AthleteStudioController::message() const
{
    const auto writeError=m_writeQueue?m_writeQueue->error(SimulationV2::ProfilePackKind::Athletes):QString();
    if(!writeError.isEmpty())return writeError;
    if(m_writeQueue && m_writeQueue->saving(SimulationV2::ProfilePackKind::Athletes))return tr("Zapisywanie paczki…");
    return m_message;
}
void AthleteStudioController::setWriteQueue(SimulationV2::ProfilePackWriteQueue *queue)
{
    m_writeQueue=queue;
    connect(queue,&SimulationV2::ProfilePackWriteQueue::statusChanged,this,&AthleteStudioController::statusChanged);
}
bool AthleteStudioController::persist(const QJsonObject &pack,QString &error,bool immediate)const{
    const SimulationV2::ProfilePackRepository repository(SimulationV2::ProfilePackKind::Athletes,m_root);
    return m_writeQueue && !immediate?m_writeQueue->enqueue(repository,pack,error,false):repository.save(pack,error,false);
}
bool AthleteStudioController::commit(const QJsonObject &next,int selection,const QString &message,Refresh refresh){
    const auto previous=currentPack();
    if(next==previous){m_selected=selection;return true;}
    QString error;
    const auto profiles=next["profiles"].toArray();
    if(profiles.size()>10000){status(tr("Paczka może mieć najwyżej 10 000 profili."));return false;}
    if(profiles.size()!=previous["profiles"].toArray().size()){
        QSet<QString> ids;
        for(const auto &entry:profiles){
            AthleteProfile checked;
            if(!AthleteProfile::fromJson(entry.toObject(),checked,error)){status(error);return false;}
            if(ids.contains(checked.id)){status(tr("Powtórzony identyfikator skoczka."));return false;}
            ids.insert(checked.id);
        }
        refresh=Refresh::Packs;
    }
    if(!persist(next,error)){status(error);return false;}
    m_undo.append(QJsonObject{{"pack",previous},{"selection",m_selected}});
    if(m_undo.size()>100)m_undo.removeFirst();
    m_redo.clear();m_packs[m_pack]=next;m_selected=selection;m_listView.reset();
    m_message=message.isEmpty()?tr("Zapisano"):message;
    if(refresh==Refresh::Perks){
        m_profileView.reset();
        emit perksChanged();emit historyChanged();emit statusChanged();
    }else notifyChanged(refresh);
    return true;
}
QVariantList AthleteStudioController::packs()const{QVariantList list;for(const auto &p:m_packs)list.append(QVariantMap{{"name",p["name"].toString()},{"count",p["profiles"].toArray().size()}});return list;}
QVariantList AthleteStudioController::profiles()const{
    if(m_listView)return *m_listView;
    const auto source=currentPack()["profiles"].toArray();
    QVariantList rows;rows.reserve(source.size());
    QHash<QString,QString> flags;
    for(int i=0;i<source.size();++i){
        const auto object=source[i].toObject();
        auto p=object.toVariantMap();
        const auto country=p["country"].toString();
        auto flag=flags.constFind(country);
        if(flag==flags.cend())flag=flags.insert(country,AppPaths::flagUrl(country));
        p["label"]=title(object);p["index"]=i;p["flag"]=flag.value();
        rows.append(p);
    }
    m_listView=std::move(rows);
    return *m_listView;
}
QString AthleteStudioController::resolvedPhotoPath() const {
    const auto entries=currentPack()["profiles"].toArray();if(m_selected<0 || m_selected>=entries.size())return {};
    const auto relative=photoReference(entries[m_selected].toObject());return relative.isEmpty()?QString():QDir(packDirectory()).absoluteFilePath(relative);
}
QString AthleteStudioController::photoUrl() const {
    return availablePhoto(resolvedPhotoPath(),packDirectory());
}
void AthleteStudioController::refreshPhoto(bool periodic)
{
    if(!m_photoWatcher){
        const auto photo=photoUrl();
        if(photo==m_lastPhoto)return;
        m_lastPhoto=photo;
        notifyChanged();
        return;
    }

    const auto path=resolvedPhotoPath();
    if(path==m_photoRequested && !periodic)return;
    if(path!=m_photoRequested){
        m_photoRequested=path;
        m_lastPhoto.clear();
    }
    if(path.isEmpty() || !m_photoInFlight.isEmpty())return;

    m_photoInFlight=path;
    m_photoWatcher->setFuture(QtConcurrent::run([path,directory=packDirectory()]{
        return availablePhoto(path,directory);
    }));
}
QVariantMap AthleteStudioController::profile()const {
    if(m_profileView)return *m_profileView;
    const auto entries=currentPack()["profiles"].toArray();if(m_selected<0 || m_selected>=entries.size())return {};
    const auto object=entries[m_selected].toObject();auto p=object.toVariantMap();p["label"]=title(object);
    AthleteAppearance appearance;
    AthleteAppearance::fromJson(object["appearance"].toObject(),appearance);
    p["appearance"]=appearance.toJson().toVariantMap();
    p["flag"]=AppPaths::flagUrl(p["country"].toString());
    const auto photo=m_photoWatcher?m_lastPhoto:photoUrl();m_lastPhoto=photo;
    if(p["photoPath"].toString().isEmpty() && !object["portrait"].toString().isEmpty())p["photoPath"]=object["portrait"].toString();
    p["photo"]=photo;p["photoAvailable"]=!photo.isEmpty();m_profileView=std::move(p);return *m_profileView;
}
QVariantList AthleteStudioController::countries()const{if(!m_countryOptions.isEmpty())return m_countryOptions;QVariantList values;QSet<QString> codes;for(const auto &country:GlobalDatabase::get()->getCountries()){const auto code=CountryCodes::toFis(country.getAlpha3());if(code.size()!=3 || codes.contains(code))continue;codes.insert(code);values.append(QVariantMap{{"code",code},{"name",country.getName()+" · "+code},{"flag",AppPaths::flagUrl(code)}});}m_countryOptions=values;return m_countryOptions;}
QVariantList AthleteStudioController::legacyPacks()const{QVariantList values;for(const auto &p:GlobalDatabase::get()->getPacks())if(p.kind==DataPack::Jumpers)values.append(QVariantMap{{"name",p.name},{"id",p.id},{"count",p.jumpers.size()}});return values;}
QVariantList AthleteStudioController::legacyAthletes(int pack)const{int index=0;for(const auto &p:GlobalDatabase::get()->getPacks())if(p.kind==DataPack::Jumpers){if(index++!=pack)continue;QVariantList values;for(int i=0;i<p.jumpers.size();++i)values.append(QVariantMap{{"name",p.jumpers[i].getNameAndSurname()},{"index",i}});return values;}return {};}
void AthleteStudioController::selectPack(int index){if(index<0 || index>=m_packs.size() || index==m_pack)return;m_pack=index;m_selected=currentPack()["profiles"].toArray().isEmpty()?-1:0;m_undo.clear();m_redo.clear();m_message.clear();notifyChanged(Refresh::Packs);}
void AthleteStudioController::renamePack(const QString &name){if(name.trimmed().isEmpty() || name.size()>100){status(tr("Nazwa paczki musi mieć od 1 do 100 znaków."));return;}auto next=currentPack();next["name"]=name.trimmed();commit(next,m_selected,{},Refresh::Packs);}
void AthleteStudioController::createPack(){auto next=emptyPack(tr("Nowa paczka %1").arg(m_packs.size()+1));QString error;if(!persist(next,error,true)){status(error);return;}m_packs.append(next);m_pack=m_packs.size()-1;m_selected=-1;m_undo.clear();m_redo.clear();m_message=tr("Utworzono paczkę");notifyChanged(Refresh::Packs);}
void AthleteStudioController::select(int index){if(index<0 || index>=currentPack()["profiles"].toArray().size() || index==m_selected)return;m_selected=index;m_message.clear();notifyChanged();}
void AthleteStudioController::move(int from,int to){
    auto next=currentPack();auto entries=next["profiles"].toArray();
    if(from<0 || to<0 || from>=entries.size() || to>=entries.size() || from==to)return;
    const auto moved=entries.takeAt(from);entries.insert(to,moved);next["profiles"]=entries;
    int selected=m_selected;
    if(selected==from)selected=to;
    else if(from<selected && selected<=to)--selected;
    else if(to<=selected && selected<from)++selected;
    commit(next,selected);
}
void AthleteStudioController::sortByCountry(){
    auto next=currentPack();const auto entries=next["profiles"].toArray();if(entries.size()<2)return;
    const auto selectedId=m_selected>=0 && m_selected<entries.size()?entries[m_selected].toObject()["id"].toString():QString();
    QVector<QJsonObject> sorted;sorted.reserve(entries.size());for(const auto &entry:entries)sorted.append(entry.toObject());
    std::stable_sort(sorted.begin(),sorted.end(),[](const QJsonObject &a,const QJsonObject &b){return a["country"].toString()<b["country"].toString();});
    QJsonArray result;int selection=-1;for(const auto &entry:sorted){if(!selectedId.isEmpty() && entry["id"].toString()==selectedId)selection=result.size();result.append(entry);}
    next["profiles"]=result;commit(next,selection);
}
void AthleteStudioController::add(){auto next=currentPack();auto entries=next["profiles"].toArray();auto athlete=AthleteProfile::create();athlete.name=tr("Nowy");athlete.surname=tr("zawodnik");entries.append(athlete.toJson());next["profiles"]=entries;commit(next,entries.size()-1,tr("Dodano skoczka"));}
void AthleteStudioController::duplicate(){if(m_selected<0)return;auto next=currentPack();auto entries=next["profiles"].toArray();auto copy=entries[m_selected].toObject();copy["id"]=uuid();copy["surname"]=(copy["surname"].toString().left(90)+tr(" — kopia")).left(100);entries.append(copy);next["profiles"]=entries;commit(next,entries.size()-1,tr("Utworzono kopię"));}
void AthleteStudioController::remove(){if(m_selected<0)return;auto next=currentPack();auto entries=next["profiles"].toArray();entries.removeAt(m_selected);next["profiles"]=entries;commit(next,entries.isEmpty()?-1:qMin(m_selected,entries.size()-1),tr("Usunięto skoczka · możesz cofnąć"));}
void AthleteStudioController::setValue(const QString &key,const QVariant &value){
    if(m_selected<0)return;
    if(key=="photoPath"){setPhoto(value.toString());return;}
    static const QSet<QString> listFields{"name","surname","country","overall"};
    static const QSet<QString> detailFields{"form","landing","birthYear","personalBest"};
    const bool listField=listFields.contains(key);
    if(!listField && !detailFields.contains(key))return;
    auto next=currentPack();auto entries=next["profiles"].toArray();auto p=entries[m_selected].toObject();
    p[key]=QJsonValue::fromVariant(value);
    AthleteProfile checked;QString error;
    if(!AthleteProfile::fromJson(p,checked,error)){status(error);return;}
    entries[m_selected]=checked.toJson();next["profiles"]=entries;
    commit(next,m_selected,{},listField?Refresh::List:Refresh::Profile);
}
void AthleteStudioController::setAppearance(const QVariantMap &values)
{
    if(m_selected<0)return;
    auto pack=currentPack();
    auto entries=pack["profiles"].toArray();
    if(m_selected>=entries.size())return;
    auto profile=entries[m_selected].toObject();
    AthleteAppearance previous;
    if(!AthleteAppearance::fromJson(profile["appearance"].toObject(),previous))return;
    auto appearance=previous.toJson();
    for(auto it=values.cbegin();it!=values.cend();++it)appearance[it.key()]=QJsonValue::fromVariant(it.value());
    AthleteAppearance checked;
    if(!AthleteAppearance::fromJson(appearance,checked)){
        status(tr("Sprawdź zakres ustawień i zapis koloru #RRGGBB."));
        return;
    }
    if(profile["appearance"]==checked.toJson())return;
    profile["appearance"]=checked.toJson();
    entries[m_selected]=profile;
    pack["profiles"]=entries;
    commit(pack,m_selected,{},Refresh::Profile);
}

void AthleteStudioController::copyAppearance(int index,bool includeColours)
{
    const auto entries=currentPack()["profiles"].toArray();
    if(index<0 || index>=entries.size() || index==m_selected)return;
    AthleteAppearance source;
    if(!AthleteAppearance::fromJson(entries[index].toObject()["appearance"].toObject(),source))return;
    setAppearance(source.toJson(includeColours).toVariantMap());
}

void AthleteStudioController::setPerk(int pair,int side,int level,bool toggle){if(m_selected<0 || pair<0 || pair>=4 || (side!=1 && side!=-1) || level<1 || level>4)return;auto next=currentPack();auto entries=next["profiles"].toArray();auto p=entries[m_selected].toObject();auto values=p["perks"].toArray();while(values.size()<4)values.append(0);const int old=values[pair].toInt();values[pair]=(toggle && old*side>0)?0:side*level;p["perks"]=values;entries[m_selected]=p;next["profiles"]=entries;commit(next,m_selected,{},Refresh::Perks);}
void AthleteStudioController::undo(){if(m_undo.isEmpty())return;const auto snapshot=m_undo.last();QString error;if(!persist(snapshot["pack"].toObject(),error)){status(error);return;}m_redo.append(QJsonObject{{"pack",currentPack()},{"selection",m_selected}});m_undo.removeLast();m_packs[m_pack]=snapshot["pack"].toObject();m_selected=snapshot["selection"].toInt();m_message=tr("Cofnięto");notifyChanged(Refresh::Packs);}
void AthleteStudioController::redo(){if(m_redo.isEmpty())return;const auto snapshot=m_redo.last();QString error;if(!persist(snapshot["pack"].toObject(),error)){status(error);return;}m_undo.append(QJsonObject{{"pack",currentPack()},{"selection",m_selected}});m_redo.removeLast();m_packs[m_pack]=snapshot["pack"].toObject();m_selected=snapshot["selection"].toInt();m_message=tr("Ponowiono");notifyChanged(Refresh::Packs);}
void AthleteStudioController::copyLegacy(int pack,int athlete){int index=0;for(const auto &p:GlobalDatabase::get()->getPacks())if(p.kind==DataPack::Jumpers){if(index++!=pack)continue;if(athlete<0 || athlete>=p.jumpers.size())return;const auto &old=p.jumpers[athlete];const auto skills=old.getJumperSkills();const double range=qMax(1,GlobalSimulationSettings::get()->getMaxSkills());auto profile=AthleteProfile::create();profile.name=old.getName();profile.surname=old.getSurname();profile.country=CountryCodes::toFis(old.getCountryCode());profile.birthYear=old.getBirthYear();profile.personalBest=qBound(0.,old.getPersonalBest(),1000.);profile.overall=qBound(1,qRound((skills.getTakeoffTechnique()+skills.getFlightTechnique())*.5/range*100),100);profile.form=qBound(1,qRound(skills.getForm()/range*100),100);profile.landing=qBound(0,qRound(skills.getLandingStyle()/5.),4);profile.sourceId=old.getIDStr();QString imageName=old.getImageName();imageName.replace('\\','/');profile.photoPath=QFileInfo(imageName).fileName();auto next=currentPack();auto entries=next["profiles"].toArray();entries.append(profile.toJson());next["profiles"]=entries;commit(next,entries.size()-1,tr("To niedokładna, przybliżona migracja. OVR i forma są przeliczone, lądowanie przybliżone, perki od zera. Plik zdjęcia nie jest kopiowany."));return;}}
bool AthleteStudioController::setPhoto(const QString &file) {
    if(m_selected<0)return false;
    QString relative=file.trimmed();const auto url=QUrl(relative);if(url.isLocalFile())relative=url.toLocalFile();
    if(QFileInfo(relative).isAbsolute())relative=QDir(packDirectory()).relativeFilePath(relative);
    auto next=currentPack();auto entries=next["profiles"].toArray();auto p=entries[m_selected].toObject();
    p["photoPath"]=relative;p["portrait"]="";AthleteProfile checked;QString error;
    if(!AthleteProfile::fromJson(p,checked,error)){status(error);return false;}
    const QFileInfo target(QDir(packDirectory()).absoluteFilePath(checked.photoPath));
    if(!checked.photoPath.isEmpty() && target.exists() && !insidePack(target.absoluteFilePath(),packDirectory())){status(tr("Zdjęcie musi znajdować się w folderze paczki."));return false;}
    entries[m_selected]=checked.toJson();next["profiles"]=entries;return commit(next,m_selected,{},Refresh::Profile);
}
void AthleteStudioController::choosePhoto(){const auto file=QFileDialog::getOpenFileName(qobject_cast<QWidget *>(parent()),tr("Zdjęcie z folderu paczki"),packDirectory(),tr("Zdjęcia (*.png *.jpg *.jpeg *.webp)"));if(!file.isEmpty())setPhoto(file);}
void AthleteStudioController::openPackFolder(){
    const auto folder=packDirectory();
    if(!QFileInfo::exists(QDir(folder).filePath("pack.json"))){
        if(m_writeQueue && !QDir().mkpath(folder)){status(tr("Nie można utworzyć folderu paczki."));return;}
        QString error;if(!persist(currentPack(),error)){status(error);return;}
    }
    if(!QDesktopServices::openUrl(QUrl::fromLocalFile(folder)))status(tr("Nie udało się otworzyć folderu paczki: %1").arg(folder));
}

void AthleteStudioController::clearPhoto(){setPhoto({});}
bool AthleteStudioController::readPack(const QString &file,QJsonObject &pack,QString &error)const{
    return SimulationV2::ProfilePackRepository(SimulationV2::ProfilePackKind::Athletes,m_root).read(file,pack,error);
}
bool AthleteStudioController::exportTo(const QString &destination){
    if(QFileInfo::exists(destination)){status(tr("Wybierz nowy folder. Istniejące pliki nie zostaną nadpisane."));return false;}
    if(!QDir().mkdir(destination)){status(tr("Nie udało się utworzyć nowego folderu eksportu."));return false;}
    QString error;const bool images=copyReferencedPhotos(currentPack(),packDirectory(),destination,error);
    if(!images || !writeJson(destination+"/pack.json",currentPack())){QDir(destination).removeRecursively();status(error.isEmpty()?tr("Nie udało się wyeksportować paczki."):error);return false;}
    const int missing=missingPhotos(currentPack(),packDirectory());
    status(missing ? tr("Wyeksportowano paczkę do %1. Brakuje zdjęć: %2.").arg(QDir::toNativeSeparators(destination)).arg(missing) : tr("Wyeksportowano paczkę do %1.").arg(QDir::toNativeSeparators(destination)));return true;
}
bool AthleteStudioController::importFrom(const QString &file){
    QJsonObject pack;QString error;if(!readPack(file,pack,error)){status(error);return false;}pack["id"]=uuid();const auto target=directory(pack);
    if(!QDir().mkpath(target)){status(tr("Nie udało się utworzyć folderu paczki."));return false;}
    if(!copyReferencedPhotos(pack,QFileInfo(file).absolutePath(),target,error) || !persist(pack,error,true)){QDir(target).removeRecursively();status(error);return false;}
    m_packs.append(pack);m_pack=m_packs.size()-1;m_selected=pack["profiles"].toArray().isEmpty()?-1:0;m_undo.clear();m_redo.clear();
    const int missing=missingPhotos(pack,QFileInfo(file).absolutePath());
    m_message=missing ? tr("Wczytano kopię paczki. Brakuje zdjęć: %1; skoczkowie pozostają dostępni.").arg(missing) : tr("Wczytano kopię paczki wraz ze zdjęciami.");
    notifyChanged(Refresh::Packs);return true;
}

void AthleteStudioController::exportPack(){const auto file=QFileDialog::getSaveFileName(qobject_cast<QWidget *>(parent()),tr("Udostępnij paczkę"),packName()+".sjsim-pack",tr("Paczka Sj.Sim (*.sjsim-pack)"));if(file.isEmpty())return;QString error;status(ResourceBundle::exportPack(file,currentPack(),packDirectory(),error)?tr("Zapisano paczkę do udostępnienia."):error);}
void AthleteStudioController::importPack(){const auto file=QFileDialog::getOpenFileName(qobject_cast<QWidget *>(parent()),tr("Wczytaj paczkę"),{},tr("Paczka Sj.Sim (*.sjsim-pack)"));if(file.isEmpty())return;QStringList installed;QString error;if(!ResourceLibraryWindow::installPackage(qobject_cast<QWidget *>(parent()),file,installed,error)){status(error);return;}reloadPacks();for(const auto &key:installed)if(key.startsWith("Athletes/")){const auto id=QFileInfo(key.section('/',1)).completeBaseName();for(int i=0;i<m_packs.size();++i)if(m_packs[i]["id"]==id){selectPack(i);break;}break;}status(tr("Wczytano paczkę."));}

void AthleteStudioController::notifyChanged(Refresh refresh)
{
    if(m_photoWatcher)refreshPhoto(false);
    m_profileView.reset();
    if(refresh>=Refresh::List)m_listView.reset();
    m_pendingRefresh=std::max(m_pendingRefresh,refresh);
    // Synchronize domain observers now; refresh QML after its input callback.
    if(!m_changePending) {
        m_changePending=true;
        QTimer::singleShot(0,this,[this]{
            m_changePending=false;
            const auto refresh=m_pendingRefresh;
            m_pendingRefresh=Refresh::Profile;
            if(refresh==Refresh::Packs)emit packsChanged();
            if(refresh>=Refresh::List)emit profilesChanged();
            emit uiChanged();
        });
    }
    emit changed();
}

void AthleteStudioController::reloadPacks(){const auto id=currentPack()["id"].toString();const auto loaded=SimulationV2::ProfilePackRepository(SimulationV2::ProfilePackKind::Athletes,m_root).load();m_packs=loaded.packs;if(m_packs.isEmpty())m_packs.append(emptyPack(tr("Nowa paczka")));m_pack=0;for(int i=0;i<m_packs.size();++i)if(m_packs[i]["id"]==id)m_pack=i;m_selected=currentPack()["profiles"].toArray().isEmpty()?-1:0;m_undo.clear();m_redo.clear();notifyChanged(Refresh::Packs);}
