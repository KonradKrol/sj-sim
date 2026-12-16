#pragma once
#include <QJsonObject>
#include <QString>
#include <array>

// Visual data is optional in older packs and never used by the scoring engine.
struct AthleteAppearance {
    int skis=0, spread=0, lean=0, flightHeight=0, stability=0, asymmetry=0;
    static constexpr int minimumHeight=150, maximumHeight=205;
    int height=177;
    bool rightFoot=false;
    QString suit="#282d35", helmet="#ffffff", skiColour="#e5f500";

    QJsonObject toJson() const;
    static bool fromJson(const QJsonObject &json,AthleteAppearance &appearance);
};

// Shared athlete parameters; latent automatic-form state belongs to the save.
struct AthleteProfile {
    QString id, name, surname, country="POL", portrait, photoPath, sourceId;
    int overall=70, form=70, landing=2, birthYear=0;
    double personalBest=0;
    AthleteAppearance appearance;
    // 0: none; magnitude 1..4: perk strength; negative: opposite perk.
    std::array<int,4> perks{{0,0,0,0}};
    static AthleteProfile create();
    QJsonObject toJson() const;
    static bool fromJson(const QJsonObject &json,AthleteProfile &profile,QString &error);
};
