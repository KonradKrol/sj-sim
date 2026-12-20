#include "Ceremony.h"
#include "Crowd.h"
#include <QFont>
#include <QPainter>
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
using V=QVector3D;
float chance(quint32 seed,quint32 index) // 0..1, always the same for the same numbers
{
    quint32 h=seed*0x9E3779B1u^index*0x85EBCA77u;h^=h>>15;h*=0x2C1B3C6Du;h^=h>>12;h*=0x297A2D39u;h^=h>>15;return float(h>>8)/float(1<<24);
}
double ease(double a,double b,double x) {x=std::clamp((x-a)/(b-a),0.,1.);return x*x*(3-2*x);}
void put(QVector<float> &out,const V &p,float size,const V &velocity,int tint,float opacity)
{
    if(opacity<=.004f)return;
    out<<p.x()<<p.y()<<p.z()<<size<<velocity.x()<<velocity.y()<<velocity.z()<<-(float(tint)+std::clamp(opacity,0.f,1.f)*.98f+.01f);
}
constexpr float gravity=3.4f,drag=1.35f; // glowing sparks are light and stop quickly in the air
constexpr double burstLife=2.6,climb=1.15;
}

Ceremony::Ceremony(const Celebration &c,const HillGeometry &hill,const HillScene &scene):m_seed(c.seed),m_scene(&scene)
{
    int together=1;for(const auto &s:c.steps)together=std::max(together,int(s.numbers.size()));
    const float person=together>1?1.12f:1.60f,depth=together>1?1.25f:1.15f;
    // In the middle of the outrun, with room for the camera on its lower side.
    const float end=float(hill.xEnd()),foot=float(hill.xU());
    const float x=foot+std::clamp((end-foot)*.42f,8.f,std::max(8.f,end-foot-20.f));
    m_room=std::clamp(end-1.5f-x,8.f,27.f);
    float base=scene.height(x,0);// Some outruns climb: the steps stand on the highest ground below them and reach down to the rest.
    for(float z:{-6.f,-3.f,0.f,3.f,6.f})for(float dx:{-1.f,-.5f,.5f,1.f})base=std::max(base,scene.height(x+dx*depth*.55f,z));
    m_base=base;

    // Boards with the place and the medal, painted once for every step.
    m_lettering=QImage(1024,256,QImage::Format_RGBA8888);m_lettering.fill(QColor("#0d2038"));
    QPainter p(&m_lettering);p.setRenderHints(QPainter::Antialiasing|QPainter::TextAntialiasing);
    const QColor medal[3]{QColor("#f0c64a"),QColor("#c9d3df"),QColor("#c98748")};QFont font("Barlow Condensed");font.setWeight(QFont::Black);
    for(int i=0;i<3;++i) {
        const QRect area(i*256,0,256,256);p.fillRect(area,QColor("#12305c"));p.fillRect(area.adjusted(0,0,0,-236),medal[i]);
        font.setPixelSize(230);p.setFont(font);p.setPen(QColor("#f4f8ff"));p.drawText(area.adjusted(0,16,0,0),Qt::AlignCenter,QString::number(i+1));
    }
    p.end();
    const auto area=[](const QRect &r,QVector2D &a,QVector2D &b){a=QVector2D((r.left()+1)/1024.f,(r.top()+1)/256.f);b=QVector2D((r.left()+r.width()-1)/1024.f,(r.top()+r.height()-1)/256.f);};

    // The winner in the middle, the second on the right hand, as seen from the steps.
    const float heights[3]{.92f,.64f,.42f};
    const Surface side{.071f,.188f,.361f,1,.5f,.1f},top{.72f,.77f,.84f,1,.75f,0},sign{1,1,1,1,.55f,0,0,1},edge{.82f,.92f,.45f,1,.5f,0};
    QVector<float> width,middle;for(const auto &s:c.steps)width.append(std::max(1.f,float(s.numbers.size()))*person+(s.numbers.size()>1?.35f:.0f));
    for(int i=0;i<c.steps.size();++i)middle.append(i==0?0:i==1?(width[0]+width[1])*.5f:i==2?-(width[0]+width[2])*.5f:0);
    float left=0,right=0;
    for(int i=0;i<c.steps.size() && i<3;++i) {
        const auto &s=c.steps[i];const int place=std::clamp(s.place,1,3);const float h=heights[place-1],w=width[i]*.5f,z=middle[i],up=base+h;
        m_podium.box({x,up-h*.5f-.4f,z},{depth*.5f,0,0},{0,h*.5f+.4f,0},{0,0,w-.012f},side);
        m_podium.box({x,up+.012f,z},{depth*.5f,0,0},{0,.012f,0},{0,0,w-.012f},top);
        m_podium.box({x+depth*.5f+.006f,up-.035f,z},{.006f,0,0},{0,.045f,0},{0,0,w-.012f},edge);
        const float size=std::min(h-.13f,.66f),low=base+std::max(.02f,(h-.10f-size)*.5f),f=x+depth*.5f+.016f;QVector2D a,b;area({(place-1)*256,0,256,256},a,b);
        // Seen from below the hill the picture runs from the right to the left of the steps.
        m_podium.quad({f,low,z+size*.5f},{f,low,z-size*.5f},{f,low+size,z-size*.5f},{f,low+size,z+size*.5f},sign,a,b);
        left=std::min(left,z-w);right=std::max(right,z+w);
        const int people=std::max(1,int(s.numbers.size()));
        for(int n=0;n<s.numbers.size();++n)m_figures.append({V(x+.08f,up+.024f,z+(people>1?((people-1)*.5f-n)*person:0)),c.seed*131u+quint32(i*17+n*7+3),place,s.numbers[n],c.outfits.value(s.numbers[n])});
    }
    m_breadth=right-left;m_centre=V(x,base+1.2f,(left+right)*.5f);m_radius=std::max(3.4f,m_breadth*.5f+1.7f);
    // Masts behind the podium, the winner's flag highest.
    const int count=std::min<int>(6,std::min(c.flags.size(),c.places.size()));QVector<int> order; // from the left to the right of the steps
    for(int i=0;i<count;++i)order.append(i);
    std::stable_sort(order.begin(),order.end(),[&](int a,int b){const auto at=[&](int i){const int p=c.places[i];return p==1?0.f:p==2?1.f+i*.01f:-1.f-i*.01f;};return at(a)<at(b);});
    const Surface pole{.86f,.89f,.93f,1,.35f,.6f};const float apart=2.75f;
    for(int n=0;n<order.size();++n) {
        const int i=order[n],place=std::clamp(c.places[i],1,3);const float z=m_centre.z()+(n-(order.size()-1)*.5f)*apart+.9f,px=x-3.4f,ground=scene.height(px,z),h=place==1?7.2f:place==2?6.5f:6.0f;
        m_podium.tube({px,ground-.4f,z},{px,ground+h,z},.045f,.030f,8,pole);m_podium.tube({px,ground+h,z},{px,ground+h+.10f,z},.06f,.02f,8,edge,true);
        m_banners.append({px,ground+h-.06f,z,place==1?2.1f:1.85f,0,chance(c.seed,quint32(i+40)),float(i),h-1.9f});
    }
    if(!c.flags.isEmpty()){const auto colours=mainColours(c.flags.first());m_colours<<colours.first<<colours.second;}else m_colours<<V(.9f,.9f,.9f)<<V(.5f,.8f,.12f);
}

SkierTransforms Ceremony::skier(const Figure &f,double seconds,bool still) const
{
    // Skis held upright by the left hand, the right one greets the stands.
    const double t=still?3.2:seconds,own=chance(f.seed,1)*6.283,pace=.85+.3*chance(f.seed,2);
    const auto swell=[&](double speed,double phase){return float(std::sin(t*speed*pace+own+phase));};
    const bool winner=f.place==1;
    // Turns of greeting: long for the winner, shorter for the others.
    const double turn=std::fmod(t*pace+own*2,9.);
    const float raised=float(winner?.25+.75*ease(0,.8,turn)*(1-ease(7.4,8.3,turn)):ease(0,.9,turn)*(1-ease(3.8,4.9,turn)));
    const float joy=winner?float(still?0:.5+.5*std::exp(-t*.10)):.25f;
    Pose p;p.spacing=.13f+.02f*chance(f.seed,3);p.lean=90;p.extension=.985f-.012f*(1+swell(1.6,0));p.torso=91+1.2f*swell(1.3,.5);p.curve=-1;p.head=6+5*raised+3*swell(.7,1);
    p.heading=7*swell(.37,2)+(f.feet.z()-m_centre.z())*-2.2f;p.bodyRoll=1.6f*swell(.9,1.2);
    const float right=winner?18+152*raised:10+135*raised,hand=28;
    p.armSwing=(right+hand)*.5f;p.armSplit=(right-hand)*.5f;p.elbow=24+6*raised;
    p.armOut=14;p.armRight=raised*(winner?8+2*swell(1.1,.4):15+2*swell(1.3,.3));p.armLeft=16; // held up, nobody waves like a flag
    const float hop=joy*raised*.13f*std::max(0.f,swell(6.1,0));p.lift=hop;p.extension-=joy*raised*.06f*std::max(0.f,-swell(6.1,0));
    SkierTransforms s=solvePose(p,f.feet);
    const V wrist=pointsOf(s).wrist[0],grip(wrist.x()+.055f,f.feet.y()+1.05f+hop*.4f,wrist.z()-.045f);
    const V up=V(-.035f,1,-.05f+.012f*swell(1.1,.7)).normalized();
    for(int i=0;i<2;++i) { // base to base, the tops outwards
        const V outward=(i?V(1,0,0):V(-1,0,0)),normal=(outward-up*V::dotProduct(outward,up)).normalized(),across=V::crossProduct(up,normal);
        const V at=grip+normal*.006f;
        s.bones[std::size_t(i?Bone::SkiR:Bone::SkiL)]=QMatrix4x4(up.x(),normal.x(),across.x(),at.x(),up.y(),normal.y(),across.y(),at.y(),up.z(),normal.z(),across.z(),at.z(),0,0,0,1);
    }
    return s;
}

QVector<Ceremony::Banner> Ceremony::banners(double seconds,bool still) const
{
    auto list=m_banners;for(auto &b:list)b.risen=still?1.f:float(ease(2.2,11.5,seconds));
    return list;
}

Ceremony::Shot Ceremony::view(double seconds,double aspect,bool still) const
{
    // One quiet move: from the whole stadium to the faces, then slowly from side to side.
    const double t=still?60:seconds;
    const float narrow=float(std::clamp(1.6/std::max(.5,aspect),1.,1.8));
    const float close=std::min(m_room,std::max(8.4f,m_breadth*1.22f)*narrow),wide=std::max(close,m_room);
    const float f=float(ease(0,13,t)),away=wide+(close-wide)*(1-(1-f)*(1-f)),swing=still?-.16f:float(.36*std::sin(t*.085+.6)*ease(5,18,t)-.20*(1-ease(2,14,t)));
    Shot shot;shot.eye=m_centre+V(std::cos(swing)*away,0,std::sin(swing)*away);
    const float limit=m_scene->halfWidth(shot.eye.x())-1.2f;shot.eye.setZ(std::clamp(shot.eye.z(),-limit,limit));
    shot.eye.setY(std::max(float(m_base),m_scene->height(shot.eye.x(),shot.eye.z()))+1.35f+2.6f*(1-f));
    shot.fieldOfView=42-3*f;
    // The steps in the lower third, flags and fireworks above them.
    shot.target=m_centre+V(0,0,0);shot.target.setY(float(m_base)+1.35f+away*(.150f+.085f*(1-f)));
    return shot;
}

double Ceremony::startOf(int i)
{
    // A dense beginning, then single ones for as long as anybody watches.
    if(i<26)return .5+i*.55+.22*std::sin(i*2.4);
    if(i<44)return 15.2+(i-26)*1.25+.35*std::sin(i*1.7);
    return 38+(i-44)*3.4+.8*std::sin(i*2.1);
}

int Ceremony::bangs(double from,double to)
{
    int count=0;
    for(int i=0;;++i){const double heard=startOf(i)+climb+.20;if(heard>=to && i>0 && startOf(i)>to+2)return count;if(heard>=from && heard<to)++count;} // the sound needs a moment to come
}

Ceremony::Burst Ceremony::burst(int i) const
{
    const auto r=[&](quint32 n){return chance(m_seed+quint32(i)*97u,n);};
    Burst b;b.start=startOf(i);b.seed=m_seed*7u+quint32(i)*1013u;b.tint=int(r(1)*float(sparkTints-.01f));b.size=8.5f+5.5f*r(2);
    const float side=i%2?1.f:-1.f;
    const float x=m_centre.x()-42-34*r(3),z=m_centre.z()+side*(9+32*r(4)),ground=m_scene->height(x,z);
    b.centre=V(x,std::max(ground+15,float(m_base)+20)+11*r(5),z);b.origin=V(x+(r(6)-.5f)*8,ground,z+(r(7)-.5f)*8);
    return b;
}

QVector<Ceremony::Burst> Ceremony::burstsAt(double seconds) const
{
    QVector<Burst> list;
    const int first=seconds<15?0:seconds<38?std::max(0,26+int((seconds-15.2)/1.25)-6):std::max(26,44+int((seconds-38)/3.4)-3);
    for(int i=first;i<first+16;++i){const double start=startOf(i);if(seconds>=start && seconds<start+climb+burstLife)list.append(burst(i));}
    return list;
}

void Ceremony::particles(double seconds,const V &cameraVelocity,QVector<float> &out) const
{
    for(const auto &b:burstsAt(seconds)) {
        const double t=seconds-b.start;
        if(t<climb) { // a rocket with a short tail
            for(int n=0;n<7;++n){const double at=std::max(0.,t-n*.035),f=1-(1-at/climb)*(1-at/climb);put(out,b.origin+(b.centre-b.origin)*float(f),.16f,-cameraVelocity,7,.55f*(1-n/7.f)*float(1-.5*t/climb));}
            continue;
        }
        const float age=float(t-climb);
        if(age<.16f)put(out,b.centre,1.5f+6*age,-cameraVelocity,b.tint,.30f*(1-age/.16f));
        const int sparks=132;const bool willow=b.seed%4==0,ring=b.seed%5==1;const float life=float(burstLife)*(willow?1.f:.74f);
        for(int i=0;i<sparks;++i) {
            // Even directions over a sphere, each a little off.
            const float u=1-2*(i+.5f)/sparks,phi=i*2.39996f,s=std::sqrt(std::max(0.f,1-u*u)),own=.88f+.2f*chance(b.seed,quint32(i));
            V direction(s*std::cos(phi),ring?u*.22f:u,s*std::sin(phi));
            const float speed=b.size*own*drag*(willow?.85f:1.f),ends=life*(.75f+.25f*chance(b.seed,quint32(i+500)));
            for(int tail=0;tail<4;++tail) {
                const float at=age-tail*.050f;if(at<0 || at>ends)continue;
                const float slow=std::exp(-drag*at);
                const V p=b.centre+direction*(speed*(1-slow)/drag)-V(0,gravity*(at/drag-(1-slow)/(drag*drag)),0),velocity=direction*speed*slow-V(0,gravity*(1-slow)/drag,0);
                const float f=at/ends;float glow=(1-f*f)*(1-tail*.23f);
                if(f>.45f)glow*=.55f+.45f*std::sin(seconds*37+i*2.1f+b.seed%7); // glitter before they go out
                put(out,p,.21f*(1-.45f*f)*(1-tail*.12f),velocity-cameraVelocity,f<.06f && tail==0?6:b.tint,glow);
            }
        }
    }
    // Confetti in the colours of the winner, thrown from both sides of the podium.
    const int pieces=420;
    for(int i=0;i<pieces;++i) {
        const auto r=[&](quint32 n){return chance(m_seed*31u+quint32(i),n);};
        const double start=(i%3==0?7.5:i%3==1?1.4:3.6)+.5*r(1),age=seconds-start;if(age<0 || age>17)continue;
        const float side=i%2?1.f:-1.f,a=float(age),slow=1-std::exp(-1.5f*a);
        const V from=m_centre+V(-1.2f,-1.f,side*(m_breadth*.5f+1.3f)),push(-.6f+3.6f*r(2),10.5f+5.5f*r(3),-side*(1.6f+6.5f*r(4)));
        const float fall=.62f+.40f*r(5);
        V p=from+push*(slow/1.5f)-V(0,fall*std::max(0.f,a-slow/1.5f),0)+V(std::sin(a*1.9f+i)*.22f,0,std::cos(a*1.5f+i*1.7f)*.26f);
        const float ground=m_scene->height(p.x(),p.z())+.02f;float shown=float(1-ease(14,17,age));
        if(p.y()<ground){p.setY(ground);shown*=.8f;}
        put(out,p,.026f+.016f*r(6),push*(.8f*(1-slow))-cameraVelocity,sparkTints+i%4+(p.y()>ground+.01f && std::sin(a*(7+5*r(7))+i)>.1f?4:0),shown);
    }
}

QVector<QVector4D> Ceremony::palette() const
{
    QVector<QVector4D> c{{1,.30f,.03f,1},{1,.045f,.03f,1},{.12f,1,.10f,1},{.06f,.26f,1,1},{1,.08f,.55f,1},{1,.62f,.12f,1},{1,.96f,.88f,1},{1,.62f,.25f,1}};
    const V a=m_colours[0],b=m_colours[1],lime(.56f,.84f,.12f),white(.85f,.88f,.92f);
    for(const V &v:{a,b,lime,white})c.append({v.x()*.62f,v.y()*.62f,v.z()*.62f,1}); // turned away from the light
    for(const V &v:{a,b,lime,white})c.append({v.x()*1.15f,v.y()*1.15f,v.z()*1.15f,1});
    return c;
}

V Ceremony::flash(double seconds) const
{
    V light;const auto colours=palette();
    for(const auto &b:burstsAt(seconds)){const float age=float(seconds-b.start-climb);if(age>=0)light+=colours[b.tint].toVector3D()*std::exp(-age*4.2f)*.055f;}
    return light;
}

}
