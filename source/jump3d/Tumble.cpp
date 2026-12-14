#include "Tumble.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace Jump3D {
namespace {
constexpr double gravity=9.81,substep=1./960;

struct V {
    double x=0,y=0,z=0;
    V()=default;
    V(double x,double y,double z):x(x),y(y),z(z) {}
    explicit V(const QVector3D &v):x(v.x()),y(v.y()),z(v.z()) {}
    QVector3D single() const {return {float(x),float(y),float(z)};}
    V operator+(const V &o) const {return {x+o.x,y+o.y,z+o.z};}
    V operator-(const V &o) const {return {x-o.x,y-o.y,z-o.z};}
    V operator*(double f) const {return {x*f,y*f,z*f};}
    V &operator+=(const V &o) {x+=o.x;y+=o.y;z+=o.z;return *this;}
    V &operator-=(const V &o) {x-=o.x;y-=o.y;z-=o.z;return *this;}
    double dot(const V &o) const {return x*o.x+y*o.y+z*o.z;}
    V cross(const V &o) const {return {y*o.z-z*o.y,z*o.x-x*o.z,x*o.y-y*o.x};}
    double length() const {return std::sqrt(dot(*this));}
    V unit() const {const double l=length();return l>1e-9?*this*(1/l):V(0,1,0);}
};

quint64 scramble(quint64 x) {x+=0x9e3779b97f4a7c15ull;x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;x=(x^(x>>27))*0x94d049bb133111ebull;return x^(x>>31);}
double chance(quint64 seed,quint64 stream) {return double(scramble(scramble(seed)^scramble(stream*6151+29))>>11)/9007199254740992.0;}
double ease(double a,double b,double x) {x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);}

// The order of the joints is the order of BodyPoints.
enum {Waist,Neck,Head,HipL,HipR,ShoulderL,ShoulderR,ElbowL,ElbowR,WristL,WristR,KneeL,KneeR,AnkleL,AnkleR,ToeL,ToeR,Body,
    TipL=Body,TipR,TailL,TailR,TopL,TopR,All};
static_assert(All==BodyPoints::count);
constexpr double mass[All]{12,4,5,9,9,10,10,2.4,2.4,1.5,1.5,6,6,3,3,1.2,1.2,.8,.8,.8,.8,1.4,1.4};
constexpr double radius[All]{.115,.09,.125,.115,.115,.10,.10,.05,.05,.045,.045,.07,.07,.055,.055,.03,.03,.006,.006,.006,.006,.02,.02};

struct Frame3 {V front,up,right;V local(const V &v) const {return {v.dot(front),v.dot(up),v.dot(right)};}V world(const V &v) const {return front*v.x+up*v.y+right*v.z;}};

struct Solver {
    std::array<V,All> x,before,v;
    std::array<double,All> w{}; // inverse masses
    std::array<bool,2> worn{{true,true}};

    void distance(int a,int b,double length,double stiffness=1)
    {
        const V d=x[b]-x[a];const double l=d.length();if(l<1e-9)return;
        const V n=d*(stiffness*(l-length)/(l*(w[a]+w[b])));x[a]+=n*w[a];x[b]-=n*w[b];
    }
    void range(int a,int b,double least,double most,double stiffness=1)
    {
        const double l=(x[b]-x[a]).length();
        if(l<least)distance(a,b,least,stiffness);else if(l>most)distance(a,b,most,stiffness);
    }
    // Keeps the middle joint of a limb on the wanted side of the line between its ends.
    void bend(int a,int middle,int b,const V &direction,double least)
    {
        const double miss=least-(x[middle]-(x[a]+x[b])*.5).dot(direction);if(miss<=0)return;
        const double s=miss/(w[middle]+.25*(w[a]+w[b]));
        x[middle]+=direction*(s*w[middle]);x[a]-=direction*(s*.5*w[a]);x[b]-=direction*(s*.5*w[b]);
    }
    Frame3 pelvis() const {Frame3 f;const V right=x[HipR]-x[HipL];f.up=(x[Waist]-(x[HipL]+x[HipR])*.5).unit();f.front=f.up.cross(right).unit();f.right=f.front.cross(f.up);return f;}
    Frame3 chest() const {Frame3 f;const V right=x[ShoulderR]-x[ShoulderL];f.up=(x[Neck]-x[Waist]).unit();f.front=f.up.cross(right).unit();f.right=f.front.cross(f.up);return f;}
};

BodyPoints stored(const std::array<V,All> &x)
{
    BodyPoints p;auto *out=reinterpret_cast<QVector3D *>(&p);for(int i=0;i<All;++i)out[i]=x[std::size_t(i)].single();return p;
}
std::array<V,All> read(const BodyPoints &p)
{
    std::array<V,All> x;const auto *in=reinterpret_cast<const QVector3D *>(&p);for(int i=0;i<All;++i)x[std::size_t(i)]=V(in[i]);return x;
}
// What the muscles want, as offsets from the hips (legs) and the neck (arms, head) in body axes.
struct Intention {std::array<V,All> offset;};
Intention intention(const Pose &pose)
{
    const auto p=read(pointsOf(solvePose(pose,QVector3D())));Solver s;s.x=p;const Frame3 pelvis=s.pelvis(),chest=s.chest();
    Intention out;
    for(int i:{KneeL,AnkleL,ToeL})out.offset[i]=pelvis.local(p[i]-p[HipL]);
    for(int i:{KneeR,AnkleR,ToeR})out.offset[i]=pelvis.local(p[i]-p[HipR]);
    for(int i:{Head,ElbowL,ElbowR,WristL,WristR})out.offset[i]=chest.local(p[i]-p[Neck]);
    return out;
}
Pose limbs(double hip,double extension,double torso,double curve,double swing,double out,double elbow,double split=0)
{
    Pose p;p.lean=float(hip);p.extension=float(extension);p.torso=float(torso);p.curve=float(curve);p.head=float(torso-90);p.armSwing=float(swing);p.armOut=float(out);p.elbow=float(elbow);p.armSplit=float(split);p.spacing=.20f;return p;
}
}

void Tumble::build(const HillGeometry &hill,const SkierTransforms &first,const SkierTransforms &touch,double interval,double groundAngle,quint64 seed)
{
    m_frames.clear();m_contact=-1;
    Solver s;const auto earlier=read(pointsOf(first));s.x=read(pointsOf(touch));
    for(int i=0;i<All;++i){s.w[i]=1/mass[i];s.v[i]=(s.x[i]-earlier[i])*(1/interval);}
    const auto start=s.x;const auto apart=[&](int a,int b){return (start[std::size_t(b)]-start[std::size_t(a)]).length();};

    // The snow as a table: the profile is asked for twenty joints nearly a thousand times a second.
    constexpr double grid=.1;const double from=std::max(0.,s.x[Waist].x-6),end=hill.xEnd()-2.5;
    std::vector<double> snow;for(double x=from;x<hill.xEnd()+4;x+=grid)snow.push_back(hill.landingY(x));
    const auto ground=[&](double x,double &slope) {
        const double p=std::clamp((x-from)/grid,0.,double(snow.size())-2.001);const int i=int(p);
        slope=(snow[std::size_t(i)+1]-snow[std::size_t(i)])/grid;return snow[std::size_t(i)]+slope*(p-i)*grid;
    };

    // How it begins. Back: the weight stays behind and the skis run away. Side: an edge catches.
    // Forward: the tips dig in and the body goes over them.
    const double pick=chance(seed,1);const int kind=pick<.40?0:pick<.78?1:2;
    const double side=chance(seed,2)<.5?-1:1,power=.8+.5*chance(seed,3);
    {
        V centre;double total=0;for(int i=0;i<Body;++i){centre+=s.x[i]*mass[i];total+=mass[i];}centre=centre*(1/total);
        const V along(std::cos(groundAngle),-std::sin(groundAngle),0),right(0,0,1);
        // Rotation about the direction of travel, about the axis across it, and about the vertical one.
        const V turn=(kind==0?right*1.5+along*(.7*side):kind==1?along*(2.1*side)+right*.3:right*-2.1+along*(.8*side))*power+V(0,1,0)*(side*.5*chance(seed,4));
        for(int i=0;i<Body;++i)s.v[i]+=turn.cross(s.x[i]-centre);
    }
    const double release[2]{.35+.5*chance(seed,5),.6+1.5*chance(seed,6)};const int loose=chance(seed,7)<.5?0:1;const bool both=chance(seed,8)<.8;

    // Everything that keeps the body together: bones, the reach of the joints and the bindings.
    const auto hold=[&] {
        // Trunk and head.
        s.distance(HipL,HipR,2*Skeleton::hipWidth);s.distance(Waist,HipL,.1416);s.distance(Waist,HipR,.1416);
        s.distance(ShoulderL,ShoulderR,2*Skeleton::shoulderWidth);s.distance(Neck,Waist,.410);s.distance(Neck,ShoulderL,.2);s.distance(Neck,ShoulderR,.2);s.distance(Waist,ShoulderL,.3827);s.distance(Waist,ShoulderR,.3827);
        for(int i=0;i<2;++i){s.range(HipL+i,ShoulderL+i,.36,.50,.5);s.range(HipL+i,ShoulderR-i,.44,.56,.5);s.distance(HipL+i,ShoulderL+i,.449,.02);s.distance(HipL+i,ShoulderR-i,.5216,.02);s.range(Head,ShoulderL+i,.215,.335);}
        s.distance(Neck,Head,.13);s.range(Head,Waist,.46,.56);
        const V front=s.pelvis().front,lead=(front+s.pelvis().up*.5).unit();
        for(int i=0;i<2;++i) {
            const int other=1-i;
            s.distance(ShoulderL+i,ElbowL+i,Skeleton::upperArm);s.distance(ElbowL+i,WristL+i,Skeleton::forearm);s.range(ShoulderL+i,WristL+i,.23,.552);
            s.range(WristL+i,Head,.19,9);s.range(WristL+i,Waist,.20,9);s.range(ElbowL+i,Waist,.22,9);
            s.distance(HipL+i,KneeL+i,Skeleton::thigh);s.distance(KneeL+i,AnkleL+i,Skeleton::shin);s.range(HipL+i,AnkleL+i,.34,.868);
            s.range(KneeL+i,Waist,.30,9);s.range(KneeL+i,Neck,.40,9);s.bend(HipL+i,KneeL+i,AnkleL+i,lead,.004);
            // The thigh cannot go far behind the body.
            if(const double back=-.17-(s.x[KneeL+i]-s.x[HipL+i]).dot(front);back>0){const double f=back/(s.w[KneeL+i]+s.w[HipL+i]);s.x[KneeL+i]+=front*(f*s.w[KneeL+i]);s.x[HipL+i]-=front*(f*s.w[HipL+i]);}
            s.distance(AnkleL+i,ToeL+i,.2081);s.range(KneeL+i,ToeL+i,.47,.61);
            s.range(AnkleL+i,KneeL+other,.16,9);
            s.distance(TipL+i,TailL+i,Skeleton::skiLength);s.distance(TipL+i,TopL+i,apart(TipL+i,TopL+i));s.distance(TailL+i,TopL+i,apart(TailL+i,TopL+i));
            if(s.worn[std::size_t(i)]){s.distance(AnkleL+i,TopL+i,0);s.distance(ToeL+i,TipL+i,1.3705);s.distance(ToeL+i,TailL+i,1.0506);s.range(KneeL+i,TipL+i,1.18,1.75);}
        }
        s.range(KneeL,KneeR,.17,9);s.range(AnkleL,AnkleR,.17,9);
    };
    // The flight pose bends where the simple joints cannot: put the bones right first, without
    // giving the correction any speed. The difference fades away in the picture.
    for(int i=0;i<200;++i)hold();
    for(int i=0;i<All;++i)m_offset[std::size_t(i)]=(start[std::size_t(i)]-s.x[std::size_t(i)]).single();

    const double widths=1.2;
    // The reported place starts at the feet, as in the flight, and moves below the hips.
    const V behind=((s.x[ToeL]+s.x[ToeR])-(s.x[HipL]+s.x[HipR]))*.5;
    double resting=0;bool still=false;V seat,ahead(1,0,0);double lifted=0;
    constexpr int every=int(1/(substep*rate)+.5);constexpr int longest=int(26/substep);
    Intention wanted;double contact=0;
    for(int tick=0;tick<longest;++tick) {
        const double t=tick*substep,since=m_contact<0?0:t-m_contact,down=still?t-m_rest:0;
        Frame3 pelvis=s.pelvis(),chest=s.chest();
        V centre,speed;double total=0;for(int i=0;i<Body;++i){centre+=s.x[i]*mass[i];speed+=s.v[i]*mass[i];total+=mass[i];}centre=centre*(1/total);speed=speed*(1/total);

        // Muscles: first a fight for balance, then limbs spread to brake, finally only rest.
        if(tick%16==0) {
            const double wave=t*7.5+chance(seed,20)*6,fight=m_contact<0?1:std::max(0.,1-since*1.6),calm=ease(9,2,speed.length());
            Pose p=mix(limbs(112,.80,62,6,58+46*std::sin(wave),82,26,52*std::cos(wave*.8)),limbs(118,.78,70,10,70+12*std::sin(t*3.1),74,38,16*std::sin(t*2.3+side)),float(1-fight));
            p=mix(p,limbs(112,.86,78,6,42,58,30),float(calm));
            p.stagger=float((1-calm)*.30*std::sin(t*3.6+side));p.spacing=float(.20+.05*std::sin(t*2.6));
            wanted=intention(p);
        }
        const double legs=m_contact<0?std::max(5.,24-46*t):5.5,arms=m_contact<0?9:5.5;
        std::array<V,All> pull{};
        const auto steer=[&](int joint,int root,const Frame3 &frame,double strength,std::initializer_list<int> carriers) {
            const V a=(s.x[root]+frame.world(wanted.offset[std::size_t(joint)])-s.x[joint])*(strength*strength)-(s.v[joint]-s.v[root])*(1.1*strength);
            const V limited=a*std::min(1.,190/std::max(1.,a.length()));pull[std::size_t(joint)]+=limited;
            for(int c:carriers)pull[std::size_t(c)]-=limited*(mass[joint]/(mass[c]*double(carriers.size())));
        };
        const double effort=still?std::max(0.,1-down/.5):1;
        if(effort>0) {
            for(int i:{KneeL,AnkleL,ToeL})steer(i,HipL,pelvis,legs*effort,{HipL,HipR,Waist});
            for(int i:{KneeR,AnkleR,ToeR})steer(i,HipR,pelvis,legs*effort,{HipL,HipR,Waist});
            for(int i:{ElbowL,ElbowR,WristL,WristR})steer(i,Neck,chest,arms*effort,{ShoulderL,ShoulderR,Waist});
        }
        steer(Head,Neck,chest,14,{ShoulderL,ShoulderR});
        // Nobody stays on the face: while losing speed the athlete turns on the back or the side.
        const double righting=m_contact<0?0:ease(.5,1.5,since)*(still?0:1)*(3.5+9*ease(8,2,speed.length()));
        V roll=chest.front.cross(V(0,1,0));if(roll.length()<.1 && chest.front.y<0)roll=chest.up*side;
        // Rotation of the body as a whole, kept apart from the movement of the limbs.
        V spin;double a11=0,a22=0,a33=0,a12=0,a13=0,a23=0;
        for(int i=0;i<Body;++i) {
            const V r=s.x[i]-centre;spin+=r.cross(s.v[i]-speed)*mass[i];
            a11+=mass[i]*(r.y*r.y+r.z*r.z);a22+=mass[i]*(r.x*r.x+r.z*r.z);a33+=mass[i]*(r.x*r.x+r.y*r.y);a12-=mass[i]*r.x*r.y;a13-=mass[i]*r.x*r.z;a23-=mass[i]*r.y*r.z;
        }
        const double b11=a22*a33-a23*a23,b12=a13*a23-a12*a33,b13=a12*a23-a13*a22,determinant=a11*b11+a12*b12+a13*b13;
        V turning;if(determinant>1e-6)turning=V((b11*spin.x+b12*spin.y+b13*spin.z),(b12*spin.x+(a11*a33-a13*a13)*spin.y+(a12*a13-a11*a23)*spin.z),(b13*spin.x+(a12*a13-a11*a23)*spin.y+(a11*a22-a12*a12)*spin.z))*(1/determinant);
        const double tone=still?7:m_contact<0?2.5:4.2,brakeTurn=std::max(0.,turning.length()-8)*.9; // nobody spins like a propeller

        // Sitting up once everything has stopped.
        const double rise=still?ease(.6,1.9,down):0;
        std::array<V,All> sit{};
        if(rise>0) {
            if(lifted==0) {
                lifted=1;seat=(s.x[HipL]+s.x[HipR])*.5;ahead=(s.x[AnkleL]+s.x[AnkleR]+s.x[KneeL]+s.x[KneeR])*.25-seat;
                if(std::hypot(ahead.x,ahead.z)<.2)ahead=seat-s.x[Neck];
                ahead.y=0;ahead=ahead.unit();
            }
            const V right=V(-ahead.z,0,ahead.x);const double hello=ease(2.3,3.0,down),hand=.13*std::sin((down-2.6)*6.2)*hello;
            const auto spot=[&](double f,double u,double r){V p=seat+ahead*f+right*r;double slope;p.y=ground(p.x,slope)+u;return p;};
            sit[Waist]=spot(-.03,.225,0);sit[Neck]=spot(-.09,.63,0);sit[Head]=spot(-.08,.76,0);
            for(int i=0;i<2;++i) {
                const double r=i?1:-1;const bool waving=(i?1:-1)==int(side);
                sit[HipL+i]=spot(0,.12,.095*r);sit[ShoulderL+i]=spot(-.075,.555,.185*r);
                sit[KneeL+i]=spot(.36,.37,.17*r);sit[AnkleL+i]=spot(.72,.155,.19*r);sit[ToeL+i]=spot(.89,.035,.20*r);
                const V restElbow=spot(-.24,.33,.30*r),restWrist=spot(-.34,.06,.36*r),highElbow=spot(.02,.74,(.38+.4*hand)*r),highWrist=spot(.06,.99,(.36+1.6*hand)*r);
                sit[ElbowL+i]=waving?restElbow*(1-hello)+highElbow*hello:restElbow;sit[WristL+i]=waving?restWrist*(1-hello)+highWrist*hello:restWrist;
            }
        }
        for(int i=0;i<All;++i) {
            V a=pull[std::size_t(i)]+V(0,-gravity,0);
            if(i<Body) {
                a-=s.v[i]*(.0026*s.v[i].length());
                a+=(speed+turning.cross(s.x[i]-centre)-s.v[i])*tone;
                if(brakeTurn>0)a-=turning.cross(s.x[i]-centre)*brakeTurn;
                if(righting>0 && i<KneeL)a+=roll.cross(s.x[i]-centre)*righting;
                if(rise>0) {
                    const double strength=9*rise;a=a*(1-rise)+(sit[std::size_t(i)]-s.x[i])*(strength*strength)-s.v[i]*(1.7*strength);
                } else if(still)a-=s.v[i]*6;
            }
            s.v[i]+=a*substep;
            const double v=s.v[i].length();if(v>48)s.v[i]=s.v[i]*(48/v);
            s.before[i]=s.x[i];s.x[i]+=s.v[i]*substep;
        }
        // Bindings open once the body has hit the snow: first one ski, usually the other as well.
        if(m_contact>=0)for(int i=0;i<2;++i)if(s.worn[std::size_t(i)] && !still && since>release[i==loose?0:1] && (i==loose || both)) {
            s.worn[std::size_t(i)]=false;const double r=i?1:-1;
            s.v[std::size_t(TipL+i)]+=V(.4,1.2+1.4*chance(seed,30+i),r*(1+1.6*chance(seed,32+i)));s.v[std::size_t(TailL+i)]+=V(0,.5+chance(seed,34+i),-r*chance(seed,36+i));s.v[std::size_t(TopL+i)]+=V(0,.8,r*.6);
        }

        double touched=0;
        for(int pass=0;pass<2;++pass) {
            hold();
            // Snow: everything stays above it and rubs against it.
            for(int i=0;i<All;++i) {
                double slope;const double level=ground(s.x[i].x,slope),flat=1/std::sqrt(1+slope*slope);const V normal(-slope*flat,flat,0);
                const double depth=(level+radius[i]/flat-s.x[i].y)*flat;
                // Boards beside the hill and at the end of the outrun.
                const double half=hill.widthAt(std::max(0.,s.x[i].x))*.5-widths;
                if(std::abs(s.x[i].z)>half)s.x[i].z=std::copysign(half,s.x[i].z);
                if(s.x[i].x>end)s.x[i].x=end;
                if(depth<=0)continue;
                s.x[i]+=normal*depth;
                V slide=s.x[i]-s.before[i];slide-=normal*slide.dot(normal);const double path=slide.length();if(path<1e-12)continue;
                const bool outrun=s.x[i].x>hill.xU()-12;
                if(i<Body) {
                    const double rub=((outrun?.62:.36)+(i==Head||i==Neck?-.1:0))*depth*(still?2:1);
                    s.x[i]-=slide*std::min(1.,rub/path);
                    if(i<KneeL || i==KneeL || i==KneeR)touched+=depth/substep*mass[i]/total;
                    if(m_contact<0 && i<ElbowL && t>.05)m_contact=t;
                } else {
                    const int ski=(i-Body)%2;const V axis=(s.x[TipL+ski]-s.x[TailL+ski]).unit();const double forward=slide.dot(axis);const V across=slide-axis*forward;
                    const bool worn=s.worn[std::size_t(ski)];
                    // Digging tips start the fall over the front, a catching edge the one to the side.
                    const bool caught=m_contact<0 && t<.40 && (kind==2?i<TailL:kind==1 && ski==(side>0?1:0));
                    const double run=(caught?(kind==2?1.1:.35):worn?.07:outrun?.50:.28)*depth,edge=(caught?1.3:worn?.35:outrun?.55:.32)*depth;
                    s.x[i]-=axis*(forward*std::min(1.,run/std::max(1e-12,std::abs(forward))));const double l=across.length();if(l>1e-12)s.x[i]-=across*std::min(1.,edge/l);
                }
            }
        }
        for(int i=0;i<All;++i)s.v[i]=(s.x[i]-s.before[i])*(1/substep);
        contact+=(std::min(1.,touched/substep/gravity)-contact)*substep/.06; // 1: the snow carries the whole weight, or stops a blow

        if(tick%every==0) {
            Stored f;f.points=stored(s.x);const V hip=(s.x[HipL]+s.x[HipR])*.5+behind*(1-ease(0,1.2,t));double slope;
            f.position=QVector3D(float(hip.x),float(ground(hip.x,slope)),float(hip.z));f.speed=float(std::hypot(speed.x,speed.y,speed.z));f.contact=float(contact);
            m_frames.append(f);
        }
        if(!still) {
            resting=speed.length()<.45?resting+substep:0;
            if((resting>.25 && (chest.front.y>.15 || resting>2.5)) || t>19){still=true;m_rest=t;}
        } else if(down>5)break;
    }
    if(m_contact<0)m_contact=0;
}

Tumble::Motion Tumble::motion(double seconds) const
{
    if(m_frames.isEmpty())return {};
    const double at=std::clamp(seconds*rate,0.,double(m_frames.size()-1));const int i=std::min(int(at),int(m_frames.size())-1),next=std::min(i+1,int(m_frames.size())-1);const float f=float(at-i);
    const auto &a=m_frames[i],&b=m_frames[next];
    return {a.position+(b.position-a.position)*f,a.speed+(b.speed-a.speed)*f,a.contact+(b.contact-a.contact)*f};
}

SkierTransforms Tumble::at(double seconds) const
{
    if(m_frames.isEmpty())return {};
    const double at=std::clamp(seconds*rate,0.,double(m_frames.size()-1));const int i=std::min(int(at),int(m_frames.size())-1),next=std::min(i+1,int(m_frames.size())-1);const float f=float(at-i);
    BodyPoints p;auto *out=reinterpret_cast<QVector3D *>(&p);
    const auto *a=reinterpret_cast<const QVector3D *>(&m_frames[i].points),*b=reinterpret_cast<const QVector3D *>(&m_frames[next].points);
    const float settling=float(1-ease(0,.14,seconds));
    for(int n=0;n<BodyPoints::count;++n)out[n]=a[n]+(b[n]-a[n])*f+m_offset[std::size_t(n)]*settling;
    return assemble(p);
}

}
