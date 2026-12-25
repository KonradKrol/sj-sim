#include "Supporter.h"
#include "HillScene.h"
#include <QMatrix4x4>
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
using V=QVector3D;
constexpr float cell=1.1f,tall=1.72f,reach=.98f,stride=1.9f; // metres: grid of places, eyes above the floor, how far from a place one can stand, how far apart two places are still one stand
constexpr double degree=.01745329252;
float toward(float a,float b,float rate,double seconds) {return a+(b-a)*float(1-std::exp(-rate*seconds));}
QPair<int,int> square(float x,float z) {return {int(std::floor(x/cell)),int(std::floor(z/cell))};}
}

QVector<Supporter::Stand> Supporter::stands(const HillScene &scene,const HillGeometry &hill)
{
    const auto &seats=scene.seats;const float end=float(hill.xEnd()),start=float(hill.xU())-13,wide=scene.halfWidth(end);
    const auto side=[&](const Seat &s) {
        if(s.x>end && std::abs(s.z)<wide+(s.x-end))return Stand::Middle;
        return s.x<start?(s.z>0?Stand::SlopeLeft:Stand::SlopeRight):s.z>0?Stand::Left:Stand::Right;
    };
    QHash<QPair<int,int>,QVector<int>> cells;for(int i=0;i<seats.size();++i)cells[square(seats[i].x,seats[i].z)].append(i);
    QVector<int> part(seats.size(),-1);QVector<Stand> found;int grounds=0;
    for(int i=0;i<seats.size();++i) {
        if(part[i]>=0)continue;
        // Everybody who can be reached on foot, over the stairs as well; then each side by itself.
        QVector<int> open{i};Stand sides[5];part[i]=grounds;
        while(!open.isEmpty()) {
            const int at=open.takeLast();sides[side(seats[at])].seats.append(at);const auto home=square(seats[at].x,seats[at].z);
            for(int a=-2;a<=2;++a)for(int b=-2;b<=2;++b)for(const int other:cells.value({home.first+a,home.second+b})) {
                if(part[other]>=0)continue;
                const float dx=seats[other].x-seats[at].x,dz=seats[other].z-seats[at].z;
                if(dx*dx+dz*dz<stride*stride && std::abs(seats[other].y-seats[at].y)<.75f){part[other]=grounds;open.append(other);}
            }
        }
        for(int k=0;k<5;++k)if(!sides[k].seats.isEmpty()){sides[k].side=k;sides[k].ground=grounds;found.append(sides[k]);}
        ++grounds;
    }
    // A few people on a platform are not a stand; on a hill without stands the biggest group will do.
    if(found.isEmpty())return found;
    std::stable_sort(found.begin(),found.end(),[](const Stand &a,const Stand &b){return a.seats.size()>b.seats.size();});
    while(found.size()>1 && found.last().seats.size()<40)found.removeLast();
    const auto along=[&](const Stand &s){double sum=0;for(const int i:s.seats)sum+=s.side==Stand::Middle?-seats[i].z:seats[i].x;return sum/s.seats.size();};
    std::stable_sort(found.begin(),found.end(),[&](const Stand &a,const Stand &b){return a.side!=b.side?a.side<b.side:along(a)<along(b);});
    int of[5]{};for(auto &s:found)s.number=++of[s.side];
    for(auto &s:found)s.of=of[s.side];
    return found;
}

void Supporter::setScene(const HillScene *scene,const HillGeometry &hill)
{
    m_seats=scene?scene->seats:QVector<Seat>();m_stands=scene?stands(*scene,hill):QVector<Stand>();m_cells.clear();m_placed=m_ready=false;m_here=0;
    m_standOf.fill(-1,m_seats.size());for(int k=0;k<m_stands.size();++k)for(const int i:m_stands[k].seats)m_standOf[i]=k;
}

void Supporter::enter(int stand)
{
    m_placed=true;m_ready=false;m_cells.clear();m_speed=V();m_up=m_rise=m_dip=0;m_here=0;
    if(m_stands.isEmpty())return;
    if(stand>=0)m_here=stand%count();
    else for(int k=1;k<count();++k)if(m_stands[k].seats.size()>m_stands[m_here].seats.size())m_here=k;
    for(const auto &s:m_stands)if(s.ground==m_stands[m_here].ground)for(const int i:s.seats)m_cells[square(m_seats[i].x,m_seats[i].z)].append(i);
    const auto &members=m_stands[m_here].seats;V middle;for(const int i:members){const auto &s=m_seats[i];middle+=V(s.x,s.y,s.z);}
    // A good place: in the lower half, near the middle, where others stand as well.
    middle/=float(members.size());float best=1e9f;
    for(const int i:members){const auto &s=m_seats[i];const float score=(V(s.x,0,s.z)-V(middle.x(),0,middle.z())).length()*.35f+std::abs(s.y-middle.y()+.7f)+s.wish*2;if(score<best){best=score;m_at=V(s.x,s.y,s.z);}}
    m_floor=m_at.y();
}

bool Supporter::floor(float x,float z,float &y,int *seat) const
{
    const auto home=square(x,z);float nearest=reach*reach;bool found=false;
    for(int a=-1;a<=1;++a)for(int b=-1;b<=1;++b)for(const int i:m_cells.value({home.first+a,home.second+b})) {
        const auto &s=m_seats[i];const float dx=s.x-x,dz=s.z-z,d=dx*dx+dz*dz;
        if(d<nearest){nearest=d;y=s.y;found=true;if(seat)*seat=i;}
    }
    return found;
}

View Supporter::update(const SupporterWish &wish,const V &jumper,bool jumping,double seconds,bool reduced)
{
    const bool moves=!m_placed || wish.stand!=m_wanted || wish.arrivals!=m_arrivals,arrived=moves || !m_ready;
    if(moves){m_wanted=wish.stand;m_arrivals=wish.arrivals;enter(wish.stand);}
    m_clock+=seconds;const float dt=float(seconds);
    // The eyes follow the jumper; whoever looks around with the mouse gets them back after a moment, sooner during a jump.
    const V eyes=m_at+V(0,tall,0),to=(jumper-eyes).normalized();
    const double yaw=std::atan2(double(to.z()),double(to.x()))/degree,pitch=std::asin(std::clamp(double(to.y()),-1.,1.))/degree;
    if(arrived){m_yaw=yaw;m_pitch=pitch;m_wishYaw=wish.yaw;m_wishPitch=wish.pitch;m_free=99;m_beats=wish.beats;m_shouts=wish.shouts;m_ready=true;}
    const double turned=wish.yaw-m_wishYaw,raised=wish.pitch-m_wishPitch;m_wishYaw=wish.yaw;m_wishPitch=wish.pitch;
    const bool walks=wish.walk.x()*wish.walk.x()+wish.walk.y()*wish.walk.y()>.01;
    if(turned!=0 || raised!=0){m_free=0;m_yaw+=turned;m_pitch+=raised;}else if(!walks)m_free+=seconds; // who walks looks where they go
    if(wish.followJumper && m_free>(jumping?2.5:30)) {
        const double rate=1-std::exp(-(m_free>90?9.:3.5)*seconds),way=std::remainder(yaw-m_yaw,360.);
        m_yaw+=way*(jumping?std::max(rate,1-std::exp(-9*seconds)):rate);m_pitch+=(pitch-m_pitch)*(jumping?std::max(rate,1-std::exp(-9*seconds)):rate);
        if(std::abs(way)<.6 && std::abs(pitch-m_pitch)<.6)m_free=99;
    }
    m_pitch=std::clamp(m_pitch,-70.,75.);m_yaw=std::remainder(m_yaw,360.);

    // Walking: along the rows and over the steps, never off the stand; along its edge when the way leads out.
    const V ahead(float(std::cos(m_yaw*degree)),0,float(std::sin(m_yaw*degree))),right(-ahead.z(),0,ahead.x());
    V step=ahead*float(wish.walk.y())+right*float(wish.walk.x());if(step.lengthSquared()>1)step.normalize();
    step*=wish.hurry?2.7f:1.45f;m_speed+=(step-m_speed)*float(1-std::exp(-seconds/.12));
    if(!m_stands.isEmpty()) {
        const V before=m_at;float y=m_floor;
        // Straight on if possible; at an edge or a high step the fan slides along it instead of stopping.
        const V full=m_speed*dt;const auto turnedBy=[&](float angle,float share){const float c=std::cos(angle),s=std::sin(angle);return V(full.x()*c-full.z()*s,0,full.x()*s+full.z()*c)*share;};
        for(const V &way:{full,full*.5f,turnedBy(.6f,.85f),turnedBy(-.6f,.85f),turnedBy(1.1f,.6f),turnedBy(-1.1f,.6f),turnedBy(1.45f,.4f),turnedBy(-1.45f,.4f)}) {
            float there=0;int seat=-1;if(!floor(m_at.x()+way.x(),m_at.z()+way.z(),there,&seat) || std::abs(there-m_floor)>1.15f)continue;
            m_at+=way;y=there;if(m_standOf[seat]>=0)m_here=m_standOf[seat];break;
        }
        m_floor=y;const float gone=(m_at-before).length();m_stride+=gone;if(gone<dt*.05f)m_speed*=.8f;
        m_at.setY(toward(m_at.y(),m_floor,10,seconds));
    }
    // Hopping: pushes off again while the key is held, the knees give way a little on landing.
    if(m_up<=0 && wish.hop){m_rise=reduced?1.3f:2.15f;m_up=.001f;m_armsFor=.7f;}
    if(m_up>0){m_rise-=9.81f*dt;m_up+=m_rise*dt;if(m_up<=0){m_up=0;m_dip=reduced?0:.055f;}}
    m_dip=toward(m_dip,0,9,seconds);
    const float swing=reduced?0:std::min(1.f,m_speed.length()/1.4f);
    const float bob=swing*.028f*float(std::sin(m_stride*8.4)),sway=swing*.018f*float(std::sin(m_stride*4.2))+(reduced?0:.006f*float(std::sin(m_clock*.9)));

    if(wish.beats!=m_beats){m_beats=wish.beats;m_hit=0;m_hand^=1;m_drumFor=3.2f;}
    if(wish.shouts!=m_shouts){m_shouts=wish.shouts;m_armsFor=1.5f;}
    if(wish.horn)m_hornFor=.7f;
    const auto use=[&](float &shown,float &left){left-=dt;shown=toward(shown,left>0?1.f:0.f,left>0?11.f:6.f,seconds);};
    m_hit+=dt;use(m_horn,m_hornFor);use(m_drum,m_drumFor);use(m_arms,m_armsFor);
    const float loud=wish.horn?.8f:m_hit<.6f?.75f:m_armsFor>0?1.f:0.f;m_spirit=toward(m_spirit,loud,loud>m_spirit?2.6f:.55f,seconds);

    View view;const double a=m_yaw*degree,b=m_pitch*degree;
    const V look(float(std::cos(b)*std::cos(a)),float(std::sin(b)),float(std::cos(b)*std::sin(a)));
    const float seat=wish.seated && !walks && !wish.hop?.52f:0.f;
    m_seat=reduced || arrived?seat:toward(m_seat,seat,6.f,seconds);
    view.eye=m_at+V(0,tall-m_seat+m_up-m_dip+bob,0)+right*sway;view.target=view.eye+look;view.fieldOfView=float(std::clamp(58*wish.zoom,12.,78.));view.cut=arrived;view.nearPlane=.08f;
    hold(view,float(m_clock),reduced);
    QMatrix4x4 head;head.lookAt(view.eye,view.target,V(0,1,0));m_carried=arrived?QMatrix4x4():m_head*head;m_head=head.inverted();
    return view;
}

// Sleeves, gloves and what they hold. They belong to the head: a longer lens leaves them out of the picture.
void Supporter::hold(const View &view,float clock,bool reduced)
{
    m_props=Mesh();if(view.fieldOfView<30)return;
    const V look=(view.target-view.eye).normalized(),right=V::crossProduct(look,V(0,1,0)).normalized(),up=V::crossProduct(right,look);
    const auto at=[&](float x,float y,float z){return view.eye+right*x+up*y+look*z;}; // right, up, ahead
    const Surface sleeve{.26f,.39f,.66f,1,.8f},cuff{.13f,.14f,.17f,1,.7f},glove{.42f,.42f,.47f,1,.75f},wood{.46f,.30f,.15f,1,.55f};
    // A round skin along a line; `rings` are the way along it and the radius, `flat` makes it thinner across.
    const auto lathe=[&](const V &from,const V &way,const QVector<QPair<float,float>> &rings,const Surface &surface,float flat=1) {
        V a=V::crossProduct(way,up);if(a.length()<.05f)a=V::crossProduct(way,right);a.normalize();const V b=V::crossProduct(a,way).normalized();
        constexpr int sides=20;const int first=int(m_props.vertices.size()),rows=int(rings.size());
        for(int k=0;k<rows;++k)for(int n=0;n<=sides;++n) {
            const auto &before=rings[std::max(0,k-1)],&after=rings[std::min(rows-1,k+1)];const float turn=float(n)/sides*6.2831853f,c=std::cos(turn),d=std::sin(turn);
            const V out=(a*c*flat+b*d).normalized(),normal=(out*(after.first-before.first)-way*(after.second-before.second)).normalized();
            m_props.add(from+way*rings[k].first+(a*c*flat+b*d)*rings[k].second,normal,{float(n)/sides,0},surface);
        }
        for(int k=0;k+1<rows;++k)for(int n=0;n<sides;++n) {
            const quint32 q=quint32(first+k*(sides+1)+n),t=q+sides+1;m_props.indices<<q<<t<<q+1<<q+1<<t<<t+1;
        }
    };
    // A padded sleeve with seams, a cuff and a mitten with a thumb on the inner side.
    const auto arm=[&](const V &elbow,const V &hand) {
        const V way=(hand-elbow).normalized();const float length=(hand-elbow).length()-.055f;QVector<QPair<float,float>> rings;constexpr int steps=30;
        for(int k=0;k<=steps;++k){const float t=float(k)/steps;rings.append({length*t,.066f-.016f*t+.008f*std::pow(std::abs(std::sin(t*3.1415927f*length/.085f)),.6f)});}
        rings.append({length+.004f,.036f});lathe(elbow,way,rings,sleeve);
        lathe(hand-way*.075f,way,{{0,.040f},{.004f,.0455f},{.030f,.0445f},{.036f,.036f}},cuff);
        rings.clear();for(int k=0;k<=12;++k){const float b=-1.25f+(1.25f+1.5707963f)*k/12;rings.append({.020f+.072f*std::sin(b),std::max(.0008f,.050f*std::cos(b))});}
        lathe(hand,way,rings,glove,.72f);
        const V inner=V::dotProduct(hand-view.eye,right)>0?-right:right,thumb=(way*.75f+inner*.65f).normalized();
        rings.clear();for(int k=0;k<=8;++k){const float b=-1.5707963f+3.1415927f*k/8;rings.append({.034f*std::sin(b),std::max(.0006f,.0185f*std::cos(b))});}
        lathe(hand+inner*.040f+way*.018f,thumb,rings,glove);
    };
    if(m_horn>.02f) {
        // The trumpet at the mouth: a long cone that rises from below, the right hand holds it, it trembles while it sounds.
        const float low=(1-m_horn)*.75f,shake=reduced || m_hornFor<.65f?0:.0025f*std::sin(clock*67.f);
        const Surface tube_{.75f,.10f,.07f,1,.30f},rim{.80f,.78f,.74f,1,.35f},inside{.20f,.02f,.015f,1,.5f};
        const V from=at(.01f,-.135f-low+shake,.11f),to=at(.05f,-.20f-low*1.25f+shake,.72f),way=to-from;
        const float parts[][2]{{0,.011f},{.12f,.015f},{.45f,.027f},{.78f,.044f},{.92f,.062f},{1,.088f}};
        for(int i=0;i<5;++i)m_props.tube(from+way*parts[i][0],from+way*parts[i+1][0],parts[i][1],parts[i+1][1],20,tube_);
        m_props.tube(to-way*.012f,to,.090f,.092f,20,rim);m_props.tube(to,to-way*.07f,.086f,.060f,20,inside);
        m_props.tube(from-way*.03f,from+way*.01f,.017f,.015f,14,rim,true);
        arm(at(.30f,-.50f-low,.18f),at(.062f,-.195f-low,.30f));
    }
    if(m_drum>.02f) {
        // A small drum on a strap in front of the belly, seen when the fan plays it; the sticks strike in turn.
        const float low=(1-m_drum)*.55f;const V axis=(V(0,1,0)*.86f-look*.18f).normalized();
        V side=V::crossProduct(axis,right).normalized();Q_UNUSED(side)
        const V base=at(0,-.385f-low,.62f);const Surface shell{.62f,.05f,.05f,1,.35f},skin{.80f,.78f,.72f,1,.55f},hoop{.72f,.72f,.74f,1,.35f,.6f};
        m_props.tube(base-axis*.24f,base,.235f,.235f,28,shell);m_props.tube(base-axis*.012f,base+axis*.004f,.235f,.232f,28,skin,true);
        m_props.tube(base-axis*.03f,base+axis*.014f,.246f,.246f,28,hoop);m_props.tube(base-axis*.245f,base-axis*.20f,.246f,.246f,28,hoop);
        for(int hand=0;hand<2;++hand) {
            const float s=hand?1.f:-1.f,t=hand==m_hand?m_hit:9.f;
            // Down at once, back up in a fifth of a second.
            const float down=t<.05f?1-t/.05f*.15f:std::max(0.f,.85f-(t-.05f)/.16f),tip=.012f+.17f*(1-down);
            const V end=base+axis*tip+right*(s*.05f)+look*.03f,grip=base+right*(s*.255f)-look*.17f+axis*(.12f+.06f*(1-down));
            m_props.tube(grip-(end-grip)*.18f,end,.0105f,.0085f,10,wood,true);m_props.tube(end-(end-grip)*.03f,end+(end-grip)*.02f,.016f,.016f,10,wood,true);
            arm(at(s*.42f,-.62f-low,.16f),grip);
        }
    }
    if(m_arms>.02f && m_horn<.3f && m_drum<.3f) {
        // Both fists in the air, at the edges of the picture.
        const float beat=reduced?0:.05f*std::sin(clock*9.5f);
        for(const float s:{-1.f,1.f})arm(at(s*.46f,-.55f+.25f*m_arms,.34f),at(s*(.40f-.02f*s),-.62f+.80f*m_arms+beat*(s>0?1.f:.8f),.62f));
    }
}

}
