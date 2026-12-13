#pragma once
#include "Jump3DView.h"
#include "../../simulator/JumpData.h"
#include <QObject>
#include <QVariantMap>

// The playground of the 3D preview: one jump of a chosen athlete, outside any competition.
class Jump3DTrial : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList hills READ hills CONSTANT)
    Q_PROPERTY(QStringList athletes READ athletes CONSTANT)
    Q_PROPERTY(QStringList sceneries READ sceneries CONSTANT)
    Q_PROPERTY(QVariantMap values READ values NOTIFY valuesChanged)
    Q_PROPERTY(QVariantMap summary READ summary NOTIFY summaryChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY summaryChanged)
public:
    explicit Jump3DTrial(QObject *parent=nullptr);
    QStringList hills() const;
    QStringList athletes() const;
    QStringList sceneries() const;
    QVariantMap values() const {return m_values;}
    QVariantMap summary() const {return m_summary;}
    bool busy() const {return m_stage>0 && m_stage<5;}
    Q_INVOKABLE void set(const QString &key,const QVariant &value);
    Q_INVOKABLE void reset();
    Q_INVOKABLE void showHill(Jump3DView *view);
    Q_INVOKABLE bool jump(Jump3DView *view);
    Q_INVOKABLE void clear();
signals:
    void valuesChanged();
    void summaryChanged();
private:
    void chooseAthlete(int index);
    void reveal();
    void advance(int stage);
    const Jump3D::HillCertificate *hill() const;
    QVariantMap m_values,m_summary;
    JumpData m_jump;
    QString m_name,m_flag;
    int m_stage=0,m_mask=0,m_run=0;
    QPointer<Jump3DView> m_view;
};
