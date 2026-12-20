#pragma once
#include "HillProfile.h"
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <optional>

namespace SimulationV2 { struct ProfilePackListing; class ProfilePackWriteQueue; }

class HillStudioController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList packs READ packs NOTIFY uiChanged)
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY uiChanged)
    Q_PROPERTY(QVariantList selectedPerks READ selectedPerks NOTIFY perksChanged)
    Q_PROPERTY(double realHs READ realHs NOTIFY perksChanged)
    Q_PROPERTY(QVariantList countries READ countries CONSTANT)
    Q_PROPERTY(QVariantList legacyHills READ legacyHills NOTIFY uiChanged)
    Q_PROPERTY(int packIndex READ packIndex NOTIFY uiChanged)
    Q_PROPERTY(int selectedIndex READ selectedIndex NOTIFY uiChanged)
    Q_PROPERTY(QString packName READ packName NOTIFY uiChanged)
    Q_PROPERTY(QString message READ message NOTIFY statusChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    QString m_root,m_message;
    mutable QVariantList m_countryOptions;
    mutable std::optional<QVariantList> m_listView;
    mutable std::optional<QVariantMap> m_profileView;
    QVector<QJsonObject> m_packs,m_undo,m_redo;
    int m_pack=0,m_selected=-1;
    bool m_changePending=false;
    bool m_rowsChanged=false;
    SimulationV2::ProfilePackWriteQueue *m_writeQueue=nullptr;
    void notifyChanged(bool rowsChanged=true);
    QJsonObject currentPack()const;
    bool persist(const QJsonObject &pack,QString &error,bool validate=true,bool immediate=false)const;
    bool commit(const QJsonObject &pack,int selection,const QString &message={},bool perksOnly=false);
    bool validatePack(const QJsonObject &pack,QString &error)const;
    void status(const QString &message);
public:
    explicit HillStudioController(QObject *parent=nullptr,const QString &root={});
    HillStudioController(QObject *parent,const QString &root,const SimulationV2::ProfilePackListing &loaded);
    QVariantList packs()const;
    QVariantList profiles()const;
    QVariantMap profile()const;
    QVariantList selectedPerks()const;
    double realHs()const;
    QVariantList countries()const;
    QVariantList legacyHills()const;
    int packIndex()const{return m_pack;}
    int selectedIndex()const{return m_selected;}
    QString packName()const;
    QString message()const;
    void setWriteQueue(SimulationV2::ProfilePackWriteQueue *queue);
    bool canUndo()const{return !m_undo.isEmpty();}
    bool canRedo()const{return !m_redo.isEmpty();}
    Q_INVOKABLE void selectPack(int index);
    Q_INVOKABLE void sortByCountry();
    void invalidateText(){notifyChanged();}
    Q_INVOKABLE void createPack();
    Q_INVOKABLE void renamePack(const QString &name);
    Q_INVOKABLE void select(int index);
    Q_INVOKABLE void add();
    Q_INVOKABLE void duplicate();
    Q_INVOKABLE void remove();
    Q_INVOKABLE void move(int from,int to);
    Q_INVOKABLE void setValue(const QString &key,const QVariant &value);
    Q_INVOKABLE void setGeometry(const QVariantMap &geometry) {setValue("geometry",geometry);}
    Q_INVOKABLE void setLocation(const QVariantMap &location) {setValue("location",location);}
    Q_INVOKABLE void setPerk(int pair,int side,int level,bool toggle=true);
    Q_INVOKABLE void copyLegacy(int index);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void exportPack();
    Q_INVOKABLE void importPack();
    Q_INVOKABLE void reloadPacks();
    bool exportTo(const QString &file);
    bool importFrom(const QString &file);
signals:
    void profilesChanged();
    void changed();
    void uiChanged();
    void perksChanged();
    void historyChanged();
    void statusChanged();
};
