#include "ProfilePackRepository.h"

#include <QDir>
#include <QCache>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include "../global/JsonImportError.h"
#include "../global/AppPaths.h"
#include <QHash>
#include <QLockFile>
#include <QMutex>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QUuid>
#include <QtConcurrentRun>
#include <cmath>
#include <utility>

namespace SimulationV2 {
namespace {
constexpr qint64 maximumBytes=20*1024*1024;

// The real places of the hills in the packs shipped with the game, by hill id.
const QHash<QString,QJsonObject> &builtInLocations()
{
    static const QHash<QString,QJsonObject> places=[] {
        QHash<QString,QJsonObject> result;
        QString defaults=AppPaths::resources()+QStringLiteral("/Defaults");
        if(auto *app=QCoreApplication::instance();app && !app->property("sjSimDefaultsRoot").toString().isEmpty())
            defaults=app->property("sjSimDefaultsRoot").toString();
        for(const auto &entry:QDir(defaults+QStringLiteral("/Packs/Hills")).entryInfoList({QStringLiteral("*.json")},QDir::Files)) {
            QFile file(entry.absoluteFilePath());
            if(!file.open(QIODevice::ReadOnly) || file.size()>maximumBytes)continue;
            for(const auto &value:QJsonDocument::fromJson(file.readAll()).object().value(QStringLiteral("profiles")).toArray()) {
                const auto profile=value.toObject();
                if(profile.value(QStringLiteral("location")).isObject())
                    result.insert(profile.value(QStringLiteral("id")).toString(),profile.value(QStringLiteral("location")).toObject());
            }
        }
        return result;
    }();
    return places;
}

// Copies of the built-in hills made before their places were known get them when they are read.
// A hill whose place the player cleared keeps an empty "location" and is left alone.
void addBuiltInLocations(QJsonObject &pack)
{
    const auto &places=builtInLocations();
    if(places.isEmpty())return;
    auto profiles=pack.value(QStringLiteral("profiles")).toArray();
    bool changed=false;
    for(int i=0;i<profiles.size();++i) {
        auto profile=profiles[i].toObject();
        if(profile.contains(QStringLiteral("location")))continue;
        const auto found=places.constFind(profile.value(QStringLiteral("id")).toString());
        if(found==places.cend())continue;
        profile.insert(QStringLiteral("location"),found.value());profiles[i]=profile;changed=true;
    }
    if(changed)pack.insert(QStringLiteral("profiles"),profiles);
}
struct ManifestVersion {
    qint64 size;
    QDateTime modified,changed,created;
    bool operator==(const ManifestVersion &other) const {
        return size==other.size && modified==other.modified && changed==other.changed && created==other.created;
    }
};
ManifestVersion fileVersion(const QString &path)
{
    const QFileInfo file(path);
    if(!file.isFile())return {-1,{},{},{}};
    return {file.size(),file.lastModified(),file.metadataChangeTime(),file.birthTime()};
}
struct CachedManifest {
    ManifestVersion version;
    QByteArray bytes;
    QJsonObject pack;
};
// Folder enumeration still runs on every load. Keep the parsed contents and
// original bytes only for manifests whose on-disk metadata is unchanged.
QCache<QString,CachedManifest> recentManifests(32*1024);
QMutex recentManifestsMutex;

bool writeManifest(const QString &path,const QByteArray &bytes,QString &error)
{
    if(!QDir().mkpath(QFileInfo(path).absolutePath())) {error=QObject::tr("Nie można utworzyć folderu paczki.");return false;}
    QSaveFile file(path);
    if(!file.open(QIODevice::WriteOnly) || file.write(bytes)!=bytes.size() || !file.commit()){
        error=QObject::tr("Nie udało się bezpiecznie zapisać paczki.");return false;
    }
    const QMutexLocker lock(&recentManifestsMutex);
    recentManifests.remove(path);
    error.clear();
    return true;
}

bool inside(const QString &path,const QString &directory)
{
    const QString base=QFileInfo(directory).canonicalFilePath();
    const QString resolved=QFileInfo(path).canonicalFilePath();
#ifdef Q_OS_WIN
    return !base.isEmpty() && !resolved.isEmpty() && resolved.startsWith(base+"/",Qt::CaseInsensitive);
#else
    return !base.isEmpty() && !resolved.isEmpty() && resolved.startsWith(base+"/",Qt::CaseSensitive);
#endif
}
}

ProfilePackRepository::ProfilePackRepository(ProfilePackKind type,QString directory)
    : kind(type),root(QDir(std::move(directory)).absolutePath())
{}

bool ProfilePackRepository::validateEnvelope(const QJsonObject &pack,QString &error) const
{
    const QString format=kind==ProfilePackKind::Athletes?"sj-sim-athlete-pack":"sj-sim-hill-pack";
    const QString id=pack["id"].toString();
    if(pack["format"]!=format || pack["version"]!=1 || QUuid(id).isNull()
        || QUuid(id).toString(QUuid::WithoutBraces)!=id || !pack["name"].isString()
        || pack["name"].toString().trimmed().isEmpty() || pack["name"].toString().size()>100
        || !pack["profiles"].isArray() || pack["profiles"].toArray().size()>10000) {
        error=QObject::tr("Nieprawidłowy format paczki profili.");return false;
    }
    if(pack.contains("approximate-migration-source") && !pack["approximate-migration-source"].isString()) {
        error=QObject::tr("Nieprawidłowe pochodzenie migrowanej paczki.");return false;
    }
    return true;
}

bool ProfilePackRepository::validate(const QJsonObject &pack,QString &error) const
{
    if(!validateEnvelope(pack,error))return false;
    if(kind==ProfilePackKind::Hills){
        DataPack parsed;
        return DataPack::fromJson(pack,parsed,error);
    }
    QSet<QString> ids;
    for(const auto &entry:pack["profiles"].toArray()){
        if(!entry.isObject()){error=QObject::tr("Nieprawidłowy profil w paczce.");return false;}
        AthleteProfile profile;
        if(!AthleteProfile::fromJson(entry.toObject(),profile,error))return false;
        if(ids.contains(profile.id)){error=QObject::tr("Powtórzony identyfikator profilu w paczce.");return false;}
        ids.insert(profile.id);
    }
    error.clear();
    return true;
}

QString ProfilePackRepository::packDirectory(const QJsonObject &pack) const
{
    return kind==ProfilePackKind::Athletes?QDir(root).filePath(pack["id"].toString()):root;
}

QString ProfilePackRepository::filePath(const QJsonObject &pack) const
{
    return kind==ProfilePackKind::Athletes?QDir(packDirectory(pack)).filePath("pack.json")
        :QDir(root).filePath(pack["id"].toString()+".json");
}

bool ProfilePackRepository::convertPerkLevels(QJsonObject &pack,bool &changed,QString &error) const
{
    changed=false;
    if(!validateEnvelope(pack,error))return false;
    auto profiles=pack["profiles"].toArray();
    for(int i=0;i<profiles.size();++i) {
        auto profile=profiles[i].toObject();
        const auto marker=profile.value("perkLevels");
        if(marker.isDouble() && marker.toDouble()==4)continue;
        if(!marker.isUndefined() && (!marker.isDouble() || marker.toDouble()!=3)) {
            error=QObject::tr("Nieprawidłowy poziom perka.");return false;
        }
        if(!profile["perks"].isArray()) {error=QObject::tr("Nieprawidłowy zestaw perków.");return false;}
        auto perks=profile["perks"].toArray();
        if(perks.size()!=3 && perks.size()!=4) {
            error=QObject::tr("Nieprawidłowy zestaw perków.");return false;
        }
        for(int level=0;level<perks.size();++level) {
            const double value=perks[level].toDouble(99);
            if(!perks[level].isDouble() || !std::isfinite(value) || value!=std::floor(value) || value< -3 || value>3) {
                error=QObject::tr("Nieprawidłowy poziom perka.");return false;
            }
            if(value==3)perks[level]=4;
            else if(value== -3)perks[level]= -4;
        }
        if(kind==ProfilePackKind::Hills && perks.size()==3)perks.append(0);
        profile["perks"]=perks;profile["perkLevels"]=4;profiles[i]=profile;changed=true;
    }
    pack["profiles"]=profiles;
    return validate(pack,error);
}

bool ProfilePackRepository::read(const QString &path,QJsonObject &result,QString &error) const
{
    QByteArray bytes;
    return readManifest(path,result,error,bytes);
}

bool ProfilePackRepository::readManifest(const QString &path,QJsonObject &result,QString &error,QByteArray &original) const
{
    error.clear();
    original.clear();
    QJsonObject pack;
    bool converted=false;
    const auto readFile=[&] {
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)) {
            error=JsonImportError::file(path,QObject::tr("Nie można otworzyć pliku: %1").arg(file.errorString()));return false;
        }
        if(file.size()>maximumBytes) {
            error=JsonImportError::file(path,QObject::tr("Paczka przekracza dopuszczalny rozmiar 20 MB."));return false;
        }
        original=file.readAll();
        if(file.error()!=QFile::NoError){
            error=JsonImportError::file(path,file.errorString());return false;
        }
        QJsonParseError parse;const auto document=QJsonDocument::fromJson(original,&parse);
        if(parse.error!=QJsonParseError::NoError || !document.isObject()) {
            error=JsonImportError::file(path,parse.error!=QJsonParseError::NoError?JsonImportError::syntax(original,parse)
                :QObject::tr("Plik paczki musi zawierać obiekt JSON."));return false;
        }
        pack=document.object();
        if(!convertPerkLevels(pack,converted,error))return false;
        if(kind==ProfilePackKind::Hills)addBuiltInLocations(pack);
        return true;
    };
    if(!readFile()) {
        if(!error.contains(QFileInfo(path).fileName()))error=JsonImportError::file(path,error);
        return false;
    }
    // Imported files are converted in memory; only canonical authoring files are rewritten.
    if(converted && inside(path,root) && QFileInfo(path)==QFileInfo(filePath(pack))) {
        QLockFile lock(path+".perk-levels.lock");
        if(!lock.tryLock(100) || !readFile()) {
            if(error.isEmpty())error=QObject::tr("Trwa migracja paczek w innej instancji aplikacji.");
            return false;
        }
        if(converted) {
            QString backupPath=path+".three-levels.bak";
            QFile backup(backupPath);
            const bool matchingBackup=backup.open(QIODevice::ReadOnly) && backup.readAll()==original;
            backup.close();
            if(!matchingBackup) {
                if(QFileInfo::exists(backupPath))backupPath=path+".three-levels."+QUuid::createUuid().toString(QUuid::WithoutBraces)+".bak";
                if(!QFile::copy(path,backupPath)) {error=QObject::tr("Nie udało się utworzyć kopii zapasowej paczki.");return false;}
                QFile copied(backupPath);
                if(!copied.open(QIODevice::ReadOnly) || copied.readAll()!=original) {error=QObject::tr("Nie udało się utworzyć kopii zapasowej paczki.");return false;}
            }
            const auto bytes=QJsonDocument(pack).toJson(QJsonDocument::Indented);
            QSaveFile file(path);
            if(bytes.size()>maximumBytes || !file.open(QIODevice::WriteOnly) || file.write(bytes)!=bytes.size() || !file.commit()) {
                error=QObject::tr("Nie udało się zapisać paczki. Zmiana nie została zastosowana.");return false;
            }
            original=bytes;
        }
    }
    result=pack;error.clear();return true;
}

ProfilePackListing ProfilePackRepository::load(bool includeManifests) const
{
    ProfilePackListing result;QDir directory(root);
    const auto files=kind==ProfilePackKind::Athletes
        ?directory.entryInfoList(QDir::Dirs|QDir::NoDotAndDotDot,QDir::Name)
        :directory.entryInfoList({"*.json"},QDir::Files,QDir::Name);
    for(const auto &file:files) {
        const QString path=kind==ProfilePackKind::Athletes?QDir(file.absoluteFilePath()).filePath("pack.json"):file.absoluteFilePath();
        const auto version=fileVersion(path);
        QJsonObject pack;
        QByteArray bytes;
        {
            const QMutexLocker lock(&recentManifestsMutex);
            if(auto *cached=recentManifests.object(path);cached && version==cached->version){
                pack=cached->pack;
                bytes=cached->bytes;
            }
        }
        QString error;
        const bool cacheHit=!pack.isEmpty();
        if(!cacheHit && !readManifest(path,pack,error,bytes)) {
            result.issues.append(file.fileName()+": "+error);
            if(!bytes.isEmpty()){
                const auto profiles=QJsonDocument::fromJson(bytes).object()["profiles"].toArray();
                for(auto profile:profiles)if(profile.toObject().contains("perks") && profile.toObject()["perkLevels"].toDouble()!=4)result.needsPerkConversion=true;
            }
            continue;
        }
        const QString expected=kind==ProfilePackKind::Athletes?file.fileName():file.completeBaseName();
        if(expected!=pack["id"].toString()) {result.issues.append(QObject::tr("Niezgodny identyfikator paczki: %1").arg(file.fileName()));continue;}
        if(!cacheHit && version.modified.isValid() && version==fileVersion(path)){
            const QMutexLocker lock(&recentManifestsMutex);
            const int cost=1+int(bytes.size()/256);
            recentManifests.insert(path,new CachedManifest{version,bytes,pack},cost);
        }
        if(includeManifests)result.manifests.insert(path,bytes);
        result.packs.append(pack);
    }
    return result;
}

bool ProfilePackRepository::save(const QJsonObject &pack,QString &error,bool validateProfiles) const
{
    const auto bytes=prepareWrite(pack,error,validateProfiles);
    return !bytes.isEmpty() && writeManifest(filePath(pack),bytes,error);
}

QByteArray ProfilePackRepository::prepareWrite(const QJsonObject &pack,QString &error,bool validateProfiles) const
{
    if(!(validateProfiles?validate(pack,error):validateEnvelope(pack,error)))return {};
    const QByteArray bytes=QJsonDocument(pack).toJson(QJsonDocument::Indented);
    if(bytes.size()>maximumBytes) {error=QObject::tr("Paczka przekracza limit 20 MB.");return {};}
    error.clear();
    return bytes;
}

ProfilePackWriteQueue::ProfilePackWriteQueue(QObject *parent):QObject(parent)
{
    statusDelay.setSingleShot(true);
    statusDelay.setInterval(350);
    connect(&statusDelay,&QTimer::timeout,this,[this]{showStatus=true;emit statusChanged();});
    connect(&watcher,&QFutureWatcherBase::finished,this,[this]{
        const auto write=std::move(*inFlight);
        const auto error=watcher.result();
        inFlight.reset();
        if(!error.isEmpty() && !waiting.contains(write.path)){
            failures.insert(write.path,{write,tr("Paczka „%1” · %2").arg(write.name,error)});
            emit statusChanged();
        }
        startNext();
    });
}

ProfilePackWriteQueue::~ProfilePackWriteQueue()
{
    if(inFlight)watcher.waitForFinished();
    for(const auto &write:waiting){
        QString error;
        writeManifest(write.path,write.bytes,error);
    }
}

bool ProfilePackWriteQueue::enqueue(const ProfilePackRepository &repository,const QJsonObject &pack,QString &error,bool validateProfiles)
{
    auto bytes=repository.prepareWrite(pack,error,validateProfiles);
    if(bytes.isEmpty())return false;
    const auto path=repository.filePath(pack);
    waiting.insert(path,{repository.kind,path,pack["name"].toString(),std::move(bytes)});
    if(failures.remove(path) || showStatus)emit statusChanged();
    startNext();
    return true;
}

void ProfilePackWriteQueue::startNext()
{
    if(inFlight)return;
    if(waiting.isEmpty()){
        statusDelay.stop();
        if(std::exchange(showStatus,false))emit statusChanged();
        emit idle();
        return;
    }
    auto next=waiting.begin();
    inFlight=std::move(next.value());
    waiting.erase(next);
    watcher.setFuture(QtConcurrent::run([write=*inFlight]{
        QString error;
        writeManifest(write.path,write.bytes,error);
        return error;
    }));
    if(showStatus)emit statusChanged();
    else if(!statusDelay.isActive())statusDelay.start();
}

QString ProfilePackWriteQueue::error() const
{
    return failures.isEmpty()?QString():failures.first().error;
}

QString ProfilePackWriteQueue::error(ProfilePackKind kind) const
{
    for(const auto &failure:failures)if(failure.write.kind==kind)return failure.error;
    return {};
}

bool ProfilePackWriteQueue::saving(ProfilePackKind kind) const
{
    if(!showStatus)return false;
    if(inFlight && inFlight->kind==kind)return true;
    for(const auto &write:waiting)if(write.kind==kind)return true;
    return false;
}

void ProfilePackWriteQueue::retryFailed()
{
    if(failures.isEmpty())return;
    for(auto it=failures.cbegin();it!=failures.cend();++it)waiting.insert(it.key(),it.value().write);
    failures.clear();
    emit statusChanged();
    startNext();
}

bool ProfilePackRepository::migrate(const DataPack &source,double maximumSkills,const QString &photoRoot,
    QJsonObject &result,QStringList &issues,QString &error) const
{
    if(source.id.isEmpty() || source.engineVersion!=1) {
        error=QObject::tr("Wybierz starą paczkę z identyfikatorem. Nowe profile nie wymagają migracji.");return false;
    }
    if((kind==ProfilePackKind::Athletes && source.kind!=DataPack::Jumpers)
        || (kind==ProfilePackKind::Hills && source.kind!=DataPack::Hills)) {
        error=QObject::tr("Nieprawidłowy rodzaj paczki do migracji.");return false;
    }
    if(!QDir().mkpath(root)) {error=QObject::tr("Nie można utworzyć folderu paczek.");return false;}
    QLockFile lock(QDir(root).filePath(".migration.lock"));
    if(!lock.tryLock(100)) {error=QObject::tr("Trwa migracja paczek w innej instancji aplikacji.");return false;}
    const auto existing=load();
    if(existing.needsPerkConversion){error=QObject::tr("Najpierw skonwertuj istniejące paczki do czterech poziomów perków. Nie utworzono zastępczych kopii.");return false;}
    for(const auto &pack:existing.packs)if(pack["approximate-migration-source"].toString()==source.id) {
        result=pack;issues=existing.issues;error.clear();return true;
    }
    PackMigration migrated;if(!approximateLegacyPack(source,maximumSkills,migrated,error))return false;
    QJsonArray profiles;
    for(const auto &athlete:migrated.pack.jumpers)profiles.append(athlete.getSimulationProfile()->toJson());
    for(const auto &hill:migrated.pack.hills)profiles.append(hill.getSimulationProfile()->toJson());
    QJsonObject pack{{"format",kind==ProfilePackKind::Athletes?"sj-sim-athlete-pack":"sj-sim-hill-pack"},
        {"version",1},{"id",migrated.pack.id},{"name",migrated.pack.name},{"profiles",profiles},
        {"approximate-migration-source",source.id},{"migration-notice",migrated.warning}};
    if(!validate(pack,error))return false;
    QStringList warnings=existing.issues;
    if(kind==ProfilePackKind::Athletes) {
        QTemporaryDir staged(QDir(root).filePath(".migration-XXXXXX"));
        if(!staged.isValid()) {error=QObject::tr("Nie można przygotować folderu migracji.");return false;}
        for(const auto &photo:migrated.photos) {
            const QString original=QDir(photoRoot).filePath(photo.first);
            if(!QFileInfo(original).isFile() || !inside(original,photoRoot)) {
                warnings.append(QObject::tr("Nie przeniesiono zdjęcia %1; profil pozostaje dostępny bez zdjęcia.").arg(QFileInfo(photo.first).fileName()));continue;
            }
            const QString destination=QDir(staged.path()).filePath(photo.second);
            if(!QDir().mkpath(QFileInfo(destination).absolutePath()) || !QFile::copy(original,destination)) {
                error=QObject::tr("Nie udało się skopiować zdjęć. Oryginalna paczka pozostaje bez zmian.");return false;
            }
        }
        const QByteArray bytes=QJsonDocument(pack).toJson(QJsonDocument::Indented);
        QSaveFile file(QDir(staged.path()).filePath("pack.json"));
        if(bytes.size()>maximumBytes || !file.open(QIODevice::WriteOnly) || file.write(bytes)!=bytes.size() || !file.commit()
            || QFileInfo::exists(packDirectory(pack)) || !QDir().rename(staged.path(),packDirectory(pack))) {
            error=QObject::tr("Nie udało się opublikować migrowanej paczki. Oryginał pozostaje bez zmian.");return false;
        }
    } else {
        QTemporaryFile file(QDir(root).filePath(".migration-XXXXXX"));
        const QByteArray bytes=QJsonDocument(pack).toJson(QJsonDocument::Indented);
        if(bytes.size()>maximumBytes || !file.open() || file.write(bytes)!=bytes.size() || !file.flush()) {
            error=QObject::tr("Nie udało się przygotować migrowanej paczki.");return false;
        }
        if(!file.rename(filePath(pack))) {
            error=QObject::tr("Nie udało się opublikować migrowanej paczki. Istniejące pliki pozostają bez zmian.");return false;
        }
        file.setAutoRemove(false);
    }
    result=pack;issues=warnings;error.clear();return true;
}

}
