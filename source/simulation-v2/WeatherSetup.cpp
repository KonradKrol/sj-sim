#include "../global/AppPaths.h"
#include "../balance/BalanceRuntime.h"
#include "../balance/BalanceLabModel.h"
#include "WeatherSetup.h"
#include "ProfileBridge.h"
#include <QRandomGenerator>
#include <QDir>
#include <QUrl>
#include "../global/CountryCodes.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace {
constexpr double pi=3.14159265358979323846;
SimulationV2::Wind mean(const SimulationV2::WindParameters &wind) {
    SimulationV2::Wind result;
    for(const auto &point:wind.references){result.head+=point.value.head/wind.references.size();result.cross+=point.value.cross/wind.references.size();}
    return result;
}
double angle(SimulationV2::Wind value) {return std::fmod(std::atan2(value.cross,value.head)*180/pi+360,360);}
SimulationV2::Wind polar(double strength,double degrees) {return {strength*std::cos(degrees*pi/180),strength*std::sin(degrees*pi/180)};}
// Piecewise linear response: retain medium settings, soften the upper tail.
double temporalResponse(double v) {
    const double y[]{0,.12,.24,.30,.36};
    const int i=std::min(3,int(v*4));return y[i]+(y[i+1]-y[i])*(v*4-i);
}
double temporalLevel(double amplitude) {
    const double y[]{0,.12,.24,.30,.36};
    for(int i=0;i<4;++i)if(amplitude<=y[i+1])return (i+(amplitude-y[i])/(y[i+1]-y[i]))*25;
    return 100;
}
int windLevel(double value) { return value<12?0:value<40?1:value<59?2:value<83?3:4; }
bool bounded(double v,double lo,double hi) {return std::isfinite(v) && v>=lo && v<=hi;}
void sampleReferences(SimulationV2::WindParameters &wind,double k,double differences,SimulationV2::Wind centre,SimulationV2::Seed seed) {
    SimulationV2::SeededRandom rng(SimulationV2::deriveSeed(seed,99));wind.references.clear();SimulationV2::Wind average;
    for(int i=0;i<6;++i){const SimulationV2::Wind offset{rng.uniform(-1,1),rng.uniform(-1,1)};average.head+=offset.head/6;average.cross+=offset.cross/6;wind.references.push_back({k*1.2*(i+.5)/6,offset});}
    for(auto &point:wind.references){point.value.head=centre.head+(point.value.head-average.head)*differences*.025;point.value.cross=centre.cross+(point.value.cross-average.cross)*differences*.025;}
}
}
SimulationWeatherSetup::SimulationWeatherSetup(QObject *parent):QObject(parent) {
    setProperty("balanceProfile",BalanceRuntime::gameCapture().toVariantMap());seed=QRandomGenerator::global()->generate64();rebuild();
}
void SimulationWeatherSetup::setHill(const HillProfile &profile) {
    HillProfile checked;QString validationError;
    if(!HillProfile::fromJson(profile.toJson(),checked,validationError)){error=validationError;emit changed();return;}
    const bool contextChanged=hill.toJson()!=profile.toJson();
    const bool newHill=!hasHill || hill.id!=profile.id;
    const double previousK=hill.k;hill=profile;hasHill=true;
    if(newHill){suggest();return;}
    if(previousK!=hill.k) {
        for(auto &point:wind.references)point.distance*=hill.k/previousK;
        wind.correlationMetres*=hill.k/previousK;wind.gustWidthMetres*=hill.k/previousK;rebuild();
    } else if(contextChanged) {error.clear();emit changed();}
}
void SimulationWeatherSetup::clearHill() {if(!hasHill)return;hasHill=false;error.clear();emit changed();emit previewChanged();}
void SimulationWeatherSetup::inferControls() {
    variability=std::clamp(temporalLevel(std::max({wind.temporalAmplitude/2.2,wind.gustAmplitude/4.8,wind.trendAmplitude/3.7})),0.0,100.0);
    const auto average=mean(wind);requestedStrength=average.strength();if(requestedStrength>1e-9)requestedDirection=angle(average);double spread=0;
    for(const auto &point:wind.references)spread+=std::hypot(point.value.head-average.head,point.value.cross-average.cross)/wind.references.size();
    differences=std::clamp(std::max(wind.spatialAmplitude/1.5,spread/1.5)*100,0.0,100.0);
}
void SimulationWeatherSetup::rebuild() {
    precipitation.scenario=SimulationV2::PrecipitationScenario::None;precipitation.intensity=0;
    weather=std::make_shared<SimulationV2::ContinuousWeather>(seed,wind,precipitation);
    error.clear();emit changed();emit previewChanged();
}
namespace {
struct WindField { const char *name; double SimulationV2::WindParameters::*value; };
constexpr WindField windFields[]{
    {"temporal-amplitude",&SimulationV2::WindParameters::temporalAmplitude},{"spatial-amplitude",&SimulationV2::WindParameters::spatialAmplitude},
    {"correlation-seconds",&SimulationV2::WindParameters::correlationSeconds},{"correlation-metres",&SimulationV2::WindParameters::correlationMetres},
    {"gust-amplitude",&SimulationV2::WindParameters::gustAmplitude},{"gust-probability",&SimulationV2::WindParameters::gustProbability},
    {"gust-period",&SimulationV2::WindParameters::gustPeriodSeconds},{"gust-width",&SimulationV2::WindParameters::gustWidthMetres},
    {"gust-travel",&SimulationV2::WindParameters::gustTravelMetresPerSecond},{"maximum-strength",&SimulationV2::WindParameters::maximumStrength},
    {"trend-amplitude",&SimulationV2::WindParameters::trendAmplitude},{"trend-period",&SimulationV2::WindParameters::trendPeriodSeconds},
    {"trend-transition",&SimulationV2::WindParameters::trendTransitionSeconds},{"activity-variation",&SimulationV2::WindParameters::activityVariation},
    {"activity-correlation",&SimulationV2::WindParameters::activityCorrelationSeconds},{"fast-correlation",&SimulationV2::WindParameters::fastCorrelationSeconds}};
}
QJsonObject SimulationWeatherSetup::saved() const {
    QJsonArray points,zeroes;QJsonObject parameters;
    for(const auto &point:wind.references)points.append(QJsonArray{point.distance,point.value.head,point.value.cross});
    for(const double direction:stationZeroDirections)zeroes.append(direction);
    for(const auto &field:windFields)parameters[field.name]=wind.*field.value;
    return {{"seed",QString::number(seed)},{"points",points},{"zero-directions",zeroes},{"wind",parameters},{"preset",preset},{"modified",modified},
        {"variability",variability},{"variability-custom",variabilityCustom},{"differences",differences},{"differences-custom",differencesCustom},
        {"direction",requestedDirection},{"strength",requestedStrength}};
}
bool SimulationWeatherSetup::restore(const QJsonObject &state) {
    bool valid=false;const auto savedSeed=state["seed"].toString().toULongLong(&valid);
    auto next=wind;next.references.clear();
    for(const auto &entry:state["points"].toArray()){const auto point=entry.toArray();next.references.push_back({point.at(0).toDouble(),{point.at(1).toDouble(),point.at(2).toDouble()}});}
    const auto parameters=state["wind"].toObject();
    for(const auto &field:windFields)next.*field.value=parameters[field.name].toDouble(next.*field.value);
    const auto zeroes=state["zero-directions"].toArray();
    if(!valid || zeroes.size()!=int(stationZeroDirections.size()) || !hasHill)return false;
    try{next.validate();}catch(const std::exception &){return false;}
    seed=savedSeed;wind=next;for(int i=0;i<zeroes.size();++i)stationZeroDirections[size_t(i)]=zeroes[i].toDouble();
    preset=state["preset"].toInt(-1);modified=state["modified"].toBool();
    variability=state["variability"].toDouble();variabilityCustom=state["variability-custom"].toBool();
    differences=state["differences"].toDouble();differencesCustom=state["differences-custom"].toBool();
    requestedDirection=state["direction"].toDouble();requestedStrength=state["strength"].toDouble();
    rebuild();return true;
}
void SimulationWeatherSetup::regenerate(bool includePrecipitation) {
    stationZeroDirections.fill(0);
    seed=QRandomGenerator::global()->generate64();SimulationV2::SeededRandom rng(SimulationV2::deriveSeed(seed,0));
    const auto proposed=SimulationV2::proposeWeather(SimulationV2::weatherProposalContext(hill,surface,eventDate.month()),rng,BalanceLab::generatorValues(QJsonObject::fromVariantMap(property("balanceProfile").toMap())));
    wind=proposed.wind;
    if(includePrecipitation)precipitation=proposed.precipitation;
    preset=-1;modified=false;variabilityCustom=differencesCustom=false;inferControls();rebuild();
}
void SimulationWeatherSetup::suggest() {if(!hasHill)return;precipitationEdited=false;regenerate(true);}
void SimulationWeatherSetup::applyPreset(int index) {
    if(!hasHill || index<0 || index>=SimulationV2::weatherPresetCount)return;
    stationZeroDirections.fill(0);
    seed=QRandomGenerator::global()->generate64();SimulationV2::SeededRandom rng(SimulationV2::deriveSeed(seed,0));
    wind=SimulationV2::sampleWeatherPreset(static_cast<SimulationV2::WeatherPreset>(index),hill.k,rng,BalanceLab::generatorValues(QJsonObject::fromVariantMap(property("balanceProfile").toMap()))).wind;
    preset=index;modified=false;variabilityCustom=differencesCustom=false;inferControls();rebuild();
}
void SimulationWeatherSetup::reroll() {
    if(preset>=0 && !modified){applyPreset(preset);return;}
    if(preset<0 && !modified){regenerate(!precipitationEdited);return;}
    seed=QRandomGenerator::global()->generate64();sampleReferences(wind,hill.k,differences,polar(requestedStrength,requestedDirection),seed);rebuild();
}
QVariantMap SimulationWeatherSetup::values() const {
    QVariantMap result{{"ready",hasHill},{"preset",preset},{"modified",modified},{"seed",QString::number(seed)},
        {"strength",requestedStrength},{"direction",requestedDirection},{"variability",variability},{"differences",differences},
        {"variabilityLevel",windLevel(variability)},{"differencesLevel",windLevel(differences)},
        {"variabilityCustom",variabilityCustom},{"differencesCustom",differencesCustom},
        {"surface",int(surface)},{"precipitationScenario",int(precipitation.scenario)},{"precipitationIntensity",precipitation.intensity},
        {"precipitationKind",int(precipitation.kind)},{"precipitationType",precipitation.scenario==SimulationV2::PrecipitationScenario::None || precipitation.intensity==0 ? 0 : int(precipitation.kind)+1},
        {"precipitationLevel",precipitation.scenario==SimulationV2::PrecipitationScenario::None ? 0 : precipitation.intensity<=3 ? 1 : precipitation.intensity<=6.5 ? 2 : 3},
        {"precipitationPattern",precipitation.scenario==SimulationV2::PrecipitationScenario::Variable || precipitation.scenario==SimulationV2::PrecipitationScenario::Increasing ? 1 : 0},
        {"precipitationVariation",precipitation.variation},{"precipitationIncrease",precipitation.increasePerMinute},
        {"hillName",hill.name},{"hs",hill.hs},{"flag",AppPaths::flagUrl(hill.country)},{"k",hill.k}};
    result["staticWind"]=wind.temporalAmplitude==0 && wind.spatialAmplitude==0 && (wind.gustAmplitude==0 || wind.gustProbability==0) && wind.trendAmplitude==0;
    result["temporalAmplitude"]=wind.temporalAmplitude;result["correlationSeconds"]=wind.correlationSeconds;
    result["spatialAmplitude"]=wind.spatialAmplitude;result["correlationMetres"]=wind.correlationMetres;
    result["trendAmplitude"]=wind.trendAmplitude;result["trendPeriodSeconds"]=wind.trendPeriodSeconds;
    result["trendTransitionSeconds"]=wind.trendTransitionSeconds;result["activityVariation"]=wind.activityVariation;
    result["activityCorrelationSeconds"]=wind.activityCorrelationSeconds;result["fastCorrelationSeconds"]=wind.fastCorrelationSeconds;
    result["gustAmplitude"]=wind.gustAmplitude;result["gustProbability"]=wind.gustProbability;
    result["gustPeriodSeconds"]=wind.gustPeriodSeconds;result["gustWidthMetres"]=wind.gustWidthMetres;
    result["gustTravelMetresPerSecond"]=wind.gustTravelMetresPerSecond;result["maximumStrength"]=wind.maximumStrength;
    return result;
}
QVariantList SimulationWeatherSetup::references() const {
    QVariantList rows;
    for(const auto &point:wind.references)rows.append(QVariantMap{{"distance",point.distance},{"strength",point.value.strength()},{"direction",angle(point.value)}});
    return rows;
}
QVariantList SimulationWeatherSetup::presets() const {
    return {tr("Stabilny w plecy"),tr("Mocno pod narty"),tr("Loteria"),tr("Zmienny boczny"),tr("Cisza"),
        tr("Spokojnie pod narty"),tr("Mocno w plecy"),tr("Spokojny boczny"),tr("Zmiennie pod narty"),
        tr("Zmiennie w plecy"),tr("Różny na zeskoku")};
}
QVariantList SimulationWeatherSetup::preview() const {
    QVariantList rows;
    for(int i=0;i<6;++i) {
        const double distance=hill.k*1.2*(i+.5)/6;const auto value=weather->wind(distance,origin+previewTime);
        rows.append(QVariantMap{{"distance",distance},{"strength",value.strength()},{"direction",angle(value)},{"head",value.head},{"cross",value.cross}});
    }
    return rows;
}
QVariantList SimulationWeatherSetup::basePreview() const {
    QVariantList rows;
    for(int i=0;i<6;++i) {
        auto point=station(i);const double radians=point["direction"].toDouble()*pi/180;
        point["head"]=point["strength"].toDouble()*std::cos(radians);point["cross"]=point["strength"].toDouble()*std::sin(radians);rows.append(point);
    }
    return rows;
}
void SimulationWeatherSetup::setPreviewOrigin(double value) {if(!bounded(value,0,1e12-100000) || origin==value)return;origin=value;emit previewChanged();}
void SimulationWeatherSetup::setPreviewSeconds(double value) {if(!bounded(value,0,3600) || previewTime==value)return;previewTime=value;emit previewChanged();}
void SimulationWeatherSetup::setLevel(const QString &key,int level) {
    if (!hasHill || level<0 || level>4 || (key!="variability" && key!="differences")) return;
    const double current=key=="variability"?variability:differences;
    bool &custom=key=="variability"?variabilityCustom:differencesCustom;
    if (windLevel(current)==level) {
        if(custom){custom=false;emit changed();}
        return;
    }
    static const double low[]{0,18,40,65,86}, high[]{3,30,59,80,100};
    applyValue(key, low[level]+QRandomGenerator::global()->generateDouble()*(high[level]-low[level]),false);
}
void SimulationWeatherSetup::setCustom(const QString &key) {
    if(!hasHill)return;
    if(key=="variability") {if(variabilityCustom)return;variabilityCustom=true;}
    else if(key=="differences") {if(differencesCustom)return;differencesCustom=true;}
    else return;
    emit changed();
}
void SimulationWeatherSetup::setValue(const QString &key,double value) {applyValue(key,value,true);}
void SimulationWeatherSetup::applyValue(const QString &key,double value,bool customEdit) {
    if(!hasHill || !std::isfinite(value))return;
    auto next=wind;auto nextPrecipitation=precipitation;
    double nextVariability=variability,nextDifferences=differences;
    bool windEdit=true;
    if(key=="strength" || key=="direction") {
        if(!bounded(value,0,key=="strength"?10:360))return;
        const auto average=mean(next);const double rotation=(value-requestedDirection)*pi/180;
        if(key=="strength") {
            const auto target=polar(value,requestedDirection);
            for(auto &point:next.references){point.value.head+=target.head-average.head;point.value.cross+=target.cross-average.cross;}
        } else for(auto &point:next.references) {
            const auto old=point.value;point.value={old.head*std::cos(rotation)-old.cross*std::sin(rotation),old.head*std::sin(rotation)+old.cross*std::cos(rotation)};
        }
    } else if(key=="variability") {
        if(!bounded(value,0,100))return;
        nextVariability=value;const double v=value/100;
        // Absolute amplitudes: stronger baseline wind never implies higher lottery.
        const double response=temporalResponse(v);
        next.temporalAmplitude=2.2*response;next.trendAmplitude=3.7*response;next.activityVariation=.75*v;
        next.correlationSeconds=180-150*v;next.trendPeriodSeconds=300-210*v;
        next.trendTransitionSeconds=std::min(next.trendPeriodSeconds*.3,20-14*v);
        next.gustAmplitude=4.8*response;next.gustProbability=.6*v;next.gustPeriodSeconds=25-10*v;
        next.fastCorrelationSeconds=12-6*v;next.spatialAmplitude=1.5*differences/100*v;
    } else if(key=="differences") {
        if(!bounded(value,0,100))return;
        nextDifferences=value;sampleReferences(next,hill.k,value,polar(requestedStrength,requestedDirection),seed);
        next.spatialAmplitude=1.5*value/100*variability/100;
    } else if(key=="surface") {
        if(value!=0 && value!=1)return;
        surface=static_cast<SimulationV2::Surface>(int(value));emit changed();return;
    } else if(key.startsWith("precipitation")) {
        windEdit=false;
        if(key=="precipitationType") {
            if(value!=std::floor(value) || !bounded(value,0,2))return;
            if(value==0)nextPrecipitation.scenario=SimulationV2::PrecipitationScenario::None;
            else {
                nextPrecipitation.kind=static_cast<SimulationV2::PrecipitationKind>(int(value)-1);
                if(nextPrecipitation.scenario==SimulationV2::PrecipitationScenario::None)nextPrecipitation.scenario=SimulationV2::PrecipitationScenario::Stable;
                if(nextPrecipitation.intensity==0)nextPrecipitation.intensity=2;
            }
        }
        else if(key=="precipitationKind") {if(value!=0 && value!=1)return;nextPrecipitation.kind=static_cast<SimulationV2::PrecipitationKind>(int(value));}
        else if(key=="precipitationLevel") {
            if(value!=std::floor(value) || !bounded(value,0,3))return;
            static const double intensities[]{0,2,5,9};nextPrecipitation.intensity=intensities[int(value)];
            if(value==0)nextPrecipitation.scenario=SimulationV2::PrecipitationScenario::None;
            else if(nextPrecipitation.scenario==SimulationV2::PrecipitationScenario::None || nextPrecipitation.scenario==SimulationV2::PrecipitationScenario::Blizzard)
                nextPrecipitation.scenario=SimulationV2::PrecipitationScenario::Stable;
        }
        else if(key=="precipitationPattern") {
            if(value!=std::floor(value) || !bounded(value,0,1))return;
            static const SimulationV2::PrecipitationScenario scenarios[]{SimulationV2::PrecipitationScenario::Stable,SimulationV2::PrecipitationScenario::Variable};
            nextPrecipitation.scenario=scenarios[int(value)];
            if(nextPrecipitation.intensity==0)nextPrecipitation.intensity=2;
        }
        else if(key=="precipitationScenario") {if(value!=std::floor(value) || !bounded(value,0,4))return;nextPrecipitation.scenario=static_cast<SimulationV2::PrecipitationScenario>(int(value));if(value>0 && nextPrecipitation.intensity==0)nextPrecipitation.intensity=value==3?9:3;if(value==3)nextPrecipitation.intensity=std::max(8.0,nextPrecipitation.intensity);}
        else if(key=="precipitationIntensity")nextPrecipitation.intensity=nextPrecipitation.scenario==SimulationV2::PrecipitationScenario::Blizzard && bounded(value,0,10)?std::max(8.0,value):value;
        else if(key=="precipitationVariation")nextPrecipitation.variation=value;
        else if(key=="precipitationIncrease")nextPrecipitation.increasePerMinute=value;
        else return;
    } else {
        double *target=nullptr;
        if(key=="temporalAmplitude")target=&next.temporalAmplitude;else if(key=="correlationSeconds")target=&next.correlationSeconds;
        else if(key=="spatialAmplitude")target=&next.spatialAmplitude;else if(key=="correlationMetres")target=&next.correlationMetres;
        else if(key=="trendAmplitude")target=&next.trendAmplitude;else if(key=="trendPeriodSeconds")target=&next.trendPeriodSeconds;
        else if(key=="trendTransitionSeconds")target=&next.trendTransitionSeconds;else if(key=="activityVariation")target=&next.activityVariation;
        else if(key=="activityCorrelationSeconds")target=&next.activityCorrelationSeconds;else if(key=="fastCorrelationSeconds")target=&next.fastCorrelationSeconds;
        else if(key=="gustAmplitude")target=&next.gustAmplitude;else if(key=="gustProbability")target=&next.gustProbability;
        else if(key=="gustPeriodSeconds")target=&next.gustPeriodSeconds;else if(key=="gustWidthMetres")target=&next.gustWidthMetres;
        else if(key=="gustTravelMetresPerSecond")target=&next.gustTravelMetresPerSecond;else if(key=="maximumStrength")target=&next.maximumStrength;
        if(!target)return;
        *target=value;
        if(key=="trendPeriodSeconds")next.trendTransitionSeconds=std::min(next.trendTransitionSeconds,value*.3);
    }
    try {next.validate();nextPrecipitation.validate();}
    catch(const std::invalid_argument &){error=tr("Wartość poza zakresem. Zachowano poprzednie ustawienia.");emit changed();return;}
    wind=std::move(next);precipitation=nextPrecipitation;
    if(windEdit) {
        modified=true;
        if(key=="strength")requestedStrength=value;
        else if(key=="direction")requestedDirection=std::fmod(value,360);
        else if(key=="variability"){variability=nextVariability;variabilityCustom=customEdit;}
        else if(key=="differences"){differences=nextDifferences;differencesCustom=customEdit;}
        else inferControls();
    }
    else precipitationEdited=true;
    rebuild();
}
void SimulationWeatherSetup::setReference(int index,const QString &key,double value) {
    if(!hasHill || index<0 || index>=int(wind.references.size()) || !std::isfinite(value))return;
    auto next=wind;auto &point=next.references[std::size_t(index)];
    if(key=="distance" && bounded(value,0,hill.k*1.5))point.distance=value;
    else if(key=="strength" && bounded(value,0,15))point.value=polar(value,angle(point.value));
    else if(key=="direction" && bounded(value,0,360))point.value=polar(point.value.strength(),value);
    else return;
    try {next.validate();}catch(const std::invalid_argument &){error=tr("Punkty muszą być ustawione w rosnącej kolejności odległości.");emit changed();return;}
    wind=std::move(next);modified=true;rebuild();
}

QVariantMap SimulationWeatherSetup::referenceAt(double distance) const {
    if(!hasHill || !bounded(distance,0,hill.k*1.5))return {};
    auto base=wind;base.temporalAmplitude=base.spatialAmplitude=base.trendAmplitude=base.gustAmplitude=0;
    const auto value=SimulationV2::ContinuousWeather(seed,base).wind(distance,0);
    int index=-1;for(std::size_t i=0;i<wind.references.size();++i)if(std::abs(wind.references[i].distance-distance)<.05){index=int(i);break;}
    return {{"strength",value.strength()},{"direction",angle(value)},{"index",index}};
}

void SimulationWeatherSetup::putReference(double distance,double strength,double direction) {
    if(!hasHill || !bounded(distance,0,hill.k*1.5) || !bounded(strength,0,15) || !bounded(direction,0,360))return;
    auto next=wind;
    auto point=std::lower_bound(next.references.begin(),next.references.end(),distance,[](const SimulationV2::WindReference &p,double d){return p.distance<d;});
    if(point!=next.references.end() && std::abs(point->distance-distance)<.05)point->value=polar(strength,direction);
    else if(point!=next.references.begin() && std::abs((point-1)->distance-distance)<.05)(point-1)->value=polar(strength,direction);
    else {
        if(next.references.size()>=1000){error=tr("Osiągnięto limit punktów wiatru.");emit changed();return;}
        next.references.insert(point,{distance,polar(strength,direction)});
    }
    next.validate();wind=std::move(next);modified=true;rebuild();
}

void SimulationWeatherSetup::removeReference(int index) {
    if(!hasHill || wind.references.size()<=1 || index<0 || index>=int(wind.references.size()))return;
    wind.references.erase(wind.references.begin()+index);modified=true;rebuild();
}

QVariantMap SimulationWeatherSetup::station(int index) const {
    if(!hasHill || index<0 || index>=6)return {};
    const double distance=hill.k*1.2*(index+.5)/6;
    auto result=referenceAt(distance);result["distance"]=distance;
    if(result["strength"].toDouble()<1e-8)result["direction"]=stationZeroDirections[std::size_t(index)];
    return result;
}

void SimulationWeatherSetup::setStation(int index,const QString &key,double value) {
    if(!hasHill || index<0 || index>=6 || !std::isfinite(value))return;
    if((key!="strength" || !bounded(value,0,15)) && (key!="direction" || !bounded(value,0,360)))return;
    if(key=="direction")stationZeroDirections[std::size_t(index)]=std::fmod(value,360);
    auto next=wind;next.references.clear();
    for(int i=0;i<6;++i) {
        const auto point=station(i);
        next.references.push_back({point["distance"].toDouble(),polar(point["strength"].toDouble(),point["direction"].toDouble())});
    }
    const auto current=station(index);
    next.references[std::size_t(index)].value=polar(key=="strength"?value:current["strength"].toDouble(),key=="direction"?value:current["direction"].toDouble());
    next.validate();wind=std::move(next);modified=true;rebuild();
}
