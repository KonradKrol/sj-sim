#include "HillScene.h"
#include <thread>
#include "Surroundings.h"
#include <QFont>
#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <algorithm>
#include <cmath>
#include <random>

namespace Jump3D {
namespace {
using V=QVector3D;
float ease(float a,float b,float x) {x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}
float hash(int x,int y) {quint32 h=quint32(x)*374761393u+quint32(y)*668265263u;h=(h^(h>>13))*1274126177u;return float((h^(h>>16))&0xffffff)/float(0xffffff);}
float noise(float x,float y)
{
    const int ix=int(std::floor(x)),iy=int(std::floor(y));const float fx=ease(0,1,x-ix),fy=ease(0,1,y-iy);
    const float a=hash(ix,iy)+(hash(ix+1,iy)-hash(ix,iy))*fx,b=hash(ix,iy+1)+(hash(ix+1,iy+1)-hash(ix,iy+1))*fx;
    return (a+(b-a)*fy)*2-1;
}
float fractal(float x,float y) {return noise(x,y)*.55f+noise(x*2.1f+7,y*2.1f+3)*.28f+noise(x*4.3f,y*4.3f+11)*.14f;}
const Surface concrete{.46f,.48f,.52f,1,.85f},steel{.40f,.44f,.50f,1,.42f,.75f},darkSteel{.10f,.12f,.16f,1,.5f,.5f},timber{.36f,.22f,.12f,1,.75f},
    snow{.90f,.94f,1.f,1,.75f,0,0,.2f},ice{.62f,.76f,.88f,1,.12f,0,0,.4f},lamp{1,.97f,.90f,1,.4f,0,1},strip{.70f,.84f,.92f,1,.4f,0,.17f,.1f},warm{1.f,.70f,.36f,1,.3f,0,.14f,.13f},glass{.05f,.07f,.10f,1,.08f,.2f};
Surface textured(float roughness=.5f,float glow=0) {return {1,1,1,1,roughness,0,glow,1};}
}

HillScene::HillScene(const HillGeometry &geometry,int size,const HillScene *same):hill(geometry),stands(std::clamp(size,0,3))
{
    m_rows=standRows();
    real=same?same->real:Surroundings::of(hill);
    if(same){atlas=same->atlas;needles=same->needles;panorama=same->panorama;panoramaReach=same->panoramaReach;tracks=same->tracks;tracksLength=same->tracksLength;terrain=same->terrain;landing=same->landing;}
    else {paintAtlas();paintNeedles();paintPanorama();paintTracks();buildGround();}
    buildInrun();buildTower();buildMasts();buildBoards();buildStands();buildTrees();buildHouses();
}

float HillScene::halfWidth(float x) const
{
    if(x<0)return float(hill.certificate().b2)*.5f;
    return float(hill.widthAt(x))*.5f;
}

float HillScene::centreHeight(float x) const
{
    const auto &c=hill.certificate();
    if(x>=0) {
        const float end=float(hill.xEnd()),y=float(hill.landingY(std::min(x,end)));
        const float beyond=std::max(0.f,x-end-30);
        // The forest behind the stadium ends with a ridge; the ground falls away behind it.
        const float behind=std::max(0.f,beyond-112);
        return y+std::min(beyond*beyond/420,beyond*.30f)-std::min(behind*behind*.012f,behind*1.1f);
    }
    const auto top=hill.start();const float back=-x,xs=float(-top.x())+6;
    const auto clearance=[&](float b){return float(c.s)+4.2f*ease(0,34,b)-3.4f*ease(52,92,b);};
    if(back<xs)return float(hill.inrun(hill.inrunLeftAt(x)).y())-clearance(back);
    const float beyond=back-xs;
    return float(hill.inrun(hill.inrunLeftAt(-xs)).y())-clearance(xs)+beyond*.50f-beyond*beyond*.0011f*(beyond<200?1:0);
}

float HillScene::height(float x,float z) const
{
    const float made=invented(x,z);
    if(!real)return made;
    const float share=realShare(x,z);
    if(share<=0)return made;
    // The real ground with small bumps that the maps are too coarse to show.
    const float truth=real->distant(x,z)+fractal(x*.11f,z*.11f)*.8f+fractal(x*.55f,z*.55f)*.16f;
    return made+(truth-made)*share;
}

float HillScene::realShare(float x,float z) const
{
    const float end=float(hill.xEnd()),start=float(hill.start().x()),away=std::abs(z)-halfWidth(std::clamp(x,start,end));
    // The hill, its stands and the space around them stay as built; the real slopes begin beyond.
    const float u=float(hill.xU());float inner=x<0?7.f:10.f;
    if(stands) {
        inner=std::max(inner,(std::max(14.f,3.2f+slopeRows()*.95f)+6)*ease(.30f*u-34,.30f*u-6,x)); // people beside the landing hill
        inner=std::max(inner,(standsDepth()+6)*ease(u-44,u-18,x));                               // the stands around the outrun
    }
    else inner=std::max(inner,18*ease(u-44,u-18,x));
    const float behind=end+(stands?standsDepth()+6:20);
    const float keep=(1-ease(inner,inner+40,away))*(1-ease(behind,behind+55,x))*ease(start-75,start-14,x);
    return 1-keep;
}

float HillScene::invented(float x,float z) const
{
    const float half=halfWidth(x)+(x<0?1.5f:2.4f),away=std::max(0.f,std::abs(z)-half);
    if(real) {
        // The hill lies on the real ground: that is lifted or lowered only as much as the edges of the hill need,
        // and a few steps away it is as it was measured. An inrun on a tower leaves the ground below as it is.
        const float end=float(hill.xEnd()),top=float(hill.start().x())-8,at=std::clamp(x,top,end),half2=halfWidth(at)+(at<0?1.5f:2.4f),side=std::clamp(z,-half2,half2);
        const float out=std::hypot(x-at,z-side),truth=real->distant(at,side);float wanted=centreHeight(at);
        if(at<0)wanted+=(std::min(wanted,truth)-wanted)*ease(4,26,-at);
        const float lift=wanted-truth,reach=std::clamp(std::abs(lift)*4.5f,10.f,55.f);
        float y=out>0?real->distant(x,z)+lift*(1-ease(0,reach,out)):wanted;
        y+=.55f*std::exp(-std::pow((away-2.2f)/1.2f,2))*ease(0,12,x)*(1-ease(end,end+25,x)); // a bank of shovelled snow
        return y+ease(1,6,away)*fractal(x*.55f,z*.55f)*.16f;
    }
    float y=centreHeight(x);
    // Bank of shovelled snow beside the hill, then a forest bowl that rises to both sides.
    y+=.55f*std::exp(-std::pow((away-2.2f)/1.2f,2))*ease(0,12,x)*(1-ease(float(hill.xEnd()),float(hill.xEnd())+25,x));
    const float side=z>0?1.f:.55f,flat=z>0?7.f:(x>20 && x<130?17.f:9.f);
    const float run=std::max(0.f,away-flat);
    y+=side*(run*.34f*ease(0,40,run)-run*run*.00055f*(run<300?1:0));
    const float rough=ease(2,34,away);
    y+=rough*(fractal(x*.021f,z*.021f)*6.5f+fractal(x*.11f,z*.11f)*.8f);
    y+=ease(1,6,away)*fractal(x*.55f,z*.55f)*.16f;
    const float outside=std::max(0.f,std::abs(z)-196);y-=std::min(outside*outside*.014f,outside*1.1f); // behind the ridge
    return y;
}

// Triangles between the points of a grid, in narrow bands that go up and down by turns: neighbours in the list
// are neighbours on the ground, so the card works out each point once and whole pieces can be left out.
static void weave(Mesh &mesh,int lines,int points)
{
    constexpr int band=8;bool back=false;
    for(int from=0;from+1<points;from+=band,back=!back)for(int n=0;n+1<lines;++n)for(int j=from;j<std::min(from+band,points-1);++j) {
        const int i=back?lines-2-n:n;const quint32 a=quint32(i*points+j),b=a+1,c=a+quint32(points),d=c+1;
        mesh.triangle(a,b,d);mesh.triangle(a,d,c);
    }
}

void HillScene::buildGround()
{
    // With a map the real valley reaches as far as the camera sees; without one a bowl of forest.
    const float reach=real?groundReach:230.f,end=float(hill.xEnd()),x0=-reach,x1=end+reach;
    QVector<float> xs,zs;
    for(float x=x0;x<x1;x+=(x>-110 && x<end+25)?1.8f:(x>-300 && x<end+300)?5.f:14.f)xs.append(x);
    float z=0;while(z<reach){zs.append(z);z+=z<26?1.f:z<60?1.9f:z<120?4.2f:z<300?9.f:16.f;}
    if(real) {
        // Further slopes in longer and longer steps: a flying camera sees past the corners of the near ground.
        float step=18;for(float out=0;reach+out<landReach;step*=1.22f){out+=step;xs.append(x1+out);xs.prepend(x0-out);zs.append(reach+out);}
    }
    QVector<float> full;for(int i=int(zs.size())-1;i>0;--i)full.append(-zs[i]);full+=zs;
    const auto ground=[&](float x,float z) {
        float y=height(x,z);
        // The prepared hill is a separate, finer mesh lying on top.
        if(x>=0 && x<hill.xEnd()+2 && std::abs(z)<halfWidth(x)+.4f)y-=.55f;
        return y;
    };
    // Beyond the planted trees the crowns of a distant forest are one surface lifted above the ground.
    const auto crowns=[&](float x,float z) {
        if(!real)return 0.f;
        const float out=std::max({treesFrom-x,x-(end+treesBehind),std::abs(z)-treesBeside});
        // Where the map of the covers ends, the woods are those that the satellites saw.
        const QRectF &known=real->coverArea;const float inside=std::min({x-float(known.left()),float(known.right())-x,z-float(known.top()),float(known.bottom())-z});
        const float mapped=ease(20,120,inside),near_=mapped>0?ease(.12f,.88f,real->canopy(x,z)):0,beyond=mapped<1 && real->landKnown()?real->land(x,z).x():mapped<1?.5f:0;
        return ease(-12,34,out)*(near_*mapped+beyond*(1-mapped));
    };
    constexpr float crownHeight=6; // the trees of the groves stand out of it
    // Lit as the surface it is: the slopes of the crowns too, not only the ground under them.
    const auto top=[&](float x,float z){return height(x,z)+crowns(x,z)*crownHeight;};
    for(float x:xs)for(float z:full) {
        const float beyond=real?std::max({x0-x,x-x1,std::abs(z)-reach,0.f}):0,e=real?.6f+3.4f*realShare(x,z)+std::min(40.f,beyond*.06f):.6f;
        const V n(-(top(x+e,z)-top(x-e,z))/(2*e),1,-(top(x,z+e)-top(x,z-e))/(2*e));
        const float away=std::max(0.f,std::abs(z)-halfWidth(x)),canopy=crowns(x,z);
        Surface s{canopy,0,0,1,0,0,0,0};
        s.occlusion=real?1-.35f*real->forest(x,z)*ease(4,30,away):1-.35f*ease(14,40,away); // darker under the forest
        terrain.add({x,ground(x,z)+canopy*crownHeight,z},n.normalized(),{x,z},s);
    }
    const int rows=int(full.size());
    weave(terrain,int(xs.size()),rows);
    // Landing hill: uv = competition distance and metres from the axis.
    constexpr int across=40;
    QVector<float> along;
    for(float x=0;x<hill.xU()+6;x+=.6f)along.append(x);
    for(float x=float(hill.xU())+6;x<=hill.xEnd()+3;x+=1.6f)along.append(x);
    for(float x:along) {
        const float half=halfWidth(x)+.9f,y=float(hill.landingY(x)),angle=float(hill.landingAngle(x));
        for(int j=0;j<=across;++j) {
            const float side=(j*2.f/across-1)*half,edge=std::max(0.f,std::abs(side)-half+.8f);
            Surface s{0,0,0,1,0,0,0,1};
            landing.add({x,y-edge*edge*.25f,side},{std::sin(angle),std::cos(angle),0},{float(hill.distanceAt(std::max(x,1e-3f))),side},s);
        }
    }
    weave(landing,int(along.size()),across+1);
}

void HillScene::buildInrun()
{
    const auto &c=hill.certificate();
    const float half=float(c.b1)*.5f,top=float(c.e1)+7;
    const auto at=[&](float left,float up,float z){const auto p=hill.inrun(left);const float a=float(hill.inrunAngle(left));return V(float(p.x())+std::sin(a)*up,float(p.y())+std::cos(a)*up,z);};
    // Track cross-section swept along the profile. Skis run at y=0 on two ice grooves.
    struct Strip {float z0,y0,z1,y1;const Surface *surface;};
    const float g=.165f,w=.068f;
    const Surface bed{.80f,.88f,.96f,1,.6f,0,0,.3f},wall{.15f,.22f,.36f,1,.45f},rail{.75f,.80f,.86f,1,.35f,.6f};
    const Strip strips[]{
        {-half,.10f,-g-w-.03f,.035f,&bed},{-g-w-.03f,.035f,-g-w,0,&ice},{-g-w,0,-g+w,0,&ice},{-g+w,0,-g+w+.03f,.035f,&ice},
        {-g+w+.03f,.035f,g-w-.03f,.035f,&bed},{g-w-.03f,.035f,g-w,0,&ice},{g-w,0,g+w,0,&ice},{g+w,0,g+w+.03f,.035f,&ice},{g+w+.03f,.035f,half,.10f,&bed},
        {half,.10f,half,.32f,&wall},{half,.32f,half+.10f,.32f,&rail},{half+.10f,.32f,half+.10f,-.55f,&wall},
        {-half-.10f,-.55f,-half-.10f,.32f,&wall},{-half-.10f,.32f,-half,.32f,&rail},{-half,.32f,-half,.10f,&wall},
        {half+.10f,-.55f,-half-.10f,-.55f,&darkSteel},
        {half+.005f,.326f,half+.045f,.326f,&strip},{-half-.045f,.326f,-half-.005f,.326f,&strip}};
    constexpr float piece=.9f;const int count=int(top/piece);
    for(const auto &s:strips) {
        const quint32 first=quint32(structures.vertices.size());
        for(int i=0;i<=count;++i) {
            const float left=i*piece,a=float(hill.inrunAngle(left));
            const V along(-std::cos(a),std::sin(a),0),edge=at(left,s.y1,s.z1)-at(left,s.y0,s.z0),n=V::crossProduct(along,edge).normalized()*-1;
            const V normal=n;
            structures.add(at(left,s.y0,s.z0),normal,{left,s.z0},*s.surface);structures.add(at(left,s.y1,s.z1),normal,{left,s.z1},*s.surface);
        }
        for(quint32 i=0;i<quint32(count);++i){const quint32 k=first+i*2;structures.triangle(k,k+1,k+3);structures.triangle(k,k+3,k+2);}
    }
    // Table front with the name of the place.
    const float wide=float(c.b2)*.5f,drop=float(c.s)+.6f;
    structures.box({-.35f,-drop*.5f-.03f,0},{.35f,0,0},{0,drop*.5f,0},{0,0,wide},{.12f,.18f,.30f,1,.5f});
    structures.quad({.06f,-1.75f,wide*.92f},{.06f,-1.75f,-wide*.92f},{.06f,-.42f,-wide*.92f},{.06f,-.42f,wide*.92f},textured(.5f,.10f),{0,0},{.75f,.125f});
    structures.box({-3.2f,.0f+std::sin(float(c.alpha)*.01745f)*3.2f-.62f,0},{3.2f,-3.2f*std::tan(float(c.alpha)*.01745f),0},{0,.10f,0},{0,0,wide},darkSteel);
    structures.box({-3.2f,std::sin(float(c.alpha)*.01745f)*3.2f-.44f,0},{3.15f,-3.15f*std::tan(float(c.alpha)*.01745f),0},{0,.08f,0},{0,0,wide-.05f},snow);
    // Walkway with stairs on the left, railing and supports.
    const float stairs=-half-.75f;
    for(float left=2;left<top;left+=.48f) {
        const float a=float(hill.inrunAngle(left));
        structures.box(at(left,.02f,stairs),{.17f,0,0},{0,.025f,0},{0,0,.52f},snow);
        Q_UNUSED(a)
    }
    for(float left=2;left<top;left+=2.4f) {
        structures.tube(at(left,0,stairs-.54f),at(left,0,stairs-.54f)+V(0,1.05f,0),.022f,.022f,6,steel);
        if(left+2.4f<top)for(float h:{.55f,1.05f})structures.tube(at(left,0,stairs-.54f)+V(0,h,0),at(left+2.4f,0,stairs-.54f)+V(0,h,0),.018f,.018f,5,steel);
    }
    for(float left=6;left<top;left+=7.5f) {
        const V beam=at(left,-.72f,0);
        structures.beam(beam+V(0,0,-half-1.35f),beam+V(0,0,half+.3f),.26f,.30f,steel);
        for(float z:{-half-1.0f,half}) {
            const float ground=height(beam.x(),z)-.6f;
            structures.tube(beam+V(0,0,z),{beam.x(),ground,z},.14f,.17f,10,steel);
        }
        const float ground=height(beam.x(),0);
        if(beam.y()-ground>9) { // a tower: cross-pieces between the legs all the way down
            for(float y=beam.y()-5;y>ground+3;y-=6)structures.beam({beam.x(),y,-half-1.0f},{beam.x(),y,half},.12f,.12f,steel);
            for(float y=beam.y()-.4f,s=1;y>ground+7;y-=6,s=-s)structures.beam({beam.x(),y,s>0?-half-1.0f:half},{beam.x(),y-5,s>0?half:-half-1.0f},.08f,.08f,steel);
        }
        else if(beam.y()-ground>3)structures.beam({beam.x(),ground+.4f,-half-1.0f},{beam.x(),beam.y()-.3f,half},.10f,.10f,steel);
    }
    // Start gates: posts for every gate on the certificate.
    for(int gate=1;gate<=c.gates;++gate) {
        const float left=float(hill.gateLeft(gate));
        for(float z:{-half+.06f,half-.06f})structures.box(at(left,.22f,z),{.035f,0,0},{0,.13f,0},{0,0,.035f},gate%5==0?Surface{.66f,.69f,.50f,1,.6f,0}:rail);
    }
    // Start house.
    const V house=at(top-.5f,1.2f,0);
    const Surface wood{.30f,.18f,.10f,1,.8f};
    structures.box(house+V(-3.0f,.9f,0),{2.2f,0,0},{0,1.7f,0},{0,0,2.6f},wood);
    structures.box(house+V(-2.8f,2.75f,0),{2.9f,0,0},{0,.16f,0},{0,0,3.2f},darkSteel);structures.box(house+V(-2.8f,3.02f,0),{2.85f,0,0},{0,.14f,0},{0,0,3.15f},snow);
    structures.quad(house+V(-.79f,.1f,1.5f),house+V(-.79f,.1f,-1.5f),house+V(-.79f,2.1f,-1.5f),house+V(-.79f,2.1f,1.5f),warm);
    // Coaches' platform beside the table, raised so that they see the flight over the knoll.
    const float deck=4.6f,px=-4.5f,pz=-float(c.b2)*.5f-4.2f;coaches={px,deck+.12f,pz};
    structures.box({px,deck,pz},{3.6f,0,0},{0,.09f,0},{0,0,2.1f},timber);structures.box({px,deck+.12f,pz},{3.5f,0,0},{0,.03f,0},{0,0,2.0f},snow);
    for(float x:{px-3.5f,px,px+3.5f})for(float z:{pz-2.f,pz+2.f}){structures.tube({x,height(x,z)-.6f,z},{x,deck,z},.09f,.09f,8,steel);structures.tube({x,deck,z},{x,deck+1.1f,z},.025f,.025f,6,steel);}
    for(float h:{.55f,1.1f})for(float z:{pz-2.f,pz+2.f})structures.tube({px-3.5f,deck+h,z},{px+3.5f,deck+h,z},.02f,.02f,6,steel);
    for(float z:{pz-2.f,pz+2.f})for(float s:{-1.f,1.f})structures.tube({px+s*3.5f,height(px+s*3.5f,z)+.3f,z},{px,deck-.15f,z},.045f,.045f,6,steel); // braces
}

Mesh HillScene::startBeam(float left) const
{
    // Where the hips of the sitting jumper are, seen from the bindings: behind and above the track.
    constexpr float behind=.385f,seat=.455f;
    const float half=float(hill.certificate().b1)*.5f,at=left+behind,angle=float(hill.inrunAngle(at));
    const auto p=hill.inrun(at);const V track(float(p.x()),float(p.y()),0),out(std::sin(angle),std::cos(angle),0),down(std::cos(angle),-std::sin(angle),0);
    const V centre=track+out*seat;Mesh m;
    const Surface wood{.80f,.64f,.42f,1,.55f},edge{.66f,.69f,.50f,1,.6f,0};
    // A level plank between the side walls with a painted front edge, on two steel brackets.
    m.box(centre,{.10f,0,0},{0,.028f,0},{0,0,half+.04f},wood);
    m.box(centre+V(.104f,-.012f,0),{.010f,0,0},{0,.042f,0},{0,0,half+.04f},edge);
    m.box(centre+V(0,-.055f,0),{.045f,0,0},{0,.026f,0},{0,0,half+.02f},steel);
    for(float side:{-1.f,1.f}) {
        const V foot=track+out*.30f+V(0,0,side*(half+.05f));
        m.beam(foot,centre+V(0,-.06f,side*(half+.05f)),.07f,.05f,steel);
        m.box(foot+out*.03f,down*.14f,out*.02f,{0,0,.05f},darkSteel);
    }
    // The banner stands behind the back of the jumper, across the whole track.
    const V low=centre+V(-.46f,.24f,0),up(-.05f,.80f,0),along(0,0,half+.10f);
    const Surface print=textured(.5f,.10f);
    m.quad(low+along,low-along,low-along+up,low+along+up,print,{.5f,.3125f},{1,.5f});
    m.quad(low-along+V(-.035f,0,0),low+along+V(-.035f,0,0),low+along+up+V(-.035f,0,0),low-along+up+V(-.035f,0,0),darkSteel);
    for(float side:{-1.f,1.f}) {
        const V foot=track-down*.46f+out*.25f+V(0,0,side*(half+.07f));
        m.tube(foot,low+up+V(-.02f,.02f,side*(half+.07f)),.022f,.022f,8,steel);
    }
    m.beam(low+up+along+V(-.02f,.015f,0),low+up-along+V(-.02f,.015f,0),.035f,.035f,steel);
    return m;
}

void HillScene::buildTower()
{
    const auto &c=hill.certificate();
    const float x=float(c.d),front=-float(c.q),base=height(x,front-3.5f);
    // High enough for a clear view of the whole flight and the landing area.
    const float floor=std::max(base+7.5f,float(hill.landingY(x*.45))+1.0f);
    towerCentre={x,floor+2,front-2.6f};
    const Surface cladding{.33f,.20f,.11f,1,.75f},dark{.07f,.09f,.13f,1,.45f},frame{.80f,.84f,.90f,1,.5f};
    // Two concrete cores carry five judges' cabins stepping down the hill.
    for(float dx:{-5.2f,4.6f})structures.box({x+dx,(base-1.5f+floor)*.5f,front-3.4f},{.75f,0,0},{0,(floor-base+1.5f)*.5f,0},{0,0,1.5f},concrete);
    for(float y=base+2.4f;y<floor-1;y+=2.6f)structures.beam({x-4.5f,y,front-2.2f},{x+3.9f,y,front-2.2f},.14f,.14f,steel);
    constexpr float width=2.45f;
    for(int i=0;i<5;++i) {
        const float cx=x+(i-2)*width,y=floor+(2-i)*.42f;
        const V centre(cx,y+1.35f,front-2.6f);
        structures.box(centre+V(0,-1.45f,0),{width*.5f,0,0},{0,.14f,0},{0,0,2.6f},dark);          // floor
        structures.box(centre+V(0,0,-2.5f),{width*.5f,0,0},{0,1.35f,0},{0,0,.10f},cladding);        // back
        for(float s:{-1.f,1.f})structures.box(centre+V(s*(width*.5f-.05f),0,0),{.05f,0,0},{0,1.35f,0},{0,0,2.5f},cladding);
        structures.box(centre+V(0,1.46f,.25f),{width*.5f+.04f,0,0},{0,.11f,0},{0,0,2.95f},dark);   // roof
        structures.box(centre+V(0,1.66f,.2f),{width*.5f+.03f,0,0},{0,.10f,0},{0,0,2.85f},snow);
        structures.box(centre+V(0,-.86f,2.5f),{width*.5f,0,0},{0,.46f,0},{0,0,.06f},cladding);      // parapet
        structures.quad(centre+V(-width*.5f+.1f,-.35f,-2.36f),centre+V(width*.5f-.1f,-.35f,-2.36f),centre+V(width*.5f-.1f,1.3f,-2.36f),centre+V(-width*.5f+.1f,1.3f,-2.36f),warm);
        structures.box(centre+V(0,1.30f,-.4f),{.75f,0,0},{0,.03f,0},{0,0,.10f},{1,.82f,.55f,1,.5f,0,.75f});
        for(float s:{-1.f,1.f})structures.box(centre+V(s*width*.5f,.45f,2.5f),{.045f,0,0},{0,.95f,0},{0,0,.05f},frame);
        // The judge sits at a desk behind the parapet, turned to the hill: on a chair, the forearms
        // on the desk beside the sheet of marks, each one in an own jacket, some in a cap.
        {
            static const Surface jackets[]{{.05f,.08f,.16f,1,.75f},{.30f,.05f,.05f,1,.7f},{.05f,.10f,.07f,1,.75f},{.03f,.03f,.04f,1,.6f},{.18f,.20f,.24f,1,.75f}};
            static const Surface hairs[]{{.05f,.035f,.025f,1,.8f},{.30f,.29f,.28f,1,.8f},{.13f,.08f,.04f,1,.8f},{.02f,.02f,.02f,1,.8f},{.35f,.25f,.13f,1,.8f}};
            const Surface &jacket=jackets[i],&hair=hairs[(i*3+1)%5],trousers{.04f,.045f,.06f,1,.8f},skin{.62f,.45f,.36f,1,.65f},chair{.06f,.065f,.07f,1,.6f};
            const float lean=.03f*float((i*7)%3)-.03f,turn=.06f*float(i-2); // some sit forward, the outer ones turn to the middle of the hill
            const auto at=[&](float ax,float ay,float az){return centre+V(.08f+ax+turn*az,ay,az);};
            structures.box(at(0,-.84f,1.25f),{.22f,0,0},{0,.03f,0},{0,0,.21f},chair);structures.box(at(0,-.52f,1.02f),{.21f,0,0},{0,.28f,0},{0,0,.03f},chair);
            for(float s:{-1.f,1.f}) {
                structures.tube(at(s*.10f,-.78f,1.30f),at(s*.11f,-.79f,1.72f),.08f,.065f,8,trousers,true);                    // thigh
                structures.tube(at(s*.11f,-.79f,1.72f),at(s*.12f,-1.28f,1.80f),.058f,.046f,8,trousers,true);                 // shin
                structures.tube(at(s*.205f,-.23f,1.43f+lean),at(s*.25f,-.50f,1.72f),.064f,.052f,8,jacket,true);             // upper arm
                structures.tube(at(s*.25f,-.50f,1.72f),at(s*.14f,-.41f,2.06f),.050f,.042f,8,jacket,true);                   // forearm on the desk
                structures.tube(at(s*.14f,-.41f,2.06f),at(s*.12f,-.40f,2.15f),.036f,.03f,6,skin,true);                      // hand
            }
            structures.tube(at(0,-.80f,1.32f),at(0,-.24f,1.42f+lean),.17f,.19f,10,jacket,true);                             // trunk
            structures.tube(at(-.21f,-.22f,1.43f+lean),at(.21f,-.22f,1.43f+lean),.075f,.075f,8,jacket,true);                 // shoulders
            structures.tube(at(0,-.21f,1.44f+lean),at(0,-.11f,1.46f+lean),.052f,.048f,8,skin,true);                          // neck
            // A round head from rings: chin, cheeks, temples, crown; hair or a cap over the back and the top.
            const auto round=[&](float bottom,float top,float z,float r,float back,const Surface &surface,bool open) {
                const float rings[][2]{{0,.55f},{.18f,.86f},{.42f,1},{.66f,.95f},{.86f,.72f},{1,.30f}};
                for(int k=open?2:0;k<5;++k)structures.tube(at(0,bottom+(top-bottom)*rings[k][0],z-back*rings[k][0]),at(0,bottom+(top-bottom)*rings[k+1][0],z-back*rings[k+1][0]),r*rings[k][1],r*rings[k+1][1],12,surface,k==4);
            };
            round(-.115f,.115f,1.49f+lean,.092f,0,skin,false);                                                                    // head
            if(i%3==1)round(-.01f,.16f,1.47f+lean,.104f,0,jacket,true);                                                            // a knitted cap
            else round(-.045f,.13f,1.455f+lean,.099f,.02f,hair,true);
            structures.box(at(0,-.445f,2.18f),{width*.5f-.12f,0,0},{0,.02f,0},{0,0,.20f},{.22f,.20f,.17f,1,.6f});            // desk
            structures.box(at(-.05f,-.42f,2.16f),{.10f,0,0},{0,.004f,0},{0,0,.075f},{.85f,.86f,.84f,1,.8f});                // sheet of marks
            structures.box(at(.27f,-.41f,2.14f),{.07f,0,0},{0,.012f,0},{0,0,.05f},{.04f,.045f,.05f,1,.3f});                  // the box for the marks
        }
    }
    structures.quad({x-5.5f,floor-2.6f,front-1.86f},{x+5.0f,floor-2.6f,front-1.86f},{x+5.0f,floor-1.29f,front-1.86f},{x-5.5f,floor-1.29f,front-1.86f},textured(.5f,.10f),{0,0},{.75f,.125f});
    // Stairs behind.
    for(int i=0;i<22;++i){const float f=i/21.f;structures.box({x-5+10*f,base+(floor-base)*f,front-5.9f},{.22f,0,0},{0,.03f,0},{0,0,.6f},steel);}
    structures.beam({x-5,base,front-6.5f},{x+5,floor,front-6.5f},.06f,.20f,steel);structures.beam({x-5,base+1,front-6.5f},{x+5,floor+1,front-6.5f},.04f,.04f,steel);
}

void HillScene::buildMasts()
{
    const auto &c=hill.certificate();
    const float length=float(hill.xU());
    const auto mast=[&](float x,float z,float tall,const V &target,float power,float inner,float outer,float range) {
        const float ground=height(x,z);const V top(x,ground+tall,z);
        const int first=structures.indices.size();
        structures.tube({x,ground-1,z},top,.26f,.13f,10,steel);
        const V aim=(target-top).normalized(),side=V::crossProduct(aim,{0,1,0}).normalized(),up=V::crossProduct(side,aim);
        structures.box(top-aim*.22f,side*1.75f,up*.95f,aim*.10f,darkSteel);
        for(int i=0;i<4;++i)for(int j=0;j<2;++j) {
            const V centre=top+side*((i-1.5f)*.82f)+up*((j-.5f)*.84f);
            structures.tube(centre-aim*.12f,centre+aim*.02f,.30f,.36f,14,darkSteel);
            const quint32 k=structures.add(centre+aim*.01f,aim,{},lamp);
            for(int n=0;n<=14;++n){const float a=n*6.2831853f/14;structures.add(centre+aim*.01f+side*(.32f*std::cos(a))+up*(.32f*std::sin(a)),aim,{},lamp);}
            for(quint32 n=0;n<14;++n)structures.triangle(k,k+2+n,k+1+n);
        }
        masts.append({top,ground,first,int(structures.indices.size())});
        lights.append({top+aim*.6f,aim,QVector3D(1.f,.965f,.90f)*power,range,inner,outer});
    };
    // Pairs of masts along the landing hill, aimed across and slightly down the slope.
    const float positions[]{.07f,.31f,.56f,.83f};
    // The same number on a longer hill: taller and stronger.
    const float longer=std::max(1.f,length/178.f),tall=21*longer,power=500*std::pow(longer,2.1f);
    for(float f:positions)for(float side:{-1.f,1.f}) {
        float x=f*length;
        if(side<0 && std::abs(x-float(c.d))<11)x=float(c.d)+(x<c.d?-13.f:13.f); // not in front of the judges
        const float z=side*(halfWidth(x)+11.5f),ahead=x+13;
        mast(x,z,tall,{ahead,float(hill.landingY(std::max(0.f,ahead))),side*-2.f},power,.84f,.50f,95*longer);
    }
    // Outrun.
    for(float part:{.40f,.92f})for(float side:{-1.f,1.f}){const float x=float(hill.xU())+c.a*part;mast(x,side*(halfWidth(x)+9),19,{x-13,float(hill.yU()),side*-2.f},430,.80f,.40f,85);}
    // Inrun.
    for(int i=0;i<4;++i) {
        const float left=14+i*(float(c.e1)-12)/3.2f,side=i%2?1.f:-1.f;const auto p=hill.inrun(left);const float x=float(p.x());
        mast(x,side*8.5f,15.f+float(p.y())-height(x,side*8.5f)-6,{x+4,float(p.y()),0},150,.78f,.40f,48);
    }
}

void HillScene::buildBoards()
{
    const auto &c=hill.certificate();
    // Board fence along both sides from the knoll to the end of the outrun.
    const float from=float(hill.xAt(.30*c.k)),to=float(hill.xEnd())-6;
    for(int side=-1;side<=1;side+=2) {
        int n=0;
        for(float x=from;x<to;++n) {
            const float slope=float(hill.landingAngle(x)),next=x+4.f*std::cos(slope);
            const auto foot=[&](float at){return V(at,float(hill.landingY(at))-.12f,side*(halfWidth(at)+1.0f));};
            const V a=foot(x),b=foot(next),up(0,1.02f,0);
            const int kind=n%6==2?1:n%6==5?2:0;
            const float v=.25f+kind*.0625f;
            // Readable from the hill; the outside stays dark.
            if(side<0)structures.quad(a,b,b+up,a+up,textured(.45f,.03f),{0,v},{.25f,v+.0625f});
            else structures.quad(b,a,a+up,b+up,textured(.45f,.03f),{0,v},{.25f,v+.0625f});
            const V out(0,0,side*.05f);
            if(side<0)structures.quad(b+out,a+out,a+up+out,b+up+out,darkSteel);else structures.quad(a+out,b+out,b+up+out,a+up+out,darkSteel);
            structures.beam(a+up,b+up,.09f,.05f,snow);
            x=next;
        }
    }
    // Distance boards every ten metres.
    for(int distance=int(std::ceil(c.k*.4/10))*10;distance<=int(c.hs)+12;distance+=10) {
        const float x=float(hill.xAt(distance)),y=float(hill.landingY(x));
        for(int side=-1;side<=1;side+=2) {
            const float z=side*(halfWidth(x)+1.35f);
            structures.tube({x,y-.3f,z},{x,y+1.35f,z},.03f,.03f,6,steel);
            const QRectF uv=signArea(distance);const QVector2D u0(float(uv.left()),float(uv.top())),u1(float(uv.right()),float(uv.bottom()));
            // Turned towards the inrun and the judges.
            const V centre(x,y+1.72f,z),across=side<0?V(-.35f,0,-.62f):V(.35f,0,-.62f),up(0,.36f,0);
            const V off=V::crossProduct(across,V(0,1,0)).normalized()*-.025f; // towards the inrun
            structures.quad(centre+across-up+off,centre-across-up+off,centre-across+up+off,centre+across+up+off,textured(.5f,.07f),u0,u1);
            structures.quad(centre-across-up-off,centre+across-up-off,centre+across+up-off,centre-across+up-off,textured(.5f,.07f),u0,u1);
        }
    }
    for(int distance:{0,20,40,60,80,100,120,140,160})for(int side=-1;side<=1;side+=2) {
        const double at=distance*c.k/125;if(at>c.hs*1.2)continue;
        const float x=distance?float(hill.xAt(at)):-.5f,z=side*(distance?halfWidth(x)+1.0f:std::max(halfWidth(x),4.6f)+.7f),y=distance?float(hill.landingY(x)):-.1f;
        const float tall=distance?3.1f:2.6f;
        structures.tube({x,y-.4f,z},{x,y+tall,z},.028f,.020f,8,{.88f,.91f,.95f,1,.35f,.3f});
        flags.append({x,y+tall-.06f,z,distance?1.05f:.85f,distance%40==0?0.f:1.f,float(distance)*.37f+side,float(at),0});
    }
}

// Rows of the stands beside the outrun.
constexpr float standDepth=.92f;
int HillScene::standRows() const
{
    const float size=float(std::clamp((hill.certificate().hs-30.)/110,0.,1.));const int usual=3+int(std::lround(4*size));
    if(stands<2)return usual+(stands?int(std::lround(2+5*size)):0);
    const int big=usual+int(std::lround(4+13*size));if(stands==2)return big;
    // As many rows as the most people need on this hill; small hills stay a little smaller.
    const float end=float(hill.xEnd()),start=float(hill.xU())-12,landing=.70f*float(hill.xU())-12;const int highest=big+int(std::lround(6+40*size));
    for(int rows=big+2;rows<highest;++rows) {
        const float beside=2*(end-5-start)*rows,behind=2*(halfWidth(end)+3.5f+rows*standDepth)*std::min(rows*3/4,24);
        if((beside+behind)/.50f*.87f+landing/.72f*1.55f*slopeRows()>most*1.12f)return rows;
    }
    return highest;
}
int HillScene::slopeRows() const
{
    const float size=float(std::clamp((hill.certificate().hs-30.)/110,0.,1.));
    return stands==3?5+int(std::lround(9*size)):stands==2?3+int(std::lround(7*size)):stands==1?2+int(std::lround(3*size)):2;
}
float HillScene::standsDepth() const {return 3.5f+m_rows*standDepth;}

void HillScene::paintTracks()
{
    // Nobody jumps first on a hill: about thirty athletes have landed, and before them people
    // pressed the snow with their skis, step by step across the slope.
    constexpr int across=1024,along=2048;const auto &c=hill.certificate();
    tracksLength=float(hill.distanceAt(hill.xEnd()))+4;const float dz=tracksWidth/across,dd=tracksLength/along;
    QVector<float> height(across*along,0.f),pressed(across*along,0.f);std::mt19937 random(quint32(c.hs*97+c.k));std::uniform_real_distribution<float> r(0,1);std::normal_distribution<float> bell(0,1);
    const auto hump=[](float v){v=std::abs(v);return v>=1?0.f:1-v*v*(3-2*v);};
    const float half=tracksWidth*.5f;
    for(int step=0;step<int(tracksLength*13);++step) { // prints of skis laid across the hill
        const float d=r(random)*tracksLength,z=(r(random)-.5f)*tracksWidth,length=.7f+.5f*r(random),turn=(r(random)-.5f)*.24f,deep=.006f+.010f*r(random);
        for(int i=std::max(0,int((z-length+half)/dz));i<=std::min(across-1,int((z+length+half)/dz));++i) {
            const float s=(i+.5f)*dz-half-z,at=d+turn*s,end=hump(std::max(0.f,std::abs(s)/length-.8f)*5);
            for(int j=std::max(0,int((at-.24f)/dd));j<=std::min(along-1,int((at+.24f)/dd));++j) {
                const float e=(j+.5f)*dd-at;height[j*across+i]+=deep*end*(hump((e-.15f)/.12f)*.6f-hump(e/.13f));
            }
        }
    }
    const float k=float(c.k),bend=float(hill.distanceAt(hill.xU()));
    for(int jumper=0;jumper<34;++jumper) {
        const float land=std::clamp(k*.93f+bell(random)*k*.085f,k*.55f,float(c.hs)),z0=bell(random)*.55f,drift=bell(random)*.010f,swing=.10f+.25f*r(random),phase=r(random)*6.28f,spacing=.10f+.09f*r(random),fresh=.30f+.70f*r(random)*r(random);
        const float brake=r(random)<.6f?bell(random)*.0011f:0,lead=(r(random)<.5f?-1:1)*.45f;
        for(int j=std::max(0,int(land/dd)-6);j<along;++j) {
            const float d=(j+.5f)*dd,since=d-land;const float over=std::max(0.f,d-bend);
            const float middle=z0+drift*since+swing*std::sin(since*.035f+phase)*std::min(1.f,std::max(0.f,since)/45)+brake*over*over;
            for(int ski=-1;ski<=1;ski+=2) {
                const float own=since-ski*lead;if(own<0)continue; // telemark: one foot touches the snow first
                const float dent=std::exp(-own*own*.9f),deep=fresh*(.020f+.034f*dent)*std::min(1.f,own*2.5f),wide=.050f+.020f*dent,centre=middle+ski*spacing;
                for(int i=std::max(0,int((centre-.24f+half)/dz));i<=std::min(across-1,int((centre+.24f+half)/dz));++i) {
                    const float e=(i+.5f)*dz-half-centre,trough=hump(std::max(0.f,std::abs(e)-wide*.5f)/(wide*.8f)),rim=hump((std::abs(e)-wide*1.9f)/.055f);
                    float &h=height[j*across+i],&p=pressed[j*across+i];h=std::min(h*(1-trough),h)-deep*trough+deep*.42f*rim;p=std::max(p,trough*fresh);
                }
            }
        }
    }
    tracks=QImage(across,along,QImage::Format_RGBA8888);
    for(int j=0;j<along;++j) {
        auto *row=tracks.scanLine(j);
        for(int i=0;i<across;++i) {
            const auto h=[&](int x,int y){return height[std::clamp(y,0,along-1)*across+std::clamp(x,0,across-1)];};
            const float sz=(h(i-1,j)-h(i+1,j))/(2*dz),sd=(h(i,j-1)-h(i,j+1))/(2*dd);
            const auto pack=[](float v){return quint8(std::clamp(v*.5f+.5f,0.f,1.f)*255+.5f);};
            row[i*4]=pack(sz*1.1f);row[i*4+1]=pack(sd*2.2f);row[i*4+2]=quint8(std::clamp(pressed[j*across+i],0.f,1.f)*255);row[i*4+3]=quint8(std::clamp(-h(i,j)*16,0.f,1.f)*255);
        }
    }
}

void HillScene::buildStands()
{
    const auto vertices=structures.vertices.size(),indices=structures.indices.size();
    for(int attempt=0;;++attempt) {
        raiseStands();const int missing=most-int(seats.size());
        if(stands<3 || hill.certificate().hs<120 || missing<=0 || attempt==4)break;
        // Steep slopes take the ends of the rows away: build the stands again with more of them.
        m_rows+=1+missing*m_rows/int(seats.size());structures.vertices.resize(vertices);structures.indices.resize(indices);seats.clear();
    }
    if(seats.size()>most)seats.resize(most);
}

void HillScene::raiseStands()
{
    // Terraces on both sides of the outrun and behind its end, then rows along the fence of
    // the landing hill. Small hills have small stands with room on them. For great crowds the
    // terraces grow and people also stand on the slopes beside the landing hill.
    const auto &c=hill.certificate();const float end=float(hill.xEnd()),start=float(hill.xU())-12,size=float(std::clamp((c.hs-30.)/110,0.,1.));
    const int rows=m_rows;constexpr float depth=standDepth,rise=.37f;const float apart=stands==3?.50f:stands?.54f:.60f;
    std::mt19937 random(4242);std::uniform_real_distribution<float> r(0,1);
    const Surface deck{.13f,.16f,.21f,1,.8f,.1f},front{.055f,.085f,.14f,1,.6f,.2f};
    const auto seat=[&](const V &p,float turn,float along,float full,float back) {
        if(std::fmod(std::abs(along),15.f)<1.25f || r(random)>full)return; // stairs and free places
        if(p.y()<height(p.x(),p.z())-.10f)return; // the slope reaches over the end of this row
        for(const auto &l:lights)if(std::hypot(l.position.x()-p.x(),l.position.z()-p.z())<1.1f)return;
        const float x=p.x()+(r(random)-.5f)*.16f,z=p.z()+(r(random)-.5f)*.16f;seats.append({x,p.y(),z,turn,.45f*back+.55f*r(random)});
    };
    const float full=stands?.97f:.52f+.40f*size;
    // Stands drawn on the map of a real hill: their rows run along the outrun and around its end, row behind
    // row, only within their outlines on the map. The outrun on the map may end earlier or be narrower than
    // in the certificate: the stands keep their shape and order and move back until they clear it. The
    // stands of the game stay only where the map has none.
    QVector<Surroundings::Stand> drawn=real?real->stands(start-20,end+90,halfWidth(end)+90):QVector<Surroundings::Stand>();
    QVector<QPointF> placed; // where the rows of the stands of the map stand
    {
        const float outrun=halfWidth(end),length=end-start,pi=3.14159265f;
        float back=0;
        for(const auto &stand:drawn)for(const auto &p:stand.ring)if(std::abs(p.y())<outrun*.5 && p.x()>end-40)back=std::max(back,end+1.5f-float(p.x()));
        for(auto &stand:drawn)stand.ring.translate(back,0);
        // The outrun seen as a line from start to end, as wide as at its end: how far a point lies from it.
        const auto away=[&](const QPointF &p){const double x=std::clamp(p.x(),double(start),double(end));return float(std::hypot(p.x()-x,p.y()))-outrun;};
        // A point at distance r from that line: u metres up its right side, then u-length radians around the
        // end, then down the left side.
        const auto contour=[&](float u,float r,QPointF &normal)->QPointF {
            if(u<length){normal={0,1};return {start+u,r};}
            u-=length;if(u<pi){normal={std::sin(u),std::cos(u)};return {end+r*std::sin(u),r*std::cos(u)};}
            u-=pi;normal={0,-1};return {end-u,-r};
        };
        const auto next=[&](float u,float r){return u+(u>=length && u<length+pi?apart/r:apart);};
        for(const auto &stand:drawn) {
            float nearest=1e9f,farthest=0;
            for(int k=0;k<stand.ring.size();++k){const QPointF a=stand.ring[k],b=stand.ring[(k+1)%stand.ring.size()];for(float t=0;t<1;t+=.1f){const float d=away(a+(b-a)*t);nearest=std::min(nearest,d);farthest=std::max(farthest,d);}}
            const float out=std::max(0.f,1.5f-nearest);nearest+=out;farthest+=out; // moved out of the outrun
            const int count=std::clamp(int((farthest-nearest)/depth),1,std::clamp(int((stand.height>3?stand.height:9.f)/rise),1,40));
            const auto inside=[&](float u,float r){QPointF n;return stand.ring.containsPoint(contour(u,r-out,n),Qt::OddEvenFill);};
            // Along the outrun and around its end, the height on which the first row stands: it follows the ground,
            // smoothed over a few metres, so that a stand on a slope goes down with it instead of growing into a wall.
            constexpr float part=.1f;const int parts=int((2*length+pi)/part)+1;QVector<float> foot(parts,-1e9f),base(parts,-1e9f);
            for(int k=0;k<parts;++k)for(int i=0;i<count;++i) {
                const float u=k*part,r=outrun+nearest+(i+.5f)*depth;if(!inside(u,r))continue;
                QPointF n;const QPointF p=contour(u,r,n);foot[k]=height(float(p.x()),float(p.y()))-i*rise;
                // Where the outrun stands on a bank, the first row is built up a little.
                if(p.x()>hill.xU()-25)foot[k]=std::max(foot[k],std::min(foot[k]+3,centreHeight(std::min(float(p.x()),end))-1.6f));
                break;
            }
            // Around the end a metre of u is as long as the distance from the middle: there only the neighbours count.
            for(int k=0;k<parts;++k) {
                const bool round=k*part>=length-2 && k*part<=length+pi+2;const int window=round?2:40;float sum=0;int known=0;
                for(int j=std::max(0,k-window);j<=std::min(parts-1,k+window);++j)if(foot[j]>-1e8f){sum+=foot[j];++known;}
                if(known)base[k]=sum/known;
            }
            // Each row as high as its place in the stand, or above the ground where it rises faster.
            const auto level=[&](int i,const QPointF &p,float u){
                const float at=std::clamp(u/part,0.f,float(parts-1));const int k=std::min(int(at),parts-2);const float a=base[k],b=base[k+1],low=a<-1e8f?b:b<-1e8f?a:a+(b-a)*(at-k);
                return std::max(low+.35f+i*rise,height(float(p.x()),float(p.y()))+.06f);
            };
            // Below the bank of an outrun there are no rows from which only the bank would be seen,
            // and where that is most of a stand, none at all.
            const auto low=[&](int i,const QPointF &p,float u){return p.x()>hill.xU()-25 && level(i,p,u)+1.7f<centreHeight(std::min(float(p.x()),end));};
            const auto blind=[&](int i,const QPointF &p,float u){QPointF n;return low(i,p,u) || low(count/2,contour(u,outrun+nearest+(count/2+.5f)*depth,n),u);};
            const auto at=[](const QPointF &p,float y){return V(float(p.x()),y,float(p.y()));};
            const Surface concrete{.46f,.46f,.44f,1,.85f},wall{.36f,.36f,.35f,1,.9f}; // bare concrete, as such stands are
            for(int i=0;i<count;++i) {
                const float r=outrun+nearest+(i+.5f)*depth;float along=0;
                for(float u=0;u<2*length+pi;u=next(u,r)) {
                    const float v=next(u,r);
                    if(v>=2*length+pi || !inside(u,r) || !inside(v,r))continue;
                    QPointF n0,n1;const QPointF p0=contour(u,r,n0),p1=contour(v,r,n1);
                    if(blind(i,p0,u) || blind(i,p1,v))continue;
                    const bool lowest=!i || blind(i-1,p0-n0*double(depth),u) || blind(i-1,p1-n1*double(depth),v);
                    const QPointF o0=p0+n0*double(depth*.5f),o1=p1+n1*double(depth*.5f),i0=p0-n0*double(depth*.5f),i1=p1-n1*double(depth*.5f);
                    const float y0=level(i,p0,u),y1=level(i,p1,v);
                    structures.quad(at(o0,y0),at(o1,y1),at(i1,y1),at(i0,y0),concrete);
                    const float d0=!lowest?level(i-1,i0,u):height(float(i0.x()),float(i0.y()))-.3f,d1=!lowest?level(i-1,i1,v):height(float(i1.x()),float(i1.y()))-.3f;
                    structures.quad(at(i0,y0),at(i1,y1),at(i1,d1),at(i0,d0),wall);
                    if(i==count-1 || !inside(u,r+depth) || !inside(v,r+depth) || y0-height(float(o0.x()),float(o0.y()))>1.2f)structures.quad(at(o1,y1),at(o0,y0),at(o0,height(float(o0.x()),float(o0.y()))-.3f),at(o1,height(float(o1.x()),float(o1.y()))-.3f),wall);
                    // The ends of the rows are closed down to the ground.
                    const auto side=[&](float beyond,const QPointF &o,const QPointF &in,float y) {
                        QPointF n;const QPointF p=contour(std::clamp(beyond,0.f,2*length+pi),r,n);
                        if(beyond>0 && beyond<2*length+pi && inside(beyond,r) && !blind(i,p,beyond))return;
                        const float go=std::min(y,height(float(o.x()),float(o.y()))-.3f),gi=std::min(y,height(float(in.x()),float(in.y()))-.3f);
                        structures.quad(at(o,y),at(in,y),at(in,gi),at(o,go),wall);structures.quad(at(in,y),at(o,y),at(o,go),at(in,gi),wall);
                    };
                    side(u-(v-u),o0,i0,y0);side(next(v,r),o1,i1,y1);
                    const QPointF m=(p0+p1)*.5;placed.append(m);along+=apart;
                    seat(V(float(m.x()),(y0+y1)*.5f,float(m.y())),std::atan2(-float(m.y()),float(hill.xU())*.86f-float(m.x())-12),along,full,float(i)/count);
                }
            }
        }
    }
    const auto taken=[&](float x0,float x1,float z0,float z1){for(const auto &p:placed)if(p.x()>=x0 && p.x()<=x1 && p.y()>=z0 && p.y()<=z1)return true;return false;};
    for(int side=-1;side<=1;side+=2) {
        constexpr float piece=4;
        for(float x=start;x+piece<=end-5;x+=piece) {
            const auto row=[&](float at,int i){return side*(halfWidth(at)+3.5f+i*depth);};
            const float near_=row(x,0),far_=row(x,rows);
            if(taken(x-2,x+piece+2,std::min(near_,far_)-2,std::max(near_,far_)+2))continue; // a stand of the map stands here
            // Every section stands as high as the ground below it needs; on a steep slope the rows follow it.
            QVector<float> lift(rows,0);
            for(int i=0;i<rows;++i){for(float at:{x,x+piece*.5f,x+piece})lift[i]=std::max(lift[i],height(at,row(at,i))+.06f-(centreHeight(at)+.25f+i*rise));}
            if(stands==0)lift.fill(*std::max_element(lift.begin(),lift.end()));
            else for(int i=1;i<rows;++i)lift[i]=std::max(lift[i],lift[i-1]);
            // Walls behind the last row and at the ends of the terraces, down to the ground.
            const bool first=x==start || taken(x-piece-2,x+2,std::min(near_,far_)-2,std::max(near_,far_)+2),last=x+2*piece>end-5 || taken(x+piece-2,x+2*piece+2,std::min(near_,far_)-2,std::max(near_,far_)+2);
            const auto wall=[&](float px,float pz,float qx,float qz,float py,float qy) {
                const float g0=height(px,pz)-.3f,g1=height(qx,qz)-.3f;if(py<=g0+.35f && qy<=g1+.35f)return;
                const V p(px,py,pz),q(qx,qy,qz),r0(qx,std::min(qy,g1),qz),s0(px,std::min(py,g0),pz);structures.quad(p,q,r0,s0,front);structures.quad(q,p,s0,r0,front);
            };
            {
                const int i=rows-1;const float up=.25f+lift[i]+i*rise;
                wall(x,row(x,i)+side*depth*.5f,x+piece,row(x+piece,i)+side*depth*.5f,centreHeight(x)+up,centreHeight(x+piece)+up);
            }
            for(int i=0;i<rows;++i)for(int k=0;k<2;++k)if(k?last:first) {
                const float ex=x+k*piece,y=centreHeight(ex)+.25f+lift[i]+i*rise;wall(ex,row(ex,i)-side*depth*.5f,ex,row(ex,i)+side*depth*.5f,y,y);
            }
            for(int i=0;i<rows;++i) {
                const V a(x,centreHeight(x)+.25f+lift[i]+i*rise,row(x,i)),b(x+piece,centreHeight(x+piece)+.25f+lift[i]+i*rise,row(x+piece,i)),half(0,0,side*depth*.5f),down(0,-rise-(i?lift[i]-lift[i-1]:1.f),0);
                const auto face=[&](const V &p,const V &q,const V &s,const V &t,const Surface &surface){if(side>0)structures.quad(p,q,s,t,surface);else structures.quad(q,p,t,s,surface);};
                face(a+half,b+half,b-half,a-half,deck);face(a-half,b-half,b-half+down,a-half+down,front);
                for(float at=x+apart*.5f;at<x+piece;at+=apart) {
                    const float f=(at-x)/piece;const V p=a+(b-a)*f;
                    // They look up the hill, towards the place where the jumpers land.
                    const float turn=std::atan2(-p.z(),float(hill.xU())*.86f-p.x()-12);seat(p,turn,at-start,full,float(i)/rows);
                }
            }
        }
    }
    const float wide=halfWidth(end)+(stands?standsDepth():7);int behind=stands?std::min(rows*3/4,24):rows+1;
    if(taken(end+1,end+4.5f+behind*depth+2,-wide,wide))behind=0; // stands of the map behind the end
    for(int i=0;i<behind;++i) {
        const float x=end+4.5f+i*depth,y=centreHeight(end)+.35f+i*rise;
        float ground=y;for(float z=-wide;z<=wide;z+=wide*.25f)ground=std::min(ground,height(x,z));
        const float deep=std::max(.6f,(y-ground+.4f)*.5f); // it stands on the ground also where that falls away
        structures.box({x,y-deep,0},{depth*.5f,0,0},{0,deep,0},{0,0,wide},i?deck:front);
        for(float z=-wide+.4f;z<wide;z+=apart)seat({x,y,z},std::atan2(-z*.7f,-40.f),z+wide,full,float(i)/behind);
    }
    // Behind the fence of the landing hill, opposite the judges and more sparsely below them.
    const int slope=slopeRows();
    for(int side=-1;side<=1;side+=2)for(int i=0;i<slope;++i)for(float x=(stands==3?.30f:stands==2?.34f:stands==1?.48f:.62f)*float(hill.xU());x<start-1;x+=.72f) {
        if(side<0 && std::abs(x-float(c.d))<(stands?14:12))continue;
        const float z=side*(halfWidth(x)+2.9f+i*.95f+.3f*r(random));
        if(r(random)<(stands?side>0?.94f:.80f:(side>0?.62f:.34f)*(.4f+.6f*size)))seat({x,height(x,z)-.04f,z},std::atan2(-float(side),.35f-.5f*r(random)),7,1,.25f+.75f*i/slope);
    }
    std::stable_sort(seats.begin(),seats.end(),[](const Seat &a,const Seat &b){return a.wish<b.wish;});
}

float HillScene::leafyAt(float y) const {return leafShare*(1-ease(leafTop-600,leafTop,y));}

void HillScene::buildTrees()
{
    // Two versions of the same spruce: whorls of drooping branch cards around a dark core.
    for(int detail=0;detail<2;++detail) {
        Mesh &m=trees[detail];std::mt19937 random(11);std::uniform_real_distribution<float> r(0,1);
        const Surface bark{.16f,.11f,.08f,1,.9f},core{.030f,.050f,.042f,1,.95f};
        m.tube({0,-.06f,0},{0,.9f,0},.0125f,.003f,detail?4:7,bark);
        m.tube({0,.10f,0},{0,.90f,0},detail?.044f:.034f,.002f,detail?5:7,core); // the dark inside of the crown
        const int whorls=detail?10:17;
        for(int i=0;i<whorls;++i) {
            const float f=float(i)/(whorls-1),y=.085f+.86f*std::pow(f,.92f),reach=(.205f*std::pow(1-f,.85f)+.022f)*(detail?1.12f:1);
            const int count=detail?(f<.5f?5:4):std::max(5,int(9-4*f));
            for(int b=0;b<count;++b) {
                const float a=6.2831853f*(b+.5f*(i%2)+.35f*r(random))/count,l=reach*(.82f+.36f*r(random)),droop=.34f+.30f*(1-f)+.12f*r(random);
                const V out(std::cos(a),0,std::sin(a)),side(-std::sin(a),0,std::cos(a));
                const V root(0,y+.012f,0),middle=root+out*l*.55f-V(0,l*droop*.42f,0),tip=root+out*l-V(0,l*droop*(1.02f),0);
                const float w=l*.50f;
                const V normal=(V(0,1,0)+out*.55f).normalized();
                Surface s{1,1,1,1,.9f,0,0,1};s.occlusion=.55f+.45f*f;
                const auto row=[&](const V &p,float u,float bend,float light){Surface at=s;at.occlusion*=light;const quint32 k=m.add(p-side*w-V(0,bend,0),(normal-side*.5f).normalized(),{u,0},at);m.add(p+side*w-V(0,bend,0),(normal+side*.5f).normalized(),{u,1},at);return k;};
                const quint32 k0=row(root,0,l*.04f,.45f),k1=row(middle,.55f,l*.10f,.85f),k2=row(tip,1,l*.06f,1.f);
                m.triangle(k0,k1,k1+1);m.triangle(k0,k1+1,k0+1);m.triangle(k1,k2,k2+1);m.triangle(k1,k2+1,k1+1);
            }
        }
        const quint32 k=m.add({-.018f,.90f,0},{0,1,0},{.62f,.36f},{1,1,1,1,.9f,0,0,1});m.add({.018f,.90f,0},{0,1,0},{.62f,.64f},{1,1,1,1,.9f,0,0,1});m.add({0,1.f,0},{0,1,0},{1,.5f},{1,1,1,1,.9f,0,0,1});m.triangle(k,k+1,k+2);
    }
    // A broadleaved tree: a trunk that divides and a round crown of leafy twigs, denser on the outside.
    for(int detail=0;detail<2;++detail) {
        Mesh &m=trees[2+detail];std::mt19937 random(23);std::uniform_real_distribution<float> r(0,1);
        const Surface bark{.17f,.14f,.11f,1,.9f};const V middle(0,.62f,0);
        m.tube({0,-.05f,0},{.01f,.46f,0},.020f,.012f,detail?4:7,bark);
        const int boughs=detail?3:7;
        for(int i=0;i<boughs;++i){const float a=6.2831853f*(i+.5f*r(random))/boughs,from=.26f+.20f*r(random);m.tube({0,from,0},V(std::cos(a)*.17f,from+.20f+.16f*r(random),std::sin(a)*.17f),.009f,.003f,detail?3:5,bark);}
        const int clumps=detail?26:74;
        for(int i=0;i<clumps;++i) {
            // Spread evenly over a sphere and then pressed into the shape of a crown.
            const float up=1-2*(i+.5f)/clumps,a=i*2.39996f+.5f*r(random),flat=std::sqrt(std::max(0.f,1-up*up)),deep=i%4==3?.55f:.80f+.20f*r(random);
            const V out(flat*std::cos(a),up,flat*std::sin(a)),at=middle+V(out.x()*.235f,out.y()*(out.y()>0?.335f:.265f),out.z()*.235f)*deep;
            const V normal=(out+V(0,.45f,0)).normalized();
            V side=V::crossProduct(out+V((r(random)-.5f)*.9f,(r(random)-.5f)*.9f,(r(random)-.5f)*.9f),V(r(random)-.5f,1,r(random)-.5f)).normalized(),along=V::crossProduct(side,(out+V(0,(r(random)-.5f)*.8f,0)).normalized()).normalized();
            const float size=(detail?.135f:.088f)*(.85f+.4f*r(random));side*=size;along*=size;
            Surface s{1,1,1,1,.9f,0,0,1};s.occlusion=(.42f+.58f*std::clamp((at.y()-.36f)/.5f,0.f,1.f))*(deep<.7f?.62f:1.f);
            const quint32 k=m.add(at-side-along,(normal-side*3).normalized(),{0,0},s);m.add(at+side-along,(normal+side*3).normalized(),{1,0},s);m.add(at+side+along,(normal+side*3).normalized(),{1,1},s);m.add(at-side+along,(normal-side*3).normalized(),{0,1},s);
            m.triangle(k,k+1,k+2);m.triangle(k,k+2,k+3);
        }
    }
    { // From far away: three cones on each other, and a lumpy ball on a trunk.
        Mesh &m=trees[4];const Surface body{.030f,.050f,.042f,1,.95f,1};constexpr int sides=5;
        const float foot[]{.05f,.30f,.58f},top[]{.52f,.78f,1.f},wide[]{.185f,.135f,.080f};
        for(int k=0;k<3;++k) {
            Surface low=body,high=body;low.occlusion=.42f+.16f*k;high.occlusion=.80f+.10f*k;
            const quint32 tip=m.add({0,top[k],0},{0,1,0},{0,0},high),first=tip+1;
            for(int i=0;i<sides;++i){const float a=6.2831853f*(i+.5f*(k%2))/sides,r=wide[k]*(i%2?1.f:.80f);m.add({std::cos(a)*r,foot[k]+(i%2?0.f:.05f),std::sin(a)*r},V(std::cos(a),.55f,std::sin(a)).normalized(),{0,0},low);}
            for(int i=0;i<sides;++i)m.triangle(tip,first+quint32(i),first+quint32((i+1)%sides));
        }
        Mesh &l=trees[5];std::mt19937 random(31);std::uniform_real_distribution<float> r(0,1);constexpr int rings=3,round=6;
        l.tube({0,-.05f,0},{0,.4f,0},.018f,.014f,3,{.17f,.14f,.11f,1,.9f});
        const quint32 first=quint32(l.vertices.size());
        for(int j=0;j<=rings;++j)for(int i=0;i<round;++i) {
            const float b=3.1415927f*j/rings,a=6.2831853f*(i+.5f*(j%2))/round,lump=j==0 || j==rings?1.f:.82f+.36f*r(random);const V out(std::sin(b)*std::cos(a),-std::cos(b),std::sin(b)*std::sin(a));
            Surface at{.034f,.060f,.030f,1,.95f,1};at.occlusion=.42f+.58f*float(j)/rings;
            l.add(V(0,.60f,0)+V(out.x()*.27f,out.y()*(out.y()>0?.38f:.30f),out.z()*.27f)*lump,(out+V(0,.3f,0)).normalized(),{0,0},at);
        }
        for(int j=0;j<rings;++j)for(int i=0;i<round;++i){const quint32 a=first+quint32(j*round+i),b=first+quint32(j*round+(i+1)%round),c=a+quint32(round),d=b+quint32(round);l.triangle(a,c,d);l.triangle(a,d,b);}
    }
    {
        const float latitude=real?std::abs(real->latitude()):hill.certificate().latitude?std::abs(float(*hill.certificate().latitude)):-1.f;
        if(latitude>=0) {
            const float top=latitude<46?1350.f:latitude<50?1250.f:latitude<56?850.f:latitude<62?750.f:450.f;
            leafShare=latitude<46?.50f:latitude<48?.42f:latitude<50?.27f:latitude<56?.52f:latitude<62?.26f:.32f;
            leafTop=real?top-real->elevation(0):400;
        }
    }
    const auto grown=[&](TreeInstance tree,float chance,float patch) { // leaves or needles: both stand in groups
        if(chance<std::clamp(leafyAt(tree.y)+patch,0.f,.95f)){tree.kind=1+tree.kind*.98f;tree.scale*=.84f;tree.lean*=1.4f;}
        return tree;
    };
    std::mt19937 random(20261213);std::mt19937 other(771);std::uniform_real_distribution<float> r(0,1);
    const auto &c=hill.certificate();const float end=float(hill.xEnd());
    if(real) {
        // Trees where the map has forest, none on roads, in water or in gardens.
        for(float x=treesFrom;x<end+treesBehind;x+=5.2f)for(float z=-treesBeside;z<treesBeside;z+=5.2f) {
            const float px=x+r(random)*5.2f,pz=z+r(random)*5.2f,away=std::abs(pz)-halfWidth(std::max(px,float(hill.start().x()))),chance=r(random);
            float clear=px<0?8.5f:(pz<0 && px>c.d-26 && px<c.d+24?24.f:14.5f);
            if(stands && px>.30f*float(hill.xU()))clear=std::max(clear,(px>float(hill.xU())-16?standsDepth():std::max(14.f,3.2f+slopeRows()*.95f))+4.5f);
            if(away<clear && !(px>end+(stands?standsDepth()+8:26)))continue;
            if(real->paved(px,pz)>.15f || real->wet(px,pz)>.15f || real->built(px,pz))continue;
            const float forest=real->forest(px,pz),edge=std::max(ease(clear,clear+10,away),ease(end+26,end+60,px));
            if(chance>(forest*1.08f+.10f*fractal(px*.018f+40,pz*.018f)-.06f)*(.35f+.65f*edge))continue;
            bool blocked=false;for(const auto &light:lights)blocked=blocked || std::hypot(light.position.x()-px,light.position.z()-pz)<4.5f;
            if(blocked)continue;
            // As tall as the laser scan measured the trees here, where it reaches.
            const float measured=real->treeHeight(px,pz),guess=(8+11*r(random)*r(random)+6*edge*r(random))*(.75f+.3f*forest);
            const float tall=measured>4?std::min(measured,42.f)*(.82f+.22f*r(random)):guess;
            const TreeInstance tree{px,height(px,pz)-.25f,pz,tall,r(random)*6.283f,(r(random)-.5f)*.06f,.75f+.5f*r(random),r(random)};
            (away<46 && px>-120 && px<end+30?nearTrees:farTrees).append(grown(tree,r(other),leafyAt(tree.y)*.9f*fractal(px*.013f+9,pz*.013f+71)));
        }
    }
    else for(float x=-200;x<end+170;x+=5.2f)for(float z=-210;z<210;z+=5.2f) {
        const float px=x+r(random)*5.2f,pz=z+r(random)*5.2f,away=std::abs(pz)-halfWidth(px);
        float clear=px<0?8.5f:(pz<0 && px>c.d-26 && px<c.d+24?24.f:14.5f);
        if(stands && px>.30f*float(hill.xU()))clear=std::max(clear,(px>float(hill.xU())-16?standsDepth():std::max(14.f,3.2f+slopeRows()*.95f))+4.5f);
        if(away<clear && !(px>end+(stands?standsDepth()+8:26)))continue;
        if(px<-float(-hill.start().x())-14 && false)continue;
        const float density=.80f+.5f*fractal(px*.018f+40,pz*.018f)-.45f*ease(90,200,away);
        const float edge=std::max(ease(clear,clear+10,away),ease(end+26,end+60,px));
        if(r(random)>density*(.35f+.65f*edge))continue;
        bool blocked=false;for(const auto &light:lights)blocked=blocked || std::hypot(light.position.x()-px,light.position.z()-pz)<4.5f;
        if(blocked)continue;
        const float tall=(8+11*r(random)*r(random)+6*edge*r(random))*(px>end+20?.9f:1.f);
        const TreeInstance tree{px,height(px,pz)-.25f,pz,tall,r(random)*6.283f,(r(random)-.5f)*.06f,.75f+.5f*r(random),r(random)};
        (away<46 && px>-120 && px<end+30?nearTrees:farTrees).append(grown(tree,r(other),.30f*fractal(px*.013f+9,pz*.013f+71)));
    }
    if(real) {
        // The same forests further away, up to the end of the ground: their trees are simple and stand a little wider.
        constexpr float step=6.4f,square=160;const float x0=-groundReach+8,x1=end+groundReach-8,z1=groundReach-8;
        QHash<qint64,int> places;
        for(float x=x0;x<x1;x+=step)for(float z=-z1;z<z1;z+=step) {
            const float px=x+r(other)*step,pz=z+r(other)*step,chance=r(other),own=r(other),turn=r(other),size=r(other);
            if(px>treesFrom && px<end+treesBehind && std::abs(pz)<treesBeside)continue;
            const float forest=real->forest(px,pz);
            if(chance>forest*1.06f || real->paved(px,pz)>.2f || real->wet(px,pz)>.2f || real->built(px,pz))continue;
            const float measured=real->treeHeight(px,pz),tall=(measured>4?std::min(measured,42.f):13+9*forest)*(.78f+.34f*size);
            const TreeInstance tree=grown({px,height(px,pz)-.25f,pz,tall,turn*6.283f,0,.75f+.5f*own,own},r(other),leafyAt(height(px,pz))*.9f*fractal(px*.013f+9,pz*.013f+71));
            const int i=int(std::floor(px/square)),j=int(std::floor(pz/square));const qint64 key=qint64(i+100)*1000+j+100;
            auto at=places.find(key);if(at==places.end()){at=places.insert(key,int(groves.size()));groves.append(Grove());}
            auto &grove=groves[*at];(tree.leafy()?grove.leaves:grove.needles).append(tree);
        }
        for(auto &grove:groves) {
            V low(1e9f,1e9f,1e9f),high=-low;for(const auto *list:{&grove.needles,&grove.leaves})for(const auto &t:*list){low=V(std::min(low.x(),t.x),std::min(low.y(),t.y),std::min(low.z(),t.z));high=V(std::max(high.x(),t.x),std::max(high.y(),t.y+t.scale),std::max(high.z(),t.z));}
            grove.middle=(low+high)*.5f;grove.reach=(high-low).length()*.5f+6;
        }
    }
    const float line=float(hill.xU())+fallLine,reach=halfWidth(line)-.55f;
    for(float z=-reach;z<=reach;z+=.30f+.12f*r(random)) {
        const float x=line+(r(random)-.5f)*.14f;
        twigs.append({x,float(hill.landingY(x))-.03f,z,.26f+.20f*r(random),r(random)*6.283f,(r(random)-.5f)*1.1f,.80f+.35f*r(random),2+r(random)});
    }
}

// The houses, halls and barns of the map: walls on the ground, a roof, windows lit in the evening.
void HillScene::buildHouses()
{
    if(!real)return;
    const Surface head{1.f,.80f,.56f,1,.3f,0,.24f,.13f},pole{.20f,.22f,.25f,1,.5f,.6f};
    // Cars of the people who came, in rows on the real car parks: fuller the bigger the crowd.
    {
        const float full=stands==0?.18f:stands==1?.42f:stands==2?.66f:.86f;
        const Surface paints[]{{.86f,.87f,.88f,1,.25f,.4f},{.10f,.11f,.12f,1,.25f,.4f},{.60f,.62f,.65f,1,.25f,.6f},{.38f,.40f,.43f,1,.25f,.6f},{.12f,.18f,.36f,1,.25f,.4f},{.55f,.10f,.09f,1,.25f,.4f},{.80f,.80f,.76f,1,.25f,.4f},{.20f,.30f,.26f,1,.25f,.4f}};
        const Surface window{.06f,.08f,.10f,1,.10f,.3f},topSnow{.90f,.94f,1.f,1,.75f,0,0,.2f};
        std::mt19937 random(7);std::uniform_real_distribution<float> r(0,1);
        for(const auto &lot:real->parking) {
            if(lot.size()<4)continue;
            QPointF middle;for(const auto &p:lot)middle+=p;middle/=lot.size();
            if(realShare(float(middle.x()),float(middle.y()))<.6f || std::abs(middle.y())>650 || middle.x()<-650 || middle.x()>double(hill.xEnd())+650)continue;
            // Rows along the longest side of the car park.
            QPointF along(1,0);double longest=0;
            for(int i=0;i+1<lot.size();++i){const QPointF d=lot[i+1]-lot[i];const double l=std::hypot(d.x(),d.y());if(l>longest){longest=l;along=d/l;}}
            const QPointF across(-along.y(),along.x());
            double a0=1e9,a1=-1e9,b0=1e9,b1=-1e9;
            for(const auto &p:lot){a0=std::min(a0,QPointF::dotProduct(p,along));a1=std::max(a1,QPointF::dotProduct(p,along));b0=std::min(b0,QPointF::dotProduct(p,across));b1=std::max(b1,QPointF::dotProduct(p,across));}
            for(double b=b0+2.6;b<b1-2.4;b+=(int((b-b0)/5.3)%2?6.8:5.3))for(double a=a0+1.6;a<a1-1.4;a+=2.55) {
                const QPointF at=along*a+across*b;
                if(!lot.containsPoint(at,Qt::OddEvenFill) || r(random)>full)continue;
                const float x=float(at.x()),z=float(at.y()),y=height(x,z),turn=(r(random)-.5f)*.06f,big=.92f+.16f*r(random);
                const V u=V(float(across.x()),0,float(across.y()))*std::cos(turn)+V(float(along.x()),0,float(along.y()))*std::sin(turn),v=QVector3D::crossProduct(V(0,1,0),u);
                const Surface &paint=paints[int(r(random)*8)%8];
                structures.box({x,y+.55f,z},u*2.2f*big,{0,.38f,0},v*.90f,paint);
                structures.box(V(x,y+1.18f,z)-u*.25f,u*1.25f*big,{0,.27f,0},v*.82f,window);
                structures.box(V(x,y+1.46f,z)-u*.25f,u*1.15f*big,{0,.02f,0},v*.76f,topSnow);
            }
        }
    }
    // Lifts of the map: stations at the ends, masts on the way, ropes between them, chairs or cabins on the ropes.
    {
        const Surface mast{.52f,.55f,.58f,1,.45f,.7f},rope{.12f,.12f,.13f,1,.4f,.6f},seat{.16f,.20f,.28f,1,.5f,.3f},cabin{.70f,.14f,.10f,1,.3f,.3f};
        for(const auto &lift:real->lifts) {
            QVector<QPointF> line;
            for(int i=0;i<lift.line.size();++i) {
                if(i>0) { // masts every 110 m at most where the map has none
                    const QPointF a=lift.line[i-1],b=lift.line[i];const int parts=std::max(1,int(std::hypot(b.x()-a.x(),b.y()-a.y())/110));
                    for(int k=1;k<parts;++k)line.append(a+(b-a)*(double(k)/parts));
                }
                line.append(lift.line[i]);
            }
            const float high=lift.kind==1?17.f:lift.kind==0?10.5f:5.5f,half=lift.kind==2?.35f:2.3f;
            const auto away=[&](const QPointF &p){const float x=float(p.x()),z=float(p.y());return realShare(x,z)>.6f && std::abs(z)<640 && x>-640 && x<float(hill.xEnd())+640;};
            QVector<V> left,right;QVector<bool> shown;
            for(int i=0;i<line.size();++i) {
                const QPointF d=line[std::min(i+1,int(line.size())-1)]-line[std::max(i-1,0)];const double l=std::max(.01,std::hypot(d.x(),d.y()));
                const V side(float(-d.y()/l),0,float(d.x()/l)),at(float(line[i].x()),0,float(line[i].y()));const float ground=height(at.x(),at.z());
                const bool end=i==0 || i+1==line.size(),here=away(line[i]);
                const float top=ground+(end?4.5f:high);
                left.append(V(at.x(),top,at.z())-side*half);right.append(V(at.x(),top,at.z())+side*half);shown.append(here);
                if(!here)continue;
                if(end) {
                    const V u(float(d.x()/l),0,float(d.y()/l));
                    structures.box({at.x(),ground+2.f,at.z()},u*4.5f,{0,2.6f,0},side*3.2f,concrete);
                    structures.box({at.x(),ground+4.8f,at.z()},u*5.2f,{0,.25f,0},side*3.8f,{.90f,.94f,1.f,1,.75f,0,0,.2f});
                }
                else {
                    structures.tube({at.x(),ground-.4f,at.z()},{at.x(),top+.2f,at.z()},lift.kind==2?.16f:.32f,lift.kind==2?.12f:.24f,6,mast);
                    structures.beam(left.last()+V(0,.25f,0),right.last()+V(0,.25f,0),.18f,.22f,mast);
                }
            }
            for(int i=0;i+1<line.size();++i) {
                if(!shown[i] || !shown[i+1])continue;
                for(int s=0;s<(lift.kind==2?1:2);++s) {
                    const V a=s?right[i]:left[i],b=s?right[i+1]:left[i+1],m=(a+b)*.5f-V(0,(a-b).length()*.012f,0); // the rope sags a little
                    structures.beam(a,m,.035f,.035f,rope);structures.beam(m,b,.035f,.035f,rope);
                    if(lift.kind==2)continue;
                    const float length=(a-b).length();
                    for(float t=lift.kind==1?40.f:14.f;t<length-6;t+=lift.kind==1?80.f:24.f) {
                        const float f=t/length,sag=4*f*(1-f)*length*.012f;const V on=a+(b-a)*f-V(0,sag,0);
                        structures.beam(on,on-V(0,lift.kind==1?2.2f:1.9f,0),.03f,.03f,rope);
                        if(lift.kind==1)structures.box(on-V(0,3.4f,0),{1.f,0,0},{0,1.2f,0},{0,0,1.f},cabin);
                        else structures.box(on-V(0,2.1f,0),(b-a).normalized()*.35f,{0,.08f,0},QVector3D::crossProduct(b-a,V(0,1,0)).normalized()*.9f,seat);
                    }
                }
            }
        }
    }
    for(const auto &l:real->lamps) {
        const float x=float(l.at.x()),z=float(l.at.y());
        if(realShare(x,z)<.6f)continue;
        const float y=height(x,z);const V top(x,y+6.4f,z),reach(float(l.arm.x()),y+6.6f,float(l.arm.y()));
        structures.tube({x,y-.3f,z},top,.075f,.055f,5,pole);structures.beam(top,reach,.06f,.06f,pole);
        structures.box(reach-V(0,.08f,0),{.22f,0,0},{0,.05f,0},{0,0,.12f},head);
    }
    const bool north=real->latitude()>57;
    // Plaster, timber and stone of the Alps and the Carpathians; painted wood in the north.
    const Surface walls[]{{.80f,.78f,.72f,1,.85f},{.74f,.70f,.62f,1,.85f},{.46f,.33f,.22f,1,.8f},{.33f,.23f,.16f,1,.8f},{.64f,.64f,.63f,1,.85f},{.76f,.66f,.48f,1,.85f}};
    const Surface painted[]{{.58f,.17f,.12f,1,.8f},{.84f,.78f,.52f,1,.8f},{.86f,.86f,.84f,1,.8f},{.40f,.44f,.42f,1,.8f},{.62f,.22f,.14f,1,.8f}};
    const Surface roof{.90f,.94f,1.f,1,.75f,0,0,.2f},plinth{.36f,.36f,.37f,1,.9f};
    for(const auto &b:real->buildings) {
        QVector<QPointF> ring=b.ring;const int n=int(ring.size());
        if(n<3)continue;
        bool inside=false;for(const auto &p:ring)inside=inside || realShare(float(p.x()),float(p.y()))<.6f;
        if(inside)continue; // the hill, the stands and the space around them are built already
        double turn=0;for(int i=0;i<n;++i){const auto &a=ring[i],&c=ring[(i+1)%n];turn+=a.x()*c.y()-c.x()*a.y();}
        if(turn>0)std::reverse(ring.begin(),ring.end()); // clockwise in x and z: the walls face out
        float low=1e9f,high=-1e9f;for(const auto &p:ring){const float g=height(float(p.x()),float(p.y()));low=std::min(low,g);high=std::max(high,g);}
        if(high-low>6)continue; // on a slope too steep for a house: a structure of another hill, drawn by the ground already
        const quint32 seed=b.seed;const float any=float(seed%1000)/1000.f;
        const Surface wall=north?painted[(seed/7)%5]:walls[(seed/7)%6];
        const float base=low-.8f,eaves=std::max(low+b.height,high+2.6f);
        // Ridge along the longer side of the rectangle around the house.
        QPointF axis(1,0);double best=1e18;
        for(int i=0;i<n;++i) {
            const QPointF d=ring[(i+1)%n]-ring[i];const double l=std::hypot(d.x(),d.y());if(l<.5)continue;
            const QPointF u=d/l,v(-u.y(),u.x());double a0=1e9,a1=-1e9,b0=1e9,b1=-1e9;
            for(const auto &p:ring){a0=std::min(a0,QPointF::dotProduct(p,u));a1=std::max(a1,QPointF::dotProduct(p,u));b0=std::min(b0,QPointF::dotProduct(p,v));b1=std::max(b1,QPointF::dotProduct(p,v));}
            if((a1-a0)*(b1-b0)<best){best=(a1-a0)*(b1-b0);axis=(a1-a0)>=(b1-b0)?u:v;}
        }
        const QPointF across(-axis.y(),axis.x());
        double a0=1e9,a1=-1e9,b0=1e9,b1=-1e9;
        for(const auto &p:ring){a0=std::min(a0,QPointF::dotProduct(p,axis));a1=std::max(a1,QPointF::dotProduct(p,axis));b0=std::min(b0,QPointF::dotProduct(p,across));b1=std::max(b1,QPointF::dotProduct(p,across));}
        const bool gabled=b.gabled && (b1-b0)<22 && best>1;
        const auto at=[&](const QPointF &p,float y){return V(float(p.x()),y,float(p.y()));};
        // Walls, a darker plinth on the slope, and the windows of every storey.
        for(int i=0;i<n;++i) {
            const QPointF p=ring[i],q=ring[(i+1)%n];const double length=std::hypot(q.x()-p.x(),q.y()-p.y());
            if(length<.2)continue;
            structures.quad(at(p,base),at(q,base),at(q,eaves),at(p,eaves),wall);
            const QPointF out=QPointF(-(q.y()-p.y()),q.x()-p.x())/length*.04;
            const float ground=std::max(height(float(p.x()),float(p.y())),height(float(q.x()),float(q.y())));
            structures.quad(at(p+out*.5,base),at(q+out*.5,base),at(q+out*.5,ground+.45f),at(p+out*.5,ground+.45f),plinth);
            if(length<2.6)continue;
            const int count=std::min(int(length/2.7),14);
            for(float y=ground+1.3f;y+1.5f<eaves;y+=2.9f)for(int k=0;k<count;++k) {
                const double f=(k+.5)/count;const QPointF c=p+(q-p)*f+out,h=(q-p)/length*.55;
                const quint32 lot=seed*2654435761u+quint32(k*97+int(y*13)+i*31);
                const Surface &pane=(lot>>16)%100<38?warm:glass;
                structures.quad(at(c-h,y),at(c+h,y),at(c+h,y+1.15f),at(c-h,y+1.15f),pane);
            }
        }
        if(gabled) {
            // A pitched roof overhanging the walls, its gables closed with the wall.
            const float pitch=north?.62f:.50f+.22f*any,half=float(b1-b0)*.5f,rise=half*pitch,over=.7f;
            const QPointF middle=axis*((a0+a1)*.5)+across*((b0+b1)*.5);
            const QPointF e0=middle-axis*((a1-a0)*.5+over),e1=middle+axis*((a1-a0)*.5+over);
            const QPointF l0=e0-across*(half+over),l1=e1-across*(half+over),r0=e0+across*(half+over),r1=e1+across*(half+over);
            const float drop=over*pitch,top=eaves+rise;
            structures.quad(at(l0,eaves-drop),at(l1,eaves-drop),at(e1,top),at(e0,top),roof);
            structures.quad(at(r1,eaves-drop),at(r0,eaves-drop),at(e0,top),at(e1,top),roof);
            // About half of the homes have a chimney through the roof.
            if(best<420 && (seed>>9)%100<55) {
                const float shift=float(a1-a0)*(any>.5f?.22f:-.22f),aside=half*.38f*(any>.25f && any<.75f?1.f:-1.f);
                const QPointF c=middle+axis*double(shift)+across*double(aside);
                const float under=eaves+rise*(1-std::abs(aside)/half)-.3f,stack=top+.9f+.4f*any;
                const V centre(float(c.x()),(under+stack)*.5f,float(c.y()));
                structures.box(centre,V(float(axis.x()),0,float(axis.y()))*.32f,{0,(stack-under)*.5f,0},V(float(across.x()),0,float(across.y()))*.32f,{.30f,.17f,.12f,1,.85f,0});
                structures.box(centre+V(0,(stack-under)*.5f+.04f,0),V(float(axis.x()),0,float(axis.y()))*.40f,{0,.05f,0},V(float(across.x()),0,float(across.y()))*.40f,{.20f,.20f,.21f,1,.8f,0});
                chimneys.append(QVector4D(centre.x(),stack+.1f,centre.z(),any));
            }
            const QPointF g0=middle-axis*((a1-a0)*.5),g1=middle+axis*((a1-a0)*.5);
            for(const QPointF &g:{g0,g1}) {
                const V a=at(g-across*half,eaves),c=at(g+across*half,eaves),t=at(g,top);
                const V normal=QVector3D::crossProduct(c-a,t-a).normalized();
                const quint32 k=structures.add(a,normal,{},wall);structures.add(c,normal,{},wall);structures.add(t,normal,{},wall);
                structures.triangle(k,k+1,k+2);structures.triangle(k,k+2,k+1);
            }
        }
        else {
            // A flat roof: the footprint cut into triangles, ear by ear.
            std::reverse(ring.begin(),ring.end()); // counter-clockwise: a corner that turns left is an ear
            QVector<int> left;for(int i=0;i<n;++i)left.append(i);
            const auto cross=[](const QPointF &o,const QPointF &a,const QPointF &c){return (a.x()-o.x())*(c.y()-o.y())-(a.y()-o.y())*(c.x()-o.x());};
            int guard=0;
            while(left.size()>2 && guard++<4*n) {
                bool cut=false;
                for(int i=0;i<left.size();++i) {
                    const int ia=left[(i+left.size()-1)%left.size()],ib=left[i],ic=left[(i+1)%left.size()];
                    const QPointF &pa=ring[ia],&pb=ring[ib],&pc=ring[ic];
                    if(cross(pa,pb,pc)<=0)continue;
                    bool empty=true;
                    for(int j:left)if(j!=ia && j!=ib && j!=ic && cross(pa,pb,ring[j])>0 && cross(pb,pc,ring[j])>0 && cross(pc,pa,ring[j])>0){empty=false;break;}
                    if(!empty)continue;
                    const quint32 k=structures.add(at(pa,eaves+.25f),{0,1,0},{},roof);structures.add(at(pb,eaves+.25f),{0,1,0},{},roof);structures.add(at(pc,eaves+.25f),{0,1,0},{},roof);
                    structures.triangle(k,k+2,k+1);structures.triangle(k,k+1,k+2);
                    left.removeAt(i);cut=true;break;
                }
                if(!cut)break;
            }
            for(int i=0;i<n;++i)structures.quad(at(ring[i],eaves),at(ring[(i+1)%n],eaves),at(ring[(i+1)%n],eaves+.35f),at(ring[i],eaves+.35f),plinth); // the parapet
        }
    }
}

QRectF HillScene::signArea(int distance) const
{
    const int index=distance/10,column=index%8,row=index/8; // up to 320 m
    return {column*.0625,.5+row*.0625,.0625,.0625};
}

void HillScene::paintAtlas()
{
    atlas=QImage(atlasSize,atlasSize,QImage::Format_RGBA8888);atlas.fill(QColor("#0c1d33"));
    QPainter p(&atlas);p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing);
    const auto font=[](int size,int stretch=100){QFont f("Barlow Condensed");f.setWeight(QFont::Black);f.setPixelSize(size);f.setStretch(stretch);return f;};
    const auto &c=hill.certificate();
    // Lettering for the table and the tower.
    p.fillRect(0,0,1536,256,QColor("#0b1e3a"));p.fillRect(0,236,1536,20,QColor("#b3b886"));
    QFont title=font(190);title.setLetterSpacing(QFont::PercentageSpacing,108);p.setFont(title);p.setPen(QColor("#dfe3e3"));
    const QString place=c.place.toUpper();
    if(QFontMetrics(title).horizontalAdvance(place)>1440){title.setPixelSize(int(190*1440./QFontMetrics(title).horizontalAdvance(place)));p.setFont(title);}
    p.drawText(QRect(0,0,1536,236),Qt::AlignCenter,place);
    // Boards: plain, project name, hill name.
    const QRect boards[]{{0,512,512,128},{0,640,512,128},{0,768,512,128}};
    p.fillRect(boards[0],QColor("#16304f"));
    {QPainterPath wave;wave.moveTo(0,640);wave.cubicTo(170,540,330,650,512,545);wave.lineTo(512,640);p.fillPath(wave,QColor("#24456b"));}
    p.fillRect(boards[1],QColor("#b3b886"));p.setFont(font(112));p.setPen(QColor("#0b1e3a"));p.drawText(boards[1],Qt::AlignCenter,"Sj.Sim");
    p.fillRect(boards[2],QColor("#dfe3e3"));p.setPen(QColor("#0b1e3a"));
    {   // Long names get smaller letters instead of losing a line.
        const QString name=c.name.isEmpty()?place:c.name;const QRect room=boards[2].adjusted(14,4,-14,-4);int size=54;
        for(;size>24;size-=2){const QRect needed=QFontMetrics(font(size)).boundingRect(QRect(0,0,room.width(),1000),Qt::AlignCenter|Qt::TextWordWrap,name);if(needed.height()<=room.height() && needed.width()<=room.width())break;}
        p.setFont(font(size));p.drawText(room,Qt::AlignCenter|Qt::TextWordWrap,name);
    }
    {   // Banner behind the start beam.
        const QRect banner(1024,640,1024,384);p.fillRect(banner,QColor("#0b1e3a"));
        QPainterPath wave;wave.moveTo(1024,1024);wave.cubicTo(1300,820,1640,1010,2048,790);wave.lineTo(2048,1024);p.fillPath(wave,QColor("#24456b"));
        p.fillRect(QRect(1024,640,1024,22),QColor("#b3b886"));p.fillRect(QRect(1024,1002,1024,22),QColor("#b3b886"));
        p.setFont(font(170));p.setPen(QColor("#b3b886"));p.drawText(QRect(1064,668,944,196),Qt::AlignCenter,"Sj.Sim");
        const QString size=place+QString(" HS%1").arg(qRound(c.hs));QFont tiny=font(96);
        if(const int wide=QFontMetrics(tiny).horizontalAdvance(size);wide>900)tiny.setPixelSize(int(96*900./wide));
        p.setFont(tiny);p.setPen(QColor("#dfe3e3"));p.drawText(QRect(1064,860,944,124),Qt::AlignCenter,size);
    }
    for(int distance=0;distance<=310;distance+=10) {
        const QRectF uv=signArea(distance);const QRect area(int(uv.x()*atlasSize),int(uv.y()*atlasSize),128,128);
        const bool special=std::abs(distance-c.k)<5 || std::abs(distance-c.hs)<5;
        p.fillRect(area,special?QColor("#c8283c"):QColor("#dfe3e3"));p.setFont(font(distance>=100?74:88));p.setPen(special?QColor("#ffffff"):QColor("#0b1e3a"));
        p.drawText(area.adjusted(0,0,0,0),Qt::AlignCenter,QString::number(distance));
    }
    // Top sheet of the skis, read along the ski.
    const QRect sheet(1024,512,1024,64);QLinearGradient gradient(sheet.topLeft(),sheet.topRight());
    gradient.setColorAt(0,QColor("#0a1730"));gradient.setColorAt(.45,QColor("#203f70"));gradient.setColorAt(.8,QColor("#587c9c"));gradient.setColorAt(1,QColor("#b3b886"));
    p.fillRect(sheet,gradient);p.setRenderHint(QPainter::SmoothPixmapTransform);const QImage word(":/jump3d/textures/wordmark.png");
    p.drawImage(QRect(sheet.x()+590,sheet.y()+5,300,54),word);p.drawImage(QRect(sheet.x()+100,sheet.y()+9,240,46),word);
}

void HillScene::paintNeedles()
{
    // One spruce branch seen from above; the stem runs along x.
    needles=QImage(512,1536,QImage::Format_RGBA8888);needles.fill(QColor(24,40,34,0));
    QPainter p(&needles);p.setRenderHint(QPainter::Antialiasing);
    std::mt19937 random(5);std::uniform_real_distribution<float> r(0,1);
    const auto twig=[&](QPointF from,float angle,float length,float needle) {
        const QPointF direction(std::cos(angle),std::sin(angle));
        for(float t=0;t<length;t+=2.1f) {
            const QPointF base=from+direction*t;const float size=needle*(1-.55f*t/length)*(.75f+.5f*r(random));
            for(int side=-1;side<=1;side+=2) {
                const float a=angle+side*(.95f-.25f*t/length)+.25f*(r(random)-.5f);const float tone=.6f+.6f*r(random);
                p.setPen(QPen(QColor(int(26*tone),int(52*tone),int(40*tone)),2.1f,Qt::SolidLine,Qt::RoundCap));
                p.drawLine(base,base+QPointF(std::cos(a),std::sin(a))*size);
            }
        }
    };
    for(float t=18;t<500;t+=27) {
        const float f=t/512,length=(232*std::pow(1-f,.62f)+26)*(.86f+.22f*r(random));
        for(int side=-1;side<=1;side+=2)twig({t,256},side*(1.02f-.30f*f)+.08f*(r(random)-.5f),length,15);
    }
    twig({4,256},0,505,20);
    // Snow resting on the branch, not in the gaps between its twigs.
    p.setCompositionMode(QPainter::CompositionMode_SourceAtop);
    for(int i=0;i<520;++i) {
        const float f=std::pow(r(random),.8f),x=12+490*f,spread=(225*std::pow(1-f,.7f)+14);const float y=256+(r(random)*2-1)*spread*.82f;
        if(qAlpha(needles.pixel(int(x),std::clamp(int(y),0,511)))<90)continue;
        p.setPen(Qt::NoPen);const float s=5+11*r(random);p.setBrush(QColor(224,234,246,200));p.drawEllipse(QPointF(x,y),s*1.25f,s*.8f);
    }
    p.setCompositionMode(QPainter::CompositionMode_SourceOver);
    // Twigs of a broadleaved tree: the branches divide again and again. With leaves in the second picture,
    // bare in the third.
    for(int picture=1;picture<3;++picture) {
        const bool leaves=picture==1;const double top=512*picture;p.setClipRect(QRectF(6,top+6,500,500));
        struct Branch {QPointF at;float angle,length,width;int order;};
        QVector<Branch> open;for(int i=0;i<7;++i)open.append({{256,top+256},6.2831853f*(i+.6f*r(random))/7,62+30*r(random),leaves?4.f:6.5f,0});
        while(!open.isEmpty()) {
            const Branch b=open.takeLast();const QPointF to=b.at+QPointF(std::cos(b.angle),std::sin(b.angle))*double(b.length);
            const float tone=.75f+.5f*r(random);p.setPen(QPen(QColor(int(92*tone),int(80*tone),int(70*tone)),double(b.width),Qt::SolidLine,Qt::RoundCap));p.drawLine(b.at,to);
            if(b.order<(leaves?2:4))for(int k=0;k<(b.order?2:3);++k)open.append({b.at+(to-b.at)*double(.55f+.45f*r(random)),b.angle+(r(random)-.5f)*1.5f,b.length*(.58f+.28f*r(random)),std::max(leaves?1.6f:2.2f,b.width*.64f),b.order+1});
        }
        if(!leaves)continue;
        for(int i=0;i<1500;++i) {
            const float a=6.2831853f*r(random),ragged=.80f+.20f*std::sin(a*5+1)+.10f*std::sin(a*11),far_=std::sqrt(r(random))*236*std::min(1.f,ragged);
            const QPointF at(256+std::cos(a)*far_,top+256+std::sin(a)*far_);const float tone=(.50f+.62f*float(i)/1500)*(.8f+.4f*r(random)),length=7+6*r(random);
            p.save();p.translate(at);p.rotate(360*r(random));p.setPen(Qt::NoPen);p.setBrush(QColor(int(34*tone),int(62*tone),int(30*tone)));p.drawEllipse(QPointF(0,0),double(length),double(length*.56f));p.restore();
        }
    }
    p.setClipping(false);
}

QImage HillScene::panoramaShade(const QVector3D &sun) const
{
    // A quarter of the panorama is enough: the shade of a ridge covers whole slopes.
    const int width=panorama.width(),height=panorama.height(),w=width/4,h=height/4;
    QImage result(w,h,QImage::Format_Grayscale8);result.fill(255);
    const float flat=std::hypot(sun.x(),sun.z());
    if(!real || panoramaReach.size()!=width*height || sun.y()<=0 || flat<1e-4f)return result;
    const float dx=sun.x()/flat,dz=sun.z()/flat,rise=sun.y()/flat;
    const auto rows=[&](int from,int to) {
        for(int j=from;j<to;++j)for(int i=0;i<w;++i) {
            const float reach=panoramaReach[(j*4+2)*width+i*4+2];
            if(reach<=0)continue;
            const float angle=(i*4+2.5f)/width*6.2831853f,x=std::cos(angle)*reach,z=std::sin(angle)*reach;
            result.scanLine(j)[i]=quint8(255*(1-real->hidden(x,real->distant(x,z)+4,z,dx,dz,rise)));
        }
    };
    const int threads=std::clamp(int(std::thread::hardware_concurrency()),1,8);
    std::vector<std::thread> workers;
    for(int k=0;k<threads;++k)workers.emplace_back(rows,h*k/threads,h*(k+1)/threads);
    for(auto &t:workers)t.join();
    return result;
}

void HillScene::paintPanorama()
{
    constexpr int width=3072,height=512;
    panorama=QImage(width,height,QImage::Format_RGBA8888);panorama.fill(QColor(128,128,0,0));
    // Ridged noise in kilometres: sharp crests, gullies and calm valley floors.
    const auto mountain=[](float x,float y) {
        const float wx=x+.35f*noise(x*.9f+31,y*.9f),wy=y+.35f*noise(x*.9f,y*.9f+57);
        float sum=0,amplitude=.5f,frequency=.42f,previous=1;
        for(int i=0;i<7;++i) {
            float n=1-std::abs(noise(wx*frequency+i*13.7f,wy*frequency+i*7.1f));n*=n;
            sum+=n*amplitude*previous;previous=std::min(1.f,n*1.25f);amplitude*=.52f;frequency*=2.07f;
        }
        const float farOff=std::hypot(x,y),angle=std::atan2(y,x);
        // The valley opens down the hill; the highest peaks stand across it.
        const float valley=ease(.55f,3.1f,farOff*(1.f-.30f*std::exp(-std::pow((std::abs(angle)-1.9f)/.6f,2))));
        return -.16f+valley*(sum*1.75f-.18f)+.10f*valley*std::cos(angle*1.5f+.6f);
    };
    const float eye=-.03f;
    if(real) {
        // The real mountains around the valley, from the coarse heights of the map, in kilometres.
        const float latitude=real->latitude(),treeLine=latitude<48?1900.f:latitude<56?1450.f:950.f;
        const auto ground=[&](float x,float y){return real->distant(x*1000,y*1000)/1000;};
        panoramaReach.fill(0,width*height);
        for(int column=0;column<width;++column) {
            const float angle=(column+.5f)/width*6.2831853f,cx=std::cos(angle),cy=std::sin(angle);
            float highest=panoramaLow;
            // The panorama begins where the ground that is really built ends.
            const float ahead=cx>0?(float(hill.xEnd())+landReach)/1000/std::max(cx,1e-3f):landReach/1000/std::max(-cx,1e-3f),beside=landReach/1000/std::max(std::abs(cy),1e-3f);
            for(float farOff=std::min(ahead,beside)*.97f;farOff<19.5f;farOff*=1.0045f) {
                const float x=cx*farOff,y=cy*farOff,h=ground(x,y),rise=(h-eye)/farOff;
                if(rise<=highest)continue;
                const float e=std::max(.025f,farOff*.004f);
                const V normal=V(-(ground(x+e,y)-h)/e,1,-(ground(x,y+e)-h)/e).normalized();
                const float above=real->elevation(h*1000)+90*noise(x*2.3f,y*2.3f);
                float forest=(1-ease(treeLine-140,treeLine+20,above))*ease(.38f,.62f,normal.y()+.12f*noise(x*21,y*21));
                if(real->landKnown()) {
                    // The woods, meadows and lakes as the satellites saw them, with natural edges inside their cells.
                    const V land=real->land(x*1000,y*1000);
                    forest=ease(.28f,.62f,land.x()+.22f*noise(x*17,y*17)+.12f*noise(x*47,y*47))*(1-land.z());
                    if(highest<=panoramaLow) {
                        // The lowest rows stand for everything nearer: the usual land around, without stripes.
                        forest=0;for(int k=-6;k<=6;++k){const float a=angle+k*.07f;forest+=real->land(std::cos(a)*farOff*1000,std::sin(a)*farOff*1000).x()/13;}
                    }
                }
                const int from=int((highest-panoramaLow)/(panoramaHigh-panoramaLow)*height),to=std::min(height-1,int((rise-panoramaLow)/(panoramaHigh-panoramaLow)*height));
                for(int row=std::max(0,from);row<=to;++row) {
                    auto *p=panorama.scanLine(row)+column*4;
                    p[0]=quint8((normal.x()*.5f+.5f)*255);p[1]=quint8((normal.z()*.5f+.5f)*255);p[2]=quint8(30+std::min(1.f,farOff/9.5f)*225);p[3]=quint8(forest*255);
                    panoramaReach[row*width+column]=quint16(std::min(65000.f,farOff*1000));
                }
                highest=rise;
            }
            for(int row=1;row<height;++row){const auto *below=panorama.constScanLine(row-1)+column*4;auto *p=panorama.scanLine(row)+column*4;if(p[2]==0){p[0]=below[0];p[1]=below[1];p[3]=below[3];panoramaReach[row*width+column]=panoramaReach[(row-1)*width+column];}}
        }
        return;
    }
    for(int column=0;column<width;++column) {
        const float angle=(column+.5f)/width*6.2831853f,cx=std::cos(angle),cy=std::sin(angle);
        float highest=panoramaLow;
        for(float farOff=.5f;farOff<9.5f;farOff*=1.0045f) {
            const float x=cx*farOff,y=cy*farOff,h=mountain(x,y),rise=(h-eye)/farOff;
            if(rise<=highest)continue;
            const float e=std::max(.008f,farOff*.0022f);
            const V normal=V(-(mountain(x+e,y)-h)/e,1,-(mountain(x,y+e)-h)/e).normalized();
            const float line=.28f+.16f*noise(x*2.3f,y*2.3f); // height of the tree line
            const float forest=(1-ease(line-.10f,line+.02f,h))*ease(.50f,.72f,normal.y()+.12f*noise(x*21,y*21));
            const int from=int((highest-panoramaLow)/(panoramaHigh-panoramaLow)*height),to=std::min(height-1,int((rise-panoramaLow)/(panoramaHigh-panoramaLow)*height));
            for(int row=std::max(0,from);row<=to;++row) {
                auto *p=panorama.scanLine(row)+column*4;
                p[0]=quint8((normal.x()*.5f+.5f)*255);p[1]=quint8((normal.z()*.5f+.5f)*255);p[2]=quint8(30+std::min(1.f,farOff/9.5f)*225);p[3]=quint8(forest*255);
            }
            highest=rise;
        }
        // Continue the colour of the crest upwards so that filtering leaves no pale outline.
        for(int row=1;row<height;++row){const auto *below=panorama.constScanLine(row-1)+column*4;auto *p=panorama.scanLine(row)+column*4;if(p[2]==0){p[0]=below[0];p[1]=below[1];p[3]=below[3];}}
    }
}

}
