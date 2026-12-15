#include "HillCertificate.h"
#include <algorithm>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <cmath>

namespace Jump3D {
namespace {
QString folded(const QString &text)
{
    QString result;
    for(const QChar &c:text.normalized(QString::NormalizationForm_KD))if(c.isLetterOrNumber())result.append(c.toLower());
    return result;
}
}

bool HillCertificate::fromJson(const QJsonObject &json,HillCertificate &result,QString &error)
{
    if(json["format"].toString()!="sjsim-hill-certificate" || json["version"].toInt()!=1){error="Unknown certificate format";return false;}
    HillCertificate c;
    c.id=json["id"].toString();c.place=json["place"].toString();c.name=json["name"].toString();
    c.number=json["certificate"].toString();c.country=json["country"].toString();c.validUntil=json["validUntil"].toString();
    for(const auto &value:json["matches"].toArray())c.matches.append(value.toString());
    if(c.matches.isEmpty())c.matches.append(c.place);
    c.circularInrun=json["inrunCurve"].toString("cubic")=="circle";
    const auto parameters=json["parameters"].toObject();
    bool valid=true;
    const auto read=[&](const char *key,double low,double high,bool required=true,double fallback=0) {
        const auto value=parameters[QLatin1String(key)];
        if(!value.isDouble()) {
            if(required && valid){valid=false;error=QString("Missing certificate parameter %1").arg(QLatin1String(key));}
            return fallback;
        }
        const double number=value.toDouble();
        if((!std::isfinite(number) || number<low || number>high) && valid){valid=false;error=QString("Certificate parameter %1 is out of range").arg(QLatin1String(key));}
        return number;
    };
    c.hs=read("HS",10,400);c.k=read("K",8,350);
    c.e1=read("e1",10,250);c.es=read("es",0,80,false);c.e2=read("e2",5,250,false,c.e1-c.es);
    c.t=read("t",1,15);c.gamma=read("gamma",15,45);c.alpha=read("alpha",4,15);c.r1=read("r1",10,250);
    c.h=read("h",2,200);c.n=read("n",5,300);c.s=read("s",0,8);
    c.l1=read("l1",0,160,false);c.l2=read("l2",0,100,false);
    c.beta=read("beta",10,45);c.beta0=read("beta0",0,15,false,c.beta/6);
    c.betaP=read("betaP",10,45,false,c.beta);c.betaL=read("betaL",5,45,false,c.beta);
    c.rL=read("rL",0,1000,false);c.r2=read("r2",10,400);c.r2L=read("r2L",10,1000,false,c.r2);
    c.zU=read("zU",3,250,false);c.p=read("P",5,320,false,c.k-c.l1);
    c.a=read("a",20,250,false,18.9+1.113*c.k-.00482*c.k*c.k);c.outrunSlope=read("delta",-25,15,false);c.outrunRadius=read("ru",20,600,false,c.r2);
    c.b1=read("b1",1,6,false,2.5);c.b2=read("b2",2,20,false,.068*c.k);c.bK=read("bK",4,60,false,.2*c.k);c.bU=read("bU",4,70,false,.22*c.k);
    c.d=read("d",2,300,false,.6*c.k);c.q=read("q",2,120,false,.2*c.k);c.v0=read("V0",8,40,false);
    if(!valid)return false;
    if(c.gamma<=c.alpha || c.e1<c.e2 || c.e1<c.t+5 || c.hs<c.k || c.n<=c.h || c.beta0>=c.betaP){error="Certificate parameters contradict each other";return false;}
    c.gateSpacing=json["gateSpacing"].toDouble();c.gates=json["gates"].toInt();
    if(c.gateSpacing<=0)c.gateSpacing=.6;
    if(c.gates<=0)c.gates=std::max(1,int(std::lround((c.e1-c.e2)/c.gateSpacing))+1);
    result=c;return true;
}

CertificateLibrary::CertificateLibrary(const QString &folder)
{
    if(!folder.isEmpty())read(folder); // a user's file wins over a built-in one with the same id
    read(QStringLiteral(":/jump3d/certificates"));
    std::stable_sort(m_certificates.begin(),m_certificates.end(),[](const auto &a,const auto &b){const auto x=folded(a.place),y=folded(b.place);return x!=y?x<y:a.hs<b.hs;});
}

void CertificateLibrary::read(const QString &folder)
{
    const QDir directory(folder);
    for(const auto &entry:directory.entryInfoList({"*.json"},QDir::Files,QDir::Name)) {
        QFile file(entry.filePath());
        if(!file.open(QIODevice::ReadOnly)){m_errors.append(entry.fileName()+": "+file.errorString());continue;}
        HillCertificate certificate;QString error;
        if(!HillCertificate::fromJson(QJsonDocument::fromJson(file.readAll()).object(),certificate,error)){m_errors.append(entry.fileName()+": "+error);continue;}
        bool known=false;for(const auto &existing:m_certificates)known=known || existing.id==certificate.id;
        if(!known)m_certificates.append(certificate);
    }
}

const HillCertificate *CertificateLibrary::find(const QString &hillName,double k,double hs) const
{
    const QString wanted=folded(hillName);const HillCertificate *best=nullptr;
    for(const auto &c:m_certificates)for(const auto &match:c.matches) {
        const QString name=folded(match);
        // The same place can own several hills; the size decides which one it is.
        if(!name.isEmpty() && wanted.startsWith(name) && std::abs(c.k-k)<=.04*c.k && std::abs(c.hs-hs)<=.055*c.hs && (!best || std::abs(c.hs-hs)<std::abs(best->hs-hs)))best=&c;
    }
    if(best || hs<=0)return best;
    // A hill whose construction point was entered differently is still the same one when its name
    // and its size belong to a single certificate only.
    int count=0;
    for(const auto &c:m_certificates)for(const auto &match:c.matches)
        if(const QString name=folded(match);!name.isEmpty() && wanted.startsWith(name) && std::abs(c.hs-hs)<=.012*c.hs){if(&c!=best){best=&c;++count;}break;}
    return count==1?best:nullptr;
}

}
