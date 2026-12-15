#ifndef COMPETITIONRULES_H
#define COMPETITIONRULES_H

#include "../utilities/Identifiable.h"
#include "RoundInfo.h"
#include <QVector>
#include <QString>
#include <QJsonObject>
#include <QByteArray>

class CompetitionRules : public Identifiable
{
public:
    CompetitionRules(const QString & name = "");
    enum CompetitionType{
        Individual,
        Team
    };

    enum KOGroupsSelectionType{
        Classic,
        ForLargerGroups,
        BasketsDraw,
        Random,
        Manual,
        Interleaved=5,
        BasketsNoCompatriots=6,
        BalancedPotential=7
    };
    enum WindMeasurementType {
        LegacyWindMeasurement=0,
        InstantWindMeasurement,
        SensorWindMeasurement,
        WeightedWindMeasurement,
        FisApproximationWindMeasurement=WeightedWindMeasurement,
        DenseWindMeasurement,
        ImprovedWindMeasurement=DenseWindMeasurement,
        FlightWindMeasurement
    };
    int getWindMeasurementType() const { return ImprovedWindMeasurement; }
    bool setWindMeasurementType(int value) {
        if(value<LegacyWindMeasurement || value>FlightWindMeasurement)return false;
        if(value==LegacyWindMeasurement || value==InstantWindMeasurement || value==SensorWindMeasurement)value=FisApproximationWindMeasurement;
        windMeasurementType=static_cast<WindMeasurementType>(value);return true;
    }
    static bool validateWindMeasurementJson(const QJsonObject &object);

private:
    QString name;
    short competitionType;
    QVector<RoundInfo> rounds;

    bool has95HSRule;
    bool hasWindCompensations;
    bool hasGateCompensations;
    bool hasJudgesPoints;
    bool hasDsq;

    int jumpersInTeamCount;

    short windAverageCalculatingType;
    short windCompensationDistanceEffect;
    WindMeasurementType windMeasurementType=ImprovedWindMeasurement;

    bool hillRecordBreaking;
    bool koWaitTogether=false; // in a knockout round of pairs the first athlete waits for the other one at the bottom

public:
    static QJsonObject getJsonObject(const CompetitionRules &competitionRule);
    static QVector<CompetitionRules> getCompetitionRulesVectorFromJson(const QByteArray & bytes);
    static CompetitionRules getFromJson(const QJsonObject & obj);

    bool getHas95HSRule() const;
    void setHas95HSRule(bool newHas95HSRule);
    bool getHasWindCompensations() const;
    void setHasWindCompensations(bool newHasWindCompensations);
    bool getHasGateCompensations() const;
    void setHasGateCompensations(bool newHasGateCompensations);
    bool getHasJudgesPoints() const;
    void setHasJudgesPoints(bool newHasJudgesPoints);
    short getCompetitionType() const;
    void setCompetitionType(short newCompetitionType);
    QVector<RoundInfo> getRounds() const;
    void setRounds(const QVector<RoundInfo> &newRounds);
    QVector<RoundInfo> & getRoundsReference();
    QVector<double> getRoundPointWeights(int round) const;
    bool hasRoundPointAdjustments() const;
    QString getName() const;
    void setName(const QString &newName);
    int getJumpersInTeamCount() const;
    void setJumpersInTeamCount(int newJumpersInTeamCount);
    bool getHasDsq() const;
    void setHasDsq(bool newHasDsq);
    short getWindAverageCalculatingType() const;
    void setWindAverageCalculatingType(short newWindAverageCalculatingType);
    short getWindCompensationDistanceEffect() const;
    void setWindCompensationDistanceEffect(short newWindCompensationDistanceEffect);
    bool getHillRecordBreaking() const;
    bool getKoWaitTogether() const {return koWaitTogether;}
    void setKoWaitTogether(bool wait) {koWaitTogether=wait;}
    void setHillRecordBreaking(bool newHillRecordBreaking);
};

#endif // COMPETITIONRULES_H
