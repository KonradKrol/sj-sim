#pragma once
#include "Crowd.h"
#include "HillGeometry.h"
#include "Mesh.h"
#include <QImage>
#include <QRectF>
#include <QVector4D>
#include <memory>

namespace Jump3D {

struct FloodLight {
    QVector3D position,direction,colour;
    float range=90,cosInner=.8f,cosOuter=.5f;
};
class Surroundings;
// kind: 0..1 spruce and larch, 1..2 a broadleaved tree, from 2 on twigs lying on the snow.
struct TreeInstance {float x=0,y=0,z=0,scale=1,turn=0,lean=0,shade=1,kind=0;bool leafy() const {return kind>=1 && kind<2;}};
struct FlagInstance {float x=0,y=0,z=0,size=1,hue=0,phase=0,distance=0,turn=0;};

// Static world around one hill. Everything on the hill itself follows the certificate.
class HillScene {
public:
    static constexpr int maximumLights=16;
    // Stands: 0 usual, 3 the biggest, with room for most people on every bigger hill. Another scene of the same hill saves painting its pictures again.
    static constexpr int most=25000; // spectators
    // Traces on the prepared hill: r,g slope across and along, b pressed snow, a depth.
    QImage tracks;
    static constexpr float tracksWidth=25.6f;float tracksLength=1; // metres
    explicit HillScene(const HillGeometry &hill,int stands=0,const HillScene *same=nullptr);
    float height(float x,float z) const; // natural snow, without the prepared landing hill
    // The real ground, forests, roads and houses around the hill, when it has a map; nothing else.
    std::shared_ptr<const Surroundings> real;
    float realShare(float x,float z) const; // 0 on the hill and the stadium, 1 where the real ground lies
    float centreHeight(float x) const;
    float halfWidth(float x) const;

    Mesh terrain,landing,structures;
    Mesh trees[6]; // detailed and distant spruce, the same of a broadleaved tree, then both as a few triangles for the slopes far away
    QVector<TreeInstance> nearTrees,farTrees;
    // The forests on the slopes of a real valley, in squares that are drawn or left out as a whole.
    struct Grove {QVector3D middle;float reach=0;QVector<TreeInstance> needles,leaves;};
    QVector<Grove> groves;
    // Beeches, maples and birches among the spruces: their share at the bottom of the mountains and the
    // height, in the coordinates of the game, above which only spruces grow.
    float leafShare=.22f,leafTop=400;
    float leafyAt(float y) const; // share at this height
    // Fall line of the competition rules (art. 417.4): spruce twigs in a row across the outrun, at the
    // lowest point of the transition curve. Only on snow, on the grass behind the mats it is painted.
    static constexpr float fallLine=3; // metres behind the end of the transition curve, as in common.glsl
    QVector<TreeInstance> twigs;
    QVector<FlagInstance> flags;
    QVector<Seat> seats; // on the stands beside and behind the outrun, the best places first
    struct Mast {QVector3D top;float ground;int first,end;};
    QVector<Mast> masts;
    QVector<FloodLight> lights;
    QVector3D towerCentre;
    QVector3D coaches; // middle of the floor of the coaches' platform beside the table
    // The start beam with its banner, so many metres of inrun before the table. It follows the gate.
    Mesh startBeam(float left) const;
    static constexpr int atlasSize=2048;
    QImage atlas;        // signs, boards and lettering
    QImage needles;      // with alpha, one under another: a branch of a spruce, leaves and the bare twigs of a broadleaved tree
    // The Alps around the valley, once per preview: rg normal, b distance (0: sky), a forest.
    static constexpr float panoramaLow=-.10f,panoramaHigh=.42f; // tangent of the elevation
    QImage panorama;
    QVector<QVector4D> chimneys;     // tops of the chimneys of the houses, w: when this one puffs
    QVector<quint16> panoramaReach; // with a map: how far each point of the panorama lies, metres; 0 sky
    QImage panoramaShade(const QVector3D &sun) const; // with a map: which of its slopes the mountains hide from the sun
private:
    void buildGround();
    void buildInrun();
    void buildTower();
    void buildMasts();
    void buildBoards();
    void buildStands();
    void raiseStands();
    void buildTrees();
    void buildHouses();
    float invented(float x,float z) const; // the ground of a hill without a map
    static constexpr float landReach=2600; // and its slopes in broad strokes up to here; the panorama begins behind them
    static constexpr float groundReach=640; // the real valley is drawn this far around the hill
    static constexpr float treesFrom=-260,treesBehind=240,treesBeside=260; // where single trees stand on a hill with a map
    void paintAtlas();
    void paintNeedles();
    void paintPanorama();
    void paintTracks();
    QRectF signArea(int distance) const;
    int standRows() const;
    int slopeRows() const; // standing beside the landing hill
    float standsDepth() const;
    const HillGeometry hill;
    const int stands;
    int m_rows=0; // of the stands beside the outrun
};

}
