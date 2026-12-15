#pragma once
#include "AthleteProfile.h"
#include <QObject>
#include <QVariantMap>
#include <QVariantList>
#include <QVector>
#include <QJsonArray>
#include <optional>

namespace SimulationV2 { struct ProfilePackListing; class ProfilePackWriteQueue; }
template<typename T> class QFutureWatcher;

class AthleteStudioController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList packs READ packs NOTIFY packsChanged)
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY uiChanged)
    Q_PROPERTY(QVariantList selectedPerks READ selectedPerks NOTIFY perksChanged)
    Q_PROPERTY(QVariantList countries READ countries CONSTANT)
    Q_PROPERTY(QVariantList legacyPacks READ legacyPacks CONSTANT)
    Q_PROPERTY(QString packName READ packName NOTIFY packsChanged)
    Q_PROPERTY(QString packDirectory READ packDirectory NOTIFY packsChanged)
    Q_PROPERTY(int packIndex READ packIndex NOTIFY packsChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex NOTIFY uiChanged)
    Q_PROPERTY(QString message READ message NOTIFY statusChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    enum class Refresh { Perks, Profile, List, Packs };
    QString m_root,m_message;
    mutable QString m_lastPhoto;
    QString m_photoRequested,m_photoInFlight;
    QFutureWatcher<QString> *m_photoWatcher=nullptr;
    SimulationV2::ProfilePackWriteQueue *m_writeQueue=nullptr;
    mutable std::optional<QVariantMap> m_profileView;
    mutable std::optional<QVariantList> m_listView;
    mutable QVariantList m_countryOptions;
    QVector<QJsonObject> m_packs;
    QVector<QJsonObject> m_undo,m_redo;
    int m_pack=0,m_selected=-1;
    bool m_changePending=false;
    Refresh m_pendingRefresh=Refresh::Profile;
    void notifyChanged(Refresh refresh=Refresh::Profile);
    bool commit(const QJsonObject &next,int selection,const QString &message={},Refresh refresh=Refresh::List);
    bool persist(const QJsonObject &pack,QString &error,bool immediate=false) const;
    QString directory(const QJsonObject &pack) const;
    void status(const QString &message);
    QJsonObject currentPack() const;
    bool readPack(const QString &file,QJsonObject &pack,QString &error) const;
    QString resolvedPhotoPath() const;
    QString photoUrl() const;
    void refreshPhoto(bool periodic);
public:
    explicit AthleteStudioController(QObject *parent=nullptr,const QString &root={});
    AthleteStudioController(QObject *parent,const QString &root,const SimulationV2::ProfilePackListing &loaded,
                            bool resolvePhotosInBackground=true);
    QVariantList packs() const;
    QVariantList profiles() const;
    QVariantMap profile() const;
    QVariantList selectedPerks() const;
    QVariantList countries() const;
    QVariantList legacyPacks() const;
    Q_INVOKABLE QVariantList legacyAthletes(int pack) const;
    QString packName() const;
    QString packDirectory() const{return directory(currentPack());}
    Q_INVOKABLE void openPackFolder();
    int packIndex() const{return m_pack;}
    int selectedIndex() const{return m_selected;}
    QString message() const;
    void setWriteQueue(SimulationV2::ProfilePackWriteQueue *queue);
    bool canUndo() const{return !m_undo.isEmpty();}
    bool canRedo() const{return !m_redo.isEmpty();}
    Q_INVOKABLE void selectPack(int index);
    Q_INVOKABLE void move(int from,int to);
    Q_INVOKABLE void sortByCountry();
    void invalidateText(){notifyChanged(Refresh::Packs);}
    Q_INVOKABLE void renamePack(const QString &name);
    Q_INVOKABLE void createPack();
    Q_INVOKABLE void select(int index);
    Q_INVOKABLE void add();
    Q_INVOKABLE void duplicate();
    Q_INVOKABLE void remove();
    Q_INVOKABLE void setValue(const QString &key,const QVariant &value);
    Q_INVOKABLE void setAppearance(const QVariantMap &values);
    Q_INVOKABLE void copyAppearance(int index,bool includeColours);
    Q_INVOKABLE void setPerk(int pair,int side,int level,bool toggle=true);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void copyLegacy(int pack,int athlete);
    Q_INVOKABLE bool setPhoto(const QString &file);
    Q_INVOKABLE void choosePhoto();
    Q_INVOKABLE void clearPhoto();
    Q_INVOKABLE void exportPack();
    Q_INVOKABLE void importPack();
    Q_INVOKABLE void reloadPacks();
    bool exportTo(const QString &newDirectory);
    bool importFrom(const QString &file);
signals:
    void changed();
    void uiChanged();
    void profilesChanged();
    void packsChanged();
    void perksChanged();
    void historyChanged();
    void statusChanged();
};
