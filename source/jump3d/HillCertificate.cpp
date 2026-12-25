#include "HillCertificate.h"
#include "HillGeometry.h"
#include "../hills/HillProfile.h"
#include <QCryptographicHash>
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

QJsonObject HillCertificate::toJson() const
{
    QJsonObject parameters{{"K",k},{"HS",hs},{"e1",e1},{"e2",e2},{"es",es},{"t",t},
        {"gamma",gamma},{"alpha",alpha},{"r1",r1},{"h",h},{"n",n},{"s",s},{"l1",l1},{"l2",l2},
        {"a",a},{"beta0",beta0},{"betaP",betaP},{"beta",beta},{"betaL",betaL},{"rL",rL},{"r2L",r2L},
        {"r2",r2},{"P",p},{"delta",outrunSlope},{"ru",outrunRadius},{"b1",b1},{"b2",b2},
        {"bK",bK},{"bU",bU},{"d",d},{"q",q}};
    if(v0>0)parameters["V0"]=v0;
    if(zU>0)parameters["zU"]=zU;
    return {{"format","sjsim-hill-certificate"},{"version",1},{"id",id},{"place",place},{"name",name},
        {"certificate",number},{"document",document},{"country",country},{"validUntil",validUntil},
        {"inrunCurve",circularInrun?"circle":"cubic"},{"gates",gates},{"gateSpacing",gateSpacing},
        {"matches",QJsonArray::fromStringList(matches)},{"parameters",parameters}};
}

bool HillCertificate::fromJson(const QJsonObject &json,HillCertificate &result,QString &error)
{
    if(json["format"].toString()!="sjsim-hill-certificate" || json["version"].toInt()!=1){error="Unknown certificate format";return false;}
    HillCertificate c;
    c.id=json["id"].toString();c.place=json["place"].toString();c.name=json["name"].toString();
    c.number=json["certificate"].toString();c.country=json["country"].toString();c.validUntil=json["validUntil"].toString();c.document=json["document"].toString();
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

namespace {
void applyLocation(const QJsonObject &location,HillCertificate &certificate)
{
    const auto latitude=location.value(QStringLiteral("latitude")),direction=location.value(QStringLiteral("direction"));
    if(!latitude.isDouble() || !std::isfinite(latitude.toDouble()) || std::abs(latitude.toDouble())>90)return;
    certificate.latitude=float(latitude.toDouble());
    const auto lon=location.value("longitude"),alt=location.value("altitude");
    certificate.longitude.reset();
    certificate.altitude.reset();
    if(lon.isDouble() && std::abs(lon.toDouble())<=180)certificate.longitude=float(lon.toDouble());
    if(alt.isDouble() && alt.toDouble()>=-500 && alt.toDouble()<=9000)certificate.altitude=float(alt.toDouble());
    certificate.bearing.reset();
    if(direction.isDouble() && direction.toDouble()>=0 && direction.toDouble()<=360)
        certificate.bearing=float(std::fmod(direction.toDouble(),360.)*3.141592653589793/180.);
}
}

void CertificateLibrary::locate(const QString &hillName,double k,double hs,const QJsonObject &location)
{
    HillCertificate site;
    applyLocation(location,site);
    if(!site.latitude || hillName.isEmpty())return;
    // A trial certificate may have a different alias than its profile (e.g. Predazzo).
    // Neighbouring hills share the latitude of the venue, never the jump direction.
    const auto name=folded(hillName);
    HillCertificate *target=nullptr;
    for(auto &c:m_certificates) {
        if(folded(c.place)!=name)continue;
        if(!c.latitude){c.latitude=site.latitude;c.longitude=site.longitude;}
        if(c.k==k && c.hs==hs)target=&c;
    }
    if(!target) {
        if(const auto *found=find(hillName,k,hs))
            target=&m_certificates[int(found-m_certificates.constData())];
    }
    if(target){target->latitude=site.latitude;target->longitude=site.longitude;target->altitude=site.altitude;target->bearing=site.bearing;}
}

QString HillCertificate::mapName(const QString &name,double hs)
{
    QString plain;
    for(const QChar c:name.toLower().normalized(QString::NormalizationForm_D)) {
        const ushort u=c.unicode();
        if((u>='a' && u<='z') || (u>='0' && u<='9'))plain+=c;
        else if(u==0x142)plain+=QLatin1Char('l');
        else if((u==' ' || u=='-') && !plain.isEmpty() && !plain.endsWith(QLatin1Char('-')))plain+=QLatin1Char('-');
    }
    return plain+QStringLiteral("-hs")+QString::number(qRound(hs));
}

std::optional<HillCertificate> CertificateLibrary::geometry(const HillProfile &profile) const
{
    const auto *reference=find(profile.name,profile.k,profile.hs);
    if(profile.geometry.isEmpty() && reference){auto result=*reference;applyLocation(profile.location,result);return result;}

    HillCertificate result;
    if(profile.geometry["mode"]=="custom"){
        QString error;
        if(!HillCertificate::fromJson(profile.geometry["certificate"].toObject(),result,error))return std::nullopt;
    }else{
        if(profile.k<10 || profile.k>350 || profile.hs>400)return std::nullopt;
        if(reference)result=*reference;
        else{
            result.k=profile.k;result.hs=profile.hs;
            result.gamma=profile.k>=170?36:35;
            result.alpha=11;
            result.s=std::clamp(.026*profile.k,1.1,5.);
            result.t=std::clamp(.055*profile.k,2.,8.);
            result.r1=std::clamp(.70*profile.k,20.,140.);
            result.e1=std::clamp(.73*profile.k+12,21.,245.);
            result.e2=std::max(result.t+8,result.e1-.21*profile.k);
            result.es=result.e1-result.e2;
            result.gateSpacing=.60;
            result.gates=1+int(result.es/result.gateSpacing);
            result.betaP=37;result.beta=34.5;result.betaL=31.5;result.beta0=6;
            result.l1=.13*profile.k;result.l2=std::max(1.,profile.hs-profile.k);
            result.r2=std::clamp(.85*profile.k,15.,175.);result.r2L=1.1*result.r2;
            result.outrunRadius=std::max(20.,result.r2);result.a=std::clamp(.68*profile.k,20.,150.);
            result.b1=2.7;result.b2=std::max(2.8,.07*profile.k);result.bK=std::max(5.,.19*profile.k);
            result.bU=result.bK+2;result.d=std::max(3.,.59*profile.k);result.q=std::max(3.,.35*profile.k);
        }

        const auto levels=profile.geometry["levels"].toArray();
        const auto level=[&](int index){return index<levels.size()?levels.at(index).toInt():0;};
        const double ratio=reference?result.h/result.n:.575;
        result.k=profile.k;result.hs=profile.hs;
        result.n=profile.k/(1.005*std::hypot(1.,ratio));
        result.h=result.n*ratio;
        result.gamma=std::clamp(result.gamma+2.3*level(0),16.,44.);
        result.s=std::clamp(result.s+.004*profile.k*level(1),.5,7.8);
        result.beta0=std::clamp(result.beta0+1.6*level(2),.4,14.);
        result.l1=std::clamp(result.l1+.025*profile.k*level(2),.045*profile.k,.28*profile.k);
        result.beta=std::clamp(result.beta+1.1*level(3),27.,39.);
        result.betaP=std::clamp(std::max(result.betaP,result.beta+1.4),result.beta+1.4,43.);
        result.betaL=std::clamp(result.betaL+level(4)*1.0,22.,result.beta-.3);
        result.rL=0;
        result.r2=std::clamp(result.r2*(1+.11*level(4)),10.,400.);
        result.r2L=std::clamp(result.r2L*(1+.11*level(4)),10.,400.);
        result.a=std::clamp(result.a*(1+.145*level(5)),20.,250.);
        // Solve for L with the FIS distance ruler, so editing the form does not move HS.
        double low=.005,high=std::max(2.,2*(result.hs-result.k));
        for(int i=0;i<24;++i){
            result.l2=(low+high)*.5;
            const HillGeometry shape(result);
            if(shape.distanceAt(shape.xL())<result.hs)low=result.l2;
            else high=result.l2;
        }
        const HillGeometry shape(result);
        result.p=std::clamp(shape.distanceAt(shape.xP()),5.,320.);
    }
    result.place=profile.name;result.name=profile.name;result.country=profile.country;
    if(reference){result.latitude=reference->latitude;result.longitude=reference->longitude;result.altitude=reference->altitude;result.bearing=reference->bearing;}
    applyLocation(profile.location,result);
    result.number.clear();result.document.clear();result.validUntil.clear();result.matches.clear();
    const auto bytes=QJsonDocument(result.toJson()).toJson(QJsonDocument::Compact);
    result.map=reference?reference->id:HillCertificate::mapName(profile.name,profile.hs);
    result.id=profile.id+'-'+QString::fromLatin1(QCryptographicHash::hash(bytes,QCryptographicHash::Sha256).toHex().left(16));
    return result;
}

}
