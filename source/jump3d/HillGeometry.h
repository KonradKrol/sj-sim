#pragma once
#include "HillCertificate.h"
#include <QPointF>

namespace Jump3D {

// Longitudinal profile of a hill built from its certificate.
// Equations: H.-H. Gasser, "Grundlagen der Auslegung des Laengsprofils einer
// Skisprungschanze" (FIS, 2008) and the FIS Construction Norm 2018.
// Origin: take-off edge T. x runs down the hill, y points up.
class HillGeometry {
public:
    explicit HillGeometry(const HillCertificate &certificate=HillCertificate());
    const HillCertificate &certificate() const {return c;}

    // Landing side: knoll (cubic parabola), P-L (circle or straight line),
    // L-U (rotated parabola) and the outrun.
    double landingY(double x) const;
    double landingAngle(double x) const; // radians below the horizontal
    double landingCurvature(double x) const;
    // Competition distance: 1.005 * |T-X| (Construction Norm 2018, 6.4).
    double distanceAt(double x) const;
    double xAt(double distance) const;
    double widthAt(double x) const;

    // Inrun, addressed by the length of track left to the take-off edge.
    QPointF inrun(double left) const;
    double inrunAngle(double left) const;
    double inrunCurvature(double left) const;
    double inrunLeftAt(double x) const;
    double gateLeft(int gate) const; // gate 1 is the lowest one

    double xP() const {return m_xp;}
    double xL() const {return m_xl;}
    double xU() const {return m_xu;}
    double yU() const {return m_yu;}
    double xEnd() const {return m_xu+c.a;}
    QPointF start() const {return inrun(c.e1);}

    // Difference between the computed profile and the control values printed
    // on the certificate, in metres. Large values mean a misread document.
    struct Audit {double k=0,p=0,zU=0;};
    Audit audit() const;
private:
    struct TrackPoint {double left,x,y,angle;};
    double transitionXi(double x) const;
    HillCertificate c;
    // P-K and K-L: pieces of circles. Most hills have one radius rL for both, older ones are
    // straight to K and curve below it. A radius of zero means a straight line.
    struct Arc {
        double x=0,y=0,angle=0,radius=0; // a point of the arc, slope there
        double yAt(double at) const;
        double angleAt(double at) const;
        double xAt(double slope) const;
    } m_upper,m_lower;
    double m_xp=0,m_yp=0,m_xl=0,m_yl=0,m_xu=0,m_yu=0;
    double m_knoll2=0,m_knoll3=0;
    double m_tau=0,m_c=0,m_a=0;
    QVector<TrackPoint> m_track;
};

}
