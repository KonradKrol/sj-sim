#include "AthleteProfile.h"
#include <QJsonArray>
#include <QObject>
#include <QUuid>
#include <QRegularExpression>
#include <cmath>

QJsonObject AthleteAppearance::toJson(bool includeColours) const
{
    QJsonObject result{{"skis",skis},{"spread",spread},{"lean",lean},{"flightHeight",flightHeight},
                       {"stability",stability},{"asymmetry",asymmetry},
                       {"entrySpeed",entrySpeed},{"skiAsymmetry",skiAsymmetry},{"armHeight",armHeight},
                       {"height",height},{"rightFoot",rightFoot}};
    if(includeColours) {
        result["suit"]=suit;
        result["legsBack"]=legsBack.isEmpty()?suit:legsBack;
        result["sleeves"]=sleeves.isEmpty()?suit:sleeves;
        result["sleevesBack"]=sleevesBack.isEmpty()?result.value("sleeves"):QJsonValue(sleevesBack);
        result["helmet"]=helmet;
        result["skiColour"]=skiColour;
        result["boots"]=boots;
    }
    return result;
}

bool AthleteAppearance::fromJson(const QJsonObject &json,AthleteAppearance &appearance)
{
    AthleteAppearance candidate;
    const auto readInt=[&](const char *key,int &value,int low,int high){
        const auto field=json.value(key);
        if(field.isUndefined())return true;
        const double number=field.toDouble(high+1);
        if(number<low || number>high || number!=std::floor(number))return false;
        value=int(number);
        return true;
    };
    for(const auto &entry:{std::pair<const char *,int &>{"skis",candidate.skis},{"spread",candidate.spread},
        {"lean",candidate.lean},{"flightHeight",candidate.flightHeight},{"stability",candidate.stability},{"asymmetry",candidate.asymmetry},
        {"entrySpeed",candidate.entrySpeed},{"skiAsymmetry",candidate.skiAsymmetry},{"armHeight",candidate.armHeight}})
        if(!readInt(entry.first,entry.second,-6,6))return false;
    // Normalize the extremes saved by the first version of the appearance editor.
    if(!readInt("height",candidate.height,140,215))return false;
    candidate.height=qBound(minimumHeight,candidate.height,maximumHeight);
    if(json.contains("rightFoot") && !json.value("rightFoot").isBool())return false;
    candidate.rightFoot=json.value("rightFoot").toBool();
    static const QRegularExpression hex(QStringLiteral("^#[0-9a-fA-F]{6}$"));
    for(const auto &entry:{std::pair<const char *,QString &>{"suit",candidate.suit},
        {"legsBack",candidate.legsBack},{"sleeves",candidate.sleeves},{"sleevesBack",candidate.sleevesBack},
        {"helmet",candidate.helmet},{"skiColour",candidate.skiColour},{"boots",candidate.boots}}){
        const auto field=json.value(entry.first);
        if(field.isUndefined())continue;
        if(!hex.match(field.toString()).hasMatch())return false;
        entry.second=field.toString().toLower();
    }
    if(candidate.legsBack.isEmpty())candidate.legsBack=candidate.suit;
    if(candidate.sleeves.isEmpty())candidate.sleeves=candidate.suit;
    if(candidate.sleevesBack.isEmpty())candidate.sleevesBack=candidate.sleeves;
    appearance=candidate;
    return true;
}

AthleteProfile AthleteProfile::create(){AthleteProfile p;p.id=QUuid::createUuid().toString(QUuid::WithoutBraces);return p;}
QJsonObject AthleteProfile::toJson() const {
    QJsonArray values;for(int p:perks)values.append(p);
    return {{"perkLevels",4},{"id",id},{"name",name},{"surname",surname},{"country",country},{"portrait",portrait},{"photoPath",photoPath},
        {"overall",overall},{"form",form},{"landing",landing},{"birthYear",birthYear},
        {"personalBest",personalBest},{"perks",values},{"sourceId",sourceId},{"appearance",appearance.toJson()}};
}
bool AthleteProfile::fromJson(const QJsonObject &j,AthleteProfile &result,QString &error){
    const auto fail=[&](const QString &message){error=message;return false;};
    if(j["perkLevels"].toDouble()!=4)return fail(QObject::tr("Paczka wymaga jednorazowej konwersji do czterech poziomów perków."));
    AthleteProfile p;
    p.id=j["id"].toString();
    if(QUuid(p.id).isNull() || QUuid(p.id).toString(QUuid::WithoutBraces)!=p.id)return fail(QObject::tr("Nieprawidłowy identyfikator skoczka."));
    for(const auto *key:{"name","surname","country","portrait","sourceId"})if(!j[key].isString())return fail(QObject::tr("Nieprawidłowe dane profilu."));
    p.name=j["name"].toString();p.surname=j["surname"].toString();p.country=j["country"].toString();p.portrait=j["portrait"].toString();p.sourceId=j["sourceId"].toString();
    if(j.contains("photoPath") && !j["photoPath"].isString())return fail(QObject::tr("Nieprawidłowa ścieżka zdjęcia."));
    p.photoPath=j["photoPath"].toString();
    p.photoPath.replace('\\','/');
    const auto segments=p.photoPath.split('/');
    if(p.photoPath.size()>4096 || p.photoPath.contains(QChar::Null) || p.photoPath.startsWith('/') || p.photoPath.contains(':') || segments.contains("..") || segments.contains("."))
        return fail(QObject::tr("Podaj ścieżkę względną wobec folderu paczki, np. zdjecia/skoczek.jpg."));
    static const QRegularExpression countryCode(QStringLiteral("^[A-Z]{3}$"));
    static const QRegularExpression portraitPath(QStringLiteral("^portraits/[a-f0-9]{64}\\.png$"));
    if(p.name.size()>100 || p.surname.size()>100 || !countryCode.match(p.country).hasMatch())return fail(QObject::tr("Sprawdź imię, nazwisko i trzyliterowy kod kraju."));
    if(!p.portrait.isEmpty() && !portraitPath.match(p.portrait).hasMatch())return fail(QObject::tr("Nieprawidłowa ścieżka zdjęcia w paczce."));
    const auto integer=[&](const char *key,int lo,int hi,int &value){const double n=j[key].toDouble(-1);if(!j[key].isDouble() || !std::isfinite(n) || n!=std::floor(n) || n<lo || n>hi)return false;value=int(n);return true;};
    if(!integer("overall",1,100,p.overall) || !integer("form",1,100,p.form) || !integer("landing",0,4,p.landing) || !integer("birthYear",0,9999,p.birthYear))return fail(QObject::tr("Parametry skoczka są poza zakresem."));
    p.personalBest=j["personalBest"].toDouble(-1);if(!j["personalBest"].isDouble() || !std::isfinite(p.personalBest) || p.personalBest<0 || p.personalBest>1000)return fail(QObject::tr("Rekord musi mieścić się między 0 a 1000 m."));
    const auto perks=j["perks"].toArray();if(perks.size()!=3 && perks.size()!=4)return fail(QObject::tr("Nieprawidłowy zestaw perków."));
    for(int i=0;i<perks.size();++i){const double v=perks[i].toDouble(99);if(!perks[i].isDouble() || v!=std::floor(v) || v< -4 || v>4)return fail(QObject::tr("Nieprawidłowy poziom perka."));p.perks[i]=int(v);}
    if(j.contains("appearance") && (!j["appearance"].isObject() ||
        !AthleteAppearance::fromJson(j["appearance"].toObject(),p.appearance)))
        return fail(QObject::tr("Nieprawidłowy wygląd lub styl skoczka."));
    result=p;error.clear();return true;
}
