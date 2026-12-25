#pragma once
#include "../../global/UserDataPaths.h"
#include "../../simulator/Jumper.h"
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QUuid>

namespace QuickResults {
inline QString key(const Jumper *j)
{
    if(!j)return {};
    const auto p=j->getSimulationProfile();
    if(p && !p->id.isEmpty())return p->id;
    return j->getCountryCode()+"/"+j->getNameAndSurname();
}
inline QDir directory(){return QDir(UserDataPaths::path("QuickResults"));}
inline QStringList files(bool teams)
{
    return directory().entryList({teams?"team-*.json":"individual-*.json"},QDir::Files|QDir::NoSymLinks,QDir::Time);
}
inline QJsonObject read(const QString &name)
{
    QFile file(directory().filePath(name));
    if(!file.open(QIODevice::ReadOnly))return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}
inline bool save(bool teams,const QString &name,const QJsonArray &order,const QJsonObject &results)
{
    const auto dir=directory();
    if(!dir.mkpath(".") || order.isEmpty() || results.isEmpty())return false;
    QSaveFile file(dir.filePath(QString(teams?"team-":"individual-")+QUuid::createUuid().toString(QUuid::WithoutBraces)+".json"));
    const auto data=QJsonDocument(QJsonObject{{"name",name},{"order",order},{"results",results}}).toJson();
    return file.open(QIODevice::WriteOnly) && file.write(data)==data.size() && file.commit();
}
}
