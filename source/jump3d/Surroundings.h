#pragma once
#include <QImage>
#include <QDate>
#include <QVector4D>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
#include <QString>
#include <QVector3D>
#include <QVector>
#include <memory>
#include <optional>

namespace Jump3D {

class HillGeometry;

// The real ground and map around a hill, read from the files that scripts/fetch-hill-surroundings.py
// makes (heights from the national laser scans or Terrain Tiles on AWS Open Data, the map from
// OpenStreetMap). Everything is
// given in the coordinates of the game: x along the hill from the edge of the table, y up from it,
// z across, to the right when looking down the hill.
class Surroundings {
public:
    // Where the maps are: the folder Surroundings beside the program, or the one named here or in SJSIM_SURROUNDINGS.
    static void setFolder(const QString &path);
    // Nothing when the hill has no map.
    static std::shared_ptr<const Surroundings> of(const HillGeometry &hill);
    static bool available(const QString &id); // whether a map comes with the game for this hill
    static QString scanCredit(const QString &id); // who made the laser scan of the ground near the hill, or nothing
    static QString photoCredit(const QString &id); // who took the aerial photograph of the land near the hill, or nothing

    float ground(float x,float z) const;  // the real ground, metres, from the fine heights near the hill
    float distant(float x,float z) const; // the same far around, from the coarse heights
    float elevation(float y) const {return y+m_lift;} // above the sea
    float latitude() const {return m_latitude;}
    float bearing() const; // where the hill points down, radians clockwise from the north
    // The sun of a place at this hour and season, as seen on a hill pointing down towards bearing; at night
    // the moon stays where the scenery put it. Noon: where the midday sun stands, x down the hill, y to its right.
    static QVector3D sunAt(float latitude,std::optional<float> bearing,const QString &hour,int season,const QVector3D &chosen,const QDate &date={},int solarMinute=-1);
    static QPointF noonAt(float latitude,float bearing);
    QPointF noon() const;  // x and z towards the sun at midday: south north of the equator
    // The sun of a scenery as it stands over this valley: its real direction at that hour and season,
    // with the height above the horizon that the scenery chose.
    QVector3D sun(const QString &hour,int season,const QVector3D &chosen,const QDate &date={},int solarMinute=-1) const;
    // How much of the sun reaches each place of the valley past the real mountains, 0..255, and where the
    // picture lies: x and z of its corner, its length and width in metres.
    QImage mountainShade(const QVector3D &sun,QRectF &area) const;
    // How much the mountains hide the sun from a point: 0 not at all, 1 wholly. dx and dz lead towards
    // the sun over the ground, rise is how much it climbs on a metre of that way.
    float hidden(float x,float y,float z,float dx,float dz,float rise,bool forests=false) const;
    float forestTop(float x,float z) const; // how high a forest stands above the ground here, roughly
    bool covers(float x,float z) const; // whether the fine heights reach this place

    // What covers the land, one pixel per two metres: r paved, g forest, b water, a light of the street lamps.
    QImage cover;
    // The aerial photograph of the land near the hill, north at the top; null where there is none.
    QImage photo;
    double photoSize=0; // metres from its west to its east edge
    // Where a point of the game falls on the photograph: u=dot(photoU().xyz,(x,z,1)), v=dot(photoV().xyz,(x,z,1)).
    QVector4D photoU() const {const double h=photoSize/2;return {float(m_along.x()/photoSize),float(m_right.x()/photoSize),float((m_origin.x()+h)/photoSize),1};}
    QVector4D photoV() const {const double h=photoSize/2;return {float(-m_along.y()/photoSize),float(-m_right.y()/photoSize),float((h-m_origin.y())/photoSize),0};}
    QRectF coverArea; // the game x and z of the left, top, right and bottom edge of the picture
    float forest(float x,float z) const; // 0 open land, 1 thick forest
    // Far around, from the satellites: x the share of forest, y of bare rock and lasting snow, z of water.
    QVector3D land(float x,float z) const;
    bool landKnown() const {return !m_land.isNull();}
    // The same forest smoothed over some tens of metres, for the crowns of the distant forest seen as one surface.
    float canopy(float x,float z) const;
    // How tall the trees stand here by the laser scan, the highest within a few metres; 0 where it does not
    // reach or shows no tree.
    float treeHeight(float x,float z) const;
    // The stands drawn on the map whose middle lies within reach of the outrun, x from..to, in x and z of the
    // game, with how high they rise.
    struct Stand {QPolygonF ring;float height=0;};
    QVector<Stand> stands(float from,float to,float beside) const;
    float paved(float x,float z) const;
    float wet(float x,float z) const;
    bool built(float x,float z) const;

    struct Building {
        QVector<QPointF> ring; // game x and z
        float height=0;        // of the walls
        bool gabled=false;     // a pitched roof along the longer side, else flat
        quint32 seed=0;
    };
    QVector<Building> buildings;
    struct Lamp {QPointF at,arm;}; // foot of the pole, and where its head reaches over the road
    QVector<Lamp> lamps;           // along the streets between the houses
    QVector<QPolygonF> parking;    // car parks, game x and z
    struct Lift {QPolygonF line;int kind=0;}; // 0 chairs, 1 cabins, 2 dragged on the snow
    QVector<Lift> lifts;

private:
    Surroundings()=default;
    bool read(const QString &id);
    float covered(const QPointF &p) const; // share of forest by the satellites, or -1 where they do not reach
    int coverClass(const QPointF &p) const;
    void place(const HillGeometry &hill);
    void paint(const HillGeometry &hill);
    QPointF geo(float x,float z) const {return m_origin+m_along*double(x)+m_right*double(z);}
    QPointF game(const QPointF &p) const; // metres east and north to x and z
    static float sample(const QImage &image,float low,float step,float size,const QPointF &p,float scale);
    float local(const QPointF &p) const; // the near heights, with the laser scan close to the hill where there is one
    QImage m_near,m_far,m_fine,m_trees,m_houses,m_classes,m_land;
    float m_nearScale=.1f,m_farScale=.1f,m_classSize=0,m_classStep=10,m_landSize=0,m_landStep=100;
    float m_treeStep=2,m_treeSize=0,m_treeScale=.2f;
    float treeShare(const QVector<float> &share,const QPointF &p) const; // share of the ground under crowns around p
    float m_fineLow=0,m_fineStep=2,m_fineSize=0,m_fineScale=.02f;
    QVector<float> m_canopy;int m_canopyWidth=0,m_canopyHeight=0;float m_canopyPixel=8;
    float m_nearLow=0,m_nearStep=6,m_nearSize=2400,m_farLow=0,m_farStep=100,m_farSize=40000;
    float m_lift=0,m_latitude=46,m_peak=5000;
    QPointF m_top,m_bottom,m_origin,m_along{0,1},m_right{1,0};
    struct Shape {QVector<QPointF> points;float width=0;int kind=0;}; // in metres east and north
    QVector<Shape> m_forests,m_open,m_roads,m_rivers,m_water,m_parking,m_lifts;
    struct Footprint {QVector<QPointF> ring;float height=0;QString roof;};
    QVector<Footprint> m_footprints,m_stands;
};

}
