#pragma once
#include <QJsonObject>
#include <QString>
#include <array>

// Authoring data for the next simulation model; the current engine does not read it.
struct HillProfile {
    QString id, name, country="POL", sourceId;
    double k=120, hs=134, record=0;
    double pointsAtK=60, pointsPerMetre=1.8, gatePoints=5, headwindPoints=8, tailwindPoints=12;
    // Take-off/flight, forgiving/demanding landing, variable/stable wind,
    // prevailing headwind/tailwind (weather traits affect automatic proposals).
    // Sign chooses a side; magnitude 1..4 selects its strength; zero means neither.
    std::array<int,5> perks{{0,0,0,0,0}};
    QJsonObject geometry;
    // Where the hill stands: "latitude" and "longitude" of the take-off edge (WGS 84), optional "direction"
    // of the jump (degrees clockwise from north), "altitude" of the take-off edge above sea level and
    // "judges", the side of the judges' tower seen from the top of the inrun ("left" or "right").
    // Empty when the place is not known.
    QJsonObject location;
    static HillProfile create();
    static double automaticTailwindPoints(double headwindPoints);
    static double automaticPointsAtK(double k);
    static double automaticPointsPerMetre(double k);
    QJsonObject toJson() const;
    static bool fromJson(const QJsonObject &json,HillProfile &profile,QString &error);
    double realHs() const;
    double takeoffBias() const;
    double windVariability() const;
    double headwindProbability() const;
};
