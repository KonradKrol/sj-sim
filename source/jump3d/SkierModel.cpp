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

// A limb of the suit: a tube that can be deeper than it is wide.
float tube(const V &p,const V &a,const V &b,float ra,float rb,float deep)
{
    const auto flat=[&](const V &v){return V(v.x()/deep,v.y(),v.z());};
    return cone(flat(p),flat(a),flat(b),ra,rb)*std::min(1.f,deep);
}

// Jumpers are light and their suit is one size too big: the fabric hangs from the shoulders and
// the hips in plain surfaces, no muscle shows through it.
float torsoField(const V &point)
{
    constexpr float slim=.95f;const V p(point.x()/slim,point.y(),point.z()/slim);
    float d=tube(p,{-.002f,.955f,0},{-.002f,1.16f,0},.126f,.112f,.66f);
    d=blend(d,ellipsoid(p,{-.006f,1.285f,0},{.092f,.185f,.140f}),.09f);
    // Shoulders slope down from the neck.
    d=blend(d,cone(p,{-.010f,1.418f,.03f},{-.006f,1.414f,.154f},.055f,.042f),.06f);
    d=blend(d,cone(p,{-.020f,1.492f,.020f},{-.014f,1.434f,.126f},.036f,.028f),.05f);
    // The seat: the fabric falls from the back to the thighs like a curtain, flat and as wide as the hips.
    d=blend(d,roundBox(p,{-.025f,.940f,0},{.0495f,.165f,.113f},.046f),.06f);
    // Low crotch.
    d=blend(d,ellipsoid(p,{.003f,.885f,0},{.055f,.079f,.072f}),.05f);
    d=blend(d,cone(p,{-.008f,1.43f,0},{.012f,1.532f,0},.055f,.053f),.035f);
    return d*slim;
}
float armField(const V &p)
{
    return blend(cone(p,shoulder+V(0,-.012f,.002f),elbow,.0405f,.0367f),cone(p,elbow,wrist+armLine*.004f,.0367f,.0348f),.004f);
}
// One plain tube from the hip to the cuff. Joining shorter pieces would leave a ring at every joint.
float legField(const V &p)
{
    const float y=p.y(),thigh=step(.40f,.93f,y),cuff=step(.40f,.14f,y); // the cuff hangs behind the calf down to the heel
    const float radius=.0493f+.0117f*thigh+.0072f*cuff,deep=1.07f+.10f*cuff;
    const float x=.004f-.006f*step(.60f,.95f,y)-.032f*step(.56f,.12f,y),z=Skeleton::hipWidth-.009f*step(.60f,.95f,y);
    return std::hypot((p.x()-x)/deep,p.z()-z,std::max({0.f,y-.945f,.12f-y}))-radius;
}
// Few and large folds, where the spare fabric has to go.
float folds(const V &p)
{
    const float back=step(.02f,-.05f,p.x());
    const float knee=std::exp(-std::pow((p.y()-.54f)/.055f,2))*back,seat=std::exp(-std::pow((p.y()-.80f)/.035f,2))*back,ankle=std::exp(-std::pow((p.y()-.235f)/.035f,2));
    const float wave=std::sin(p.y()*74+p.z()*9);
    const float along=V::dotProduct(p-elbow,armLine),joint=std::exp(-along*along/.0035f)*(p.z()>.25f?1.f:0.f);
    return (knee*.0010f+ankle*.0012f)*wave+seat*.0026f+joint*.0014f*std::sin(along*95+p.x()*12);
}
float suitBody(const V &point)
{
    const V p(point.x(),point.y(),std::abs(point.z()));
    const float d=blend(torsoField(p),armField(p),.048f);
    return blend(d,legField(p),.05f)-.008f;
}
float suitField(const V &point)
{
    const V p(point.x(),point.y(),std::abs(point.z()));
    const float cuff=.150f+.42f*std::max(0.f,p.x()+.02f)-p.y(); // low at the heel, open above the instep
    return std::max(suitBody(p)+folds(p),cuff);
}
float bootField(const V &p) // right boot, ankle at (0,.12,.095)
{
    const float z=Skeleton::hipWidth;const V q((p.x()-.02f),p.y(),(p.z()-z)*1.12f);
    float d=cone(q,{-.045f,.058f,0},{.105f,.047f,0},.054f,.044f);
    d=blend(d,cone(q,{-.028f,.10f,0},{-.024f,.228f,0},.051f,.042f),.045f);
    d=blend(d,roundBox(q,{.020f,.014f,0},{.150f,.014f,.047f},.010f),.012f);
    
    // Buckles and the stiff spoiler at the back of the shaft.
    for(float y:{.105f,.140f})d=blend(d,roundBox(q,{.022f,y,.006f},{.016f,.0065f,.052f},.005f),.006f);
        d=blend(d,cone(q,{.030f,.098f,0},{.004f,.205f,0},.021f,.016f),.012f); // tongue
    return blend(d,roundBox(q,{-.073f,.140f,0},{.009f,.036f,.026f},.008f),.02f);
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
        // The relaxed ring and little fingers curl farther into the palm.
        const float curl=.011f+.0035f*i,len=size[i]-.095f;
        const V knuckle=at(.095f,spread[i],.005f),middle=at(.095f+.49f*len,spread[i]*1.05f,.004f);
        const V last=at(.095f+.80f*len,spread[i]*1.04f,.002f-.38f*curl),tip=at(size[i]-.001f*i,spread[i]*.99f,-curl);
        float finger=blend(cone(p,knuckle,middle,.014f,.0128f),cone(p,middle,last,.0128f,.0115f),.002f);
        finger=blend(finger,cone(p,last,tip,.0115f,.0104f),.002f);
        d=blend(d,finger,.0045f);
    }
    return blend(d,blend(cone(p,at(.03f,.038f,-.006f),at(.075f,.060f,-.018f),.018f,.0150f),cone(p,at(.075f,.060f,-.018f),at(.115f,.062f,-.028f),.0150f,.0125f),.006f),.014f);
}
const V neckBase(.010f,1.545f,0);
constexpr float headScale=.93f;
V headPoint(const V &p) {return neckBase+(p-neckBase)/headScale;}
// Egg-shaped shell that covers the forehead, the ears and the nape.
float shellField(const V &p)
{
    float d=ellipsoid(p,{.004f,1.668f,0},{.150f,.136f,.119f});
    d=blend(d,ellipsoid(p,{-.050f,1.632f,0},{.102f,.112f,.104f}),.06f);
    return blend(d,ellipsoid(p,{-.004f,1.602f,p.z()>0?.068f:-.068f},{.070f,.074f,.046f}),.05f);
}
float helmetField(const V &point)
{
    const V p=headPoint(point);
    float d=shellField(p);
    d=carve(d,roundBox(p,{.240f,1.560f,0},{.190f,.148f,.200f},.052f),.016f); // the opening, straight through
    d=carve(d,ellipsoid(p,{.000f,1.650f,0},{.126f,.118f,.096f}),.010f);
    d=std::max(d,1.540f+.16f*std::max(0.f,-p.x())-p.y()); // lower edge, higher at the nape
    // A shallow ridge runs back from the forehead on both sides of the crown.
    const float z=std::abs(p.z())-.046f;
    return d-.0030f*std::exp(-z*z/.00010f)*step(1.71f,1.76f,p.y());
}
// Outline of the goggles seen from the front, with room for the nose: below zero inside.
float goggles(const V &p)
{
    const float z=std::abs(p.z()),y=p.y()-1.6520f;constexpr float r=.034f;
    const float qz=z-.086f+r,qy=std::abs(y)-.0455f+r;
    const float box=std::hypot(std::max(qz,0.f),std::max(qy,0.f))+std::min(std::max(qz,qy),0.f)-r;
    return carve(box,std::hypot(p.z(),y+.064f)-.032f,.018f);
}
float lensSurface(const V &p) {return ellipsoid(p,{.030f,1.655f,0},{.122f,.190f,.112f});}
float lensField(const V &point)
{
    const V p=headPoint(point);
    return std::max({std::abs(lensSurface(p)+.002f)-.005f,goggles(p),.02f-p.x()});
}
// Thick frame around the lens and the strap that runs over the helmet.
float frameField(const V &point)
{
    const V p=headPoint(point);const float out=lensSurface(p),edge=goggles(p);
    const float a=std::max(std::abs(out+.004f)-.0075f,0.f),b=std::max(std::abs(edge-.002f)-.0035f,0.f);
    const float frame=std::max(std::hypot(a,b)-.0050f,.02f-p.x());
    const float width=.0185f-.004f*step(.0f,-.12f,p.x());
    const float strap=std::max({std::abs(shellField(p)+.004f)-.0085f,std::abs(p.y()-1.655f-.05f*std::min(0.f,p.x()))-width,p.x()-.100f});
    return blend(frame,strap,.006f);
}
float faceField(const V &point)
{
    const V p=headPoint(point);const V q(p.x(),p.y(),std::abs(p.z()));
    float d=ellipsoid(p,{.012f,1.650f,0},{.096f,.112f,.078f});
    d=blend(d,ellipsoid(p,{.040f,1.585f,0},{.066f,.062f,.058f}),.04f); // jaw
    d=blend(d,ellipsoid(p,{.088f,1.546f,0},{.020f,.017f,.024f}),.025f); // chin
    d=blend(d,ellipsoid(q,{.070f,1.618f,.036f},{.026f,.022f,.024f}),.025f); // cheeks
    d=blend(d,cone(p,{.104f,1.650f,0},{.130f,1.612f,0},.009f,.0125f),.014f); // nose
    d=blend(d,ellipsoid(q,{.117f,1.608f,.011f},{.011f,.008f,.008f}),.010f);
    d=blend(d,ellipsoid(p,{.103f,1.5865f,0},{.012f,.0065f,.024f}),.008f); // lips
    d=blend(d,ellipsoid(p,{.100f,1.5745f,0},{.012f,.0070f,.021f}),.008f);
    return blend(d,cone(p,{0,1.49f,0},{.004f,1.60f,0},.054f,.056f),.03f);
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

// The bib: a loose vest worn over the suit, with a deep neck and wide openings for the arms.
// Positive inside the fabric.
float vestCut(const V &p)
{
    const float z=std::abs(p.z()),front=step(-.02f,.02f,p.x());
    const float neck=std::hypot(z/.084f,std::min(0.f,p.y()-1.500f)/(.095f*front+.048f*(1-front)))-1; // and nothing higher up the neck
    const float arm=std::hypot(std::min(0.f,z-.196f)/.062f,(p.y()-1.372f)/.118f)-1; // everything beyond belongs to the arm
    return std::min(neck*.06f,arm*.06f);
}
void addVest(SkinMesh &mesh,float coarse)
{
    const int around=int(112/coarse)/4*4,rows=int(64/coarse);
    constexpr float hem=1.062f,turn=1.335f,gap=.0085f;
    struct Point {V p,n;float cut;int id;};QVector<Point> points((around+1)*(rows+1));
    for(int j=0;j<=rows;++j)for(int i=0;i<=around;++i) {
        // Rays from the spine: level up to the armpits, then rising over the shoulders.
        const float h=hem+j*.496f/rows,up=std::max(0.f,h-turn)/.150f,a=i*6.2831853f/around;
        const V from(-.006f,std::min(h,turn),0),way(std::cos(a)*std::cos(up),std::sin(up),std::sin(a)*std::cos(up));
        const float spare=gap+.012f*step(1.20f,hem,h)*(.55f+.45f*std::cos(2*a))+.0022f*std::sin(a*5+h*19)*step(1.30f,1.10f,h);
        const auto surface=[&](const V &q){const V m(q.x(),q.y(),std::abs(q.z()));return blend(torsoField(m),cone(m,shoulder+V(0,-.012f,.002f),shoulder+armLine*.05f,.0405f,.0396f),.048f)-.008f;};
        float t=.32f;for(int k=0;k<40;++k){const float d=surface(from+way*t)-spare;t-=d*.9f;if(std::abs(d)<1e-5f)break;}
        points[j*(around+1)+i]={from+way*t,{},0,-1};
    }
    const auto at=[&](int i,int j)->Point &{return points[std::clamp(j,0,rows)*(around+1)+(i+around)%around];};
    for(int j=0;j<=rows;++j)for(int i=0;i<=around;++i){auto &v=points[j*(around+1)+i];v.n=V::crossProduct(at(i,j+1).p-at(i,j-1).p,at(i+1,j).p-at(i-1,j).p).normalized();v.cut=vestCut(v.p);}
    FieldMesh sheet;
    const auto add=[&](const V &p,const V &n){sheet.positions.append(p);sheet.normals.append(n);return quint32(sheet.positions.size()-1);};
    const auto corner=[&](Point &v){if(v.id<0)v.id=int(add(v.p,v.n));return quint32(v.id);};
    const auto triangle=[&](Point &a,Point &b,Point &c) {
        Point *corners[3]{&a,&b,&c};QVector<quint32> kept;QVector<Point> edge;
        for(int k=0;k<3;++k) {
            Point &u=*corners[k],&v=*corners[(k+1)%3];if(u.cut>=0)kept.append(corner(u));
            if((u.cut>=0)!=(v.cut>=0)){const float f=u.cut/(u.cut-v.cut);const Point m{u.p+(v.p-u.p)*f,(u.n+(v.n-u.n)*f).normalized(),0,-1};kept.append(add(m.p,m.n));edge.append(m);}
        }
        if(kept.size()<3)return;
        for(int k=2;k<kept.size();++k)sheet.indices<<kept[0]<<kept[k-1]<<kept[k];
        // The fabric has an edge: it turns in towards the suit.
        if(edge.size()==2) {
            const quint32 k=add(edge[0].p,edge[0].n);add(edge[1].p,edge[1].n);add(edge[1].p-edge[1].n*.010f,edge[1].n);add(edge[0].p-edge[0].n*.010f,edge[0].n);
            sheet.indices<<k<<k+1<<k+2<<k<<k+2<<k+3<<k<<k+2<<k+1<<k<<k+3<<k+2;
        }
    };
    for(int j=0;j<rows;++j)for(int i=0;i<around;++i) {
        Point &a=at(i,j),&b=at(i+1,j),&c=at(i+1,j+1),&d=at(i,j+1);
        triangle(a,c,b);triangle(a,d,c);
        if(!j){const V up(0,.002f,0);const quint32 k=add(a.p,a.n);add(b.p,b.n);add(b.p-b.n*.018f+up,b.n);add(a.p-a.n*.018f+up,a.n);sheet.indices<<k<<k+1<<k+2<<k<<k+2<<k+3<<k<<k+2<<k+1<<k<<k+3<<k+2;}
    }
    append(mesh,sheet,Vest,[](const V &p,Weights &w,quint8 *region){bindSuit(p,w,region);region[0]=region[1]=0;});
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
    append(mesh,polygonize(suitField,{-.20f,.10f,-.60f},{.20f,1.60f,.60f},.0115f*coarse),Suit,bindSuit);
    addVest(mesh,coarse);
    const auto rigid=[](int bone){return [bone](const V &,Weights &w,quint8 *){w.add(bone,1);};};
    const auto boot=polygonize(bootField,{-.15f,-.01f,-.01f},{.21f,.38f,.19f},.0075f*coarse);
    const auto bootOn=[](int foot,int shin){return [=](const V &p,Weights &w,quint8 *){const float up=step(.085f,.175f,p.y());w.add(foot,1-up);w.add(shin,up);};}; // the shaft follows the shin
    append(mesh,boot,Boot,bootOn(Bone::BootR,Bone::ShinR));append(mesh,boot,Boot,bootOn(Bone::BootL,Bone::ShinL),true);
    const auto glove=polygonize(gloveField,wrist+V(-.07f,-.18f,-.06f),wrist+V(.09f,.07f,.16f),.0042f*coarse);
    append(mesh,glove,Glove,rigid(Bone::HandR));append(mesh,glove,Glove,rigid(Bone::HandL),true);
    append(mesh,polygonize(helmetField,{-.19f,1.48f,-.15f},{.18f,1.82f,.15f},.0050f*coarse),Helmet,rigid(Bone::Head));
    append(mesh,polygonize(lensField,{.0f,1.57f,-.12f},{.18f,1.74f,.12f},.0045f*coarse),Visor,rigid(Bone::Head));
    append(mesh,polygonize(frameField,{-.17f,1.57f,-.14f},{.18f,1.74f,.14f},.0042f*coarse),Strap,rigid(Bone::Head));
    append(mesh,polygonize(faceField,{-.10f,1.47f,-.11f},{.17f,1.78f,.11f},.0050f*coarse),Face,rigid(Bone::Head));
    addSkis(mesh);
    return mesh;
}

}
