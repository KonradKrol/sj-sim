#pragma once
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

struct HillProfile;

namespace Jump3D {

// One FIS certificate of jumping hill, with the symbols used on the document.
// Lengths in metres, angles in degrees. Adding a hill means adding a JSON file.
struct HillCertificate {
    QString id,place,name,number,country,validUntil,document;
    QStringList matches;
    bool circularInrun=false; // older certificates: plain radius r1 instead of the cubic parabola
    int gates=0;
    double gateSpacing=0;
    double hs=0,k=0,e1=0,e2=0,es=0,t=0,gamma=0,alpha=0,r1=0;
    double h=0,n=0,s=0,l1=0,l2=0,a=0;
    double beta0=0,betaP=0,beta=0,betaL=0;
    double rL=0,r2L=0,r2=0; // rL=0: straight landing area (older hills)
    double zU=0,p=0,outrunSlope=0,outrunRadius=0; // a rising outrun starts with this radius
    double b1=0,b2=0,bK=0,bU=0,d=0,q=0,v0=0;
    // Runtime lighting data from the profile, separate from the certificate document.
    std::optional<float> longitude,altitude; // degrees east, metres above sea level
    std::optional<float> latitude; // degrees
    std::optional<float> bearing;  // radians clockwise from north, if surveyed

    // Under this name the surroundings of the hill are stored. A hill whose shape was changed keeps the place
    // of its certificate, one without a certificate is known by its name and size.
    QString map;
    QString mapId() const {return map.isEmpty()?id:map;}
    static QString mapName(const QString &name,double hs);
    bool sameViewAs(const HillCertificate &other) const {
        return id==other.id && mapId()==other.mapId() && latitude==other.latitude && longitude==other.longitude && altitude==other.altitude && bearing==other.bearing;
    }

    QJsonObject toJson() const;
    static bool fromJson(const QJsonObject &json,HillCertificate &certificate,QString &error);
};

class CertificateLibrary {
public:
    // Built-in certificates plus every *.json file of an optional folder.
    explicit CertificateLibrary(const QString &folder={});
    const QVector<HillCertificate> &all() const {return m_certificates;}
    const QStringList &errors() const {return m_errors;}
    // The certificate of exactly this hill, or null. A hill is never shown with a borrowed shape.
    const HillCertificate *find(const QString &hillName,double k,double hs) const;
    std::optional<HillCertificate> geometry(const HillProfile &profile) const;
    // Gives the certificate of this hill the place where it really stands.
    void locate(const QString &hillName,double k,double hs,const QJsonObject &location);
private:
    void read(const QString &folder);
    QVector<HillCertificate> m_certificates;
    QStringList m_errors;
};

}
