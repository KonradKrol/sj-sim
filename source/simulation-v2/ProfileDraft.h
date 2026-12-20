#pragma once

#include "../global/DataPack.h"
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <optional>

// A session-local copy, exposing the same editing contract as the profile studios.
// Never writes the authoring pack or modifies a running session's source catalog.
class SimulationProfileDraft : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY uiChanged)
    Q_PROPERTY(QVariantMap profile READ profile NOTIFY uiChanged)
    Q_PROPERTY(QVariantList selectedPerks READ selectedPerks NOTIFY changed)
    Q_PROPERTY(QVariantList countries READ countries CONSTANT)
    Q_PROPERTY(double realHs READ realHs NOTIFY uiChanged)
    Q_PROPERTY(bool valid READ valid NOTIFY uiChanged)
    Q_PROPERTY(QString message READ message NOTIFY uiChanged)
public:
    explicit SimulationProfileDraft(DataPack::Kind kind,QObject *parent=nullptr);
    void load(const Jumper &,const QString &directory);
    void load(const Hill &);
    void clear();
    void setAppearanceSources(const QVector<Jumper *> *sources) {appearanceSources=sources;}
    QVariantList profiles() const;
    void setFormDiagnostic(const QVariantMap &value);
    Jumper configuredJumper() const {return athlete;}
    Hill configuredHill() const {return hill;}
    bool valid() const;
    QVariantMap profile() const;
    QVariantList selectedPerks() const;
    QVariantList countries() const;
    double realHs() const;
    QString message() const {return error;}
    Q_INVOKABLE void setValue(const QString &key,const QVariant &value);
    Q_INVOKABLE void setGeometry(const QVariantMap &geometry) {setValue("geometry",geometry);}
    Q_INVOKABLE void setLocation(const QVariantMap &location) {setValue("location",location);}
    Q_INVOKABLE void setAppearance(const QVariantMap &values);
    Q_INVOKABLE void copyAppearance(int index,bool includeColours);
    Q_INVOKABLE void setPerk(int pair,int side,int level,bool toggle=true);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void choosePhoto();
    Q_INVOKABLE void clearPhoto();
    Q_INVOKABLE void openPackFolder();
    // Season only: quick form shortcuts handled by the save owner (see AutoForm::Session::steer).
    Q_INVOKABLE void steerForm(int action,int value=0){emit formSteerRequested(action,value);}
signals:
    void formSteerRequested(int action,int value);
    void changed();
    void uiChanged();
private:
    DataPack::Kind kind;
    const QVector<Jumper *> *appearanceSources=nullptr;
    Jumper athlete,originalAthlete;
    Hill hill,originalHill;
    QString directory,error;
    bool loaded=false;
    QVariantMap formDiagnostic;
    mutable std::optional<QVariantMap> m_profileView;
    mutable std::optional<QVariantList> m_countries;
    bool m_changePending=false;
    void refreshView();
    void notifyChanged();
    bool apply(const QJsonObject &);
};
