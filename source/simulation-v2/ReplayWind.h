#pragma once
#include "Weather.h"
#include <QJsonArray>
#include <QJsonObject>
#include <memory>

namespace ReplayWind {
struct WindField { const char *name; double SimulationV2::WindParameters::*value; };
inline constexpr WindField windFields[]{
    {"temporal-amplitude",&SimulationV2::WindParameters::temporalAmplitude},{"spatial-amplitude",&SimulationV2::WindParameters::spatialAmplitude},
    {"correlation-seconds",&SimulationV2::WindParameters::correlationSeconds},{"correlation-metres",&SimulationV2::WindParameters::correlationMetres},
    {"gust-amplitude",&SimulationV2::WindParameters::gustAmplitude},{"gust-probability",&SimulationV2::WindParameters::gustProbability},
    {"gust-period",&SimulationV2::WindParameters::gustPeriodSeconds},{"gust-width",&SimulationV2::WindParameters::gustWidthMetres},
    {"gust-travel",&SimulationV2::WindParameters::gustTravelMetresPerSecond},{"maximum-strength",&SimulationV2::WindParameters::maximumStrength},
    {"trend-amplitude",&SimulationV2::WindParameters::trendAmplitude},{"trend-period",&SimulationV2::WindParameters::trendPeriodSeconds},
    {"trend-transition",&SimulationV2::WindParameters::trendTransitionSeconds},{"activity-variation",&SimulationV2::WindParameters::activityVariation},
    {"activity-correlation",&SimulationV2::WindParameters::activityCorrelationSeconds},{"fast-correlation",&SimulationV2::WindParameters::fastCorrelationSeconds}};

// Store the generator inputs, so replays can query the same field at any frame rate.
inline QJsonObject save(const SimulationV2::ContinuousWeather &field)
{
    QJsonArray points,parameters;
    const auto &wind=field.windParameters();
    for(const auto &p:wind.references)points.append(QJsonArray{p.distance,p.value.head,p.value.cross});
    for(const auto &member:windFields)parameters.append(wind.*member.value);
    return {{"seed",QString::number(field.windSeed())},{"points",points},{"parameters",parameters}};
}
inline std::shared_ptr<const SimulationV2::WeatherField> load(const QJsonObject &data)
{
    bool valid=false;
    const auto seed=data["seed"].toString().toULongLong(&valid);
    const auto parameters=data["parameters"].toArray(),points=data["points"].toArray();
    if(!valid || parameters.size()!=int(std::size(windFields)) || points.size()>1000)return {};
    SimulationV2::WindParameters wind;
    wind.references.clear();
    for(auto item:points){
        const auto p=item.toArray();
        if(p.size()!=3 || !p[0].isDouble() || !p[1].isDouble() || !p[2].isDouble())return {};
        wind.references.push_back({p[0].toDouble(),{p[1].toDouble(),p[2].toDouble()}});
    }
    int i=0;
    for(const auto &member:windFields){
        if(!parameters[i].isDouble())return {};
        wind.*member.value=parameters[i++].toDouble();
    }
    try{return std::make_shared<SimulationV2::ContinuousWeather>(seed,wind);}
    catch(const std::exception &){return {};}
}
}
