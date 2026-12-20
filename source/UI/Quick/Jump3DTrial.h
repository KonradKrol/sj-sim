#pragma once
#include "Jump3DView.h"
#include "../../competitions/CompetitionRules.h"
#include "../../simulator/JumpManipulator.h"
#include "../../simulator/Hill.h"
#include "../../simulator/Jumper.h"
#include "../../simulation-v2/WeatherSetup.h"
#include "../../simulator/JumpData.h"
#include <QObject>
#include <QTimer>
#include <QVariantMap>

// The playground of the 3D preview: one jump of a chosen athlete, outside any competition.
class Jump3DTrial : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList hills READ hills CONSTANT)
    Q_PROPERTY(QStringList athletes READ athletes CONSTANT)
    Q_PROPERTY(QStringList sceneries READ sceneries CONSTANT)
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)
    // Colours of the jumper, as Jump3DView::outfit wants them. In the values they are "outfit.skis" and so on.
    Q_PROPERTY(QVariantMap outfit READ outfit NOTIFY valuesChanged)
    // The same wind configuration as before a competition.
    Q_PROPERTY(SimulationWeatherSetup *weather READ weather CONSTANT)
    Q_PROPERTY(QVariantMap summary READ summary NOTIFY summaryChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY summaryChanged)
public:
    explicit Jump3DTrial(QObject *parent=nullptr);
    QStringList hills() const;
    QStringList athletes() const;
    QStringList sceneries() const;
    QVariantMap values() const {return m_values;}
    QVariantMap outfit() const;
    QVariantMap summary() const {return m_summary;}
    SimulationWeatherSetup *weather() {return &m_weather;}
    bool busy() const {return m_stage>0 && m_stage<5;}
    Q_INVOKABLE void set(const QString &key,const QVariant &value);
    Q_INVOKABLE void reset(); // everything apart from the colours of the jumper
    Q_INVOKABLE void resetOutfit();
    Q_INVOKABLE void setAppearance(const QString &key,const QVariant &value);
    Q_INVOKABLE void showHill(Jump3DView *view);
    Q_INVOKABLE bool jump(Jump3DView *view);
    Q_INVOKABLE void clear();
signals:
    void valuesChanged();
    void summaryChanged();
private:
    // Who jumps and where; everything that a jump and the automatic gate have in common.
    struct Venue {Jumper athlete;Hill hill;CompetitionRules rules;JumpManipulator manipulation;};
    bool prepare(Venue &venue) const;
    Hill venueHill(const Jump3D::HillCertificate &certificate) const;
    void chooseAthlete(int index);
    void changeHill();
    void audience(Jump3DView *view) const;
    void matchGate();
    void store();
    void restoreWeather(const QVariantMap &saved);
    void reveal();
    void advance(int stage);
    const Jump3D::HillCertificate *hill() const;
    QVariantMap m_values,m_summary;
    JumpData m_jump;
    QString m_name,m_flag;
    int m_stage=0,m_mask=0,m_run=0;
    QPointer<Jump3DView> m_view;
    SimulationWeatherSetup m_weather;
    QTimer m_gateTimer;
};
