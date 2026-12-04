#pragma once

#include "ProfileMigration.h"
#include <QJsonObject>
#include <QFutureWatcher>
#include <QMap>
#include <QStringList>
#include <QTimer>
#include <optional>

namespace SimulationV2 {

enum class ProfilePackKind { Athletes, Hills };

struct ProfilePackListing {
    QVector<QJsonObject> packs;
    QStringList issues;
    bool needsPerkConversion=false;
    QMap<QString,QByteArray> manifests;
};

// Canonical authoring-file persistence shared by studios and the game catalog.
// It never writes legacy data files or keeps a second editable profile model.
class ProfilePackRepository {
public:
    ProfilePackRepository(ProfilePackKind, QString root);
    ProfilePackListing load(bool includeManifests=false) const;
    bool read(const QString &file, QJsonObject &, QString &error) const;
    bool save(const QJsonObject &, QString &error, bool validateProfiles=true) const;
    bool validate(const QJsonObject &, QString &error) const;
    QString filePath(const QJsonObject &) const;
    QString packDirectory(const QJsonObject &) const;
    // Idempotent by source pack ID. New folders/files are published atomically.
    // Missing optional photos are reported; existing ready packs are untouched.
    bool migrate(const DataPack &, double maximumSkills, const QString &legacyPhotoRoot,
                 QJsonObject &createdOrExisting, QStringList &issues, QString &error) const;
private:
    friend class ProfilePackWriteQueue;
    ProfilePackKind kind;
    QString root;
    QByteArray prepareWrite(const QJsonObject &pack,QString &error,bool validateProfiles) const;
    bool readManifest(const QString &path,QJsonObject &pack,QString &error,QByteArray &bytes) const;
    bool validateEnvelope(const QJsonObject &, QString &error) const;
    bool convertPerkLevels(QJsonObject &, bool &changed, QString &error) const;
};

// Serializes writes from one editor and keeps only the newest queued version of each manifest.
class ProfilePackWriteQueue final : public QObject {
    Q_OBJECT
public:
    explicit ProfilePackWriteQueue(QObject *parent=nullptr);
    ~ProfilePackWriteQueue() override;
    bool enqueue(const ProfilePackRepository &repository,const QJsonObject &pack,QString &error,bool validateProfiles);
    bool busy() const { return inFlight.has_value() || !waiting.isEmpty(); }
    QString error() const;
    QString error(ProfilePackKind kind) const;
    bool saving(ProfilePackKind kind) const;
    void retryFailed();
signals:
    void idle();
    void statusChanged();
private:
    struct Write {
        ProfilePackKind kind;
        QString path,name;
        QByteArray bytes;
    };
    struct FailedWrite {
        Write write;
        QString error;
    };
    QMap<QString,Write> waiting;
    QMap<QString,FailedWrite> failures;
    std::optional<Write> inFlight;
    QFutureWatcher<QString> watcher;
    QTimer statusDelay;
    bool showStatus=false;
    void startNext();
};

}
