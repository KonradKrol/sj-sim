#include "HillProfile.h"
#include "../jump3d/HillCertificate.h"
#include "../jump3d/HillGeometry.h"
#include "../simulator/Hill.h"
#include <QObject>
#include <QJsonArray>
#include <QUuid>
#include <QRegularExpression>
#include <cmath>

HillProfile HillProfile::create(){HillProfile p;p.id=QUuid::createUuid().toString(QUuid::WithoutBraces);return p;}
double HillProfile::automaticTailwindPoints(double headwindPoints){return qMin(100.,headwindPoints*1.5);}
double HillProfile::automaticPointsAtK(double k){return Hill::calculatePointsForKPoint(k);}
double HillProfile::automaticPointsPerMetre(double k){return Hill::calculatePointsForMeter(k);}
QJsonObject HillProfile::toJson()const {
    QJsonArray values;for(int value:perks)values.append(value);
    QJsonObject result{{"perkLevels",4},{"id",id},{"name",name},{"country",country},{"sourceId",sourceId},{"k",k},{"hs",hs},{"record",record},
        {"pointsAtK",automaticPointsAtK(k)},{"pointsPerMetre",automaticPointsPerMetre(k)},{"gatePoints",gatePoints},{"headwindPoints",headwindPoints},{"tailwindPoints",automaticTailwindPoints(headwindPoints)},{"perks",values}};
    if(!geometry.isEmpty())result["geometry"]=geometry;
    if(!location.isEmpty())result["location"]=location;
    return result;
}
bool HillProfile::fromJson(const QJsonObject &json,HillProfile &profile,QString &error){
    const auto fail=[&](const QString &message){error=message;return false;};
    if(json["perkLevels"].toDouble()!=4)return fail(QObject::tr("Paczka wymaga jednorazowej konwersji do czterech poziomów perków."));
    HillProfile p;p.id=json["id"].toString();
    if(QUuid(p.id).isNull() || QUuid(p.id).toString(QUuid::WithoutBraces)!=p.id)return fail(QObject::tr("Nieprawidłowy identyfikator skoczni."));
    for(const auto *key:{"name","country","sourceId"})if(!json[key].isString())return fail(QObject::tr("Nieprawidłowe dane skoczni."));
    p.name=json["name"].toString();p.country=json["country"].toString();p.sourceId=json["sourceId"].toString();
    static const QRegularExpression countryCode(QStringLiteral("^[A-Z]{3}$"));
    if(p.name.size()>100 || !countryCode.match(p.country).hasMatch())return fail(QObject::tr("Sprawdź nazwę skoczni i trzyliterowy kod kraju."));
    const auto number=[&](const char *key,double lo,double hi,double &value){value=json[key].toDouble(-1);return json[key].isDouble() && std::isfinite(value) && value>=lo && value<=hi;};
    if(!number("k",1,400,p.k) || !number("hs",p.k,500,p.hs) || !number("record",0,1000,p.record))return fail(QObject::tr("Punkt K musi być dodatni, HS nie mniejszy od K, a rekord w zakresie 0–1000 m."));
    if(!number("gatePoints",0,100,p.gatePoints) || !number("headwindPoints",0,100,p.headwindPoints) || !number("tailwindPoints",0,100,p.tailwindPoints))return fail(QObject::tr("Punktacja skoczni jest poza zakresem."));
    p.pointsAtK=automaticPointsAtK(p.k);p.pointsPerMetre=automaticPointsPerMetre(p.k);
    p.tailwindPoints=automaticTailwindPoints(p.headwindPoints);
    if(!json["perks"].isArray())return fail(QObject::tr("Nieprawidłowy zestaw perków skoczni."));
    const auto values=json["perks"].toArray();
    if(values.size()!=3 && values.size()!=4 && values.size()!=5)return fail(QObject::tr("Nieprawidłowy zestaw perków skoczni."));
    for(int i=0;i<values.size();++i){double value=values[i].toDouble(99);if(!values[i].isDouble() || !std::isfinite(value) || value!=std::floor(value) || value< -4 || value>4)return fail(QObject::tr("Nieprawidłowy poziom perka."));p.perks[std::size_t(i)]=int(value);}
    if(json.contains("geometry")){
        if(!json["geometry"].isObject())return fail(QObject::tr("Nieprawidłowy profil 3D skoczni."));
        p.geometry=json["geometry"].toObject();
        if(p.geometry["mode"]=="simple"){
            const auto levels=p.geometry["levels"].toArray();
            if(levels.size()!=6)return fail(QObject::tr("Profil 3D wymaga sześciu ustawień."));
            for(const auto &level:levels){
                const double number=level.toDouble(4);
                if(number< -3 || number>3 || number!=std::floor(number))return fail(QObject::tr("Poziomy profilu muszą mieścić się od −3 do +3."));
            }
        }else if(p.geometry["mode"]=="custom"){
            Jump3D::HillCertificate certificate;
            QString problem;
            if(!Jump3D::HillCertificate::fromJson(p.geometry["certificate"].toObject(),certificate,problem))
                return fail(QObject::tr("Sprawdź parametry profilu 3D. %1").arg(problem));
            const Jump3D::HillGeometry shape(certificate);
            if(!std::isfinite(shape.xEnd()) || !std::isfinite(shape.yU()) || shape.xP()<=0 || shape.xL()<=shape.xP() || shape.xU()<=shape.xL())
                return fail(QObject::tr("Parametry nie tworzą poprawnego przekroju skoczni."));
        }else if(!p.geometry.isEmpty())return fail(QObject::tr("Nieznany tryb profilu 3D."));
    }
    if(json.contains("location")){
        if(!json["location"].isObject())return fail(QObject::tr("Nieprawidłowe położenie skoczni."));
        const auto place=json["location"].toObject();
        QJsonObject kept;
        // A missing optional value stays unknown; a given value must make sense.
        const auto read=[&](const char *key,double lo,double hi,bool required){
            const auto value=place.value(key);
            if(value.isUndefined() || value.isNull())return !required;
            const double number=value.toDouble(qQNaN());
            if(!value.isDouble() || !std::isfinite(number) || number<lo || number>hi)return false;
            kept[key]=number;return true;
        };
        if(!place.isEmpty()){
            if(!read("latitude",-90,90,true) || !read("longitude",-180,180,true))
                return fail(QObject::tr("Podaj szerokość geograficzną od −90 do 90° i długość od −180 do 180°."));
            if(!read("direction",0,360,false))return fail(QObject::tr("Kierunek skoku musi mieścić się w zakresie 0–360°."));
            if(!read("altitude",-500,9000,false))return fail(QObject::tr("Wysokość progu musi mieścić się w zakresie od −500 do 9000 m n.p.m."));
            const auto side=place.value("judges");
            if(!side.isUndefined() && !side.isNull()){
                if(side!="left" && side!="right")return fail(QObject::tr("Wieża sędziowska może stać po lewej albo po prawej stronie."));
                kept["judges"]=side;
            }
            p.location=kept;
        }
    }
    profile=p;error.clear();return true;
}
double HillProfile::realHs()const {
    static const double easy[]{0,0.0225,0.045,0.07,0.1},hard[]{0,0.01125,0.0225,0.035,0.05};
    const int value=qBound(-4,perks[1],4);return hs*(value>=0?1+easy[value]:1-hard[-value]);
}
double HillProfile::takeoffBias()const{static const double strength[]{0,0.1125,0.225,0.3625,0.55};const int value=qBound(-4,perks[0],4);return (value>=0?1:-1)*strength[std::abs(value)];}
double HillProfile::windVariability()const{static const double variable[]{1,1.2625,1.575,1.975,2.5},stable[]{1,0.8125,0.625,0.4375,0.25};const int value=qBound(-4,perks[2],4);return value>=0?variable[value]:stable[-value];}
double HillProfile::headwindProbability()const{static const double probability[]{0.5,0.65,0.77,0.865,0.94};const int value=qBound(-4,perks[3],4);return value>=0?probability[value]:1-probability[-value];}
