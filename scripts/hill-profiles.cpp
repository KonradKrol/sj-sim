// The landing profiles of the built-in hills for scripts/fetch-hill-surroundings.py, as JSON on the standard
// output: hill-profiles data/defaults/Packs/Hills/<pack>.json > profiles.json
// A hill without a certificate has the usual shape of its size, as in the game.
// Built with the sources of the 3D view: HillCertificate.cpp, HillGeometry.cpp and jump3d.qrc.
#include "../source/jump3d/HillCertificate.h"
#include "../source/jump3d/HillGeometry.h"
#include "../source/hills/HillProfile.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
using namespace Jump3D;

int main(int argc,char **argv)
{
    QCoreApplication app(argc,argv);
    QFile file(argc>1?argv[1]:"");
    if(!file.open(QIODevice::ReadOnly))return 1;
    const CertificateLibrary library;QJsonArray hills;
    for(const auto &value:QJsonDocument::fromJson(file.readAll()).object()["profiles"].toArray()) {
        const auto hill=value.toObject();
        QJsonObject row{{"name",hill["name"]},{"k",hill["k"]},{"hs",hill["hs"]}};
        std::optional<HillCertificate> c;
        if(const auto *known=library.find(hill["name"].toString(),hill["k"].toDouble(),hill["hs"].toDouble()))c=*known;
        else {HillProfile profile;profile.id=hill["id"].toString();profile.name=hill["name"].toString();profile.k=hill["k"].toDouble();profile.hs=hill["hs"].toDouble();c=library.geometry(profile);}
        if(c) {
            const HillGeometry shape(*c);const double end=shape.xEnd();QJsonArray xs,ys,widths;
            for(double x=std::max(5.,shape.xP()*.3);x<=std::min(end,shape.xU()+25);x+=4){xs.append(x);ys.append(shape.landingY(x));widths.append(shape.widthAt(x)*.3);}
            row["certificate"]=c->mapId();row["xs"]=xs;row["ys"]=ys;row["widths"]=widths;row["xEnd"]=end;row["inrun"]=-shape.start().x();
        }
        hills.append(row);
    }
    std::fputs(QJsonDocument(hills).toJson(QJsonDocument::Compact).constData(),stdout);
}
