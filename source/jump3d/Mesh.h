#pragma once
#include <QVector>
#include <QVector2D>
#include <QVector3D>
#include <functional>

namespace Jump3D {

// Material byte meanings: roughness, metalness, glow, texture weight. Weights below one half name
// surfaces that look different without snow: .2 lying snow, .3 bed of the inrun, .4 its tracks.
// .1 is a light strip and .13 a window, both switched on together with the floodlights.
struct Surface {
    float r=1,g=1,b=1,occlusion=1;
    float roughness=.7f,metal=0,glow=0,textured=0;
};
struct Vertex {
    float position[3],normal[3],uv[2];
    quint8 color[4],material[4];
};
struct Mesh {
    QVector<Vertex> vertices;
    QVector<quint32> indices;
    quint32 add(const QVector3D &position,const QVector3D &normal,const QVector2D &uv,const Surface &surface);
    void triangle(quint32 a,quint32 b,quint32 c) {indices<<a<<b<<c;}
    // Corners counter-clockwise when seen from the front.
    void quad(const QVector3D &a,const QVector3D &b,const QVector3D &c,const QVector3D &d,const Surface &surface,const QVector2D &uv0={},const QVector2D &uv1={});
    // Box given by its centre and three half axes.
    void box(const QVector3D &centre,const QVector3D &x,const QVector3D &y,const QVector3D &z,const Surface &surface);
    void beam(const QVector3D &a,const QVector3D &b,float width,float height,const Surface &surface,const QVector3D &up={0,1,0});
    void tube(const QVector3D &a,const QVector3D &b,float radiusA,float radiusB,int sides,const Surface &surface,bool caps=false);
};

// Body parts keep their rest position: colours and folds are painted from it.
struct SkinVertex {
    float position[3],normal[3];
    quint8 bones[4],weights[4];
    quint8 part,region[3]; // Part; arm, leg, unused
};
struct SkinMesh {
    QVector<SkinVertex> vertices;
    QVector<quint32> indices;
};
enum Part:quint8 {Suit,Boot,Glove,Helmet,Visor,Face,Ski,Binding,Vest,Strap};
SkinMesh buildSkier(float coarse=1); // 2: a quarter of the triangles, for shadows and distant shots

using Field=std::function<float(const QVector3D &)>;
struct FieldMesh {QVector<QVector3D> positions,normals;QVector<quint32> indices;};
// Smooth surface of a signed distance field (surface nets with exact normals).
FieldMesh polygonize(const Field &field,const QVector3D &low,const QVector3D &high,float step);

}
