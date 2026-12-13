// The ski jumper: a body described by smooth distance fields, turned into a
// skinned mesh once, when the 3D preview opens.
#include "Mesh.h"
#include "SkierPose.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace Jump3D {
namespace {
using V=QVector3D;
float length(const V &v) {return v.length();}
float blend(float a,float b,float k) {const float h=std::max(k-std::abs(a-b),0.f)/k;return std::min(a,b)-h*h*k*.25f;}
float carve(float a,float b,float k) {return -blend(-a,b,k);} // a without b
float ellipsoid(const V &p,const V &c,const V &r)
{
    const V q=p-c;const float k0=length(V(q.x()/r.x(),q.y()/r.y(),q.z()/r.z())),k1=length(V(q.x()/(r.x()*r.x()),q.y()/(r.y()*r.y()),q.z()/(r.z()*r.z())));
    return k1<1e-6f?-std::min({r.x(),r.y(),r.z()}):k0*(k0-1)/k1;
}
float cone(const V &p,const V &a,const V &b,float ra,float rb) // tapered capsule
{
    const V ab=b-a;const float t=std::clamp(V::dotProduct(p-a,ab)/ab.lengthSquared(),0.f,1.f);
    return length(p-a-ab*t)-(ra+(rb-ra)*t);
}
float roundBox(const V &p,const V &c,const V &h,float r)
{
    const V q(std::abs(p.x()-c.x())-h.x()+r,std::abs(p.y()-c.y())-h.y()+r,std::abs(p.z()-c.z())-h.z()+r);
    return length(V(std::max(q.x(),0.f),std::max(q.y(),0.f),std::max(q.z(),0.f)))+std::min(std::max({q.x(),q.y(),q.z()}),0.f)-r;
}
float step(float a,float b,float x) {x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}

const V shoulder(0,1.435f,Skeleton::shoulderWidth),armLine(0,-.766f,.643f);
const V elbow=shoulder+armLine*Skeleton::upperArm,wrist=elbow+armLine*Skeleton::forearm;

float torsoField(const V &p)
{
    float d=ellipsoid(p,{-.004f,.985f,0},{.116f,.118f,.158f});
    d=blend(d,ellipsoid(p,{0,1.11f,0},{.100f,.135f,.134f}),.07f);
    d=blend(d,ellipsoid(p,{-.006f,1.29f,0},{.122f,.175f,.166f}),.07f);
    // Shoulders slope down from the neck.
    d=blend(d,cone(p,{-.010f,1.418f,.03f},{-.006f,1.412f,.160f},.070f,.056f),.06f);
    d=blend(d,cone(p,{-.020f,1.492f,.020f},{-.014f,1.436f,.135f},.044f,.036f),.05f);
    d=blend(d,ellipsoid(p,{-.052f,.955f,.070f},{.082f,.092f,.084f}),.05f);
    d=blend(d,cone(p,{-.008f,1.43f,0},{.012f,1.535f,0},.064f,.059f),.035f);
    return d;
}
float armField(const V &p)
{
    return blend(cone(p,shoulder+V(0,-.012f,.002f),elbow,.054f,.046f),cone(p,elbow,wrist+armLine*.01f,.047f,.037f),.02f);
}
float legField(const V &p)
{
    const float z=Skeleton::hipWidth;
    float d=cone(p,{0,.955f,z-.004f},{.008f,.555f,z},.094f,.061f);
    d=blend(d,cone(p,{.006f,.555f,z},{-.008f,.30f,z},.060f,.056f),.03f);
    d=blend(d,cone(p,{-.010f,.30f,z},{-.026f,.165f,z},.056f,.069f),.03f);
    d=blend(d,ellipsoid(p,{-.024f,.43f,z},{.050f,.115f,.050f}),.03f);
    return blend(d,ellipsoid(p,{.030f,.80f,z},{.066f,.15f,.066f}),.04f);
}
// Loose fabric: soft folds where the suit gathers.
float folds(const V &p)
{
    const float knee=std::exp(-std::pow((p.y()-.56f)/.07f,2)),hip=std::exp(-std::pow((p.y()-.93f)/.07f,2)),ankle=std::exp(-std::pow((p.y()-.27f)/.06f,2));
    const float wave=std::sin(p.y()*118+std::sin(p.x()*31+p.z()*17)*1.3f);
    const float along=V::dotProduct(p-elbow,armLine),joint=std::exp(-along*along/.0045f)*(p.z()>.25f?1.f:0.f);
    return (knee+hip*.6f+ankle*.9f)*wave*.0026f+joint*.0022f*std::sin(along*150+p.x()*20);
}
float suitField(const V &point)
{
    const V p(point.x(),point.y(),std::abs(point.z()));
    float d=blend(torsoField(p),armField(p),.048f);
    d=blend(d,legField(p),.045f);
    d=std::max(d,.168f+.10f*p.x()-p.y()); // the cuffs fall over the boots
    return d-.008f+folds(p);
}
float bootField(const V &p) // right boot, ankle at (0,.12,.095)
{
    const float z=Skeleton::hipWidth;const V q((p.x()-.02f),p.y(),(p.z()-z)*1.12f);
    float d=cone(q,{-.045f,.058f,0},{.105f,.047f,0},.054f,.044f);
    d=blend(d,cone(q,{-.028f,.10f,0},{-.026f,.235f,0},.054f,.050f),.045f);
    d=blend(d,roundBox(q,{.020f,.014f,0},{.150f,.014f,.047f},.010f),.012f);
    
    // Buckles and the stiff spoiler at the back of the shaft.
    for(float y:{.105f,.140f,.182f})d=blend(d,roundBox(q,{.022f,y,.006f},{.016f,.0065f,.052f},.005f),.006f);
    d=blend(d,cone(q,{-.027f,.222f,0},{-.026f,.234f,0},.0555f,.0555f),.012f); // padded collar
    d=blend(d,cone(q,{.030f,.098f,0},{.012f,.225f,0},.021f,.018f),.012f); // tongue
    return blend(d,roundBox(q,{-.076f,.165f,0},{.011f,.050f,.028f},.010f),.02f);
}
float gloveField(const V &point)
{
    const V p=wrist+(point-wrist)/.84f;
    const V along=armLine,across(1,0,0),back=V::crossProduct(along,across);
    const auto at=[&](float a,float b,float c){return wrist+along*a+across*b+back*c;};
    float d=cone(p,at(-.035f,0,0),at(.02f,0,0),.046f,.040f);
    d=blend(d,cone(p,at(.03f,.014f,0),at(.085f,.016f,.002f),.032f,.029f),.02f);
    d=blend(d,cone(p,at(.03f,-.016f,0),at(.085f,-.020f,.002f),.031f,.028f),.02f);
    const float spread[]{.033f,.011f,-.012f,-.033f},size[]{.158f,.172f,.166f,.146f};
    for(int i=0;i<4;++i) {
        const V knuckle=at(.095f,spread[i],.004f),middle=at((.095f+size[i])*.5f,spread[i]*1.04f,.002f),tip=at(size[i],spread[i]*1.02f,-.012f);
        d=blend(d,std::min(cone(p,knuckle,middle,.0145f,.0135f),cone(p,middle,tip,.0135f,.0115f)),.009f);
    }
    return blend(d,blend(cone(p,at(.03f,.038f,-.006f),at(.075f,.060f,-.018f),.018f,.0150f),cone(p,at(.075f,.060f,-.018f),at(.115f,.062f,-.028f),.0150f,.0125f),.006f),.014f);
}
const V skull(.012f,1.662f,0),neckBase(.010f,1.545f,0);
constexpr float headScale=.93f;
V headPoint(const V &p) {return neckBase+(p-neckBase)/headScale;}
float helmetField(const V &point)
{
    const V p=headPoint(point);
    float shell=ellipsoid(p,skull,{.143f,.138f,.121f});
    shell=blend(shell,ellipsoid(p,skull+V(-.060f,-.028f,0),{.105f,.105f,.102f}),.05f);
    shell=blend(shell,ellipsoid(p,{-.010f,1.585f,p.z()>0?.072f:-.072f},{.070f,.075f,.036f}),.03f); // ear covers
    const float opening=roundBox(p,{.135f,1.600f,0},{.100f,.112f,.094f},.045f);
    shell=carve(shell,opening,.016f);
    shell=carve(shell,ellipsoid(p,skull+V(-.005f,-.015f,0),{.118f,.120f,.102f}),.01f);
    // Two air channels along the crown.
    const float z=std::abs(p.z())-.040f;
    return shell+.0030f*std::exp(-z*z/.00004f)*step(1.70f,1.74f,p.y());
}
float visorField(const V &point)
{
    const V p=headPoint(point);
    const float lens=ellipsoid(p,{.040f,1.655f,0},{.116f,.064f,.102f});
    return std::max(carve(lens,ellipsoid(p,{.026f,1.655f,0},{.108f,.072f,.090f}),.004f),.030f-p.x());
}
float faceField(const V &point)
{
    const V p=headPoint(point);
    float d=ellipsoid(p,{.018f,1.640f,0},{.094f,.122f,.080f});
    d=blend(d,ellipsoid(p,{.065f,1.568f,0},{.050f,.048f,.050f}),.04f); // jaw
    d=blend(d,cone(p,{.112f,1.640f,0},{.131f,1.612f,0},.010f,.014f),.018f); // nose
    d=blend(d,cone(p,{0,1.50f,0},{.008f,1.60f,0},.056f,.056f),.03f);
    return d;
}

struct Weights {
    std::array<float,Bone::Count> value{};
    void add(int bone,float w) {value[std::size_t(bone)]+=w;}
};
// Splits a weight between two bones and the helper in the bend between them. t: -1..1
void hinge(Weights &w,int from,int helper,int to,float t,float amount)
{
    t=std::clamp(t,-1.f,1.f);
    const float middle=1-std::abs(t)*std::abs(t)*(3-2*std::abs(t));
    w.add(helper,amount*middle);w.add(t<0?from:to,amount*(1-middle));
}

void append(SkinMesh &mesh,const FieldMesh &part,Part kind,const std::function<void(const V &,Weights &,quint8 *)> &bind,bool mirror=false)
{
    const quint32 first=quint32(mesh.vertices.size());
    for(int i=0;i<part.positions.size();++i) {
        V p=part.positions[i],n=part.normals[i];
        if(mirror){p.setZ(-p.z());n.setZ(-n.z());}
        SkinVertex v{{p.x(),p.y(),p.z()},{n.x(),n.y(),n.z()},{0,0,0,0},{0,0,0,0},quint8(kind),{0,0,0}};
        Weights w;bind(p,w,v.region);
        int total=0;float kept=0;std::array<int,4> best{};
        for(int slot=0;slot<4;++slot) {
            int choice=0;for(int b=1;b<Bone::Count;++b)if(w.value[std::size_t(b)]>w.value[std::size_t(choice)])choice=b;
            best[std::size_t(slot)]=choice;v.bones[slot]=quint8(choice);v.weights[slot]=0;
            const float value=w.value[std::size_t(choice)];kept+=value;w.value[std::size_t(choice)]=-1;
            v.weights[slot]=quint8(std::clamp(value,0.f,1.f)*255);
        }
        for(int slot=0;slot<4;++slot){v.weights[slot]=quint8(std::lround(v.weights[slot]/std::max(kept,1e-4f)));total+=v.weights[slot];}
        v.weights[0]=quint8(v.weights[0]+255-total);
        mesh.vertices.append(v);
    }
    for(int i=0;i<part.indices.size();i+=3)
        mesh.indices<<first+part.indices[i]<<first+part.indices[i+(mirror?2:1)]<<first+part.indices[i+(mirror?1:2)];
}

void bindSuit(const V &point,Weights &w,quint8 *region)
{
    const bool right=point.z()>0;const V p(point.x(),point.y(),std::abs(point.z()));
    const float along=V::dotProduct(p-shoulder,armLine);
    const float nearArm=armField(p),nearBody=std::min(torsoField(p),legField(p));
    const float reach=step(-.055f,.085f,along),side=step(-.018f,.030f,nearBody-nearArm);
    const float arm=p.y()>.8f?reach*std::max(side,step(.10f,.16f,along)*step(-.03f,0,nearBody-nearArm)):0;
    if(arm>0)hinge(w,right?Bone::ArmR:Bone::ArmL,right?Bone::ElbowR:Bone::ElbowL,right?Bone::ForearmR:Bone::ForearmL,(along-Skeleton::upperArm)/.062f,arm);
    const float body=1-arm,y=p.y();
    const float leg=step(1.035f,.865f,y+.35f*std::max(0.f,p.x()*-.35f));
    if(body>0) {
        // Crotch: both legs share the fabric in the middle.
        const float share=step(-.045f,.045f,point.z());
        for(int i=0;i<2;++i) {
            const float part=body*(i?share:1-share);if(part<=0)continue;
            const int hip=i?Bone::HipR:Bone::HipL,thigh=i?Bone::ThighR:Bone::ThighL,knee=i?Bone::KneeR:Bone::KneeL,shin=i?Bone::ShinR:Bone::ShinL;
            if(y>.75f) {
                const float upper=part*leg;
                hinge(w,Bone::Pelvis,hip,thigh,leg*2-1,y<1.04f?part:0);
                if(y>=1.04f)w.add(Bone::Pelvis,part);
                Q_UNUSED(upper)
            } else hinge(w,thigh,knee,shin,(Skeleton::ankle+Skeleton::shin-y)/.085f,part);
        }
        if(y>1.02f) { // move the pelvis weight up the spine
            const float spine=w.value[Bone::Pelvis];w.value[Bone::Pelvis]=0;
            const float a=step(1.035f,1.16f,y),b=step(1.16f,1.31f,y),c=step(1.485f,1.55f,y);
            w.add(Bone::Pelvis,spine*(1-a));w.add(Bone::Lumbar,spine*a*(1-b));w.add(Bone::Chest,spine*a*b*(1-c));w.add(Bone::Head,spine*a*b*c);
        }
    }
    region[0]=quint8(arm*255);region[1]=quint8(step(.99f,.90f,y)*255);
}

void addSkis(SkinMesh &mesh)
{
    // Half width and height of the ski along its length, with the raised tip.
    struct Section {float x,half,bottom,thick;};
    QVector<Section> sections;
    const float tip=Skeleton::skiTip,tail=tip-Skeleton::skiLength;
    for(int i=0;i<=64;++i) {
        const float f=i/64.f,x=tail+(tip-tail)*f;
        const float front=std::max(0.f,(x-(tip-.34f))/.34f),back=std::max(0.f,(tail+.12f-x)/.12f);
        float half=.0545f-.0030f*std::sin(f*3.14159f);
        half*=std::sqrt(std::max(0.f,1-std::pow(std::max(0.f,(x-(tip-.17f))/.17f),2.6f)))*.94f+.06f;
        const float body=1-std::pow(std::abs(f-.46f)*1.75f,2.f);
        sections.append({x,half,.105f*front*front+.010f*back*back,.007f+.013f*std::max(0.f,body)});
    }
    for(int side=0;side<2;++side) {
        const quint8 bone=quint8(side?Bone::SkiR:Bone::SkiL);
        const auto vertex=[&](const V &p,const V &n,Part part){const V u=n.normalized();mesh.vertices.append({{p.x(),p.y(),p.z()},{u.x(),u.y(),u.z()},{bone,0,0,0},{255,0,0,0},quint8(part),{0,0,0}});return quint32(mesh.vertices.size()-1);};
        const quint32 first=quint32(mesh.vertices.size());constexpr int ring=10;
        for(int i=0;i<sections.size();++i) {
            const auto &s=sections[i];const auto &a=sections[std::max(0,i-1)],&b=sections[std::min(int(sections.size())-1,i+1)];
            const float rise=(b.bottom-a.bottom)/std::max(1e-4f,b.x-a.x);
            const float top=s.bottom+s.thick,h=s.half,bevel=std::min(.004f,s.thick*.4f);
            // top centre groove is painted; ring runs counter-clockwise seen from the tip
            const V profile[ring]{{s.x,top,-h+bevel},{s.x,top,h-bevel},{s.x,top,h-bevel},{s.x,top-bevel,h},{s.x,top-bevel,h},{s.x,s.bottom,h},{s.x,s.bottom,h},{s.x,s.bottom,-h},{s.x,s.bottom,-h},{s.x,top-bevel,-h}};
            const V normals[ring]{{-rise,1,0},{-rise,1,0},{0,1,1},{0,1,1},{0,0,1},{0,0,1},{rise,-1,0},{rise,-1,0},{0,0,-1},{0,0,-1}};
            for(int k=0;k<ring;++k)vertex(profile[k],normals[k],Ski);
        }
        for(int i=0;i+1<sections.size();++i)for(int k=0;k<ring;++k) {
            const quint32 a=first+quint32(i*ring+k),b=first+quint32(i*ring+(k+1)%ring),c=a+ring,d=b+ring;
            mesh.indices<<a<<b<<d<<a<<d<<c;
        }
        const auto block=[&](const V &c,const V &h) {
            const V x(h.x(),0,0),y(0,h.y(),0),z(0,0,h.z());
            const auto face=[&](const V &n,const V &u,const V &v){const quint32 k=vertex(c+n-u-v,n,Binding);vertex(c+n+u-v,n,Binding);vertex(c+n+u+v,n,Binding);vertex(c+n-u+v,n,Binding);mesh.indices<<k<<k+1<<k+2<<k<<k+2<<k+3;};
            face(x,-z,y);face(-x,z,y);face(y,x,-z);face(-y,x,z);face(z,x,y);face(-z,-x,y);
        };
        block({-.12f,.027f,0},{.175f,.006f,.034f});block({.030f,.044f,0},{.022f,.016f,.050f});
        block({.045f,.062f,.040f},{.012f,.016f,.006f});block({.045f,.062f,-.040f},{.012f,.016f,.006f});block({-.262f,.040f,0},{.018f,.014f,.030f});
        // Lever in front of the toe, wedge below the sole and the cords that hold the heel: one end
        // of them moves with the ski, the other one with the boot.
        block({.074f,.056f,0},{.016f,.004f,.011f});block({.092f,.061f,0},{.006f,.009f,.016f});block({-.045f,.036f,0},{.040f,.004f,.028f});
        const float foot=side?Skeleton::hipWidth:-Skeleton::hipWidth;const quint8 boot=quint8(side?Bone::BootR:Bone::BootL);
        const auto cord=[&](const V &low,const V &high,float radius,bool rubber) {
            constexpr int round=8;const quint32 k=quint32(mesh.vertices.size());
            for(int end=0;end<2;++end)for(int i=0;i<round;++i) {
                const float a=i*6.2831853f/round;const V n(std::cos(a),0,std::sin(a)),p=(end?high:low)+n*radius;
                mesh.vertices.append({{p.x(),p.y(),p.z()},{n.x(),n.y(),n.z()},{end?boot:bone,0,0,0},{255,0,0,0},quint8(Binding),{quint8(rubber?255:0),0,255}}); // the last one: hangs between the boot and the ski
            }
            for(quint32 i=0;i<round;++i){const quint32 j=(i+1)%round;mesh.indices<<k+i<<k+i+round<<k+j+round<<k+i<<k+j+round<<k+j;}
        };
        for(float z:{-.024f,.024f})cord({-.205f,.034f,z},{-.100f,.060f,foot+z*.9f},.0038f,true);
        cord({-.268f,.050f,0},{-.104f,.052f,foot},.0060f,false);
        // Clip at the heel, part of the boot.
        {
            const quint32 k=quint32(mesh.vertices.size());const V c(-.101f,.056f,foot),h(.010f,.013f,.032f);
            const V normals[]{{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
            for(const V &n:normals) {
                const V u=std::abs(n.y())>.5f?V(1,0,0):V(0,1,0),v=V::crossProduct(n,u);
                for(const auto &corner:{std::pair<float,float>{-1,-1},{1,-1},{1,1},{-1,1}}){const V p=c+(n+u*corner.first+v*corner.second)*h;mesh.vertices.append({{p.x(),p.y(),p.z()},{n.x(),n.y(),n.z()},{boot,0,0,0},{255,0,0,0},quint8(Binding),{0,0,0}});}
            }
            for(quint32 f=0;f<6;++f)mesh.indices<<k+f*4<<k+f*4+1<<k+f*4+2<<k+f*4<<k+f*4+2<<k+f*4+3;
        }
    }
}
}

SkinMesh buildSkier(float coarse)
{
    SkinMesh mesh;mesh.vertices.reserve(int(60000/(coarse*coarse)));mesh.indices.reserve(int(320000/(coarse*coarse)));
    append(mesh,polygonize(suitField,{-.20f,.20f,-.60f},{.20f,1.60f,.60f},.0125f*coarse),Suit,bindSuit);
    const auto rigid=[](int bone){return [bone](const V &,Weights &w,quint8 *){w.add(bone,1);};};
    const auto boot=polygonize(bootField,{-.15f,-.01f,-.01f},{.21f,.38f,.19f},.0075f*coarse);
    const auto bootOn=[](int foot,int shin){return [=](const V &p,Weights &w,quint8 *){const float up=step(.085f,.175f,p.y());w.add(foot,1-up);w.add(shin,up);};}; // the shaft follows the shin
    append(mesh,boot,Boot,bootOn(Bone::BootR,Bone::ShinR));append(mesh,boot,Boot,bootOn(Bone::BootL,Bone::ShinL),true);
    const auto glove=polygonize(gloveField,wrist+V(-.07f,-.18f,-.06f),wrist+V(.09f,.07f,.16f),.0050f*coarse);
    append(mesh,glove,Glove,rigid(Bone::HandR));append(mesh,glove,Glove,rigid(Bone::HandL),true);
    append(mesh,polygonize(helmetField,{-.19f,1.48f,-.15f},{.18f,1.82f,.15f},.0065f*coarse),Helmet,rigid(Bone::Head));
    append(mesh,polygonize(visorField,{.0f,1.57f,-.12f},{.17f,1.74f,.12f},.0045f*coarse),Visor,rigid(Bone::Head));
    append(mesh,polygonize(faceField,{-.10f,1.49f,-.11f},{.17f,1.78f,.11f},.0065f*coarse),Face,rigid(Bone::Head));
    addSkis(mesh);
    return mesh;
}

}
