#include "JumpAnimation.h"
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
constexpr double pi=3.14159265358979323846;
constexpr double gravity=9.81;
constexpr double step=1./240;
constexpr float degrees=float(180/pi);

// Aerodynamic coefficients per metre against the angle of the airflow, measured
// by ETH Zurich in Engelberg in December 2006 (Gasser 2008, table 2, ranks 1-15 averaged).
constexpr double flowStep=2;
constexpr double dragTable[]{.00209,.00225,.00241,.00258,.00273,.00290,.00306,.00322,.00338,.00353,.00367,.00381,.00395,.00408,.00421,.00435,.00449,.00466,.00488,.00521,.00584,.00647,.00709};
constexpr double liftTable[]{.00105,.00160,.00215,.00270,.00320,.00356,.00389,.00420,.00448,.00474,.00496,.00517,.00534,.00549,.00562,.00573,.00583,.00591,.00600,.00610,.00631,.00651,.00671};
template<std::size_t size> double lookup(const double (&table)[size],double angle)
{
    const double position=std::clamp(angle/flowStep,0.0,double(size-1)-1e-9);const int i=int(position);
    return table[i]+(table[i+1]-table[i])*(position-i);
}
double smooth(double x) {x=std::clamp(x,0.0,1.0);return x*x*x*(x*(x*6-15)+10);}
double between(double x,double a,double b) {return smooth((x-a)/(b-a));}

quint64 scramble(quint64 x) {x+=0x9e3779b97f4a7c15ull;x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;x=(x^(x>>27))*0x94d049bb133111ebull;return x^(x>>31);}
double unit(quint64 seed,quint64 stream) {return double(scramble(scramble(seed)^scramble(stream*7919+13))>>11)/9007199254740992.0;}
double noise(quint64 seed,int stream,double t) // smooth, -1..1
{
    const double cell=std::floor(t),f=t-cell;const auto at=[&](double n){return unit(seed,quint64(stream)*100003+quint64(qint64(n)+50000))*2-1;};
    return at(cell)+(at(cell+1)-at(cell))*(f*f*(3-2*f));
}
struct Spring {
    double value=0,speed=0;
    void drive(double target,double frequency,double damping,double dt) {
        speed+=(frequency*frequency*(target-value)-2*damping*frequency*speed)*dt;value+=speed*dt;
    }
};
}

JumpAnimation::JumpAnimation(const JumpScript &script,const HillGeometry &hill):m_script(script),m_certificate(hill.certificate())
{
    m_script.distance=std::clamp(script.distance,8.0,hill.distanceAt(hill.xEnd()));
    m_quality=std::clamp(.86-.27*script.deduction,0.0,1.0);
    m_samples.reserve(8000);
    {
        // One dominant flaw and a trace of another, chosen by the seed of the jump.
        // Half a point is the usual scatter of the judges; mistakes are visible above it.
        const double severity=std::clamp((script.deduction-.5)/2.6,0.0,1.0);
        double *flaws[]{&m_flaws.sway,&m_flaws.squat,&m_flaws.backwards,&m_flaws.late,&m_flaws.apart};
        const int main=int(unit(script.seed,11)*5)%5,other=(main+1+int(unit(script.seed,12)*4))%5;
        *flaws[main]=severity;*flaws[other]=severity*.45;
        m_flaws.side=unit(script.seed,13)<.5?-1:1;
    }
    buildInrun(hill);
    buildFlight(hill);
    buildOutrun(hill);
    buildReactions();
}

void JumpAnimation::buildInrun(const HillGeometry &hill)
{
    // d(v^2)/ds from Gasser 2.2 with the values measured for ice tracks in Engelberg.
    const double friction=std::tan(1*pi/180),air=.0011;
    double left=hill.gateLeft(m_script.gate),speed=0;
    m_departure=2.2;
    const auto add=[&] {
        const auto point=hill.inrun(left);Sample s;
        s.x=float(point.x());s.y=float(point.y());s.angle=float(hill.inrunAngle(left));s.speed=float(speed);
        m_samples.append(s);
    };
    for(double t=0;t<m_departure;t+=step)add();
    m_departure=m_samples.size()*step;
    speed=.6;
    while(left>0) {
        add();
        const double angle=hill.inrunAngle(left),curvature=hill.inrunCurvature(left);
        speed+=(gravity*std::sin(angle)-friction*(gravity*std::cos(angle)+speed*speed*curvature)-air*speed*speed)*step;
        left-=speed*step;
    }
    m_takeoffSpeed=speed;m_takeoff=m_samples.size()*step;
}

void JumpAnimation::buildFlight(const HillGeometry &hill)
{
    const double target=hill.xAt(m_script.distance),ground=hill.landingY(target);
    const double alpha=m_certificate.alpha*pi/180,wanted=(m_script.style.flightHeight-.5)*2;
    const double edge=hill.distanceAt(1e-6);
    // Height the feet need over the snow so that the tails of the raised skis stay clear.
    const auto needed=[&](double x){return std::min({1.35,.062*(target-x),.35*x+.4});};
    // Flies with an overall aerodynamic efficiency q; returns the height missed at the target.
    double margin=0; // smallest height above the needed one during the last flight
    const auto fly=[&](double q,double high,bool record) {
        margin=1e9;
        const double lift=std::exp(.85*q),drag=std::exp(-.5*q);
        const double push=2.5+.5*high;
        // An uneven push sends the jumper to one side; in the air they hold the line beside the axis.
        const double side=std::clamp(m_script.style.asymmetry,-1.,1.),line=2.3*side;
        double x=0,y=0,z=0,vz=.75*side;
        double vx=m_takeoffSpeed*std::cos(alpha)+push*std::sin(alpha),vy=-m_takeoffSpeed*std::sin(alpha)+push*std::cos(alpha);
        double px=x,py=y;
        for(int i=0;i<240*14;++i) {
            const double distance=std::max(0.0,hill.distanceAt(std::max(x,1e-6))-edge*std::exp(-x/8));
            const double slope=x<target?hill.landingAngle(std::max(x,0.0)):hill.landingAngle(target);
            const WindSample wind=m_script.wind?m_script.wind(distance,fieldSeconds(-1-distance)):WindSample{};
            if(record) {
                Sample s;s.x=float(x);s.y=float(y);s.z=float(z);s.angle=float(std::atan2(-vy,vx));s.speed=float(std::hypot(vx,vy));
                s.height=float(y-hill.landingY(std::max(x,0.0)));s.slope=float(slope);s.distance=float(distance);s.head=float(wind.head);s.cross=float(wind.cross);
                m_samples.append(s);
            }
            // The wind follows the slope: headwind climbs it and therefore also lifts.
            const double ax=vx+wind.head*std::cos(slope),ay=vy-wind.head*std::sin(slope);
            const double air=std::hypot(ax,ay),flow=std::atan2(-ay,ax)*180/pi;
            const double progress=std::clamp(x/target,0.0,1.0);
            const double shape=1+(.08+.22*high)*(1-2*progress);
            const double up=lookup(liftTable,flow)*lift*shape*air*air,back=lookup(dragTable,flow)*drag*air*air;
            vx+=(-back*ax/air-up*ay/air)*step;vy+=(-back*ay/air+up*ax/air-gravity)*step;
            // Crosswind pushes sideways, the jumper steers back to the axis.
            vz+=(.011*air*(wind.cross-vz)-.9*(z-line*std::min(1.0,progress*3))-1.1*vz)*step;
            px=x;py=y;x+=vx*step;y+=vy*step;z+=vz*step;
            if(x>=target) {
                const double f=(target-px)/(x-px);
                if(record)m_landing=m_samples.size()*step; // the next sample lies exactly on the landing point
                return py+(y-py)*f-ground;
            }
            margin=std::min(margin,y-hill.landingY(std::max(x,0.0))-needed(std::max(x,0.0)));
            if(vx<.5)break;
        }
        return -1000.0;
    };
    const auto efficiency=[&](double high) {
        double low=-5,top=3;
        for(int i=0;i<40;++i){const double q=(low+top)/2;if(fly(q,high,false)>0)top=q;else low=q;}
        return (low+top)/2;
    };
    // The snow limits how low a jump of this length can be flown. The style is spread over
    // what is really possible: lowest flight that clears the knoll .. average .. high one.
    const auto clears=[&](double high){fly(efficiency(high),high,false);return margin>=0;};
    double lowest=-1;
    if(!clears(lowest)) {
        double above=1.8;
        if(clears(above))for(int i=0;i<9;++i){const double middle=(lowest+above)/2;if(clears(middle))above=middle;else lowest=middle;}
        lowest=above;
    }
    const double average=std::max(0.0,lowest),high=wanted<0?average+(average-lowest)*wanted:average+(std::max(1.0,average)-average)*wanted,q=efficiency(high);
    const int first=m_samples.size();
    m_residual=fly(q,high,true);
    // Extreme distances can lie outside the physical range. Bend the height over the
    // ground, never the landing point: the distance always agrees with the result.
    const double end=(m_landing-first*step)/step;
    m_maximumHeight=0;bool bent=false;double middle=0;int counted=0;
    for(int i=first;i<m_samples.size();++i) {
        auto &s=m_samples[i];const double u=std::clamp((i-first)/end,0.0,1.0);
        if(std::abs(m_residual)>1e-4) {
            const double floor=std::min(double(s.height),.9*(1-u));
            s.height=float(std::max(floor,s.height-m_residual*std::pow(u,1.6)));
            s.y=float(hill.landingY(std::max(0.f,s.x))+s.height);
        }
        // Hills with an unusual knoll: whatever the physics says, nobody flies through the snow.
        const double floor=std::max(0.0,needed(std::max(0.f,s.x))),gap=s.height-floor,soft=std::min(.3,.5*floor);
        if(gap<soft) {
            s.height=float(floor+(gap<=-soft?0:(gap+soft)*(gap+soft)/(4*soft)));
            s.y=float(hill.landingY(std::max(0.f,s.x))+s.height);bent=true;
        }
        m_maximumHeight=std::max(m_maximumHeight,double(s.height));
        if(u>.3 && u<.75){middle+=s.height;++counted;}
    }
    if(bent || std::abs(m_residual)>1e-4)for(int i=first+1;i+1<m_samples.size();++i) {
        const auto &a=m_samples[i-1],&b=m_samples[i+1];
        m_samples[i].angle=std::atan2(a.y-b.y,std::max(1e-5f,b.x-a.x));
    }
    // Both the character of the athlete and the height really reached in this jump count.
    const double usual=.0218*m_certificate.k;
    m_middleHeight=counted?middle/counted:0;
    m_loft=std::clamp(.6*wanted+.8*(m_middleHeight/std::max(.5,usual)-1),-1.,1.);
}

void JumpAnimation::buildOutrun(const HillGeometry &hill)
{
    const bool fall=m_script.landing==Landing::Fall,support=m_script.landing==Landing::Support;
    double x=hill.xAt(m_script.distance),z=m_samples.last().z,vz=0;
    const auto touch=m_samples.last();
    double speed=touch.speed*std::cos(touch.angle-hill.landingAngle(x));
    double calm=0;
    while(speed>.25 && m_samples.size()<240*70) {
        const double angle=hill.landingAngle(x),distance=hill.distanceAt(x);
        const WindSample wind=m_script.wind?m_script.wind(distance,fieldSeconds(m_samples.size()*step)):WindSample{};
        Sample s;s.x=float(x);s.y=float(hill.landingY(x));s.z=float(z);s.angle=float(angle);s.speed=float(speed);
        s.distance=float(distance);s.head=float(wind.head);s.cross=float(wind.cross);m_samples.append(s);
        // Outrun phases measured in Engelberg (Gasser, chapter 7).
        double slowing=.02*gravity*std::cos(angle)+.004*speed*speed;
        if(fall)slowing+=std::min(1.0,(m_samples.size()*step-m_landing)*1.5)*(x<hill.xU()?.42*gravity*std::cos(angle):6.5);
        if(support)slowing+=m_samples.size()*step-m_landing<.8?2.5:0;
        if(!fall && x>hill.xU()) {
            calm+=step;
            if(calm>.8){const double room=std::max(3.0,hill.xU()+.8*m_certificate.a-x);slowing+=std::clamp(speed*speed/(2*room),3.0,9.5);}
        }
        speed+=(gravity*std::sin(angle)-slowing)*step;
        if(fall && speed<1 && angle>.2)speed=std::max(speed,0.0);
        vz+=(-.6*z-1.2*vz)*step;z+=vz*step;
        x+=speed*std::cos(angle)*step;
        if(x>hill.xEnd()-2)speed=0;
    }
    Sample rest=m_samples.last();rest.speed=0;
    m_stop=m_samples.size()*step;
    for(int i=0;i<240*4;++i)m_samples.append(rest);
}

void JumpAnimation::buildReactions()
{
    const auto &style=m_script.style;const quint64 seed=m_script.seed;
    const double calm=m_quality,duration=m_landing-m_takeoff;
    const double restless=(.25+1.5*style.wobble)*(.45+1.1*(1-calm));
    // One visible correction in the air; stronger in a jump with low marks.
    const double slip=m_takeoff+duration*(.25+.45*unit(seed,1)),slipSide=unit(seed,2)<.5?-1:1;
    const double slipSize=std::max(0.0,.95-calm)*(.6+.8*unit(seed,3))*(.5+style.wobble);
    Spring pitch,roll,yaw,skiL,skiR,twistL,twistR,armL,armR,spread,squat;
    const int touchdown=int(std::lround(m_landing/step));
    const double impact=touchdown>0&&touchdown<m_samples.size()?std::max(1.2,double(m_samples[touchdown-1].speed)*std::sin(std::max(0.f,m_samples[touchdown-1].angle-m_samples[touchdown].angle))):2;
    const auto &flaw=m_flaws;
    double slowHead=0,slowCross=0,lastHead=0,lastCross=0,turbulence=0;
    const int begin=std::max(0,int((m_takeoff-.2)/step));
    for(int i=begin;i<m_samples.size();++i) {
        auto &s=m_samples[i];const double t=i*step;
        const bool air=t>=m_takeoff && t<m_landing;
        if(i==begin){slowHead=lastHead=s.head;slowCross=lastCross=s.cross;}
        const double gustHead=s.head-slowHead,gustCross=s.cross-slowCross;
        slowHead+=gustHead*step/.55;slowCross+=gustCross*step/.55;
        const double change=std::hypot(s.head-lastHead,s.cross-lastCross)/step;lastHead=s.head;lastCross=s.cross;
        turbulence+=(std::min(1.0,change/4+.12*std::hypot(gustHead,gustCross))-turbulence)*step/.12;
        s.turbulence=float(turbulence);
        if(i==touchdown && m_script.landing!=Landing::Fall) {
            // The ground hits back: real vertical speed goes into the legs, the rest into the mistakes.
            squat.speed+=impact*(.42+.34*flaw.squat);
            roll.speed+=flaw.side*(2.9*flaw.sway+.35*(1-calm))*(.7+.15*impact);
            pitch.speed+=(1.9*flaw.backwards-.25)*(.7+.15*impact);
            yaw.speed+=flaw.side*.55*flaw.sway;
            spread.speed+=1.7*flaw.apart;
            armL.speed+=(5*flaw.sway+4*flaw.backwards+1.5*flaw.late)*(.7+.6*unit(seed,14));
            armR.speed+=(5*flaw.sway+4*flaw.backwards+1.5*flaw.late)*(.7+.6*unit(seed,15));
        }
        const bool snow=i>=touchdown;
        const double hold=air?between(t,m_takeoff,m_takeoff+.35):1-between(t,m_landing,m_landing+.9);
        // Nervous right after the take-off and again when preparing the landing.
        const double tense=1+.9*(1-between(t,m_takeoff+.3,m_takeoff+1.1))+.5*between(t,m_landing-.7,m_landing-.1);
        const double power=hold*restless*tense*(1+1.6*turbulence);
        const double burst=std::exp(-std::pow((t-slip)/.16,2))*slipSize*hold;
        const auto n=[&](int stream,double frequency){return noise(seed,stream,t*frequency);};
        const double wind=hold;
        pitch.drive(wind*(.055*gustHead+.008*s.head)+power*.020*n(1,1.3),snow?5.2:6.5,snow?.30:.42,step);
        squat.drive(0,7.5-2.2*flaw.squat,.46-.12*flaw.squat,step);
        roll.drive(wind*(.065*gustCross+.014*s.cross)+power*.030*n(2,1.1)+burst*.22*slipSide,snow?4.6:6,snow?.21:.38,step);
        yaw.drive(wind*(-.030*gustCross-.010*s.cross)+power*.012*n(3,.8),5,.5,step);
        skiL.drive(wind*(.060*gustHead+.020*gustCross)+power*.035*n(4,2.3)-burst*.30*std::max(0.0,-slipSide),15,.22,step);
        skiR.drive(wind*(.060*gustHead-.020*gustCross)+power*.035*n(5,2.1)-burst*.30*std::max(0.0,slipSide),15,.22,step);
        twistL.drive(wind*.060*gustCross+power*.045*n(6,2.6)+burst*.35*std::max(0.0,-slipSide),13,.25,step);
        twistR.drive(wind*.060*gustCross+power*.045*n(7,2.4)+burst*.35*std::max(0.0,slipSide),13,.25,step);
        // Arms counter the roll: the hand on the falling side opens.
        armL.drive(std::max(0.0,-roll.value)*3.0+.12*std::abs(gustHead)*wind+power*.06*(1+n(8,1.7))+burst*.9,9,.5,step);
        armR.drive(std::max(0.0,roll.value)*3.0+.12*std::abs(gustHead)*wind+power*.06*(1+n(9,1.9))+burst*.9,9,.5,step);
        spread.drive(wind*(-.012*gustHead)+power*.012*n(10,1.2),snow?3:8,snow?.55:.4,step);
        s.pitch=float(pitch.value);s.roll=float(roll.value);s.yaw=float(yaw.value);s.skiLeft=float(skiL.value);s.skiRight=float(skiR.value);
        s.twistLeft=float(twistL.value);s.twistRight=float(twistR.value);s.armLeft=float(armL.value);s.armRight=float(armR.value);s.spread=float(spread.value);s.squat=float(squat.value);
    }
}

JumpAnimation::Sample JumpAnimation::sample(double time) const
{
    if(m_samples.isEmpty())return {};
    const double position=std::clamp(time/step,0.0,double(m_samples.size()-1));
    const int i=std::min(int(position),int(m_samples.size())-1),next=std::min(i+1,int(m_samples.size())-1);
    const float f=float(position-i);Sample result;
    const auto *a=reinterpret_cast<const float *>(&m_samples[i]),*b=reinterpret_cast<const float *>(&m_samples[next]);
    auto *out=reinterpret_cast<float *>(&result);
    for(std::size_t n=0;n<sizeof(Sample)/sizeof(float);++n)out[n]=a[n]+(b[n]-a[n])*f;
    return result;
}

double JumpAnimation::fieldSeconds(double time) const
{
    // The engine asks for the wind at second start + x/K*secondsPerK. During the flight
    // the animation uses exactly the same instants, so the jumper meets the same gusts.
    const double rate=m_script.secondsPerK/std::max(1.0,m_script.k);
    double moment;
    if(time<0)moment=(-1-time)*rate; // encoded distance, used while the flight is being computed
    else if(m_landing<=0 || time<=m_takeoff)moment=(time-m_takeoff)*.85;
    else if(time<m_landing)moment=sample(time).distance*rate;
    else moment=m_script.distance*rate+(time-m_landing)*.85;
    return std::max(0.0,m_script.startSeconds+moment);
}

WindSample JumpAnimation::windAt(double distance,double time) const
{
    return m_script.wind?m_script.wind(std::max(0.0,distance),fieldSeconds(std::max(0.0,time))):WindSample{};
}

Pose JumpAnimation::poseAt(double time,const Sample &s) const
{
    const auto &style=m_script.style;
    const float spread=float(style.skiSpread-.5)*2,flat=float(style.forwardLean-.5)*2;
    const float quality=float(m_quality);
    static const auto make=[](float spacing,float lean,float extension,float torso,float curve,float head,float swing,float out,float elbow) {
        Pose p;p.spacing=spacing;p.lean=lean;p.extension=extension;p.torso=torso;p.curve=curve;p.head=head;p.armSwing=swing;p.armOut=out;p.elbow=elbow;return p;
    };
    const Pose sitting=make(.165f,121,.63f,74,14,4,16,30,18);
    const Pose rising=make(.165f,104,.60f,42,16,2,-2,22,10);
    const Pose crouch=make(.165f,100,.515f,12,14,-6,-9,9,4);
    Pose pushed=make(.165f,72,.985f,44,5,4,-8,10,4);pushed.heel=9;
    Pose flying=make(.245f,23-6*flat,.965f,14-5*flat,4,-38,-7,17,6);
    // V: tails almost together and tips far apart. H: skis nearly parallel, as wide as the hips
    // allow and lying flatter on the air. Most jumpers of today are closer to the H.
    const float parallel=float(std::clamp(style.parallelSkis,0.,1.)),opening=1-parallel;
    flying.vHalf=4.5f+11.f*opening+spread*(1.2f+2.6f*opening);flying.skiEdge=3+5*opening;flying.heel=33;
    Pose raising=make(.15f,60,.955f,60,3,-8,18,62,8);raising.vHalf=4;raising.heel=10;
    Pose contact,deep,hold;
    switch(m_script.landing) {
    case Landing::Telemark: {
        const float split=.26f+.12f*quality;
        contact=make(.085f,86,.93f,80,2,-4,20,74,6);contact.stagger=split;contact.heelBack=24;
        deep=make(.085f,88,.80f-.05f*quality,81,2,-2,14,80,6);deep.stagger=split+.06f;deep.heelBack=34;
        hold=deep;hold.extension+=.05f;hold.armOut=76;
        break;
    }
    case Landing::TwoFeet:
        contact=make(.12f,90,.86f,66,5,-4,34,56,14);
        deep=make(.13f,99,.62f,48,10,0,44,58,18);hold=make(.13f,98,.74f,56,8,0,36,46,18);break;
    case Landing::Support:
        contact=make(.14f,98,.80f,62,6,0,30,62,12);
        deep=make(.17f,128,.36f,74,12,6,-26,40,6);deep.armSplit=-28;
        hold=make(.16f,108,.66f,58,8,0,20,52,16);break;
    case Landing::Fall:
        contact=make(.14f,104,.74f,64,6,0,36,70,12);
        deep=make(.22f,176,.60f,160,8,60,60,78,30);deep.lift=.16f;deep.vHalf=16;deep.skiEdge=12;
        hold=deep;hold.lift=.20f;break;
    }
    const Pose riding=make(.14f,98,.80f,62,7,0,26,34,22);
    Pose braking=make(.17f,103,.68f,66,6,0,42,52,26);
    const Pose standing=make(.15f,93,.965f,86,2,4,4,14,12);
    Pose joy=make(.15f,92,.975f,94,-2,16,164,24,10);
    const bool happy=m_script.landing!=Landing::Fall && m_quality>.72 && m_script.distance>=m_script.k*1.02;

    // A late telemark: both feet touch together and the split only follows on the snow.
    if(m_script.landing==Landing::Telemark && m_flaws.late>0) {
        contact.stagger*=float(1-.85*m_flaws.late);contact.heelBack*=float(1-.85*m_flaws.late);
        deep.stagger*=float(1-.5*m_flaws.late);deep.heelBack*=float(1-.45*m_flaws.late);hold.stagger*=float(1-.2*m_flaws.late);
    }
    if(style.rightFootFirst)for(Pose *pose:{&contact,&deep,&hold})pose->stagger=-pose->stagger;
    if(m_flaws.backwards>0){deep.lean+=float(13*m_flaws.backwards);deep.torso-=float(9*m_flaws.backwards);}
    // A high flight looks different from a low one. High: the skis come up steeply against
    // the air, the body stays more open and sinks under raised skis towards the end. Low: the
    // jumper presses flat over skis that lie almost along the path.
    const double airborne=std::max(.5,m_landing-m_takeoff),u=std::clamp((time-m_takeoff)/airborne,0.,1.);
    const float loft=float(m_loft),gust=float(std::clamp(double(s.head),-3.,3.));
    const float late=float(between(u,.35,.95));
    flying.lean+=(5.5f+2.5f*late)*std::max(0.f,loft)+3.5f*std::min(0.f,loft);
    flying.torso+=4.5f*loft+2.f*late*loft;flying.curve+=1.5f*loft;flying.head+=4.f*loft;
    flying.vHalf+=1.3f*loft;flying.heel-=3.f*loft;
    // The feet follow from the gap between the tails, which must never cross.
    constexpr float tail=Skeleton::skiLength-Skeleton::skiTip;
    flying.spacing=.035f+.235f*parallel+spread*(.012f+.05f*parallel)+tail*std::sin(flying.vHalf*.0174533f);
    flying.armOut+=4.f*std::max(0.f,loft)-3.f*std::max(0.f,-loft);flying.armSwing+=3.f*loft;
    const double flight=m_landing-m_takeoff,ready=std::min(.62,flight*.28),open=std::min(.66,flight*.3);
    const bool fall=m_script.landing==Landing::Fall;
    struct Key {double time;const Pose *pose;};
    const Key keys[]{
        {0,&sitting},{m_departure-.35,&sitting},{m_departure+.35,&rising},{m_departure+1.15,&crouch},{m_takeoff-.33,&crouch},{m_takeoff+.015,&pushed},
        {m_takeoff+open,&flying},{m_landing-ready,&flying},{m_landing-.10,&raising},{m_landing+.03,&contact},{m_landing+.30+.25*m_flaws.late,&deep},{m_landing+1.35,&hold},
        {fall?m_stop:m_landing+2.3,fall?&hold:&riding},{std::max(m_landing+2.4,m_stop-2.6),fall?&hold:&riding},{std::max(m_landing+2.5,m_stop-1.1),fall?&hold:&braking},
        {m_stop+.1,fall?&hold:&braking},{m_stop+.9,fall?&hold:happy?&joy:&standing}};
    constexpr int count=int(sizeof(keys)/sizeof(keys[0]));
    const auto keyed=[&](double t) {
        int i=0;while(i+1<count && keys[i+1].time<=t)++i;
        if(i+1>=count)return *keys[count-1].pose;
        const double f=(t-keys[i].time)/std::max(1e-6,keys[i+1].time-keys[i].time);
        return mix(*keys[i].pose,*keys[i+1].pose,float(smooth(f)));
    };
    // The trunk follows the legs and the arms follow the trunk: overlapping action.
    Pose p=keyed(time);
    const Pose trunk=keyed(time-.035),arms=keyed(time-.07);
    p.torso=trunk.torso;p.curve=trunk.curve;p.head=trunk.head;
    p.armSwing=arms.armSwing;p.armOut=arms.armOut;p.elbow=arms.elbow;p.armSplit=arms.armSplit;

    // Skis: glued to the track, then lifted against the airflow, then back to the slope.
    const float ground=-s.angle*degrees;
    if(time<m_takeoff || time>=m_landing)p.skiPitch=ground;
    else {
        const double t=time-m_takeoff;
        // Angle of the skis against the direction of flight. High flyers pull the tips up sooner
        // and further, and keep them up while the path bends down; headwind lifts them a little more.
        const float attack=float(5+27*(1-std::exp(-t/(.34-.07*loft)))+loft*(6.5+4.5*late)+.9*gust);
        const float attackPitch=ground+std::clamp(attack,4.f,46.f)*float(between(t,.02,.5));
        // Landing slope estimated from the last sample on the snow.
        const float slope=-sample(m_landing+2*step).angle*degrees;
        p.skiPitch=attackPitch+(slope+2.5f-attackPitch)*float(between(time,m_landing-ready*1.05,m_landing-.02));
        // Close to the snow there is only room for flatter skis: neither tails nor tips touch it.
        const float under=-s.slope*degrees,high=s.height*std::cos(s.slope),room=std::max(0.f,high-std::min(.16f,.35f*high));
        const float most=std::asin(std::min(1.f,room/(Skeleton::skiLength-Skeleton::skiTip)))*degrees,least=-std::asin(std::min(1.f,room/Skeleton::skiTip))*degrees;
        const float over=p.skiPitch-under,knee=6; // rounded limit, so the movement stays soft
        const float limited=over>most-knee?most-knee*std::exp(-(over-most+knee)/knee):over;
        p.skiPitch=under+std::max(least,limited);
    }
    // Suspension: the legs absorb the impact computed in buildReactions().
    if(!fall){p.extension-=s.squat/.875f;p.torso-=s.squat*95;p.armSwing+=s.squat*70;}
    // The centrifugal force in the transition presses the crouched jumper down.
    if(time>m_departure+1 && time<m_takeoff)p.extension-=.02f*float(between(time,m_takeoff-2.2,m_takeoff-1));
    // Small continuous movements keep the figure alive on the beam and in the track.
    const double idle=time<m_takeoff?1:0;
    p.bodyPitch+=float(idle*(.5*noise(m_script.seed,21,time*.9)+.35*noise(m_script.seed,22,time*7)*between(time,m_departure+1,m_departure+3)));
    p.extension+=float(idle*.004*noise(m_script.seed,23,time*8)*between(time,m_departure+1,m_departure+3));
    if(time<m_departure)p.head+=float(7*noise(m_script.seed,24,time*.6));

    if(style.asymmetry!=0 && time<m_landing) {
        // Uneven take-off: the body leans and turns to its side, the ski of the stronger leg
        // rides higher, and the opposite arm opens to keep the balance.
        const float side=float(std::clamp(style.asymmetry,-1.,1.)),push=float(between(time,m_takeoff-.22,m_takeoff+.12)),calming=float(between(time,m_takeoff+.5,m_takeoff+1.6));
        const float share=side*push*(1.25f-.35f*calming)*float(1-between(time,m_landing-.5,m_landing-.04));
        p.bodyRoll+=5.5f*share;p.heading+=2.6f*share;p.skiLeft+=3.2f*share;p.skiRight-=3.2f*share;
        p.twistLeft+=4*share;p.twistRight+=4*share;p.armLeft+=9*std::max(0.f,share)-3*std::max(0.f,-share);p.armRight+=9*std::max(0.f,-share)-3*std::max(0.f,share);
    }
    p.bodyPitch+=s.pitch*degrees;p.bodyRoll+=s.roll*degrees;p.heading+=s.yaw*degrees;
    p.skiLeft+=s.skiLeft*degrees;p.skiRight+=s.skiRight*degrees;p.twistLeft+=s.twistLeft*degrees;p.twistRight+=s.twistRight*degrees;
    p.armLeft+=s.armLeft*degrees;p.armRight+=s.armRight*degrees;
    if(time<m_landing){const float more=s.spread*float(between(time,m_takeoff+.2,m_takeoff+.8));p.vHalf+=more*degrees;p.spacing+=std::max(0.f,more);}
    else p.spacing+=std::max(-.03f,s.spread*.32f); // skis drifting apart on the snow
    if(time>=m_landing && !fall) { // skis lie on the snow
        const float keep=float(1-between(time,m_landing,m_landing+.12));
        p.skiLeft*=keep;p.skiRight*=keep;p.twistLeft*=keep;p.twistRight*=keep;
        const float turn=float(between(time,m_stop-1.9,m_stop-.5));
        p.heading+=34*turn;p.skiEdge=0;p.twistLeft-=16*turn*float(1-between(time,m_stop-.2,m_stop+.5));p.twistRight=p.twistLeft;
        p.bodyRoll-=12*turn*float(1-between(time,m_stop-.3,m_stop+.4));
    }
    if(fall && time>m_landing) {
        const double slide=between(time,m_landing+.25,m_stop);
        const double side=unit(m_script.seed,5)<.5?-1:1;
        p.heading+=float(side*205*slide);p.bodyRoll+=float(14*noise(m_script.seed,25,time*1.7)*(1-slide));
        p.skiLeft+=float(12*noise(m_script.seed,26,time*2.1)*(1-slide)+8);p.skiRight+=float(12*noise(m_script.seed,27,time*1.9)*(1-slide)+14);
    }
    return p;
}

Frame JumpAnimation::at(double time) const
{
    const Sample s=sample(time);Frame f;
    f.time=time;f.position=QVector3D(s.x,s.y,s.z);f.pathAngle=s.angle;f.speed=s.speed;f.height=s.height;f.distance=s.distance;
    f.wind={s.head,s.cross};f.turbulence=s.turbulence;
    f.phase=time<m_departure?Phase::Waiting:time<m_takeoff?Phase::Inrun:time<m_landing?Phase::Flight:time<m_stop?Phase::Landed:Phase::Finished;
    f.groundAngle=s.angle;
    f.pose=poseAt(time,s);
    if(time>=m_landing) {
        const double t=time-m_landing;
        const bool fall=m_script.landing==Landing::Fall;
        f.spray=float(std::exp(-t*2.6)+std::min(1.0,s.speed/25.)*(fall?.9:.12));
        if(!fall)f.spray+=float(between(time,m_stop-1.8,m_stop-1)*std::min(1.,s.speed/6.)*1.3);
        f.spray*=float(std::min(1.0,s.speed/2.));
    }
    return f;
}

}
