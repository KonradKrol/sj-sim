#pragma once
#include "../../jump3d/JumpAnimation.h"
#include "../../simulation-v2/Engine.h"
#include "../../simulation-v2/ReplayWind.h"
#include "../../simulator/JumpData.h"
#include "../../simulator/Jumper.h"
#include <QLocale>
#include <QRandomGenerator>
#include <algorithm>
#include <cmath>
#include <memory>

// Translates a jump computed by the simulation into instructions for the animation.
namespace Jump3DScript {

inline Jump3D::FlightStyle flightStyle(const AthleteAppearance &appearance)
{
    Jump3D::FlightStyle style;
    const auto atLevel=[](int level,double low,double neutral,double high) {
        return neutral+(level<0 ? neutral-low : high-neutral)*level/6.;
    };
    style.parallelSkis=atLevel(appearance.skis,.5-7.*.55/6.,style.parallelSkis,1.);
    style.skiSpread=atLevel(appearance.spread,0.,style.skiSpread,1.);
    style.forwardLean=atLevel(appearance.lean,.025,style.forwardLean,.8125);
    style.flightHeight=.5+appearance.flightHeight/12.;
    style.wobble=.5-appearance.stability*((appearance.stability<0?.65:.5)/6.);
    style.asymmetry=appearance.asymmetry/6.;
    style.entrySpeed=appearance.entrySpeed/6.;
    style.skiAsymmetry=appearance.skiAsymmetry/6.;
    style.armHeight=appearance.armHeight/6.;
    style.bodyHeight=appearance.height;
    style.rightFootFirst=appearance.rightFoot;
    return style;
}

inline QVariantMap outfit(const AthleteAppearance &appearance)
{
    const auto sleeves=appearance.sleeves.isEmpty()?appearance.suit:appearance.sleeves;
    return {{"legs",appearance.suit},{"legsBack",appearance.legsBack.isEmpty()?appearance.suit:appearance.legsBack},
            {"sleeves",sleeves},{"sleevesBack",appearance.sleevesBack.isEmpty()?sleeves:appearance.sleevesBack},
            {"helmet",appearance.helmet},{"skis",appearance.skiColour},{"boots",appearance.boots},
            {"straps","#292f3a"},{"gloves","#171a20"}};
}

inline void applyAppearance(Jump3D::JumpScript &script,const Jumper *jumper)
{
    const auto profile=jumper?jumper->getSimulationProfile():std::nullopt;
    const auto appearance=profile?profile->appearance:AthleteAppearance{};
    if(jumper)script.athleteSeed=qHash(jumper->getIDStr(),0);
    script.style=flightStyle(appearance);
    script.outfit=outfit(appearance);
}

inline Jump3D::WindFunction wind(const JumpData &jump,std::shared_ptr<const SimulationV2::WeatherField> field,double k)
{
    if(field)return [field](double distance,double seconds) {
        const auto w=field->wind(std::max(0.,distance),std::max(0.,seconds));return Jump3D::WindSample{w.head,w.cross};
    };
    // Older results store one value per sector: join them smoothly.
    QVector<Jump3D::WindSample> points;
    for(const auto &value:jump.getWinds()) {
        const double angle=value.getDirection()*3.14159265/180; // 0 in the face, 180 from behind
        points.append({std::cos(angle)*value.getStrength(),std::sin(angle)*value.getStrength()});
    }
    if(points.isEmpty())points.append({jump.getAveragedWind(),0});
    return [points,k](double distance,double seconds) {
        const double at=std::clamp(distance/std::max(1.,k)*points.size()-.5,0.,double(points.size()-1));
        const int i=int(at),n=std::min(i+1,int(points.size())-1);double f=at-i;f=f*f*(3-2*f);
        const double breath=1+.12*std::sin(seconds*1.1+distance*.05)+.06*std::sin(seconds*2.9+distance*.11);
        return Jump3D::WindSample{(points[i].head+(points[n].head-points[i].head)*f)*breath,(points[i].cross+(points[n].cross-points[i].cross)*f)*breath};
    };
}

inline Jump3D::JumpScript from(const JumpData &jump,double k,double hs,std::shared_ptr<const SimulationV2::WeatherField> field,const SimulationV2::EngineParameters &model)
{
    Jump3D::JumpScript script;script.k=k;script.hs=hs;script.gate=jump.getGate();
    script.distance=jump.getDNS() || jump.getDSQ()?0:jump.getDistance();
    const auto marks=jump.getJudges();
    switch(jump.getLanding().getType()) {
    case ::Landing::TelemarkLanding:script.landing=Jump3D::Landing::Telemark;break;
    case ::Landing::BothLegsLanding:script.landing=Jump3D::Landing::TwoFeet;break;
    case ::Landing::SupportLanding:script.landing=Jump3D::Landing::Support;break;
    default:script.landing=Jump3D::Landing::Fall;
    }
    if(!marks.isEmpty() && script.distance>0) {
        double sum=0;for(double mark:marks)sum+=mark;
        const auto kind=static_cast<SimulationV2::LandingKind>(qBound(0,int(script.landing),3));
        script.deduction=SimulationV2::LandingModel(model.landing).cleanMark(kind,script.distance,k,hs,hs)-sum/marks.size();
        // The judges disagree more about two feet and a supported landing than about a telemark.
        // Measured against the usual spread of its own kind, none of them looks unsteady more often.
        constexpr double usual=.48,spread[]{1,.82,.68,1};
        script.deduction=usual+(script.deduction-usual)*spread[int(kind)];
    }
    // Everybody has a favourite foot; the same athlete always uses the same one. On the inrun all
    // keep the classic position, the others can be chosen for a trial jump.
    applyAppearance(script,jump.getJumper());
    const auto data=jump.getSimulationV2Data();
    script.startSeconds=std::max(0.,data.value("startSeconds").toDouble());script.secondsPerK=model.flight.secondsPerK;
    script.seed=data.contains("seed")?quint64(qHash(data.value("seed").toString()))+1:quint64(jump.getDistance()*10)*7919+quint64(jump.getGate());
    script.resigned=data.value("gaveUp").toBool();
    const auto saved=data["replay"].toObject();
    if(!saved.isEmpty()){
        AthleteAppearance appearance;
        if(AthleteAppearance::fromJson(saved["appearance"].toObject(),appearance)){
            script.style=flightStyle(appearance);
            script.outfit=outfit(appearance);
        }
        script.outfit["leaderBib"]=saved["bib"].toString();
        script.athleteSeed=saved["athleteSeed"].toString().toULongLong();
        script.seed=saved["motionSeed"].toString().toULongLong();
        script.secondsPerK=saved["secondsPerK"].toDouble(script.secondsPerK);
        script.deduction=saved["deduction"].toDouble(script.deduction);
        if(auto recorded=ReplayWind::load(saved["wind"].toObject()))field=std::move(recorded);
    }
    script.wind=wind(jump,std::move(field),k);
    return script;
}


inline void remember(JumpData &jump,const std::shared_ptr<const SimulationV2::WeatherField> &field,
                     const SimulationV2::EngineParameters &model,int number,const QString &bib)
{
    const auto profile=jump.getJumper()->getSimulationProfile();
    const auto &hill=*jump.getHill();
    const auto script=from(jump,hill.getKPoint(),hill.getHSPoint(),field,model);
    QJsonObject saved{{"appearance",profile?profile->appearance.toJson():AthleteAppearance{}.toJson()},
                      {"athleteSeed",QString::number(script.athleteSeed)},{"motionSeed",QString::number(script.seed)},
                      {"secondsPerK",script.secondsPerK},{"deduction",script.deduction},{"number",number},{"bib",bib}};
    if(auto *continuous=dynamic_cast<const SimulationV2::ContinuousWeather *>(field.get()))
        saved["wind"]=ReplayWind::save(*continuous);
    auto data=jump.getSimulationV2Data();
    data["replay"]=saved;
    jump.setSimulationV2Data(data);
}
}
