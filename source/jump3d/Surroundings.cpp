#include "Surroundings.h"
#include "HillGeometry.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QPair>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <thread>

namespace Jump3D {
namespace {
QPointF unit(const QPointF &p) {const double l=std::hypot(p.x(),p.y());return l>1e-9?p/l:QPointF(0,1);}
QPointF turned(const QPointF &p,double angle) {const double c=std::cos(angle),s=std::sin(angle);return {p.x()*c-p.y()*s,p.x()*s+p.y()*c};}
double dot(const QPointF &a,const QPointF &b) {return a.x()*b.x()+a.y()*b.y();}
QVector<QPointF> points(const QJsonArray &list)
{
    QVector<QPointF> result;result.reserve(list.size());
    for(const auto &p:list){const auto pair=p.toArray();result.append({pair.at(0).toDouble(),pair.at(1).toDouble()});}
    return result;
}
float area(const QVector<QPointF> &ring)
{
    double sum=0;for(int i=0;i<ring.size();++i){const auto &a=ring[i],&b=ring[(i+1)%ring.size()];sum+=a.x()*b.y()-b.x()*a.y();}
    return float(std::abs(sum)*.5);
}
}

namespace {
QString chosenFolder;
QString mapsFolder()
{
    if(!chosenFolder.isEmpty())return chosenFolder;
    static const QString found=[] {
        const auto wished=qEnvironmentVariable("SJSIM_SURROUNDINGS");
        const auto beside=QCoreApplication::applicationDirPath();
        for(const auto &path:{wished,beside+QStringLiteral("/Surroundings"),beside+QStringLiteral("/../Resources/Surroundings")})
            if(!path.isEmpty() && QFile::exists(path+QStringLiteral("/index.json")))return path;
        return QString();
    }();
    return found;
}
QJsonObject readJson(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly)?QJsonDocument::fromJson(file.readAll()).object():QJsonObject();
}
// The files of the place where a hill stands, without their endings; hills close together share one place.
QString siteOf(const QString &id)
{
    const QString folder=mapsFolder();if(folder.isEmpty())return {};
    static QHash<QString,QJsonObject> known;
    auto found=known.constFind(folder);
    if(found==known.constEnd())found=known.insert(folder,readJson(folder+QStringLiteral("/index.json")).value("hills").toObject());
    const QString site=found->value(id).toString();
    return site.isEmpty()?QString():folder+QLatin1Char('/')+site;
}
}
void Surroundings::setFolder(const QString &path) {chosenFolder=path;}

std::shared_ptr<const Surroundings> Surroundings::of(const HillGeometry &hill)
{
    std::shared_ptr<Surroundings> s(new Surroundings);
    if(!s->read(hill.certificate().mapId()))return nullptr;
    s->place(hill);s->paint(hill);
    return s;
}

bool Surroundings::available(const QString &id) {return !siteOf(id).isEmpty();}

namespace {
// Who made the scan and who took the photograph near a hill, read once from its map.
QPair<QString,QString> credits(const QString &id)
{
    static QHash<QString,QPair<QString,QString>> known;
    const QString site=siteOf(id);if(site.isEmpty())return {};
    const auto found=known.constFind(site);if(found!=known.constEnd())return *found;
    const auto json=readJson(site+QStringLiteral(".json"));
    const QPair<QString,QString> result{json.value("scan").toString(),json.value("photo").toObject().value("credit").toString()};
    known.insert(site,result);return result;
}
}
QString Surroundings::scanCredit(const QString &id) {return credits(id).first;}
QString Surroundings::photoCredit(const QString &id) {return credits(id).second;}

bool Surroundings::read(const QString &id)
{
    const QString base=siteOf(id);if(base.isEmpty())return false;
    const auto json=readJson(base+QStringLiteral(".json"));
    if(json.value("format").toString()!="sjsim-surroundings")return false;
    m_near=QImage(base+QStringLiteral("-near.png")).convertToFormat(QImage::Format_Grayscale16);
    m_far=QImage(base+QStringLiteral("-far.png")).convertToFormat(QImage::Format_Grayscale16);
    if(m_near.isNull() || m_far.isNull())return false;
    if(json.contains("photo")) {
        const auto p=json.value("photo").toObject();
        photo=QImage(base+QStringLiteral("-photo.jpg"));photoSize=p.value("size").toDouble();
        if(photo.isNull() || photoSize<=0){photo=QImage();photoSize=0;}
    }
    if(json.contains("trees")) {
        // Heights of the trees by the laser scan, 2 m apart, over the same square as the fine heights.
        const auto t=json.value("trees").toObject();
        m_trees=QImage(base+QStringLiteral("-trees.png")).convertToFormat(QImage::Format_Grayscale8);
        m_treeStep=float(t.value("step").toDouble(2));m_treeSize=m_trees.isNull()?0:float(t.value("size").toDouble());m_treeScale=float(t.value("scale").toDouble(.2));
    }
    if(json.contains("fine")) {
        // Heights of the national laser scan, 2 m apart, close to the hill.
        const auto exact=json.value("fine").toObject();
        m_fine=QImage(base+QStringLiteral("-fine.png")).convertToFormat(QImage::Format_Grayscale16);
        m_fineLow=float(exact.value("low").toDouble());m_fineStep=float(exact.value("step").toDouble(2));
        m_fineSize=m_fine.isNull()?0:float(exact.value("size").toDouble());m_fineScale=float(exact.value("scale").toDouble(.02));
    }
    if(json.contains("cover")) {
        // Classes of the land cover seen by the satellites: 10 m a pixel near the hill, shares of 100 m far around.
        const auto near10=json.value("cover").toObject(),far100=json.value("land").toObject();
        m_classes=QImage(base+QStringLiteral("-cover.png")).convertToFormat(QImage::Format_Grayscale8);
        m_classSize=m_classes.isNull()?0:float(near10.value("size").toDouble());m_classStep=float(near10.value("step").toDouble(10));
        m_land=QImage(base+QStringLiteral("-land.png")).convertToFormat(QImage::Format_RGB888);
        m_landSize=float(far100.value("size").toDouble(40000));m_landStep=float(far100.value("step").toDouble(100));
    }
    quint16 peak=0;for(int j=0;j<m_far.height();++j){const auto *row=reinterpret_cast<const quint16 *>(m_far.constScanLine(j));for(int i=0;i<m_far.width();++i)peak=std::max(peak,row[i]);}
    const auto fine=json.value("near").toObject(),coarse=json.value("far").toObject(),hill=json.value("hills").toObject().value(id).toObject();
    m_nearLow=float(fine.value("low").toDouble());m_nearStep=float(fine.value("step").toDouble(6));m_nearSize=float(fine.value("size").toDouble(2400));m_nearScale=float(fine.value("scale").toDouble(.1));
    m_farLow=float(coarse.value("low").toDouble());m_farStep=float(coarse.value("step").toDouble(100));m_farSize=float(coarse.value("size").toDouble(40000));m_farScale=float(coarse.value("scale").toDouble(.1));
    m_peak=m_farLow+m_farScale*peak;
    m_latitude=float(json.value("centre").toObject().value("lat").toDouble(46));
    const auto top=hill.value("top").toArray(),bottom=hill.value("bottom").toArray();
    m_top={top.at(0).toDouble(),top.at(1).toDouble()};m_bottom={bottom.at(0).toDouble(),bottom.at(1).toDouble()};
    for(const auto &b:json.value("buildings").toArray()) {
        const auto o=b.toObject();Footprint f{points(o.value("ring").toArray()),float(o.value("height").toDouble()),o.value("roof").toString()};
        const QString kind=o.value("kind").toString();
        if(kind=="grandstand" && f.ring.size()>=4){m_stands.append(f);continue;}
        if(kind=="stadium" || kind=="roof" || f.ring.size()<4)continue;
        m_footprints.append(f);
    }
    const auto shapes=[&](const char *key,const char *line,QVector<Shape> &into,float width) {
        for(const auto &v:json.value(key).toArray()) {
            const auto o=v.toObject();Shape s{points(o.value(line).toArray()),float(o.value("width").toDouble(width)),0};
            if(o.contains("paved"))s.kind=o.value("paved").toBool()?1:0;
            if(s.points.size()>=2)into.append(s);
        }
    };
    shapes("forests","ring",m_forests,0);shapes("open","ring",m_open,0);shapes("roads","line",m_roads,4);
    shapes("rivers","line",m_rivers,4);shapes("water","ring",m_water,0);shapes("parking","ring",m_parking,0);
    for(const auto &v:json.value("lifts").toArray()) {
        const auto o=v.toObject();const QString kind=o.value("kind").toString();
        Shape s{points(o.value("line").toArray()),0,kind=="gondola" || kind=="cable_car" || kind=="mixed_lift"?1:kind=="chair_lift"?0:2};
        if(s.points.size()>=2)m_lifts.append(s);
    }
    return true;
}

float Surroundings::sample(const QImage &image,float low,float step,float size,const QPointF &p,float scale)
{
    const float fx=float((p.x()+size*.5)/step),fy=float((size*.5-p.y())/step);
    const int w=image.width(),h=image.height();
    const int ix=std::clamp(int(std::floor(fx)),0,w-2),iy=std::clamp(int(std::floor(fy)),0,h-2);
    const float ax=std::clamp(fx-ix,0.f,1.f),ay=std::clamp(fy-iy,0.f,1.f);
    const auto *a=reinterpret_cast<const quint16 *>(image.constScanLine(iy)),*b=reinterpret_cast<const quint16 *>(image.constScanLine(iy+1));
    const float top=a[ix]*(1-ax)+a[ix+1]*ax,bottom=b[ix]*(1-ax)+b[ix+1]*ax;
    return low+scale*(top*(1-ay)+bottom*ay);
}
float Surroundings::local(const QPointF &p) const
{
    const float rough=sample(m_near,m_nearLow,m_nearStep,m_nearSize,p,m_nearScale); // "near" is a word taken on Windows
    if(m_fineSize<=0)return rough;
    const float edge=m_fineSize*.5f-3*m_fineStep,out=float(std::max(std::abs(p.x()),std::abs(p.y())));
    if(out>=edge)return rough;
    const float exact=sample(m_fine,m_fineLow,m_fineStep,m_fineSize,p,m_fineScale),w=std::clamp((edge-out)/60.f,0.f,1.f);
    return rough+(exact-rough)*w;
}

QPointF Surroundings::game(const QPointF &p) const
{
    const QPointF d=p-m_origin;
    return {dot(d,m_along),dot(d,m_right)};
}

float Surroundings::ground(float x,float z) const {return local(geo(x,z))-m_lift;}
float Surroundings::distant(float x,float z) const
{
    const QPointF p=geo(x,z);
    // Near the hill the fine heights, further the coarse ones, without a step between them.
    const float edge=m_nearSize*.5f-3*m_nearStep,out=float(std::max(std::abs(p.x()),std::abs(p.y())));
    const float coarse=sample(m_far,m_farLow,m_farStep,m_farSize,p,m_farScale)-m_lift;
    if(out>=edge)return coarse;
    const float fine=local(p)-m_lift,w=std::clamp((edge-out)/150.f,0.f,1.f);
    return coarse+(fine-coarse)*w;
}
bool Surroundings::covers(float x,float z) const
{
    const QPointF p=geo(x,z);const double edge=m_nearSize*.5-2*m_nearStep;
    return std::abs(p.x())<edge && std::abs(p.y())<edge;
}

// Where the hill lies: the place found when the map was made is moved a little along, across and around,
// until the real ground under it has the shape of the landing hill and the outrun of the certificate and
// lies level across them, as they were built. A line on the slope beside them can fall just as they do,
// but it leans across; and of two places that fit about as well, the nearer one wins.
void Surroundings::place(const HillGeometry &hill)
{
    QVector<float> xs,targets,widths;
    const float end=float(hill.xEnd());
    // Where a laser scan shows the ground as it is, the landing hill down to the end of the transition curve:
    // it is built as the certificate says, while the outrun is often shaped anew around a stadium. The
    // coarser heights elsewhere smooth the landing hill away, and need the outrun too.
    const float last=m_fineSize>0?std::min(end,float(hill.xU())+25):end+40;
    for(float x=std::max(5.f,float(hill.xP())*.3f);x<=last;x+=3){xs.append(x);targets.append(float(hill.landingY(std::min(x,end))));widths.append(float(hill.widthAt(std::min(x,end)))*.30f);}
    const QPointF line=unit(m_bottom-m_top);const double edge=-hill.start().x(); // from the top of the inrun to the edge of the table
    struct Fit {double cost=1e30,turn=0,across=0,along=0,lift=0;} best;
    const auto score=[&](double turn,double across,double along) {
        const QPointF a=turned(line,turn),r(a.y(),-a.x()),origin=m_top+line*along+r*across;
        double sum=0,squares=0,leaning=0;
        for(int i=0;i<xs.size();++i) {
            const QPointF p=origin+a*double(xs[i]),aside=r*double(widths[i]);
            const double d=local(p)-targets[i],lean=local(p+aside)-local(p-aside);sum+=d;squares+=d*d;leaning+=lean*lean;
        }
        const double mean=sum/xs.size();
        Fit f;f.cost=squares/xs.size()-mean*mean+.25*leaning/xs.size()+.003*across*across+40*turn*turn+.002*(along-edge)*(along-edge);f.turn=turn;f.across=across;f.along=along;f.lift=mean;
        if(f.cost<best.cost)best=f;
    };
    for(double turn=-.021;turn<=.022;turn+=.007)for(double across=-4;across<=4;across+=1)for(double along=edge-10;along<=edge+10;along+=1)score(turn,across,along);
    const Fit coarse=best;
    for(double turn=coarse.turn-.0035;turn<=coarse.turn+.0036;turn+=.0035)for(double across=coarse.across-.5;across<=coarse.across+.5;across+=.5)for(double along=coarse.along-.5;along<=coarse.along+.5;along+=.25)score(turn,across,along);
    m_along=turned(line,best.turn);m_right={m_along.y(),-m_along.x()};
    m_origin=m_top+line*best.along+m_right*best.across;
    m_lift=float(best.lift);
}

void Surroundings::paint(const HillGeometry &hill)
{
    const float x0=-800,x1=float(hill.xEnd())+800,z0=-800,z1=800,pixel=2;
    coverArea=QRectF(QPointF(x0,z0),QPointF(x1,z1));
    const int w=int((x1-x0)/pixel),h=int((z1-z0)/pixel);
    // Forest where the map says so; where it says nothing, as seen by the satellites, or else on the steep slopes.
    QImage forest(w,h,QImage::Format_Grayscale8);
    for(int j=0;j<h;++j) {
        auto *row=forest.scanLine(j);const float z=z0+(j+.5f)*pixel;
        for(int i=0;i<w;++i) {
            const float x=x0+(i+.5f)*pixel,e=4;
            const float dx=(ground(x+e,z)-ground(x-e,z))/(2*e),dz=(ground(x,z+e)-ground(x,z-e))/(2*e),slope=std::sqrt(dx*dx+dz*dz);
            const float t=std::clamp((slope-.14f)/(.30f-.14f),0.f,1.f),seen=covered(geo(x,z));
            // The satellites saw where the trees stand; their cells of ten metres get a natural edge.
            const float edge=std::clamp((seen-.30f)/.40f,0.f,1.f);
            row[i]=quint8(255*(seen>=0?.02f+.93f*edge*edge*(3-2*edge):.10f+.80f*t*t*(3-2*t)));
        }
    }
    const auto toGame=[&](const QVector<QPointF> &ring){QPolygonF p;p.reserve(ring.size());for(const auto &q:ring)p.append(game(q));return p;};
    QPainter paint(&forest);paint.setRenderHint(QPainter::Antialiasing);
    paint.setTransform(QTransform::fromScale(1/pixel,1/pixel).translate(-x0,-z0));
    paint.setPen(Qt::NoPen);
    paint.setBrush(QColor(0,0,0));for(const auto &s:m_open)paint.drawPolygon(toGame(s.points));
    paint.setBrush(QColor(242,242,242));for(const auto &s:m_forests)paint.drawPolygon(toGame(s.points));
    paint.end();
    if(m_treeSize>0) {
        // Close to the hill the laser scan knows every wood, row of trees and clearing better than the map:
        // the share of the ground under crowns, over about ten metres, gives the forest there. Only where the
        // map draws a wood does it stay one: the scans are made in winter, when the bare crowns of beeches
        // and maples let the laser through to the ground.
        QImage woods(w,h,QImage::Format_Grayscale8);woods.fill(0);
        {QPainter p(&woods);p.setRenderHint(QPainter::Antialiasing);p.setTransform(QTransform::fromScale(1/pixel,1/pixel).translate(-x0,-z0));p.setPen(Qt::NoPen);
         p.setBrush(QColor(255,255,255));for(const auto &s:m_forests)p.drawPolygon(toGame(s.points));p.setBrush(QColor(0,0,0));for(const auto &s:m_open)p.drawPolygon(toGame(s.points));}
        const int tw=m_trees.width(),th=m_trees.height();
        QVector<float> under(tw*th,0.f),across(tw*th,0.f);
        for(int j=0;j<th;++j){const auto *row=m_trees.constScanLine(j);for(int i=0;i<tw;++i)under[j*tw+i]=row[i]*m_treeScale>3?1.f:0.f;}
        for(int pass=0;pass<2;++pass) { // boxes of five cells, twice
            for(int j=0;j<th;++j)for(int i=0;i<tw;++i){float s=0;int n=0;for(int d=-2;d<=2;++d)if(i+d>=0 && i+d<tw){s+=under[j*tw+i+d];++n;}across[j*tw+i]=s/n;}
            for(int j=0;j<th;++j)for(int i=0;i<tw;++i){float s=0;int n=0;for(int d=-2;d<=2;++d)if(j+d>=0 && j+d<th){s+=across[(j+d)*tw+i];++n;}under[j*tw+i]=s/n;}
        }
        const float edge=m_treeSize*.5f-4*m_treeStep;
        for(int j=0;j<h;++j) {
            auto *row=forest.scanLine(j);const auto *wood=woods.constScanLine(j);const float z=z0+(j+.5f)*pixel;
            for(int i=0;i<w;++i) {
                const QPointF p=geo(x0+(i+.5f)*pixel,z);const float out=float(std::max(std::abs(p.x()),std::abs(p.y())));
                if(out>=edge)continue;
                const float share=treeShare(under,p),t=std::clamp((share-.12f)/(.55f-.12f),0.f,1.f),inside=std::clamp((edge-out)/60.f,0.f,1.f);
                const float seen=std::max(242*t*t*(3-2*t),wood[i]*(215.f/255));
                row[i]=quint8(std::lround(row[i]+(seen-row[i])*inside));
            }
        }
    }
    paint.begin(&forest);paint.setRenderHint(QPainter::Antialiasing);
    paint.setTransform(QTransform::fromScale(1/pixel,1/pixel).translate(-x0,-z0));paint.setPen(Qt::NoPen);
    paint.setBrush(QColor(0,0,0));for(const auto &s:m_water)paint.drawPolygon(toGame(s.points));for(const auto &s:m_parking)paint.drawPolygon(toGame(s.points));
    for(const auto &f:m_footprints+m_stands){QPainterPath p;p.addPolygon(toGame(f.ring));paint.strokePath(p,QPen(Qt::black,8));paint.drawPath(p);}
    for(const auto &s:m_roads+m_rivers){QPainterPath p;const auto line=toGame(s.points);p.moveTo(line.first());for(int i=1;i<line.size();++i)p.lineTo(line[i]);paint.strokePath(p,QPen(Qt::black,double(s.width)+5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));}
    for(const auto &s:m_lifts){QPainterPath p;const auto line=toGame(s.points);p.moveTo(line.first());for(int i=1;i<line.size();++i)p.lineTo(line[i]);paint.strokePath(p,QPen(Qt::black,s.kind==2?9.:15.,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));} // cleared under the lifts
    paint.end();
    // The crowns of the distant forest stand as one smooth surface: its edges, clearings and the roads
    // through it slope over some tens of metres instead of rising as walls one cell of the ground wide.
    {
        constexpr int scale=4;
        const int cw=(w+scale-1)/scale,ch=(h+scale-1)/scale;
        QVector<float> sum(cw*ch,0.f),count(cw*ch,0.f);
        for(int j=0;j<h;++j){const auto *row=forest.constScanLine(j);for(int i=0;i<w;++i){const int k=(j/scale)*cw+i/scale;sum[k]+=row[i]/255.f;count[k]+=1;}}
        for(int k=0;k<sum.size();++k)sum[k]/=std::max(1.f,count[k]);
        QVector<float> across(sum.size());
        for(int pass=0;pass<5;++pass) { // boxes of three cells, five times: about a bell 15 m wide
            for(int j=0;j<ch;++j)for(int i=0;i<cw;++i){float s=0;int n=0;for(int d=-1;d<=1;++d)if(i+d>=0 && i+d<cw){s+=sum[j*cw+i+d];++n;}across[j*cw+i]=s/n;}
            for(int j=0;j<ch;++j)for(int i=0;i<cw;++i){float s=0;int n=0;for(int d=-1;d<=1;++d)if(j+d>=0 && j+d<ch){s+=across[(j+d)*cw+i];++n;}sum[j*cw+i]=s/n;}
        }
        m_canopy=sum;m_canopyWidth=cw;m_canopyHeight=ch;m_canopyPixel=pixel*scale;
    }
    QImage paved(w,h,QImage::Format_Grayscale8),water(w,h,QImage::Format_Grayscale8),houses(w,h,QImage::Format_Grayscale8);
    for(auto *image:{&paved,&water,&houses})image->fill(0);
    {
        QPainter p(&paved);p.setRenderHint(QPainter::Antialiasing);p.setTransform(QTransform::fromScale(1/pixel,1/pixel).translate(-x0,-z0));p.setPen(Qt::NoPen);
        p.setBrush(QColor(150,150,150));for(const auto &s:m_parking)p.drawPolygon(toGame(s.points)); // packed snow or gravel
        for(const auto &s:m_roads){QPainterPath path;const auto line=toGame(s.points);path.moveTo(line.first());for(int i=1;i<line.size();++i)path.lineTo(line[i]);
            p.strokePath(path,QPen(QColor(s.kind?255:120,s.kind?255:120,s.kind?255:120),std::max(4.4,double(s.width)),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));}
    }
    {
        QPainter p(&water);p.setRenderHint(QPainter::Antialiasing);p.setTransform(QTransform::fromScale(1/pixel,1/pixel).translate(-x0,-z0));p.setPen(Qt::NoPen);
        p.setBrush(QColor(255,255,255));for(const auto &s:m_water)p.drawPolygon(toGame(s.points));
        for(const auto &s:m_rivers){QPainterPath path;const auto line=toGame(s.points);path.moveTo(line.first());for(int i=1;i<line.size();++i)path.lineTo(line[i]);
            p.strokePath(path,QPen(Qt::white,std::max(4.,double(s.width)),Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));}
    }
    {
        QPainter p(&houses);p.setRenderHint(QPainter::Antialiasing);p.setTransform(QTransform::fromScale(1/pixel,1/pixel).translate(-x0,-z0));p.setPen(Qt::NoPen);
        p.setBrush(QColor(255,255,255));for(const auto &f:m_footprints+m_stands)p.drawPolygon(toGame(f.ring));
    }
    // A road at an angle to the points of the map would have teeth: its edges are made as soft as one point.
    for(auto *image:{&paved,&water}) {
        const QImage sharp=*image;
        for(int j=1;j+1<h;++j) {
            const auto *a=sharp.constScanLine(j-1),*b=sharp.constScanLine(j),*c=sharp.constScanLine(j+1);auto *out=image->scanLine(j);
            for(int i=1;i+1<w;++i)out[i]=quint8((a[i-1]+a[i+1]+c[i-1]+c[i+1]+2*(a[i]+c[i]+b[i-1]+b[i+1])+4*b[i]+8)/16);
        }
    }
    // Street lamps every thirty-odd metres along the paved roads where people live, on alternate sides.
    {
        const int cw=w/8+1,ch=h/8+1;QVector<quint8> lived(cw*ch,0);
        for(int j=0;j<h;++j){const auto *b=houses.constScanLine(j);for(int i=0;i<w;++i)if(b[i]>128)lived[(j/8)*cw+i/8]=1;}
        QVector<quint8> byHouses(cw*ch,0);
        for(int j=0;j<ch;++j)for(int i=0;i<cw;++i)if(lived[j*cw+i])for(int b=-3;b<=3;++b)for(int a=-3;a<=3;++a){const int x=i+a,y=j+b;if(x>=0 && y>=0 && x<cw && y<ch)byHouses[y*cw+x]=1;}
        const auto inhabited=[&](const QPointF &p){const int i=int((p.x()-x0)/pixel)/8,j=int((p.y()-z0)/pixel)/8;return i>=0 && j>=0 && i<cw && j<ch && byHouses[j*cw+i];};
        for(const auto &road:m_roads) {
            if(!road.kind || road.width<4)continue;
            const auto line=toGame(road.points);double left=17;int side=int(qHash(road.points.first().x())%2);
            for(int i=0;i+1<line.size();++i) {
                const QPointF a=line[i],b=line[i+1],d=b-a;const double length=std::hypot(d.x(),d.y());if(length<.1)continue;
                const QPointF u=d/length,n(-u.y(),u.x());
                for(;left<length;left+=34) {
                    const QPointF on=a+u*left,s=n*((side?1:-1)*(double(road.width)*.5+1.1));side^=1;
                    if(inhabited(on))lamps.append({on+s,on+s*.45});
                }
                left-=length;
            }
        }
    }
    QImage glow(w,h,QImage::Format_Grayscale8);glow.fill(0);
    {
        QPainter p(&glow);p.setRenderHint(QPainter::Antialiasing);p.setTransform(QTransform::fromScale(1/pixel,1/pixel).translate(-x0,-z0));p.setPen(Qt::NoPen);
        p.setCompositionMode(QPainter::CompositionMode_Plus);
        for(const auto &l:lamps){QRadialGradient pool(l.arm,11);pool.setColorAt(0,QColor(170,170,170));pool.setColorAt(.45,QColor(70,70,70));pool.setColorAt(1,QColor(0,0,0));p.setBrush(pool);p.drawEllipse(l.arm,11,11);}
    }
    m_houses=houses;
    cover=QImage(w,h,QImage::Format_RGBA8888);
    for(int j=0;j<h;++j) {
        auto *out=cover.scanLine(j);const auto *f=forest.constScanLine(j),*p=paved.constScanLine(j),*wa=water.constScanLine(j),*b=glow.constScanLine(j);
        for(int i=0;i<w;++i){out[i*4]=p[i];out[i*4+1]=f[i];out[i*4+2]=wa[i];out[i*4+3]=b[i];}
    }
    for(const auto &s:m_parking)parking.append(toGame(s.points));
    for(const auto &s:m_lifts)lifts.append({toGame(s.points),s.kind});
    // Houses, garages and halls; none on the hill, its stands or the space around them.
    for(const auto &f:m_footprints) {
        Building b;for(const auto &q:f.ring)b.ring.append(game(q));
        if(b.ring.size()>1 && b.ring.first()==b.ring.last())b.ring.removeLast();
        QPointF middle;for(const auto &q:b.ring)middle+=q;middle/=b.ring.size();
        const float mx=float(middle.x()),mz=float(middle.y()),start=float(hill.start().x());
        if(mx>start-25 && mx<float(hill.xEnd())+90 && std::abs(mz)<(mx<0?16.f:float(hill.widthAt(std::clamp(mx,0.f,float(hill.xEnd()))))*.5f+34))continue;
        if(std::abs(mx-float(hill.xEnd())*.5f)>float(hill.xEnd())*.5f+760 || std::abs(mz)>780)continue;
        const float size=area(b.ring);
        if(size<8)continue;
        b.height=f.height>0?f.height:size<40?3.f:size<180?6.5f:size<900?8.5f:11.f;
        b.gabled=size<700 && f.roof!="flat" && b.ring.size()<=8;
        b.seed=quint32(qHash(QString::number(mx,'f',1)+QString::number(mz,'f',1)));
        buildings.append(b);
    }
}

namespace {
float coverAt(const QImage &cover,const QRectF &area,float x,float z,int channel)
{
    if(cover.isNull())return 0;
    const int i=int((x-area.left())/area.width()*cover.width()),j=int((z-area.top())/area.height()*cover.height());
    if(i<0 || j<0 || i>=cover.width() || j>=cover.height())return channel==1?.5f:0.f;
    return cover.constScanLine(j)[i*4+channel]/255.f;
}
}
float Surroundings::bearing() const {return float(std::atan2(m_along.x(),m_along.y()));}
QPointF Surroundings::noon() const {const QPointF south(0,m_latitude>=0?-1:1);return {dot(south,m_along),dot(south,m_right)};}
QPointF Surroundings::noonAt(float latitude,float bearing)
{
    // Down the hill is (sin, cos) in metres east and north, its right side (cos, -sin).
    const double south=latitude>=0?-1:1;
    return {south*std::cos(bearing),-south*std::sin(bearing)};
}

QVector3D Surroundings::sun(const QString &hour,int season,const QVector3D &chosen,const QDate &date,int solarMinute) const {return sunAt(m_latitude,bearing(),hour,season,chosen,date,solarMinute);}

QVector3D Surroundings::sunAt(float latitudeDegrees,std::optional<float> bearing,const QString &hour,int season,const QVector3D &chosen,const QDate &date,int solarMinute)
{
    constexpr double pi=3.141592653589793;
    const double latitude=latitudeDegrees*pi/180.;
    double declination=(season==0?-15.:season==2?20.:2.)*pi/180.;
    if(date.isValid()){
        // NOAA fractional-year approximation at local solar noon. The camera presets
        // use solar hours, so no civil time zone or longitude offset is required.
        const double g=2*pi*(date.dayOfYear()-1)/date.daysInYear();
        declination=.006918-.399912*std::cos(g)+.070257*std::sin(g)
            -.006758*std::cos(2*g)+.000907*std::sin(2*g)
            -.002697*std::cos(3*g)+.00148*std::sin(3*g);
    }
    const double day=std::acos(std::clamp(-std::tan(latitude)*std::tan(declination),-1.,1.))*12/pi;
    struct Hour {const char *id;double hours;int from;}; // from: 0 noon, -1 sunrise, 1 sunset
    // Late in the afternoon is later in summer than in winter: five eighths of the way from noon to sunset. So is the morning.
    const Hour hours[]{{"dawn",.7,-1},{"morning",-std::max(2.9,day*.60),0},{"day",-1.6,0},{"noon",0,0},{"early",2,0},{"afternoon",std::max(2.6,day*.625),0},{"golden",-1.1,1},{"dusk",-.1,1}};
    const Hour *h=nullptr;for(const auto &one:hours)if(hour==QLatin1String(one.id))h=&one;
    if(!h && solarMinute<0)return chosen; // by night the moon stays where the scenery put it
    // Compress the presets on very short days without moving noon away from noon.
    const double at=solarMinute>=0?(solarMinute-720)/60.:h->from<0?-day+std::min(h->hours,.25*day):
        h->from>0?day+std::max(h->hours,-.25*day):std::clamp(h->hours,-.72*day,.72*day);
    const double angle=at*pi/12;
    const double vertical=std::sin(latitude)*std::sin(declination)+std::cos(latitude)*std::cos(declination)*std::cos(angle);
    const double azimuth=std::atan2(std::sin(angle),std::cos(angle)*std::sin(latitude)-std::tan(declination)*std::cos(latitude))+pi;
    const float up=float(std::clamp(vertical,-1.,1.)),flat=std::sqrt(std::max(0.f,1-up*up));
    // A location without the direction of the inrun only fixes the sun's altitude.
    const float turn=bearing?float(azimuth)-*bearing:std::atan2(chosen.z(),chosen.x());
    // x runs down the hill, z to its right: clockwise from x when seen from above.
    return QVector3D(flat*std::cos(turn),up,flat*std::sin(turn));
}

QImage Surroundings::mountainShade(const QVector3D &sun,QRectF &area) const
{
    const float cell=10,x0=float(coverArea.left())-300,x1=float(coverArea.right())+300,z0=-1100,z1=1100;
    const int w=int((x1-x0)/cell),h=int((z1-z0)/cell);
    area=QRectF(QPointF(x0,z0),QPointF(x0+w*cell,z0+h*cell));
    QImage result(w,h,QImage::Format_RGBA8888);result.fill(Qt::white);
    const float flat=std::hypot(sun.x(),sun.z());
    if(sun.y()<=0 || flat<1e-4f)return result;
    const float dx=sun.x()/flat,dz=sun.z()/flat,rise=sun.y()/flat;
    // Along the way to the sun, how high the ground stands above the ray, as an angle: the sun is half a degree wide.
    const auto rows=[&](int from,int to) {
        for(int j=from;j<to;++j) {
            auto *row=result.scanLine(j);const float z=z0+(j+.5f)*cell;
            for(int i=0;i<w;++i) {
                const float x=x0+(i+.5f)*cell;
                const float ground=distant(x,z),open=1-hidden(x,ground+1.5f,z,dx,dz,rise);
                row[i*4]=quint8(255*open);
                // The same with the forests standing on the ridges, for the land that the map of near shadows does not reach.
                row[i*4+1]=open<=0?0:quint8(255*std::min(open,1-hidden(x,ground+1.5f+forestTop(x,z),z,dx,dz,rise,true)));
            }
        }
    };
    const int threads=std::clamp(int(std::thread::hardware_concurrency()),1,8);
    std::vector<std::thread> workers;
    for(int k=0;k<threads;++k)workers.emplace_back(rows,h*k/threads,h*(k+1)/threads);
    for(auto &t:workers)t.join();
    return result;
}

float Surroundings::forestTop(float x,float z) const {const float c=canopy(x,z);return c<=.2f?0.f:c>=.7f?15.f:30*(c-.2f);}

float Surroundings::hidden(float x,float y,float z,float dx,float dz,float rise,bool forests) const
{
    float worst=-1;
    for(float t=40;t<16000 && worst<.01f;t=t*1.065f+4) {
        const float above=(distant(x+dx*t,z+dz*t)+(forests && t<900?forestTop(x+dx*t,z+dz*t):0.f)-(y+t*rise))/t;
        worst=std::max(worst,above);
        if(y+t*rise>m_peak-m_lift)break; // above every mountain around
    }
    const float s=std::clamp((worst+.004f)/.012f,0.f,1.f);
    return s*s*(3-2*s);
}

int Surroundings::coverClass(const QPointF &p) const
{
    const int i=int(std::floor((p.x()+m_classSize*.5)/m_classStep)),j=int(std::floor((m_classSize*.5-p.y())/m_classStep));
    return m_classSize>0 && i>=0 && j>=0 && i<m_classes.width() && j<m_classes.height()?m_classes.constScanLine(j)[i]:0;
}
float Surroundings::covered(const QPointF &p) const
{
    // Trees count whole, shrubs a little; the four cells around the point are blended.
    const double s=m_classStep;const QPointF q(p.x()/s-.5,p.y()/s-.5);const double bx=std::floor(q.x()),by=std::floor(q.y()),ax=q.x()-bx,ay=q.y()-by;
    float sum=0;
    for(int k=0;k<4;++k) {
        const int kind=coverClass(QPointF((bx+(k&1)+.5)*s,(by+(k>>1)+.5)*s));if(!kind)return -1;
        sum+=float((k&1?ax:1-ax)*(k>>1?ay:1-ay))*(kind==10?1.f:kind==20?.35f:0.f);
    }
    return sum;
}
QVector3D Surroundings::land(float x,float z) const
{
    if(m_land.isNull())return {};
    const QPointF p=geo(x,z);const double fx=(p.x()+m_landSize*.5)/m_landStep-.5,fy=(m_landSize*.5-p.y())/m_landStep-.5;
    const int i=std::clamp(int(std::floor(fx)),0,m_land.width()-2),j=std::clamp(int(std::floor(fy)),0,m_land.height()-2);
    const float ax=std::clamp(float(fx-i),0.f,1.f),ay=std::clamp(float(fy-j),0.f,1.f);
    const auto *a=m_land.constScanLine(j)+i*3,*b=m_land.constScanLine(j+1)+i*3;
    const auto mix=[&](int k){return ((a[k]*(1-ax)+a[k+3]*ax)*(1-ay)+(b[k]*(1-ax)+b[k+3]*ax)*ay)/255.f;};
    return {mix(0),mix(1),mix(2)};
}
float Surroundings::forest(float x,float z) const {return coverAt(cover,coverArea,x,z,1);}
float Surroundings::canopy(float x,float z) const
{
    if(m_canopy.isEmpty())return 0;
    const float fx=float((x-coverArea.left())/m_canopyPixel)-.5f,fy=float((z-coverArea.top())/m_canopyPixel)-.5f;
    if(fx< -1 || fy< -1 || fx>m_canopyWidth || fy>m_canopyHeight)return .5f;
    const int i=std::clamp(int(std::floor(fx)),0,m_canopyWidth-2),j=std::clamp(int(std::floor(fy)),0,m_canopyHeight-2);
    const float ax=std::clamp(fx-i,0.f,1.f),ay=std::clamp(fy-j,0.f,1.f);
    const float *a=m_canopy.constData()+j*m_canopyWidth+i,*b=a+m_canopyWidth;
    return (a[0]*(1-ax)+a[1]*ax)*(1-ay)+(b[0]*(1-ax)+b[1]*ax)*ay;
}
float Surroundings::treeShare(const QVector<float> &share,const QPointF &p) const
{
    const int tw=m_trees.width(),th=m_trees.height();
    const float fx=float((p.x()+m_treeSize*.5)/m_treeStep)-.5f,fy=float((m_treeSize*.5-p.y())/m_treeStep)-.5f;
    const int i=std::clamp(int(std::floor(fx)),0,tw-2),j=std::clamp(int(std::floor(fy)),0,th-2);
    const float ax=std::clamp(fx-i,0.f,1.f),ay=std::clamp(fy-j,0.f,1.f);
    const float *a=share.constData()+j*tw+i,*b=a+tw;
    return (a[0]*(1-ax)+a[1]*ax)*(1-ay)+(b[0]*(1-ax)+b[1]*ax)*ay;
}
float Surroundings::treeHeight(float x,float z) const
{
    if(m_treeSize<=0)return 0;
    const QPointF p=geo(x,z);
    const int i=int(std::floor((p.x()+m_treeSize*.5)/m_treeStep)),j=int(std::floor((m_treeSize*.5-p.y())/m_treeStep));
    if(i<1 || j<1 || i>=m_trees.width()-1 || j>=m_trees.height()-1)return 0;
    int top=0;for(int d=-1;d<=1;++d){const auto *row=m_trees.constScanLine(j+d);top=std::max({top,int(row[i-1]),int(row[i]),int(row[i+1])});}
    return top*m_treeScale;
}
QVector<Surroundings::Stand> Surroundings::stands(float from,float to,float beside) const
{
    QVector<Stand> result;
    for(const auto &f:m_stands) {
        QPolygonF ring;QPointF middle;for(const auto &p:f.ring){ring.append(game(p));middle+=ring.last();}
        middle/=double(ring.size());
        if(middle.x()<from || middle.x()>to || std::abs(middle.y())>beside)continue;
        result.append({ring,f.height});
    }
    return result;
}
float Surroundings::paved(float x,float z) const {return coverAt(cover,coverArea,x,z,0);}
float Surroundings::wet(float x,float z) const {return coverAt(cover,coverArea,x,z,2);}
bool Surroundings::built(float x,float z) const
{
    const int i=int((x-coverArea.left())/coverArea.width()*m_houses.width()),j=int((z-coverArea.top())/coverArea.height()*m_houses.height());
    return i>=0 && j>=0 && i<m_houses.width() && j<m_houses.height() && m_houses.constScanLine(j)[i]>100;
}

}
