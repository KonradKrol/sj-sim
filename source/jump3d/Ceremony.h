#pragma once
#include "HillScene.h"
#include "SkierPose.h"
#include <QImage>
#include <QHash>
#include <QVariantMap>
#include <QVector>
#include <QVector4D>

namespace Jump3D {

// The best of a finished competition.
struct Celebration {
    struct Step {int place=1;QStringList numbers;}; // bibs of those who stand on it: one athlete, a team or equal athletes
    QVector<Step> steps;    // from the first place downwards
    QVector<QImage> flags;  // in the same order, one for every athlete or team
    QVector<int> places;    // of these flags
    quint32 seed=1;
    QHash<QString,QVariantMap> outfits;
};

// The podium on the outrun and everything that happens around it. The whole ceremony is a
// function of its time, so it looks the same however often the picture is drawn.
class Ceremony {
public:
    static constexpr int tints=16;       // colours of the particles: sparks first, then confetti
    static constexpr int sparkTints=8;
    Ceremony(const Celebration &celebration,const HillGeometry &hill,const HillScene &scene);
    struct Figure {QVector3D feet;quint32 seed=0;int place=1;QString number;QVariantMap outfit;};
    struct Banner {float x=0,y=0,z=0,width=0,risen=0,seed=0,layer=0,drop=0;}; // top of the hoisted flag
    struct Shot {QVector3D eye,target;float fieldOfView=42;};
    const Mesh &podium() const {return m_podium;}
    const QImage &lettering() const {return m_lettering;}
    const QVector<Figure> &figures() const {return m_figures;}
    QVector3D centre() const {return m_centre;}
    float radius() const {return m_radius;}
    SkierTransforms skier(const Figure &figure,double seconds,bool still) const;
    QVector<Banner> banners(double seconds,bool still) const;
    Shot view(double seconds,double aspect,bool still) const;
    // Place, size, velocity and the negative code of tint and opacity: eight numbers for each.
    void particles(double seconds,const QVector3D &cameraVelocity,QVector<float> &out) const;
    QVector<QVector4D> palette() const; // linear
    QVector3D flash(double seconds) const; // light of the fireworks on the hill
    static int bangs(double from,double to); // fireworks heard between these seconds
private:
    struct Burst {double start=0;QVector3D origin,centre;int tint=0;float size=1;quint32 seed=0;};
    QVector<Burst> burstsAt(double seconds) const;
    Burst burst(int index) const;
    static double startOf(int index);
    Mesh m_podium;
    QImage m_lettering;
    QVector<Figure> m_figures;
    QVector<Banner> m_banners;
    QVector3D m_centre;
    QVector<QVector3D> m_colours; // of the winner's flag
    float m_radius=4,m_breadth=4.5f,m_room=20;
    double m_base=0;
    quint32 m_seed=1;
    std::function<float(float,float)> m_ground;
    const HillScene *m_scene=nullptr;
};

}
