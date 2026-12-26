#include "JumpAnimation.h"
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
constexpr double pi=3.14159265358979323846;
constexpr double gravity=9.81;
constexpr double step=1./240;
constexpr double entryBefore=.25,entryLength=3.2; // seconds in which the body goes over from the push to the flight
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
// Smooth, -1..1. It flows through its points instead of stopping at each of them, and every stream
// has its own points in time: a body in which everything rests at the same moments looks like a machine.
double noise(quint64 seed,int stream,double t)
{
    t+=unit(seed,quint64(stream)*9176+5)*61;
    const double cell=std::floor(t),f=t-cell;const auto at=[&](double n){return unit(seed,quint64(stream)*100003+quint64(qint64(n)+50000))*2-1;};
    const double a=at(cell-1),b=at(cell),c=at(cell+1),d=at(cell+2);
    return .45*(2*b+(c-a)*f+(2*a-5*b+4*c-d)*f*f+(3*b-a-3*c+d)*f*f*f);
}
struct Spring {
    double value=0,speed=0;
    void drive(double target,double frequency,double damping,double dt) {
        speed+=(frequency*frequency*(target-value)-2*damping*frequency*speed)*dt;value+=speed*dt;
    }
};

// What a jumper does on purpose. A correction is a short, smooth movement of several parts of the
// body at once; its result stays for a while and is slowly given up. People never steer like a
// controller: they wait, correct a little too much or too little, and wait again.
struct Moves {
    enum Part {ArmL,ArmR,Swing,Split,ElbowL,ElbowR,Twist,Look,Hip,Knee,AnkleL,AnkleR,EdgeL,EdgeR,OpenL,OpenR,LegL,LegR,AheadL,AheadR,Roll,Pitch,Count};
    using Amount=std::array<double,Count>;
    struct Move {double start,length;Amount amount;};
    Amount held{};QVector<Move> active;
    void add(double start,double length,std::initializer_list<std::pair<Part,double>> parts,double size=1)
    {
        Move m{start,length,{}};for(const auto &p:parts)m.amount[std::size_t(p.first)]=p.second*size;active.append(m);
    }
    void run(double t,double dt)
    {
        static const Amount memory{1.1,1.1,1.5,1.4,1.5,1.5,1.5,1.0,1.8,1.6,.9,.9,.9,.9,1.6,1.6,1.2,1.2,1.4,1.4,.7,.7}; // seconds
        for(int i=0;i<Count;++i)held[std::size_t(i)]-=held[std::size_t(i)]*dt/memory[std::size_t(i)];
        for(int k=int(active.size())-1;k>=0;--k) {
            const double x=(t-active[k].start)/active[k].length;if(x>=1){active.remove(k);continue;}
            if(x>0){const double part=30*x*x*(1-x)*(1-x)*dt/active[k].length;for(int i=0;i<Count;++i)held[std::size_t(i)]+=active[k].amount[std::size_t(i)]*part;}
        }
    }
    double operator[](Part p) const {return held[std::size_t(p)];}
};
}

JumpAnimation::JumpAnimation(const JumpScript &script,const HillGeometry &hill):m_script(script),m_certificate(hill.certificate())
{
    m_script.distance=std::clamp(script.distance,8.0,hill.distanceAt(hill.xEnd()));
    m_quality=std::clamp(.86-.27*script.deduction,0.0,1.0);
    m_samples.reserve(8000);
    // In a training nobody fights for marks: the jumper stands up, lets the skis come down and glides
    // on. Only close to the hill size the landing asks for some work.
    if(script.practice && (script.landing==Landing::Telemark || script.landing==Landing::TwoFeet))m_ease=1-.55*between(m_script.distance,script.k*.95,script.hs*1.06);
    // A jump that failed completely is let go in the same way, also in a contest.
    if(script.resigned && (script.landing==Landing::Telemark || script.landing==Landing::TwoFeet))m_ease=std::max(m_ease,.82+.18*unit(script.seed,872));
    {
        // One dominant flaw and a trace of another, chosen by the seed of the jump.
        // Most jumps lose less than a point, so the first tenths already show and later ones add less.
        // What the judges saw happened partly in the air and partly at the landing, rarely only in one place.
        const double lost=1-std::exp(-std::max(0.,script.deduction+.15)/1.1),part=unit(script.seed,14);
        m_airLoss=std::min(1.1,lost*(.62+.62*part));m_snowLoss=std::min(1.1,lost*(1.24-.62*part))*(1-.9*m_ease);
        const double severity=std::min(1.,m_snowLoss);
        double *flaws[]{&m_flaws.sway,&m_flaws.squat,&m_flaws.backwards,&m_flaws.late,&m_flaws.apart};
        const int main=int(unit(script.seed,11)*5)%5,other=(main+1+int(unit(script.seed,12)*4))%5;
        *flaws[main]=severity;*flaws[other]=severity*.45;
        m_flaws.side=unit(script.seed,13)<.5?-1:1;
    }
    m_size=float(std::clamp(script.style.bodyHeight,150.,205.)/FlightStyle::usualHeight);
    {
        // Most flights are alive, some exceptionally steady, above all the good ones, and a few restless.
        const double chance=unit(script.seed,95),steady=.03+.17*std::max(0.,1-1.3*m_airLoss),more=(chance-steady)/(1-steady);
        m_life=chance<steady?.08+.24*chance/steady:more>.92?1.65:.70+.65*more;
    }
    chooseLanding();
    buildInrun(hill);
    buildFlight(hill);
    if(m_script.landing==Landing::Support)chooseSupport();
    buildOutrun(hill);
    chooseCheer();
    buildInrunMoves();
    buildReactions();
    timeLanding();
    buildEntry();
    buildMotion(0,m_script.landing==Landing::Fall?m_landing:m_stop+4);
    placeHands();
    buildBalance();
    if(m_script.landing==Landing::Fall)buildFall(hill);
}

void JumpAnimation::chooseLanding()
{
    auto &t=m_touch;const auto any=[&](int k){return unit(m_script.seed,quint64(400+k));};
    const auto about=[&](int k,double middle,double reach){return middle+reach*(any(k)+any(k+50)-1);}; // the middle is more likely than the ends
    const double loose=1.15-.35*m_quality; // good landings are alike, but never the same
    // Some sink slowly into a deep telemark and stay there, others only touch it and stand up at once.
    const double deep=any(30);
    t.ready=.64;t.deep=about(1,.25+.16*deep,.09);t.hold=t.deep+about(2,.72+.38*deep,.22);t.gather=std::max(t.hold+.22,about(3,1.55+.95*deep,.45));
    t.split=float(about(4,.24+.07*deep,.09)+.10*m_quality);t.early=float(about(5,.66,.32));t.back=float(about(6,28+12*deep,9));
    t.depth=float(about(7,-.045+.095*deep,.035));t.trunk=float(about(8,0,10*loose));t.rise=float(about(9,0,13));t.rebound=float(about(22,.065,.05));t.head=float(about(23,-3,9));
    t.armsOut=float(about(10,0,16));t.armsSwing=float(about(11,4,23));t.elbow=float(about(12,9,17));t.side=float(about(13,0,19*loose));t.split2=float(about(14,0,22*loose));
    t.tiltLeft=float(about(15,2.6,1.9));t.tiltRight=float(about(16,2.6,1.9));t.slapLeft=about(17,.065,.030);t.slapRight=about(18,.065,.030);
    t.late=about(19,.034,.030)*loose;t.rightFirst=any(20)<.5;t.arms=any(21)<.46?0:any(21)<.76?1:2;
    const bool both=m_script.landing==Landing::TwoFeet;
    if(both) {
        // Long flights end in a deeper, wider position, short ones almost standing.
        const double far=between(m_script.distance,m_script.k*.85,m_script.hs);
        const double weights[]{.9+1.1*far,.9+.5*far,1.5-1.1*far,1.2,.8+.6*far,.9};double all=0,at=0;for(double w:weights)all+=w;
        const double pick=any(31)*all;int kind=0;for(;kind<MannerCount-1;++kind)if((at+=weights[kind])>pick)break;
        t.manner=Manner(kind);
        static constexpr double times[][3]{{.30,.95,1.75},{.26,.80,1.55},{.16,.42,.95},{.24,.66,1.25},{.36,1.05,1.95},{.32,1.45,2.35}}; // lowest point, up again, gliding
        const double slow=.72+.56*any(32);t.deep=times[kind][0]*(.85+.35*any(33));t.hold=t.deep+(times[kind][1]-times[kind][0])*slow;t.gather=t.hold+(times[kind][2]-times[kind][1])*(.75+.6*any(34));
        t.late=.004+.075*any(35)*any(35);t.turn=float(about(36,0,8));t.dip=any(37)<.45?float(.035+.075*any(38)):0.f;t.wave=float(about(39,0,.55));t.hand=float(about(40,0,26));
        if(kind==Upright || kind==Forward)t.arms=2;
    }
    if(const double e=m_ease;e>0) {
        // Soft knees, hanging arms, and the feet stay where they are.
        const int kind=std::min(int(any(41)*CasualCount),CasualCount-1);t.casual=Casual(kind);const bool drawn=kind>=Stretched,ugly=kind==Sprawled || kind==Crumpled;
        const auto to=[&](double &value,double wanted){value+=(wanted-value)*e;};const double slow=.86+.30*any(42);
        // Before the snow: when the jumper begins to stand up; after it: lowest point, up again, gliding.
        static constexpr double times[][4]{{.90,.15,.42,.90},{.80,.30,.85,1.55},{.85,.22,.62,1.15},{.74,.20,.72,1.35},{.43,.52,1.65,2.75},{.56,.92,1.95,2.95},{.46,.60,1.80,2.85},{.41,.40,1.45,2.60}};
        const double *own=times[kind];to(t.ready,own[0]*(.93+.14*any(43))+(resigned() && !drawn?.08:0));
        if(both){to(t.deep,own[1]*slow);to(t.hold,own[2]*slow);to(t.gather,own[3]*slow);}
        else {to(t.deep,(drawn?.34:.21)+.07*any(0));to(t.hold,t.deep+(drawn?.95:.26)+(drawn?.45:.16)*any(2));to(t.gather,t.hold+(drawn?.80:.30)+.25*any(3));}
        t.slapLeft+=.030*e;t.slapRight+=.030*e;
        for(float *part:{&t.depth,&t.trunk,&t.rise,&t.armsOut,&t.armsSwing,&t.side,&t.split2})*part*=float(1-(both?.25:.45)*e);
        if(ugly) { // crooked, one arm anywhere, the knees give way once more
            const float way=any(44)<.5?-1.f:1.f,much=float(e);
            t.turn=way*(9+7*float(any(45)))*much;t.hand=(any(46)<.6?way:-way)*(40+26*float(any(47)))*much;t.wave=way*(.65f+.45f*float(any(48)))*much;t.dip=float(.06+.05*any(49))*much;
            t.side+=way*22*much;t.split2-=way*16*much;t.trunk-=9*much;t.late=.05+.06*any(40);
        }
        if(e>.5 && !both)t.arms=2;
    }
}

void JumpAnimation::timeLanding()
{
    auto &t=m_touch;
    const auto any=[&](int k){return unit(m_script.seed,quint64(400+k));};
    const int touchdown=int(std::lround(m_landing/step));
    // Work in metres above the actual slope. Equal times before touchdown
    // correspond to different heights on steep and flat approaches.
    const double flight=m_landing-m_takeoff;
    const int available=std::min(touchdown,int(.30*flight/step));
    if(available<2){t.ready=.25*flight;return;}
    const auto height=[&](int back){return double(m_samples[touchdown-back].height);};
    const int reference=std::clamp(int(std::round(.8*t.ready/step)),1,available);
    const double base=.90*height(reference);
    const double poor=between(m_script.deduction,.65,2.4);
    const double error=poor*(.24*m_flaws.drop-.23*m_flaws.late+.18*(any(98)-.5));
    const double wanted=base*(1+.10*(any(96)+any(97)-1)+error);
    int back=1;
    while(back<available && height(back)<wanted)++back;
    t.ready=std::max(std::min(.18,.30*flight),back*step);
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
    // A biased take-off sets the tendency. Much of the lateral motion comes later,
    // from uneven loading and corrections whose timing differs between jumps.
    const double side=std::clamp(m_script.style.asymmetry,-1.,1.);
    const auto seed=m_script.seed;
    const double bias=side*(.70+1.05*unit(seed,700));
    const double centering=.90-.56*std::abs(side),damping=1.10-.16*std::abs(side);
    const double delay=.07+.21*unit(seed,701),correction=.45+.40*unit(seed,702);
    const double firstNudge=.16+.55*unit(seed,703),secondNudge=.69+.57*unit(seed,704);
    const double room=.36*hill.widthAt(target);
    const double wander=.9*(unit(seed,707)+unit(seed,708)-1);
    // Flies with an overall aerodynamic efficiency q; returns the height missed at the target.
    double margin=0,middle=0; // of the last flight: smallest height above the needed one, average height half-way
    const auto fly=[&](double q,double high,bool record) {
        margin=1e9;double sum=0;int count=0;
        const double lift=std::exp(.85*q),drag=std::exp(-.5*q);
        const double push=2.5+.5*high;
        double x=0,y=0,z=0,vz=0;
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
            if(record) {
                const double time=i*step;
                // Even a balanced take-off is never perfectly straight: every jump wanders a little.
                double lateral=wander*between(time,.12,.85)*(1-.85*between(progress,.55,.95));
                if(side!=0) {
                    const double entry=between(time,delay,delay+.78);
                    const double counter=between(progress,correction,std::min(.99,correction+.19));
                    const double pulses=firstNudge*noise(seed,705,time*.95)+secondNudge*noise(seed,706,time*.59);
                    lateral+=1.35*bias*entry*(1.7+.95*pulses-1.6*counter);
                }
                // The edges prompt a stronger correction only after the flight has drifted away.
                const double restore=centering*z+1.55*std::copysign(std::max(0.,std::abs(z)-room*.57),z);
                vz+=(.011*air*(wind.cross-vz)+lateral-restore-damping*vz)*step;
            }
            px=x;py=y;x+=vx*step;y+=vy*step;z+=vz*step;
            if(x>=target) {
                const double f=(target-px)/(x-px);
                if(record)m_landing=m_samples.size()*step; // the next sample lies exactly on the landing point
                return py+(y-py)*f-ground;
            }
            const double above=y-hill.landingY(std::max(x,0.0));
            margin=std::min(margin,above-needed(std::max(x,0.0)));
            if(progress>.3 && progress<.75){sum+=above;++count;middle=sum/count;}
            if(vx<.5)break;
        }
        return -1000.0;
    };
    const auto efficiency=[&](double high) {
        double low=-5,top=3;
        for(int i=0;i<27;++i){const double q=(low+top)/2;if(fly(q,high,false)>0)top=q;else low=q;}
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
    // An ordinary flight is higher the longer it is: about 3.4 m on a large hill, 6 m on a flying hill.
    const double usual=std::max(.026*m_script.distance,.018*m_certificate.k);
    double average=std::max(0.0,lowest);
    fly(efficiency(average),average,false);
    if(middle<usual) {
        double below=average,above=1.8;
        for(int i=0;i<7;++i){average=(below+above)/2;fly(efficiency(average),average,false);if(middle<usual)below=average;else above=average;}
    }
    // The same athlete does not fly equally high every time: the take-off of the day lifts a little more or less.
    const double day=.42*(unit(seed,709)+unit(seed,710)-1)*std::clamp(120./m_certificate.k,.55,1.);
    // Headwind under the skis carries the flight higher, wind from behind presses it down to the slope.
    double headwind=0;
    if(m_script.wind){for(double part=.2;part<1.01;part+=.2){const double d=m_certificate.k*part;headwind+=m_script.wind(d,fieldSeconds(-1-d)).head/5;}}
    const double carried=std::clamp(.05*headwind,-.15,.15)*std::clamp(120./m_certificate.k,.6,1.);
    const double high=std::max(lowest,(wanted<0?average+(average-lowest)*wanted:average+.8*wanted)+day+carried),q=efficiency(high);
    const int first=m_samples.size();
    m_residual=fly(q,high,true);
    // Extreme distances can lie outside the physical range. Bend the height over the
    // ground, never the landing point: the distance always agrees with the result.
    const double end=(m_landing-first*step)/step;
    m_maximumHeight=0;bool bent=false;int counted=0;middle=0;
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
        Sample s;s.x=float(x);s.y=float(hill.landingY(x));s.z=float(z);s.angle=s.slope=float(angle);s.speed=float(speed);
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

void JumpAnimation::buildFall(const HillGeometry &hill)
{
    // The last moment in the air continues as a fall of a body with mass; the simple outrun
    // computed before only served to find the pose at the touchdown.
    constexpr double interval=1/120.;const int touch=int(std::lround(m_landing/step));
    const auto posed=[&](double t){const Sample s=sample(t);return solvePose(poseAt(t,s),QVector3D(s.x,s.y,s.z));};
    const auto before=posed(m_landing-interval-1e-4),landed=posed(m_landing-1e-4);
    // The speed of the flight itself: the joints alone, busy with the landing, would tell too little.
    const Sample late=sample(m_landing-1e-4),early=sample(m_landing-.05);const QVector3D flying=QVector3D(late.x-early.x,late.y-early.y,late.z-early.z)/(.05f-1e-4f);
    m_tumble.build(hill,before,landed,interval,flying,m_samples[std::min(touch,int(m_samples.size())-1)].angle,m_script.seed);
    m_samples.resize(touch);
    for(int i=0;i*step<m_tumble.length();++i) {
        const auto motion=m_tumble.motion(i*step);const double x=motion.position.x(),distance=hill.distanceAt(x);
        const WindSample wind=m_script.wind?m_script.wind(distance,fieldSeconds(m_landing+i*step)):WindSample{};
        Sample s;s.x=float(x);s.y=float(hill.landingY(x));s.z=motion.position.z();s.angle=s.slope=float(hill.landingAngle(x));s.speed=float(motion.speed);
        s.distance=float(distance);s.head=float(wind.head);s.cross=float(wind.cross);m_samples.append(s);
    }
    // The distance is measured where the feet touched, also when the hips are behind them.
    m_stop=m_landing+m_tumble.rest();
}

void JumpAnimation::chooseSupport()
{
    // There are many ways to save a landing with the hands: behind, beside or in front of the body,
    // with one hand or both, for a moment or with the whole weight, even sitting on the skis.
    const auto any=[&](int k){return unit(m_script.seed,quint64(800+k));};const auto from=[&](int k,double a,double b){return a+(b-a)*any(k);};
    auto &s=m_support;s.kind=Support(std::min(int(any(0)*SupportCount),SupportCount-1));s.right=any(1)<.5;
    const double first=m_landing+m_touch.deep+.25*m_flaws.late-from(2,.07,.01);
    const double length=s.kind==SeatAndHand?from(3,.45,.85):s.kind==TwoTouches?from(3,.09,.16):s.kind==BothInFront?from(3,.22,.45):from(3,.20,.62);
    const auto touch=[&](double at,double lasting,bool right,float ahead,float side){auto &t=s.touch[s.count++];t.from=at;t.to=at+lasting;t.right=right;t.ahead=ahead;t.side=side*(right?1:-1);};
    const float away=float(from(4,.75,1.15)),wide=float(from(5,.8,1.2));
    switch(s.kind) { // the place is a wish, see placeHands()
    case HandBehind:touch(first,length,s.right,-.30f*away,.26f*wide);break;
    case BothBehind:touch(first,length,s.right,-.26f*away,.17f*wide);touch(first+from(6,.02,.13),length*from(7,.55,1.1),!s.right,-.24f*away,.20f*wide);break;
    case HandBeside:touch(first,length,s.right,-.05f*away,.36f*wide);break;
    case HandInFront:touch(first,length,s.right,.22f*away,.14f*wide);break;
    case BothInFront:touch(first,length,s.right,.20f*away,.09f*wide);touch(first+from(6,.02,.10),length*from(7,.7,1.1),!s.right,.22f*away,.11f*wide);break;
    case TwoTouches:touch(first,length,s.right,.02f,.32f*wide);touch(first+length+from(6,.13,.26),from(7,.12,.30),s.right,-.20f*away,.28f*wide);break;
    default:touch(first+from(6,.02,.10),length,s.right,-.12f*away,.32f*wide);break;
    }
    for(int i=0;i<s.count;++i)s.until=std::max(s.until,s.touch[i].to);
}

void JumpAnimation::placeHands()
{
    // The snow lies where it lies: the hand comes down where the arm reaches from the shoulder.
    const auto high=[&](const auto &t){float most=0;for(double at:{t.from,(t.from+t.to)*.5,t.to}){const Pose p=poseAt(at,sample(at));const float pitch=p.skiPitch/degrees;most=std::max(most,QVector3D::dotProduct(shoulderOf(solvePose(p,QVector3D()),t.right),QVector3D(-std::sin(pitch),std::cos(pitch),0)));}return most;};
    for(int round=0;round<6 && m_support.count;++round) { // the body goes down until the arms are long enough
        float missing=-1;for(int i=0;i<m_support.count;++i)missing=std::max(missing,high(m_support.touch[i])-.60f);
        if(missing<.004f)break;
        m_support.lower=std::min(.45f,m_support.lower+1.1f*missing);
    }
    for(int i=0;i<m_support.count;++i) {
        auto &t=m_support.touch[i];const double middle=(t.from+t.to)*.5;const Pose p=poseAt(middle,sample(middle));const auto body=solvePose(p,QVector3D());
        const float pitch=p.skiPitch/degrees;const QVector3D along(std::cos(pitch),std::sin(pitch),0),above(-along.y(),along.x(),0),shoulder=shoulderOf(body,t.right);
        const float high=QVector3D::dotProduct(shoulder,above)-.075f,reach=std::sqrt(std::max(.0f,.535f*.535f-high*high)),wish=std::hypot(t.ahead,t.side),share=wish>1e-4f?std::min(1.f,reach/wish):0;
        t.ahead=QVector3D::dotProduct(shoulder,along)+t.ahead*share;t.side=shoulder.z()+t.side*share;
    }
}

QVector<JumpAnimation::Touched> JumpAnimation::touches() const
{
    QVector<Touched> list;for(int i=0;i<m_support.count;++i)list.append({m_support.touch[i].from,m_support.touch[i].to,m_support.touch[i].right});return list;
}

void JumpAnimation::chooseCheer()
{
    // Five simple gestures for a good jump; most are made while the skis run out, the others after the stop.
    const auto any=[&](int k){return unit(m_script.seed,quint64(860+k));};
    auto &g=m_letGo;g.right=any(14)<.7;
    const auto lengthOf=[&](int kind){static const double lengths[AngerCount]{1.05,1.25,1.0,1.9,1.7,1.3};return lengths[kind]+.35*any(15);};
    if(resigned()) {
        // No celebration: many wave it off with one hand, others shake the head, slap a thigh, put the hands
        // on the hips, look back up the hill or drop the arms; some only let the arms hang.
        const double kind=any(13);if(kind>.82)return;
        g.kind=kind<.30?Wave:kind<.45?ShakeHead:kind<.56?SlapThigh:kind<.65?HandsOnHips:kind<.74?LookBack:ArmsDrop;g.length=lengthOf(g.kind);
        const double start=m_landing+m_touch.gather+.35+.75*any(16);
        g.from=start+g.length<m_stop-2.1?start:m_stop+.4+.4*any(16);return;
    }
    // A poor contest jump that was not given up: about half of the jumpers show a quiet sign of anger after the stop.
    const bool poor=!m_script.practice && m_script.landing!=Landing::Fall && m_script.landing!=Landing::Support && (m_quality<.5 || m_script.distance<m_script.k*.9);
    if(poor) {
        if(any(17)<.5){const double kind=any(13);g.kind=kind<.3?ShakeHead:kind<.55?SlapThigh:kind<.78?HandsOnHips:LookBack;g.length=lengthOf(g.kind);g.from=m_stop+.5+.5*any(16);}
        return;
    }
    if(m_script.practice || m_script.landing==Landing::Fall || m_script.landing==Landing::Support || m_quality<=.72 || m_script.distance<m_script.k*1.02)return;
    auto &c=m_cheer;c.kind=Cheer(std::min(int(any(0)*CheerCount),CheerCount-1));c.right=any(1)<.72;
    const double length=(c.kind==FistPump?1.15:c.kind==FistsInFront?1.3:c.kind==HandsOnHelmet?2.1:c.kind==Clap?2.0:c.kind==Wings?2.2:c.kind==Salute?1.7:1.6)+.5*any(2),start=m_landing+m_touch.gather+.85+.7*any(3);
    c.from=any(4)<.65 && start+length<m_stop-2.1?start:m_stop+.55+.3*any(3);c.to=c.from+length;
}

void JumpAnimation::celebrate(Pose &p,double time) const
{
    const double t=time-m_cheer.from,length=m_cheer.to-m_cheer.from;const float own=float(unit(m_script.seed,866)),much=float(between(t,0,m_cheer.kind==BothArmsUp || m_cheer.kind==OneArmUp || m_cheer.kind==HandsOnHelmet || m_cheer.kind==Wings || m_cheer.kind==Clap?.44:.30)*(1-between(t,length-.46,length)));
    // One arm on its own: swing, out and elbow of the active one and of the other.
    const auto arms=[&](float swing,float out,float elbow,float swing2,float out2,float elbow2){
        const float right=m_cheer.right?swing:swing2,left=m_cheer.right?swing2:swing;
        p.armSwing+=(.5f*(left+right)-p.armSwing)*much;p.armSplit+=(.5f*(right-left)-p.armSplit)*much;p.elbowTurn*=1-much;
        p.armOut*=1-much;p.armLeft+=((m_cheer.right?out2:out)-p.armLeft)*much;p.armRight+=((m_cheer.right?out:out2)-p.armRight)*much;
        p.elbow*=1-much;p.elbowLeft+=((m_cheer.right?elbow2:elbow)-p.elbowLeft)*much;p.elbowRight+=((m_cheer.right?elbow:elbow2)-p.elbowRight)*much;
    };
    switch(m_cheer.kind) {
    case FistPump: { // the fist goes up in front of the chest and is pulled down to the hip
        const float pull=float(between(t,.30,.46)),again=own>.55f?float(between(t,.66,.80)*(1-between(t,.84,.98))):0;
        arms(58-74*pull+34*again,12+6*pull,104-8*pull,6,20,24);p.torso-=(9*pull-4*again)*much;p.extension-=(.035f*pull-.02f*again)*much;p.head-=(8*pull)*much;break;
    }
    case BothArmsUp:arms(158+8*own,22+8*own,12,160+8*own,26+6*own,16);p.torso+=6*much;p.curve-=3*much;p.head+=11*much;break;
    case FistsInFront: { // clenched, pulled in once with the whole body
        const float pull=float(between(t,.34,.50));
        arms(52-30*pull,18+8*pull,112,50-28*pull,20+8*pull,108);p.torso-=(5+9*pull)*much;p.curve+=5*pull*much;p.extension-=.04f*pull*much;p.head-=(4-14*float(between(t,.6,.9)))*much;break;
    }
    case OneArmUp:arms(166,9+6*own,8,8,18,20);p.torso+=3*much;p.head+=8*much;p.bend+=(m_cheer.right?-5.f:5.f)*much;break;
    case Salute: { // the hand goes to the edge of the helmet, a short nod to the stands
        const float nod=float(between(t,.45,.62)*(1-between(t,.75,.95)));
        arms(72,60,142,4,16,18);p.elbowTurn-=48*much;p.head-=(2+6*nod)*much;p.torso-=3*nod*much;p.look+=(m_cheer.right?6.f:-6.f)*much;break;
    }
    case Wings: { // the arms out like wings, the body sways like a plane in a turn
        const float sway=float(std::sin((t-.3)*2.6)*between(t,.3,.7));
        arms(12,84,6,12,84,6);p.bodyRoll+=7*sway*much;p.bend-=4*sway*much;p.head+=6*much;p.torso+=2*much;break;
    }
    case PointAtFans: { // a straight arm points at the stands, the shoulders turn with it
        const float side=m_cheer.right?1.f:-1.f,jab=float(between(t,.25,.42)*(1-between(t,.55,.75)));
        arms(112+6*jab,28,4,10,18,22);p.twist+=10*side*much;p.look+=8*side*much;p.head+=5*much;break;
    }
    case Clap: { // the hands meet over the head a few times
        const float clap=float(.5+.5*std::cos(std::max(0.,t-.45)*pi*2*2.4));
        arms(150,6+16*clap,40,150,6+16*clap,40);p.head+=9*much;p.torso+=3*much;break;
    }
    case Roar: { // the fists at the shoulders, bent forward, a short shout
        const float shout=float(between(t,.25,.40)*(1-between(t,.95,1.25))),shake=float(std::sin(t*pi*2*5.5))*shout;
        arms(34+3*shake,50,118,34-3*shake,50,118);p.torso-=(4+7*shout)*much;p.head+=(4+8*shout)*much;p.extension-=.03f*shout*much;break;
    }
    default:arms(128,46,132,126,48,134);p.torso+=2*much;p.head+=(4-14*float(between(t,.7,1.1)))*much;break; // cannot believe it
    }
}

void JumpAnimation::letGo(Pose &p,double time) const
{
    const double t=time-m_letGo.from,length=m_letGo.length;const float much=float(between(t,0,.26)*(1-between(t,length-.36,length)));
    const float side=m_letGo.right?1.f:-1.f;
    // One arm on its own, as in a celebration: swing, out and elbow of the active one.
    const auto arm=[&](float swing,float out,float elbow,float weight){
        const float w=much*weight,now=p.armSwing+side*p.armSplit,s=(swing-now)*w*.5f;p.armSwing+=s;p.armSplit+=side*s;
        (m_letGo.right?p.armRight:p.armLeft)+=(out-(m_letGo.right?p.armRight:p.armLeft))*w;(m_letGo.right?p.elbowRight:p.elbowLeft)+=(elbow-(m_letGo.right?p.elbowRight:p.elbowLeft))*w;
    };
    switch(m_letGo.kind) {
    case ShakeHead:p.look+=float(13*std::sin(t*pi*2/.62))*much;p.head-=4*much;return;
    case SlapThigh: { // the hand comes up and falls on the thigh
        const float up=float(between(t,.10,.34)*(1-between(t,.38,.48)));
        arm(-4+46*up,16-4*up,18+52*up,1);p.torso-=(2+4*float(between(t,.38,.50)))*much;p.head-=5*much;return;
    }
    case HandsOnHips: // both hands on the hips, the elbows out, the head a little down
        p.armSwing+=(-5-p.armSwing)*much;p.armSplit*=1-much;p.armOut*=1-much;p.armLeft+=(50-p.armLeft)*much;p.armRight+=(50-p.armRight)*much;
        p.elbow*=1-much;p.elbowLeft+=(110-p.elbowLeft)*much;p.elbowRight+=(110-p.elbowRight)*much;p.elbowTurn+=(90-p.elbowTurn)*much;p.head-=7*much;p.torso+=2*much;return;
    case LookBack: { // turns round to the landing hill, as if the jump could still be found there
        const float back=float(between(t,.15,.60)*(1-between(t,length-.70,length-.25)));
        p.twist+=16*side*back*much;p.look+=48*side*back*much;p.head+=(6*back-5*(1-back))*much;return;
    }
    case ArmsDrop: { // the arms come up a little and fall down hard
        const float lift=float(between(t,.05,.30)*(1-between(t,.42,.56)));
        p.armSwing+=(28*lift-p.armSwing*.5f)*much;p.armLeft+=26*lift*much;p.armRight+=26*lift*much;p.torso-=5*float(between(t,.45,.7))*much;p.head-=6*much;return;
    }
    default:break;
    }
    // One hand comes up loosely and throws the whole jump away.
    const float flick=float(between(t,.32,.50)),now=p.armSwing+side*p.armSplit,swing=(50-72*flick-now)*much*.5f;
    p.armSwing+=swing;p.armSplit+=side*swing;(m_letGo.right?p.armRight:p.armLeft)+=(10+8*flick)*much;(m_letGo.right?p.elbowRight:p.elbowLeft)+=(56-44*flick)*much;
    p.twist+=side*(3-6*flick)*much;p.head-=5*flick*much;
}

void JumpAnimation::buildInrunMoves()
{
    // Nobody sits still in the tracks: the jumper sinks deeper once the speed grows, puts the hands
    // right, looks up at the table, shifts the weight and gathers a moment before the push.
    const quint64 seed=m_script.seed;Moves moves;int count=0;
    const auto any=[&]{return unit(seed,quint64(700+count++));};const auto both=[&]{return 2*any()-1;};
    const double first=m_departure+1.15,last=m_takeoff-.62,size=1.45+.9*m_script.style.wobble;
    moves.add(m_departure+1.25+.45*any(),.45+.3*any(),{{Moves::Knee,-.010-.014*any()},{Moves::Hip,-1.-1.6*any()},{Moves::Swing,2.5*both()}},size);
    for(double t=first+.35+.5*any();t<last;t+=.42+.95*any()) {
        const double length=.26+.30*any(),little=size*(.6+.8*any());
        switch(int(any()*6)) {
        case 0:moves.add(t,length,{{Moves::Knee,.015*both()},{Moves::Hip,2.2*both()}},little);break;                                     // sits differently
        case 1:moves.add(t,length,{{Moves::ArmL,.075*both()},{Moves::ArmR,.075*both()},{Moves::Swing,3.5*both()},{Moves::ElbowL,4*both()},{Moves::ElbowR,4*both()}},little);break; // the hands
        case 2:moves.add(t,length*.8,{{Moves::Pitch,.085},{Moves::Hip,.6}},little);moves.add(t+length+.1+.3*any(),length,{{Moves::Pitch,-.06}},little);break; // a look at the table
        case 3:moves.add(t,length,{{Moves::Roll,.020*both()},{Moves::Twist,1.8*both()},{Moves::AheadL,.010*both()}},little);break;          // the weight from foot to foot
        case 4:moves.add(t,length,{{Moves::Twist,1.6*both()},{Moves::Split,3*both()},{Moves::Look,2.5*both()}},little);break;             // the shoulders
        default:moves.add(t,length,{{Moves::Hip,-1.5},{Moves::Knee,-.008},{Moves::Pitch,.03}},little);break;                             // lower against the air
        }
    }
    moves.add(m_takeoff-.50-.05*any(),.20+.04*any(),{{Moves::Knee,-.012-.016*any()},{Moves::Hip,-.8-1.8*any()},{Moves::Swing,-2.5*any()}});  // gathers for the push
    const int begin=std::max(0,int((m_departure+.8)/step)),leaving=int(std::lround(m_takeoff/step));
    for(int i=begin;i<leaving && i<m_samples.size();++i) {
        auto &s=m_samples[i];const double t=i*step,keep=1-between(t,m_takeoff-.27,m_takeoff-.03),rolling=between(t,m_departure+.9,m_departure+2.4)*keep;
        moves.run(t,step);const auto n=[&](int stream,double frequency){return noise(seed,stream,t*frequency);};
        // The tracks are never quite even: the faster, the more the knees have to swallow, and the
        // trunk and the head answer a little later.
        const double pace=std::min(1.15,std::pow(s.speed/25.,2)),bumps=rolling*(.45+2.2*pace);
        s.knee=float(keep*moves[Moves::Knee]+bumps*(.0040*n(720,3.1)+.0036*n(721,6.7)+.0016*n(722,12.)));
        s.hip=float(keep*moves[Moves::Hip]+bumps*(.55*n(723,2.3)+.40*n(720,3.1)+.25*n(724,7.1)));
        s.swing=float(keep*moves[Moves::Swing]+bumps*(1.1*n(725,1.7)+.7*n(726,5.2)));s.split=float(keep*moves[Moves::Split]+bumps*1.0*n(727,1.3));
        s.elbowLeft=float(keep*moves[Moves::ElbowL]+bumps*1.1*n(728,3.9));s.elbowRight=float(keep*moves[Moves::ElbowR]+bumps*1.1*n(729,4.3));
        s.twist=float(keep*moves[Moves::Twist]+bumps*.5*n(730,1.1));s.look=float(keep*moves[Moves::Look]+rolling*1.2*n(731,.6));
        s.armLeft=float(keep*moves[Moves::ArmL]+bumps*(.016*n(732,2.9)+.012*n(733,7.7)));s.armRight=float(keep*moves[Moves::ArmR]+bumps*(.016*n(734,2.7)+.012*n(735,8.1)));
        s.roll=float(keep*moves[Moves::Roll]+rolling*(.006*n(736,.7)+.004*pace*n(737,2.6)));
        s.nod=float(-keep*moves[Moves::Pitch]+bumps*(.011*n(738,3.0)+.009*n(739,8.3)));
        s.aheadLeft=float(keep*moves[Moves::AheadL]+rolling*.006*n(740,.5));s.aheadRight=-s.aheadLeft;
        s.wristLeft=float(bumps*(.07*n(741,2.2)+.06*n(742,9.1)));s.wristRight=float(bumps*(.07*n(743,2.0)+.06*n(744,8.7)));
    }
}

void JumpAnimation::buildReactions()
{
    const auto &style=m_script.style;const quint64 seed=m_script.seed;
    const double calm=m_quality,duration=m_landing-m_takeoff;
    // What every jump has even without a mistake is kept small; lost marks add to it. The wind is
    // answered calmly as well, as long as nothing goes wrong.
    // quiet: the air itself moves the jumper less.
    const double shaken=std::min(1.,m_airLoss*1.5),shakenOnSnow=std::min(1.,m_snowLoss*1.5),quiet=.80,answer=quiet*(.50+.50*shaken),answerOnSnow=.45+.55*shakenOnSnow;
    const double restless=quiet*(.25+1.5*style.wobble)*(.24+1.67*m_airLoss)*(.45+.55*m_life);
    // Visible corrections in the air: a dip to one side or the trunk that comes up. Lost marks bring
    // more and stronger ones; a clean flight has at most a trace of one.
    struct Lurch {double time,side,size,length,rears;};QVector<Lurch> lurches;
    {
        const int count=int(.05+3.6*m_airLoss+.9*unit(seed,1));
        for(int k=0;k<count;++k) {
            const auto any=[&](int n){return unit(seed,quint64(6200+k*8+n));};
            lurches.append({m_takeoff+duration*(.20+.62*(k+.15+.7*any(0))/count),any(1)<.5?-1.:1.,quiet*(.07+.87*m_airLoss)*(k?.35+.65*any(2):.75+.5*any(2))*(.5+style.wobble),.10+.12*any(3),any(4)<.35?.5+.8*any(5):.25*(2*any(5)-1)});
        }
    }
    Spring pitch,roll,yaw,skiL,skiR,twistL,twistR,armL,armR,spread,squat,openL,openR,bendL,bendR,tailL,tailR,nod,wristL,wristR;
    // Long skis are never still in the air, not even without wind: each one floats on its own, and
    // from time to time one of them drops or turns and has to be caught with the foot.
    const double lively=quiet*(.35+1.3*style.wobble)*(.46+1.25*m_airLoss)*m_life;
    struct Slip {double time;bool left;double drop,turn,edge;};
    QVector<Slip> slips;
    for(double t=m_takeoff+.30+.5*unit(seed,90);t<m_landing-.55;) {
        const int i=int(slips.size())*5;const auto chance=[&](int k){return unit(seed,quint64(100+i+k));};
        slips.append({t,chance(0)<.5,(.5+.9*chance(1))*(chance(2)<.72?-1:.7),2*chance(3)-1,2*chance(4)-1});
        t+=(.30+1.15*unit(seed,quint64(300+i)))*(1.8-.8*shaken);
    }
    int slipped=0;
    const int touchdown=int(std::lround(m_landing/step));
    const double impact=touchdown>0&&touchdown<m_samples.size()?std::max(1.2,double(m_samples[touchdown-1].speed)*std::sin(std::max(0.f,m_samples[touchdown-1].angle-m_samples[touchdown].angle)))*(1-.35*m_ease):2; // loose legs take the blow before it is felt
    // A landing from high above the snow with low marks: the jumper falls into it, loses the line in
    // the air and is pressed down by the impact.
    m_impact=impact;
    const double fallen=std::clamp(.55*(impact-2.4)+.9*std::max(0.,m_loft),0.,1.);
    if(m_script.landing!=Landing::Fall)m_flaws.drop=fallen*std::clamp(1.35*m_snowLoss-.35,0.,1.);
    const auto &flaw=m_flaws;
    // The worse the landing, the longer the fight for the balance, see Struggle.
    const double fight=m_script.landing==Landing::Fall?0:std::clamp(std::max({1.0*flaw.sway,.75*flaw.backwards,.55*flaw.squat,.6*flaw.apart,.8*flaw.drop}),0.,1.);
    double slowHead=0,slowCross=0,lastHead=0,lastCross=0,turbulence=0;
    // The legs hang on the skis: what moves a ski also moves the foot, the knee and the hip of its side.
    Spring legL,legR,aheadL,aheadR;Moves moves;
    double room=1; // how far a reaction may go
    // The jumper feels a change of balance, needs a seventh of a second to answer and looks after the
    // result before the next correction. In between there are small movements in search of a better position.
    constexpr int maxDelay=int(.22/step)+1;
    const int delay=std::clamp(int((.105+.065*unit(m_script.athleteSeed,820)+.035*unit(seed,821))/step),1,maxDelay);
    std::array<std::pair<double,double>,maxDelay> felt{};
    Spring balance,shoulders;
    int answers=0,tries=0;
    double able=m_takeoff+.26+.12*unit(seed,600),attempt=m_takeoff+.55+.7*unit(seed,601);
    const double nerve=.11+.95*std::min(1.5,lively),feet=.15+.85*std::min(1.,m_life); // a steady jumper needs the skis less for it
    const int begin=std::max(0,int((m_takeoff-.2)/step)),leaving=int(std::lround(m_takeoff/step));
    m_tableWind=leaving<m_samples.size()?std::min(1.,std::hypot(double(m_samples[leaving].head),double(m_samples[leaving].cross))/8):0;
    for(int i=begin;i<m_samples.size();++i) {
        auto &s=m_samples[i];const double t=i*step;const Sample ridden=s;
        const bool air=t>=m_takeoff && t<m_landing;
        if(i==begin){slowHead=lastHead=s.head;slowCross=lastCross=s.cross;}
        const double gustHead=s.head-slowHead,gustCross=s.cross-slowCross;
        slowHead+=gustHead*step/.55;slowCross+=gustCross*step/.55;
        const double change=std::hypot(s.head-lastHead,s.cross-lastCross)/step;lastHead=s.head;lastCross=s.cross;
        turbulence+=(std::min(1.0,change/4+.12*std::hypot(gustHead,gustCross))-turbulence)*step/.12;
        s.turbulence=float(turbulence*(air?quiet:1));
        if(i==leaving) {
            // No push is perfectly straight. The body leaves the table with some rotation left,
            // more of it with an unsteady jumper and in a gust.
            const auto chance=[&](int stream){return 2*unit(seed,stream)-1;};
            const double power=(.16+.9*restless)*(1+.35*std::min(3.,std::hypot(gustHead,gustCross)));
            pitch.speed+=.42*power*chance(80);roll.speed+=(.50*chance(81)+.10*s.cross)*power;yaw.speed+=.16*power*chance(82);
            // The skis spring back when the table no longer carries them, the head is left behind for a moment.
            bendL.speed-=.55;bendR.speed-=.55;tailL.speed-=.80;tailR.speed-=.80;nod.speed+=1.1;
            skiL.speed+=1.1*power*chance(83);skiR.speed+=1.1*power*chance(84);twistL.speed+=.8*power*chance(85);twistR.speed+=.8*power*chance(86);
        }
        if(i==touchdown && m_script.landing!=Landing::Fall) {
            // The ground hits back: real vertical speed goes into the legs, the rest into the mistakes.
            squat.speed+=impact*(.56+.38*flaw.squat+.36*flaw.drop);
            spread.speed+=2.1*flaw.apart;
            // The foot that comes first throws its side of the body up, and no impact goes straight through the middle.
            const double first=std::min(2.,m_touch.late/.03);
            const double stiff=(1-.65*m_ease)*answerOnSnow;
            roll.speed+=stiff*((m_touch.rightFirst?-1:1)*.17*first*(.6+.25*impact)+.16*(2*unit(seed,602)-1));pitch.speed+=stiff*.26*(2*unit(seed,603)-1);yaw.speed+=stiff*.10*(2*unit(seed,604)-1)+flaw.side*(.40*flaw.sway+.2*flaw.drop);
            attempt=t+.55+.5*unit(seed,606);
            Struggle::Cause cause;// Nobody stands like a post: nearly every landing has a small step, dip or lean of its own.
            const double little=std::max(.02,(unit(seed,608)<.10?.03:.055+.072*unit(seed,609)+.25*m_snowLoss)*(1-.8*m_ease));
            cause.amount=std::max({little,fight,m_support.kind==NoSupport?0.:.30});cause.side=m_support.kind==NoSupport?flaw.side:m_support.right?1:-1;cause.impact=impact;
            cause.sideways=std::clamp(.30+.5*unit(seed,610)*(1-fight)+(flaw.sway+.45*flaw.drop+.5*flaw.late+.45*flaw.apart+.2*flaw.squat)/std::max(.12,fight),.15,1.);cause.backwards=std::clamp(.35*unit(seed,611)*(1-fight)+(flaw.backwards+.15*flaw.drop)/std::max(.12,fight),0.,1.);
            // Some clean landings need only the normal knee compression.
            if(m_support.kind==NoSupport && m_script.landing==Landing::Telemark) {
                const double clean=1-between(m_script.deduction,1.1,2.2);
                if(unit(seed,612)<.30*clean)cause.amount=0;
                else cause.amount*=1-.15*clean*(1-between(impact,1.8,3.8));
            }
            m_struggle.build(cause,seed);
        }
        const bool snow=i>=touchdown;
        // They calm down for the landing, when the jumper takes them under control.
        const double afloat=air?between(t,m_takeoff+.02,m_takeoff+.45)*(1-.75*between(t,m_landing-.55,m_landing-.10)):0,speedy=std::min(1.25,std::pow(s.speed/25.,2)),free=lively*afloat*(.55+.45*speedy)*(1+.8*turbulence);
        {
            auto &memory=felt[std::size_t(i%delay)];const double tilt=memory.first,tip=memory.second;
            memory={roll.value+.10*roll.speed,pitch.value+.10*pitch.speed};
            const auto any=[&](int k){return unit(seed,quint64(2000+answers*8+k));};const auto share=[&](int k){return .55+.9*any(k);};
            const bool acting=m_script.landing!=Landing::Fall && air && t<m_landing-.16;
            const double care=.020+.016*any(0);
            if(acting && t>=able && std::abs(tilt)>care) {
                const double e=std::clamp(tilt,-.17,.17),sink=std::abs(e);const bool right=e>0; // the side that goes down
                moves.add(t,.19+.17*any(1),{{right?Moves::ArmR:Moves::ArmL,3.1*sink*share(2)},{right?Moves::ArmL:Moves::ArmR,-1.1*sink*share(3)},{Moves::Split,(right?1:-1)*95*sink*(any(4)-.35)},
                    {Moves::Twist,-48*e*share(5)},{Moves::Look,34*e*share(5)},{right?Moves::ElbowL:Moves::ElbowR,60*sink*any(3)},{Moves::Roll,-.55*e},{Moves::Hip,(any(6)-.5)*26*sink}});
                if(air)moves.add(t+.03,.17+.15*any(7),{{right?Moves::AnkleR:Moves::AnkleL,.60*sink*share(6)},{right?Moves::AnkleL:Moves::AnkleR,-.40*sink*share(4)},{Moves::EdgeL,-.75*e*share(2)},{Moves::EdgeR,-.75*e*share(3)},
                    {right?Moves::LegR:Moves::LegL,-.20*sink*share(5)},{right?Moves::LegL:Moves::LegR,.22*sink*share(6)},{right?Moves::AheadL:Moves::AheadR,.10*sink*share(1)}},feet);
                able=t+.27+.36*any(5);++answers;
            } else if(acting && t>=able && std::abs(tip)>care*.95) {
                const double e=std::clamp(tip,-.16,.16);
                moves.add(t,.22+.20*any(1),{{Moves::Hip,-52*e*share(2)},{Moves::Swing,-105*e*(any(3)-.15)},{Moves::ArmL,.9*std::abs(e)*share(4)},{Moves::ArmR,.9*std::abs(e)*share(5)},{Moves::Knee,(any(6)-.7)*.09*std::abs(e)},{Moves::Pitch,-.5*e}});
                if(air)moves.add(t+.02,.20+.16*any(7),{{Moves::AnkleL,-.42*e*share(4)},{Moves::AnkleR,-.42*e*share(5)},{Moves::LegL,-.08*e*share(6)},{Moves::LegR,-.08*e*share(7)}},feet);
                able=t+.27+.36*any(5);++answers;
            }
        }
        if(t>=attempt && m_script.landing!=Landing::Fall && (air?t<m_landing-.75:t<m_landing+2.6)) {
            const auto any=[&](int k){return unit(seed,quint64(4000+tries*8+k));};const auto both=[&](int k){return 2*any(k)-1;};
            const double size=(air?nerve*(.85+.5*m_airLoss):(.38+1.27*m_snowLoss)*(1-.40*m_ease))*(.65+.7*any(0)),length=.24+.30*any(1);const bool right=any(2)<.5;++tries;
            switch(air?int(any(3)*5.99):int(any(3)*2.99)) {
            case 0:moves.add(t,length,{{Moves::ArmL,.17*both(4)},{Moves::ArmR,.17*both(5)},{Moves::Swing,4.5*both(6)},{Moves::ElbowL,7*any(7)},{Moves::ElbowR,7*any(5)}},size);break;
            case 1:moves.add(t,length,{{Moves::Twist,3.4*both(4)},{Moves::Split,6*both(5)},{Moves::Look,3*both(6)}},size);break;
            case 2:moves.add(t,length,{{Moves::Hip,4.4*both(4)},{Moves::Knee,.008*both(5)},{Moves::Swing,3*both(6)}},size);break;
            case 3:moves.add(t,length,{{right?Moves::LegR:Moves::LegL,.026*both(4)},{right?Moves::AheadR:Moves::AheadL,.012*any(5)},{right?Moves::AnkleR:Moves::AnkleL,.045*both(6)},{right?Moves::EdgeR:Moves::EdgeL,.06*both(7)}},size);break;
            case 4:moves.add(t,length,{{Moves::OpenL,.028*both(4)},{Moves::OpenR,.028*both(5)},{Moves::AnkleL,.030*both(6)},{Moves::AnkleR,.030*both(7)}},size);break;
            default:moves.add(t,length*1.3,{{Moves::Hip,-2.6*any(4)},{Moves::ArmL,-.08*any(5)},{Moves::ArmR,-.08*any(6)},{Moves::AnkleL,-.02},{Moves::AnkleR,-.02},{Moves::Knee,.004*any(7)}},size);break; // presses forward again
            }
            attempt=t+length+.16+.95*any(7)/(1+.8*(air?m_airLoss:m_snowLoss));
        }
        moves.run(t,step);
        while(slipped<slips.size() && t>=slips[slipped].time) {
            const auto &e=slips[slipped++];
            (e.left?skiL:skiR).speed+=1.15*e.drop*lively;(e.left?openL:openR).speed+=.55*e.turn*lively;(e.left?twistL:twistR).speed+=1.3*e.edge*lively;
            roll.speed+=.10*(e.left?-1:1)*e.drop*lively;
        }
        if(i==touchdown) {
            const double struck=.7+.8*std::clamp(impact/3.4,.4,1.4); // the skis bend under the weight and whip back
            bendL.speed+=struck*(1.1+.9*unit(seed,91));bendR.speed+=struck*(1.1+.9*unit(seed,92));tailL.speed+=struck*(.9+.7*unit(seed,93));tailR.speed+=struck*(.9+.7*unit(seed,94));
            // The neck and the wrists stop the heavy head and the hands a moment after the feet.
            nod.speed+=1.40*(1-.35*m_ease)*std::min(5.,impact);wristL.speed-=2.6*std::min(4.,impact);wristR.speed-=2.6*std::min(4.,impact);
        }
        const double hold=air?between(t,m_takeoff,m_takeoff+.12):1-between(t,m_landing,m_landing+.9);
        // Nervous right after the take-off and again when preparing the landing.
        const double tense=1+.9*(1-between(t,m_takeoff+.3,m_takeoff+1.1))+.5*(1-m_ease)*between(t,m_landing-.7,m_landing-.1);
        const double power=hold*restless*tense*(1+1.6*turbulence);
        double burst=0,burstLeft=0,burstRight=0,burstRoll=0,burstPitch=0;
        if(air)for(const auto &l:lurches)if(const double near_=std::abs(t-l.time)/l.length;near_<3){const double now=std::exp(-near_*near_)*l.size*hold;burst+=now;(l.side<0?burstLeft:burstRight)+=now;burstRoll+=now*l.side;burstPitch+=now*l.rears;}
        const auto n=[&](int stream,double frequency){return noise(seed,stream,t*frequency);};
        const double wind=hold*(air?answer:answerOnSnow);
        pitch.drive(wind*(.075*gustHead+.008*s.head)+power*.026*n(1,1.3)+.15*burstPitch+.20*afloat*(skiL.value+skiR.value)+moves[Moves::Pitch],snow?5.2:6.5,snow?.72:.42,step);
        squat.drive(0,7.5-2.2*flaw.squat,.42-.10*flaw.squat,step);
        const double losing=air?flaw.drop*between(t,m_landing-.95,m_landing-.25):0; // the last metres of a fall from high above
        roll.drive(wind*(.085*gustCross+.014*s.cross)+power*.036*n(2,1.1)+burstRoll*.23+losing*(.16*flaw.side+.16*n(11,1.6))+.34*afloat*(skiL.value-skiR.value)+moves[Moves::Roll],snow?4.6:6,snow?.74:.38,step);
        yaw.drive(wind*(-.030*gustCross-.010*s.cross)+power*.012*n(3,.8),5,.5,step);
        skiL.drive(wind*(.085*gustHead+.030*gustCross)+power*.035*n(4,2.3)-burstLeft*.30+moves[Moves::AnkleL],15,.22,step);
        skiR.drive(wind*(.085*gustHead-.030*gustCross)+power*.035*n(5,2.1)-burstRight*.30+moves[Moves::AnkleR],15,.22,step);
        twistL.drive(wind*.060*gustCross+power*.045*n(6,2.6)+burstLeft*.35+moves[Moves::EdgeL],13,.25,step);
        twistR.drive(wind*.060*gustCross+power*.045*n(7,2.4)+burstRight*.35+moves[Moves::EdgeR],13,.25,step);
        const auto floating=[&](int stream){const double both=n(stream%10+40,.8);return free*(.030*both+.048*n(stream,.75)+.040*n(stream+1,2.2)+.012*speedy*n(stream+2,6.3));};
        skiL.speed+=225*floating(20)*step;skiR.speed+=225*floating(30)*step;
        twistL.speed+=169*free*(.050*n(23,1.0)+.040*n(24,2.8))*step;twistR.speed+=169*free*(.050*n(33,.9)+.040*n(34,3.0))*step;
        openL.drive(free*(.030*n(25,.7)+.022*n(26,1.9))+afloat*moves[Moves::OpenL],11,.32,step);openR.drive(free*(.030*n(35,.65)+.022*n(36,2.0))+afloat*moves[Moves::OpenR],11,.32,step);
        legL.drive(afloat*.09*skiL.value+free*(.018*n(50,.55)+.009*n(51,1.6))+moves[Moves::LegL],9.5,.42,step);legR.drive(afloat*.09*skiR.value+free*(.018*n(52,.5)+.009*n(53,1.7))+moves[Moves::LegR],9.5,.42,step);
        aheadL.drive(free*(.0075*n(54,.5)+.0040*n(55,1.4))-.05*afloat*skiL.value+moves[Moves::AheadL],8,.5,step);aheadR.drive(free*(.0075*n(56,.45)+.0040*n(57,1.5))-.05*afloat*skiR.value+moves[Moves::AheadR],8,.5,step);
        // The air bends the skis upwards and they swing back; on the snow the tips still bounce.
        const double lifting=air?.050*speedy*between(t,m_takeoff+.05,m_takeoff+.5):0;
        bendL.drive(lifting+free*(.022*n(27,2.6)+.024*n(28,6.4))-.022*skiL.speed*afloat,30,.14,step);
        bendR.drive(lifting+free*(.022*n(37,2.7)+.024*n(38,6.1))-.022*skiR.speed*afloat,30,.14,step);
        // The tails are shorter and stiffer, so they swing faster and less than the tips.
        tailL.drive(.4*lifting+free*.012*n(29,4.1)+.014*skiL.speed*afloat,38,.16,step);
        tailR.drive(.4*lifting+free*.012*n(39,4.3)+.014*skiR.speed*afloat,38,.16,step);
        // The head is kept still by the neck and shakes a little in rough air. The hands steer:
        // the palm on the sinking side turns against the air.
        const double rough=air?speedy*(.25+turbulence):snow?.35*std::min(1.,s.speed/25.):0;
        nod.drive(-.45*pitch.value*hold+rough*(.020*n(14,4.6)+.010*n(15,9.0)),13,.34,step);
        wristL.drive(air?afloat*(.10+std::max(0.,-roll.value)*2.2-std::max(0.,roll.value)*.9+.09*n(16,1.4)+rough*.10*n(17,6.5)):0,16,.40,step);
        wristR.drive(air?afloat*(.10+std::max(0.,roll.value)*2.2-std::max(0.,-roll.value)*.9+.09*n(18,1.5)+rough*.10*n(19,6.1)):0,16,.40,step);
        // Arms counter the roll: the hand on the falling side opens.
        const double reflex=1.1; // the rest is done on purpose, a little later
        armL.drive(std::max(0.0,-roll.value)*reflex+moves[Moves::ArmL]+.12*std::abs(gustHead)*wind+power*.06*(1+n(8,1.7))+burstLeft*1.05+burstRight*.45+losing*(.55+.45*n(12,2.3)),9,.5,step);
        armR.drive(std::max(0.0,roll.value)*reflex+moves[Moves::ArmR]+.12*std::abs(gustHead)*wind+power*.06*(1+n(9,1.9))+burstRight*1.05+burstLeft*.45+losing*(.55+.45*n(13,2.1)),9,.5,step);
        spread.drive(wind*(-.012*gustHead)+power*.012*n(10,1.2),snow?3:8,snow?.55:.4,step);
        // In a storm the jumper fights harder instead of tumbling: every reaction has a soft limit.
        const auto within=[](double value,double limit){return float(limit*std::tanh(value/limit));};
        room+=((snow?2.0:1+.5*losing)-room)*step/.08;
        s.pitch=within(pitch.value,.24*room);s.roll=within(roll.value,.33*room);s.yaw=within(yaw.value,.20*room);s.skiLeft=within(skiL.value,.26);s.skiRight=within(skiR.value,.26);
        s.twistLeft=within(twistL.value,.36);s.twistRight=within(twistR.value,.36);s.armLeft=within(armL.value,1.15*room);s.armRight=within(armR.value,1.15*room);s.spread=float(spread.value);s.squat=float(squat.value);
        s.openLeft=within(openL.value,.11);s.openRight=within(openR.value,.11);
        s.bendLeft=within(snow?std::abs(bendL.value):bendL.value,.16);s.bendRight=within(snow?std::abs(bendR.value):bendR.value,.16);
        s.tailLeft=within(snow?std::abs(tailL.value):tailL.value,.07);s.tailRight=within(snow?std::abs(tailR.value):tailR.value,.07);
        s.nod=within(nod.value,.24);s.wristLeft=within(wristL.value,.65);s.wristRight=within(wristR.value,.65);
        s.legLeft=within(legL.value,.045);s.legRight=within(legR.value,.045); // the legs stay nearly straight in the airs.aheadLeft=within(aheadL.value,.025);s.aheadRight=within(aheadR.value,.025);
        s.swing=within(moves[Moves::Swing],26);s.split=within(moves[Moves::Split],20);s.elbowLeft=within(moves[Moves::ElbowL],22);s.elbowRight=within(moves[Moves::ElbowR],22);
        // The ski catches the gust first. Hips follow its tilt and the shoulders countersteer
        // a fraction later. The underdamped recovery is continuous across wind samples.
        const double imbalance=std::clamp((skiL.value-skiR.value)+.05*gustCross,-.32,.32);
        balance.drive(afloat*imbalance,10,.53,step);
        shoulders.drive(balance.value,13,.64,step);
        const double correction=shoulders.value*afloat*(.55+.45*shaken);
        s.twist=within(moves[Moves::Twist]-15*balance.value*afloat,11);s.look=within(moves[Moves::Look],12);s.hip=within(moves[Moves::Hip]+5*std::abs(correction),9);
        s.armLeft+=float(1.35*std::max(0.,correction));s.armRight+=float(1.35*std::max(0.,-correction));
        s.look+=float(11*correction);s.knee=within(moves[Moves::Knee],.05);
        if(t<m_takeoff) { // the last movements in the tracks
            s.roll+=ridden.roll;s.nod+=ridden.nod;s.armLeft+=ridden.armLeft;s.armRight+=ridden.armRight;s.wristLeft+=ridden.wristLeft;s.wristRight+=ridden.wristRight;s.aheadLeft+=ridden.aheadLeft;s.aheadRight+=ridden.aheadRight;
            s.swing+=ridden.swing;s.split+=ridden.split;s.elbowLeft+=ridden.elbowLeft;s.elbowRight+=ridden.elbowRight;s.twist+=ridden.twist;s.look+=ridden.look;s.hip+=ridden.hip;s.knee+=ridden.knee;
        }
    }
}

void JumpAnimation::buildEntry()
{
    // From the push into the flight. Muscles need a moment to build up their force and the limbs
    // have mass, so every part starts gently, moves in its own time and settles with a small swing:
    // the body tips forward first, then the trunk flattens, then the skis come up and open, the
    // arms follow last. The rhythm belongs to this jump; unsteady jumpers and a gust spoil it more.
    const quint64 seed=m_script.seed;
    m_disorder=std::clamp(.20+.75*m_script.style.wobble*(.30+1.6*(1-m_quality))+.35*m_tableWind,.14,1.6);
    const int leaving=std::clamp(int(std::lround(m_takeoff/step))-1,0,int(m_samples.size())-1);
    m_tablePitch=-m_samples[leaving].angle*degrees;
    struct Part {
        double onset,lag,frequency,damping,rest,last;
        double force=0,value=0,speed=0;
        void move(double t,double disturbance,double haste) {
            // Most of the way with the swing of the push; for the rest the air has to carry first, and it is searched for.
            force+=((t>=onset?1-rest+rest*smooth((t-onset-.20)/last):0.)-force)*step/lag;
            // Fast limbs carry past the target when the jumper is already fighting rotation.
            // As they slow, full control returns and the correction dies out.
            const double effort=std::min(1.,std::abs(speed)/frequency*2.6);
            const double control=std::max(.32,damping-(.22+.22*haste)*disturbance*effort);
            speed+=(frequency*frequency*(force-value)-2*control*frequency*speed)*step;value+=speed*step;
        }
    };
    int number=0;const double tempo=.68+.27*unit(seed,97); // some press into the flight sooner, others take their time, but nobody is there at once
    const auto part=[&](double onset,double lag,double frequency,double damping,double loose=1,double waits=1) {
        const int i=number++;const double d=m_disorder*loose;
        return Part{onset+.045*d*unit(seed,40+i),lag,frequency*tempo*(1+.14*d*(2*unit(seed,50+i)-1)),std::clamp(damping-.18*d*unit(seed,60+i),.40,.95),waits*(.13+.15*unit(seed,quint64(640+i))),.50+.50*unit(seed,quint64(650+i))};
    };
    // The V is nearly there within half a second; only its last part waits for the air.
    Part lean=part(-.125,.050,8.8,.86,.6),reach=part(-.02,.050,9.0,.60),trunk=part(-.085,.050,9.0,.80,.8),arms=part(-.095,.060,8.0,.62),heel=part(-.075,.045,10.5,.85),
         left=part(-.005,.045,14.,.66,1,.4),right=part(-.005,.045,14.,.66,1,.4),raiseLeft=part(-.030,.055,9.2,.66,1.5),raiseRight=part(-.030,.055,9.2,.66,1.5);
    m_entry.clear();
    const double haste=std::max(0.,m_script.style.entrySpeed);
    double disturbance=0;
    int i=std::max(0,leaving-int(entryBefore/step));
    for(double t=-entryBefore;t<entryLength;t+=step) {
        // Follow the actual rotation and gusts of this attempt, on the same clock as entry().
        while(i+1<m_samples.size() && m_script.style.entryTime((i+1)*step-m_takeoff)<=t)++i;
        const auto &now=m_samples[i], &prev=m_samples[std::max(0,i-1)];
        const double rotation=std::hypot(now.pitch-prev.pitch,now.roll-prev.roll)/step;
        const double load=(rotation+.32*now.turbulence)*(.85+.6*m_disorder+.55*haste);
        disturbance+=(std::tanh(load)-disturbance)*step/.055;
        for(Part *p:{&lean,&reach,&trunk,&arms,&heel,&left,&right,&raiseLeft,&raiseRight})p->move(t,disturbance,haste);
        Entry e;e.lean=float(lean.value);e.reach=float(reach.value);e.trunk=float(trunk.value);e.arms=float(arms.value);e.heel=float(heel.value);
        e.left=float(left.value);e.right=float(right.value);e.raiseLeft=float(raiseLeft.value);e.raiseRight=float(raiseRight.value);e.skis=.5f*(e.raiseLeft+e.raiseRight); // never both skis at the same instant
        // While the legs fall behind the body, the hips open and the trunk keeps its direction for
        // a moment; the hands lag behind the trunk that goes down.
        e.unfold=float(1.5*lean.speed);e.trail=float(2.2*trunk.speed);
        m_entry.append(e);
    }
}

JumpAnimation::Entry JumpAnimation::entry(double time) const
{
    const double position=(m_script.style.entryTime(time-m_takeoff)+entryBefore)/step;
    if(position<=0 || m_entry.isEmpty())return {};
    const int i=std::min(int(position),int(m_entry.size())-1),next=std::min(i+1,int(m_entry.size())-1);const float f=float(position-i);
    if(next==i)return m_entry[i];
    Entry result;const auto *a=reinterpret_cast<const float *>(&m_entry[i]),*b=reinterpret_cast<const float *>(&m_entry[next]);auto *out=reinterpret_cast<float *>(&result);
    for(std::size_t n=0;n<sizeof(Entry)/sizeof(float);++n)out[n]=a[n]+(b[n]-a[n])*f;
    return result;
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

double JumpAnimation::load(double time) const
{
    if(time>=m_takeoff && time<m_landing)return 0;
    const double from=time<m_takeoff?0:m_landing,to=time<m_takeoff?m_takeoff-step:m_stop,a=std::clamp(time-.09,from,to),b=std::clamp(time+.09,from,to);
    if(b-a<.02)return 1;
    const Sample now=sample(time),before=sample(a),after=sample(b);
    return std::clamp(std::cos(double(now.angle))+now.speed*(before.angle-after.angle)/(b-a)/gravity,0.,3.);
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

namespace {
// The joints that follow their aim like springs: how fast (hertz) and how damped each one is.
struct Muscle {float Pose::*joint;double frequency,damping;};
const Muscle muscles[]{
    {&Pose::lean,7.5,.85},{&Pose::extension,9,.80},{&Pose::torso,5.2,.66},{&Pose::curve,4.2,.62},{&Pose::head,3.7,.58},
    {&Pose::armSwing,3.2,.52},{&Pose::armOut,3.2,.52},{&Pose::elbow,3.6,.60},{&Pose::elbowTurn,3.2,.75},{&Pose::armSplit,2.9,.52},
    {&Pose::armLeft,3.3,.50},{&Pose::armRight,3.0,.50},{&Pose::twist,2.7,.62},{&Pose::look,2.4,.72},{&Pose::heading,3.0,.80}};
constexpr double motionStep=1./120;
constexpr std::size_t muscleCount=sizeof(muscles)/sizeof(muscles[0]);
}

void JumpAnimation::buildMotion(double from,double to)
{
    static_assert(muscleCount+1==std::size_t(motionCount),"every joint has its place, the direction of the trunk comes last");
    std::array<Spring,motionCount> joints;m_motion.clear();m_motion.reserve(int((to-from)/motionStep)+2);
    const auto wanted=[&](double t){return aim(t,sample(t));};
    const Pose first=wanted(from);for(std::size_t j=0;j<muscleCount;++j)joints[j].value=first.*muscles[j].joint;joints[muscleCount].value=first.skiPitch;
    bool landed=false;const double hit=1.22*std::clamp(m_impact/3.6,.45,1.35)*(1-.5*m_ease);
    for(int i=0;from+i*motionStep<=to+motionStep;++i) {
        const double t=from+i*motionStep;const Pose target=i?wanted(t):first;
        if(!landed && t>=m_landing && m_script.landing!=Landing::Fall) {
            // The snow stops the feet, everything above them wants to go on.
            landed=true;const double sides=.7+.6*unit(m_script.seed,140);
            const auto push=[&](int joint,double speed){joints[std::size_t(joint)].speed+=speed*hit*(.45+1.1*unit(m_script.seed,quint64(141+joint)));};
            push(2,-58);push(3,44);push(4,-125);push(5,55);push(6,-185);push(10,-70*sides);push(11,-70*(2-sides));push(9,60*(2*unit(m_script.seed,160)-1));push(12,26*(2*unit(m_script.seed,161)-1));
        }
        std::array<float,motionCount> now;
        // The trunk is heavy: when both skis rise or sink together, it keeps its direction and follows later.
        for(int k=0;k<2;++k)joints[muscleCount].drive(target.skiPitch,1.15*2*pi,.80,motionStep/2);
        now[muscleCount]=float(joints[muscleCount].value);
        for(int j=0;j<int(muscleCount);++j) {
            auto &joint=joints[std::size_t(j)];const auto &muscle=muscles[j];
            for(int k=0;k<2;++k)joint.drive(target.*muscle.joint,muscle.frequency*2*pi,muscle.damping,motionStep/2);
            now[std::size_t(j)]=float(joint.value);
        }
        m_motion.append(now);
    }
}

Pose JumpAnimation::poseAt(double time,const Sample &s) const
{
    Pose p=aim(time,s);
    if(!m_motion.isEmpty()) {
        const double place=std::clamp(time/motionStep,0.,double(m_motion.size()-1)-1e-6);const int i=int(place);const float f=float(place-i);
        const auto &a=m_motion[i],&b=m_motion[std::min(i+1,int(m_motion.size())-1)];
        for(std::size_t j=0;j<muscleCount;++j)p.*muscles[j].joint=a[j]+(b[j]-a[j])*f;
        if(time>m_takeoff+.35 && time<m_landing) {
            const float carried=a[muscleCount]+(b[muscleCount]-a[muscleCount])*f,free=float(between(time,m_takeoff+.40,m_takeoff+1.1)*(1-between(time,m_landing-m_touch.ready-.15,m_landing-m_touch.ready*.6)));
            p.bodyPitch+=.85f*free*(carried-p.skiPitch);
        }
    }
    // Ninety kilometres an hour: the air shakes everything that sticks out, hands most of all.
    const bool air=time>=m_takeoff && time<m_landing;const quint64 seed=m_script.seed;
    const double pace=std::min(1.2,double(s.speed)*s.speed/(26.*26.)),shake=pace*(time<m_takeoff?.45+.55*between(time,m_takeoff-.05,m_takeoff):1-.45*between(time,m_landing-.12,m_landing+.08)-.50*between(time,m_landing+1,m_landing+4))*(.75+1.1*m_script.style.wobble)*(1+1.9*s.turbulence)*(.40+.60*m_life);
    // The blow of the landing goes through the whole body and rings for a moment.
    if(const double since=time-m_landing;since>0 && since<.7 && m_script.landing!=Landing::Fall) {
        const double ring=std::clamp(m_impact/3.4,.5,1.6)*(1-.5*m_ease)*std::exp(-since*8.5)*smooth(since/.034);const auto jolt=[&](int stream,double frequency,double size){return float(ring*size*noise(seed,stream,time*frequency));};
        p.torso+=jolt(260,13,3.4);p.curve+=jolt(261,15,2.6);p.head+=jolt(262,14,6.);p.look+=jolt(263,11,4.);p.twist+=jolt(264,10,3.);p.bend+=jolt(265,12,3.2);p.extension+=jolt(266,16,.014);
        // The arms are heavy and hang on the shoulders: the blow reaches them later and slower.
        const double later=smooth((since-.012)/.085);
        p.armLeft+=float(later)*jolt(267,9,10.);p.armRight+=float(later)*jolt(268,8.4,10.);p.elbow+=float(later)*jolt(269,9.6,8.);p.wristLeft+=float(later)*jolt(270,12,22.);p.wristRight+=float(later)*jolt(271,11,22.);
    }
    // Skis thrown across the track do not slip, they bite and let go again and again.
    if(const float skid=m_script.landing==Landing::Fall?0.f:float(between(time,m_stop-1.75,m_stop-1.2)*(1-between(time,m_stop-.18,m_stop+.02))*std::min(1.,s.speed/5.));skid>0) {
        const auto bite=[&](int stream,double frequency,float size){return skid*size*float(noise(seed,stream,time*frequency));};
        p.heading+=bite(272,8,3.2f);p.extension+=bite(273,11,.020f);p.torso+=bite(274,9,2.6f);p.bodyRoll+=bite(275,7,2.4f);p.bend+=bite(276,8,2.6f);p.armLeft+=bite(277,7,5.f);p.armRight+=bite(278,8,5.f);p.head+=bite(279,10,1.8f);
    }
    if(shake>.01) {
        const auto tremble=[&](int stream,double frequency,double size){return float(shake*size*(.65*noise(seed,stream,time*frequency)+.35*noise(seed,stream+1,time*frequency*1.9)));};
        p.torso+=tremble(200,6.5,.55);p.curve+=tremble(202,8,.45);p.head+=tremble(204,7.5,.75);p.lean+=tremble(206,5.5,.22);
        p.armLeft+=tremble(208,8.5,1.9);p.armRight+=tremble(210,9.1,1.9);p.armSplit+=tremble(212,7.7,1.2);p.elbow+=tremble(214,9.5,1.7);
        p.wristLeft+=tremble(216,10.5,7);p.wristRight+=tremble(218,11.2,7);p.look+=tremble(220,4.5,.8);p.twist+=tremble(222,4.1,.7);
        if(air) { // the skis most of all in the middle of the flight
            const float free=float(between(time,m_takeoff,m_takeoff+.15)*(1-between(time,m_landing-.25,m_landing-.02)));
            p.skiLeft+=free*tremble(224,7.3,.55);p.skiRight+=free*tremble(226,7.9,.55);p.twistLeft+=free*tremble(228,6.1,.8);p.twistRight+=free*tremble(230,6.6,.8);
        }
    }
    if(time>m_landing-.4 && time<m_landing+.9 && m_script.landing!=Landing::Fall) // a foot lifted by its ski carries the hips for this moment
        p.extension+=.60f*.5f*(p.raiseLeft+p.raiseRight)/(Skeleton::thigh+Skeleton::shin)*float(between(time,m_landing-.4,m_landing-.2)*(1-between(time,m_landing+.1,m_landing+.9)));
    if(time>=m_landing && m_script.landing!=Landing::Fall)m_struggle.apply(p,time-m_landing); // sudden, so past the muscles
    if(m_support.lower>0) {
        const float part=m_support.lower*float(between(time,m_landing+.02,m_support.touch[0].from)*(1-between(time,m_support.until,m_support.until+.40))),side=m_support.right?1:-1;
        const bool two=m_support.kind==BothBehind || m_support.kind==BothInFront,front=m_support.kind==HandInFront || m_support.kind==BothInFront;
        p.extension-=.55f*part;if(!two){p.bend+=85*part*side;p.bodyRoll+=26*part*side;}p.torso+=(front?-75:m_support.kind==HandBeside?-25:two?105:60)*part;
    }
    const auto square=[](float x){return x*x;};
    if(time>m_takeoff && time<m_landing) {
        // Wide skis need longer legs: the hips come as close as the knees, which are never quite straight, allow.
        constexpr float leg=Skeleton::thigh+Skeleton::shin;
        const float apart=p.spacing-Skeleton::hipWidth,lifted=.5f*std::abs(p.raiseLeft-p.raiseRight);
        p.extension=std::sqrt(std::max(.1f,square(std::min(.993f,p.extension))-std::max(0.f,square(apart)-.005f)/square(leg)-.5f*square(lifted)/square(leg)));
    }
    if(const float stays=float(1-between(time,m_landing+m_touch.gather,m_landing+m_touch.gather+.5));time>m_takeoff && stays>0) {
        // Arms that fight for the balance stop before they point straight ahead: there the elbow would turn over.
        // Later the limit fades, so that the arms do not jump when it ends.
        const auto kept=[stays](float x){return x>58?x+(58+24*std::tanh((x-58)/24)-x)*stays:x;};const float left=kept(p.armSwing-p.armSplit),right=kept(p.armSwing+p.armSplit);
        p.armSwing=.5f*(left+right);p.armSplit=.5f*(right-left);
    }
    if(time>m_takeoff-.2 && time<m_landing+.1) {
        // Nobody flies with locked knees: the longer of both legs decides how far the hips can be.
        const auto body=solvePose(p,QVector3D());float longest=0;
        for(int side=0;side<2;++side){const int thigh=side?Bone::ThighR:Bone::ThighL,boot=side?Bone::BootR:Bone::BootL;longest=std::max(longest,(body.bones[std::size_t(thigh)].map(Skeleton::joint(thigh))-body.bones[std::size_t(boot)].map(Skeleton::joint(boot))).length());}
        const float over=longest/(Skeleton::thigh+Skeleton::shin)-.9945f,knee=.010f;
        if(over>-knee)p.extension-=1.04f*(over>knee?over:square(over+knee)/(4*knee));
    }
    // Knees bend against the calves softly, never against a wall.
    if(p.extension<.46f)p.extension=.34f+.12f*std::exp((p.extension-.46f)/.12f);
    p.extension=std::clamp(p.extension,.34f,.993f);p.elbow=std::max(p.elbow,0.f);
    return p;
}

void JumpAnimation::buildBalance()
{
    // What flies along a smooth curve is the middle of the body. Whatever the legs and the skis do
    // happens around it, so the feet give way as much as the body would have to.
    m_balance.clear();const int count=int(std::ceil((m_landing-m_takeoff)/balanceStep))+1;if(count<40)return;
    QVector<QVector3D> middle(count);
    for(int i=0;i<count;++i){const double t=std::min(m_landing-1e-4,m_takeoff+i*balanceStep);const auto body=solvePose(poseAt(t,sample(t)),QVector3D());middle[i]=(body.pelvis*.6f+body.chest*.4f)*m_size;}
    constexpr int reach=34;double weights[reach+1];for(int k=0;k<=reach;++k)weights[k]=std::exp(-.5*std::pow(k*balanceStep/.23,2));
    m_balance.resize(count);
    for(int i=0;i<count;++i) {
        QVector3D sum;double total=0;for(int k=-reach;k<=reach;++k){const double w=weights[std::abs(k)];sum+=middle[std::clamp(i+k,0,count-1)]*float(w);total+=w;}
        const double t=i*balanceStep,keep=.9*between(t,.20,.75)*(1-between(t,m_landing-m_takeoff-.75,m_landing-m_takeoff-.22));
        m_balance[i]=(sum/float(total)-middle[i])*float(keep);
    }
}

static float skiSpacing(double arrangement,float spread,float angle)
{
    const float parallel=float(std::clamp(arrangement,0.,1.));
    const float crossing=float(std::clamp(-arrangement/.05,0.,1.));
    constexpr float tail=Skeleton::skiLength-Skeleton::skiTip;
    return std::max(.06f,.035f+.235f*parallel+spread*(.012f+.05f*parallel)
        +tail*std::sin(angle/degrees)-.085f*crossing);
}

void bendFlightPose(Pose &pose,float asymmetry)
{
    pose.bend+=9*asymmetry;
    pose.twist+=7*asymmetry;
    pose.shift+=.042f*asymmetry;
    pose.skiLeft+=4.2f*asymmetry;
    pose.skiRight-=4.2f*asymmetry;
    pose.raiseLeft+=.025f*asymmetry;
    pose.raiseRight-=.025f*asymmetry;
    pose.armSplit+=5*asymmetry;
}

double FlightStyle::entryTime(double elapsed) const
{
    // Keep the push intact. Ease into the individual tempo over the first 100 ms.
    if(elapsed<=0 || entrySpeed==0)return elapsed;
    const double ramp=elapsed<.1?5*elapsed*elapsed:elapsed-.05;
    return elapsed+ramp*entrySpeed*(entrySpeed<0?.32:.48);
}

void FlightStyle::openSkis(Pose &pose,float strength) const
{
    // Redistribute the opening angle without changing the total V or steering the body.
    const float bias=float(skiAsymmetry)*strength*std::clamp(.65f*pose.vHalf,0.f,5.5f);
    pose.openLeft-=bias;
    pose.openRight+=bias;
}

float FlightStyle::armMotion(double seconds,double phase,double wind) const
{
    if(armHeight<=0)return 0;
    // Both arms follow the same uneven beat, with brief quieter stretches.
    const double beat=seconds*(6.4+.8*std::sin(phase))+phase+.45*std::sin(2.1*seconds+phase);
    const double amplitude=(7.+2.*wobble)*armHeight*(.72+.28*std::sin(2.7*seconds+phase))
                           *(1.+.30*std::clamp(wind/3.,0.,1.));
    return float(amplitude*std::sin(beat));
}

Pose flightPose(const FlightStyle &style)
{
    const float spread=float(style.skiSpread-.5)*2;
    const float flat=float(style.forwardLean*(.6+.4*style.forwardLean)-.5)*2;
    const float forward=std::max(0.f,flat),upright=std::max(0.f,-flat);
    const float parallel=float(std::clamp(style.parallelSkis,0.,1.)),opening=1-parallel;
    Pose pose;
    pose.lean=std::max(2.f,11-16*forward+14*upright);
    pose.extension=.99f;
    pose.torso=-2-25*forward+17*upright;
    pose.curve=4-2*forward;
    pose.head=-40-10*forward+4*upright;
    pose.armSwing=-9-7*forward+3*upright;
    pose.armOut=17-5*forward;
    // A shared shoulder angle sets the habitual hand height. Keep the low end
    // near the torso, leaving independent balance corrections free to act.
    const float arms=float(std::clamp(style.armHeight,-1.,1.));
    const float target=arms>0 ? -29.f : 2.f;
    pose.armSwing+=std::abs(arms)*(target-pose.armSwing);
    pose.armOut+=1.5f*arms;
    pose.elbow=6-2.f*std::max(0.f,arms);
    pose.vHalf=4.5f+11.f*opening+spread*(1.2f+2.6f*opening);
    pose.skiEdge=3+5*opening;
    pose.heel=33;
    if(style.parallelSkis<0) {
        pose.vHalf-=30.f*float(style.parallelSkis);
        pose.raiseLeft+=.014f*float(std::clamp(-style.parallelSkis/.05,0.,1.));
    }
    pose.spacing=skiSpacing(style.parallelSkis,spread,pose.vHalf);
    return pose;
}

Pose JumpAnimation::aim(double time,const Sample &s) const
{
    const auto &style=m_script.style;
    const float spread=float(style.skiSpread-.5)*2,flat=float(style.forwardLean*(.6+.4*style.forwardLean)-.5)*2; // the middle of the scale is .4 of the way to flat
    const float quality=float(m_quality);
    static const auto make=[](float spacing,float lean,float extension,float torso,float curve,float head,float swing,float out,float elbow) {
        Pose p;p.spacing=spacing;p.lean=lean;p.extension=extension;p.torso=torso;p.curve=curve;p.head=head;p.armSwing=swing;p.armOut=out;p.elbow=elbow;return p;
    };
    // On the beam: the hands rest on it beside the hips. Then the trunk leans over the knees, the
    // hands push off backwards and trail behind until the body has folded over the skis.
    Pose sitting=make(.165f,121,.63f,100,9,20,-4,21,5),leaning=make(.165f,119,.635f,84,14,10,-5,20,4);
    for(Pose *pose:{&sitting,&leaning}) { // the beam has one height for everybody: the knees make the difference
        const float rise=(Skeleton::thigh+Skeleton::shin)*std::sin(pose->lean*.0174533f),foot=Skeleton::ankle+.035f;
        pose->extension=std::clamp(((foot+rise*pose->extension)/m_size-foot)/rise,.40f,.95f);
    }
    const Pose released=make(.165f,111,.655f,60,15,2,-46,17,5);
    Pose rising=make(.165f,103,.605f,36,15,-1,-30,14,6);
    Pose crouch=make(.165f,99,.550f,11,14,-7,-9,9,4);
    // Every jumper sits in the tracks in their own way.
    const auto arms_=[](Pose &pose,float swing,float out,float elbow,float turn,float wrist) {pose.armSwing=swing;pose.armOut=out;pose.elbow=elbow;pose.elbowTurn=turn;pose.wristLeft=pose.wristRight=wrist;};
    switch(style.inrun) {
    case FlightStyle::Compact:
        crouch=make(.160f,98,.580f,12,16,-5,0,0,0);arms_(crouch,-9,21,56,98,0);arms_(rising,-26,19,30,92,0);break;
    case FlightStyle::HandsHigh:
        crouch=make(.170f,99,.555f,9,13,-9,0,0,0);arms_(crouch,-19,21,26,118,-34);arms_(rising,-34,19,15,110,-18);break;
    case FlightStyle::WideArms:
        crouch=make(.172f,99,.540f,7,17,-14,0,0,0);arms_(crouch,-14,38,44,82,-34);arms_(rising,-30,33,24,60,-18);break;
    case FlightStyle::Deep:
        crouch=make(.165f,102,.470f,4,19,-4,0,0,0);arms_(crouch,-19,22,12,60,-12);crouch.armRight=20;crouch.armLeft=-8;crouch.armSplit=-5;rising.extension=.56f;break;
    default:break;
    }
    // The crouch holds almost to the edge; the push is short and hard, the knees nearly straight
    // and the chest high in front of the feet when the skis leave the table.
    Pose pushed=make(.165f,76,.990f,50,5,4,-8,10,4);pushed.heel=9;
    const float forward=std::max(0.f,flat);
    Pose flying=flightPose(style);
    Pose raising=make(.15f,60,.955f,60,3,-8,18,62,8);raising.vHalf=4;raising.heel=10;
    // On the way to the snow everybody opens the arms differently, and not always alike.
    const Touch &own_=m_touch;
    raising.torso+=own_.rise;raising.lean+=.7f*own_.rise;raising.armLeft=.6f*own_.side;raising.armRight=-.6f*own_.side;raising.armSplit=.6f*own_.split2;raising.elbow+=.5f*own_.elbow;raising.armSwing+=.6f*own_.armsSwing;
    if(own_.arms==1){raising.armOut=40;raising.armSwing+=32;}else if(own_.arms==2){raising.armOut=34;raising.armSwing-=12;raising.elbow+=8;}else raising.armOut+=.6f*own_.armsOut;
    if(const float drop=float(m_flaws.drop);drop>0) { // falls into the landing: upright too soon, arms wide, legs reaching for the snow
        raising.torso+=15*drop;raising.lean+=13*drop;raising.armOut+=30*drop;raising.armSwing+=26*drop;raising.head-=8*drop;raising.extension=std::min(.99f,raising.extension+.03f*drop);raising.spacing+=.03f*drop;
    }
    const float loose=float(m_ease); // how much of the careless landing replaces the usual one
    if(loose>0){Pose lazy=make(.15f,73,.965f,76,3,-5,2,11,12);lazy.vHalf=4;lazy.heel=7;
        if(own_.casual>=Stretched){lazy.torso=own_.casual==Sinking?70:own_.casual==Stretched?50:58;lazy.head=-8;lazy.armSwing=-12;} // low over the snow there is no time left to stand up
        else if(own_.casual==Sprawled){lazy.armOut=34;lazy.torso=68;}
        raising=mix(raising,lazy,.85f*loose);}
    Pose contact,deep,hold,resting; // resting: the end of a support by the hands
    switch(m_script.landing) {
    case Landing::Telemark: {
        // The feet touch the snow not yet fully apart; the front one slides on while the rear knee goes down.
        contact=make(.085f,86+.3f*own_.rise,.905f-.3f*own_.depth,84+.5f*own_.rise+.5f*own_.trunk,3,-6,15+own_.armsSwing,72+own_.armsOut,7+own_.elbow);contact.stagger=own_.split*own_.early;contact.heelBack=.7f*own_.back;
        deep=make(.085f,89,.785f-.05f*quality-own_.depth,93+own_.trunk,1,own_.head,3+.8f*own_.armsSwing,80+own_.armsOut,7+.8f*own_.elbow);deep.stagger=own_.split+.06f;deep.heelBack=own_.back;
        hold=deep;hold.extension+=own_.rebound;hold.torso=97+.6f*own_.trunk;hold.head=.4f*own_.head;hold.armOut=73+.7f*own_.armsOut;hold.armSwing=2+.5f*own_.armsSwing;
        if(own_.arms==2)contact.armOut-=14;else if(own_.arms==1)contact.armSwing+=12;
        if(loose>0) { // a step in passing: one foot a little ahead, the knees hardly bent, up again at once
            Pose lazy=make(.09f,89,.935f,85,3,-4,3,24,14);lazy.stagger=.6f*own_.split*own_.early;lazy.heelBack=.35f*own_.back;contact=mix(contact,lazy,loose);
            lazy=make(.09f,91,.885f,86,3,-2,5,27,15);lazy.stagger=.75f*own_.split;lazy.heelBack=.55f*own_.back;deep=mix(deep,lazy,loose);
            lazy=make(.10f,91,.945f,89,3,2,3,18,14);lazy.stagger=.55f*own_.split;lazy.heelBack=.3f*own_.back;hold=mix(hold,lazy,loose);
        }
        break;
    }
    case Landing::TwoFeet: {
        // First the landing that has to be stood, then the same one when nothing depends on it.
        const float ahead=own_.split2<0?-1.f:1.f; // the foot that comes first
        switch(own_.manner) {
        case WideLegs: // the skis far apart, the arms out to the sides
            contact=make(.19f,90,.88f,72,4,-4,14,66,10);deep=make(.235f,97,.67f,61,7,-2,15,70,14);hold=make(.22f,95,.79f,70,6,0,11,52,16);break;
        case Upright: // hardly gives way at all
            contact=make(.115f,88,.925f,81,3,-6,5,42,9);deep=make(.12f,92,.80f,73,5,-4,12,44,14);hold=make(.12f,92,.90f,82,4,0,5,30,12);break;
        case HalfStep: // a telemark that stayed at its beginning
            contact=make(.10f,88,.90f,76,3,-5,18,60,9);deep=make(.10f,92,.75f,75,4,-3,13,62,11);hold=make(.10f,93,.85f,83,4,0,9,46,13);
            contact.stagger=.10f*ahead;deep.stagger=.18f*ahead;hold.stagger=.14f*ahead;for(Pose *pose:{&deep,&hold})pose->heelBack=9;break;
        case Seated: // the weight on the tails, the arms in front hold the balance
            contact=make(.13f,97,.83f,70,6,0,42,40,18);deep=make(.15f,110,.58f,59,11,4,60,32,24);hold=make(.14f,105,.69f,65,8,2,46,30,26);break;
        case Forward: // bent over the skis, the arms stay behind
            contact=make(.12f,87,.87f,57,7,-12,-12,42,9);deep=make(.125f,92,.66f,33,12,-20,-28,34,10);hold=make(.13f,93,.75f,41,11,-15,-22,28,12);break;
        default:
            contact=make(.12f,90,.86f,66,5,-4,34,56,14);deep=make(.13f,99,.62f,48,10,0,44,58,18);hold=make(.13f,98,.74f,56,8,0,36,46,18);
        }
        if(loose>0) {
            Pose first,low,up;
            switch(own_.casual) {
            case SkiingHome: // sits back a little, the hands near the thighs
                first=make(.14f,94,.90f,74,5,0,20,20,36);low=make(.15f,102,.75f,65,8,2,28,21,52);up=make(.15f,99,.84f,72,7,2,21,18,46);break;
            case Stroll: // a step in passing
                first=make(.10f,89,.935f,83,3,-3,4,24,12);low=make(.10f,92,.855f,81,4,-1,9,26,16);up=make(.11f,92,.935f,88,4,2,4,17,14);
                first.stagger=.12f*ahead;low.stagger=.20f*ahead;up.stagger=.14f*ahead;low.heelBack=8;break;
            case Sprawled: // ugly: the feet far apart and not together, the arms anywhere
                first=make(.20f,92,.90f,73,7,-7,12,40,18);low=make(.25f,98,.75f,59,12,-9,24,46,34);up=make(.235f,96,.85f,68,10,-5,14,30,28);
                first.stagger=.09f*ahead;low.stagger=.15f*ahead;up.stagger=.10f*ahead;break;
            case Stretched: // still flying when the skis touch, the chest comes up long after them
                first=make(.11f,82,.935f,56,6,-9,-18,13,6);low=make(.12f,90,.84f,57,9,-7,-9,15,11);up=make(.125f,92,.90f,71,7,-3,-3,13,12);break;
            case Sinking: // touches the snow upright, the knees give way slowly and come up slowly
                first=make(.12f,89,.955f,85,3,-3,0,16,12);low=make(.13f,98,.73f,70,8,0,22,20,38);up=make(.13f,95,.87f,79,6,2,12,16,24);break;
            case Drooping: // tired: the shoulders hang, the arms dangle in front
                first=make(.13f,88,.92f,64,9,-10,10,11,14);low=make(.135f,94,.81f,47,16,-13,26,7,18);up=make(.14f,94,.875f,55,14,-13,20,6,18);break;
            case Crumpled: // ugly: gives way like an empty sack and crawls up again
                first=make(.15f,92,.87f,62,10,-8,24,32,26);low=make(.185f,105,.62f,44,18,-11,36,34,44);up=make(.17f,100,.76f,53,16,-13,25,20,40);
                low.stagger=.10f*ahead;up.stagger=.08f*ahead;break;
            default: // hardly gives way at all
                first=make(.115f,89,.955f,87,2,-4,-5,13,10);low=make(.12f,91,.895f,84,3,-2,11,13,20);up=make(.125f,91,.955f,89,3,2,-3,11,12);
            }
            contact=mix(contact,first,loose);deep=mix(deep,low,loose);hold=mix(hold,up,loose);
        }
        // Nobody is symmetrical: the shoulders turn a little, one arm does more than the other.
        for(const auto &[pose,part]:{std::pair<Pose *,float>{&contact,.6f},{&deep,1.f},{&hold,.7f}}) {
            pose->twist+=part*own_.turn;pose->bodyRoll+=part*.28f*own_.turn;pose->bend-=part*.35f*own_.turn;pose->look-=part*.5f*own_.turn;pose->shift+=part*.0022f*own_.turn;
            (own_.hand>0?pose->armLeft:pose->armRight)+=part*std::abs(own_.hand)*(1-.35f*loose);pose->armSplit+=part*.5f*own_.hand;
        }
        break;
    }
    case Landing::Support:
        contact=make(.14f,98,.80f,62,6,0,30,62,12);hold=make(.16f,106,.68f,60,8,0,20,52,16);
        {
            const float r=m_support.right?1:-1;float free=0; // the other arm looks for balance
            switch(m_support.kind) {
            case HandBehind:deep=make(.16f,146,.30f,112,6,12,-6,44,10);deep.bodyRoll=7*r;deep.bend=20*r;deep.twist=20*r;free=46;break;
            case BothBehind:deep=make(.18f,150,.28f,124,8,22,-40,34,8);deep.bend=5*r;break;
            case HandBeside:deep=make(.19f,112,.44f,60,6,0,6,56,10);deep.bodyRoll=26*r;deep.bend=30*r;deep.shift=.05f*r;deep.twist=8*r;free=52;hold.bodyRoll=5*r;break;
            case HandInFront:deep=make(.16f,98,.40f,12,17,-6,40,30,12);deep.bodyRoll=5*r;deep.bend=12*r;deep.twist=-15*r;free=34;hold.torso=44;break;
            case BothInFront:deep=make(.17f,93,.44f,5,18,-8,58,22,10);deep.bend=4*r;hold.torso=40;break;
            case TwoTouches:deep=make(.18f,120,.38f,66,8,4,0,52,10);deep.bodyRoll=23*r;deep.bend=26*r;deep.shift=.04f*r;deep.twist=12*r;free=56;hold.bodyRoll=4*r;break;
            default:deep=make(.15f,155,.20f,100,11,10,-14,44,12);deep.bodyRoll=5*r;deep.bend=17*r;deep.twist=14*r;free=38;break;
            }
            (m_support.right?deep.armLeft:deep.armRight)+=free;
            resting=deep;resting.extension+=.04f;resting.torso-=4;resting.armSplit+=12*r;resting.bend*=.9f; // the weight goes on over the hand
        }
        break;
    case Landing::Fall:
        contact=make(.14f,104,.74f,64,6,0,36,70,12);
        deep=make(.22f,176,.60f,160,8,60,60,78,30);deep.lift=.16f;deep.vHalf=16;deep.skiEdge=12;
        hold=deep;hold.lift=.20f;break;
    }
    if(m_script.landing==Landing::TwoFeet || m_script.landing==Landing::Support) {
        const float part=m_script.landing==Landing::Support?.35f:1.f;
        for(Pose *pose:{&contact,&deep,&hold,&resting}){pose->torso+=part*own_.trunk;pose->armOut+=part*own_.armsOut;pose->armSwing+=part*1.2f*own_.armsSwing;pose->elbow+=.8f*own_.elbow;pose->stagger+=part*(m_support.kind==NoSupport?.10f:.55f)*(own_.early-.7f);}
        deep.extension-=part*own_.depth;deep.spacing+=.03f*(own_.split-.36f)*5*part;
    }
    if(m_script.landing!=Landing::Fall) {
        deep.extension-=float(.034*std::clamp(m_impact-2.2,-.6,2.)); // the harder the snow comes, the deeper
        for(Pose *pose:{&contact,&deep}){pose->armLeft+=own_.side;pose->armRight-=own_.side;pose->armSplit+=own_.split2;}
        hold.armLeft+=.5f*own_.side;hold.armRight-=.5f*own_.side;hold.armSplit+=.5f*own_.split2;
        for(Pose *pose:{&contact,&deep,&hold}){const float bent=float(2*unit(m_script.seed,451)-1)*.7f*std::max(0.f,own_.elbow);pose->elbowLeft+=bent;pose->elbowRight-=bent;} // never both arms alike
    }
    // The outrun. The feet come together, the jumper straightens up and lets the skis run: the
    // weight goes from foot to foot, the arms hang and swing, the eyes look for the distance.
    Pose gather=make(.13f,97,.80f,70,7,0,18,40,20);
    Pose gliding=make(.15f,94,.935f,83,4,3,6,17,15);
    Pose braking=make(.19f,104,.69f,70,8,0,30,50,24);
    Pose standing=make(.15f,93,.965f,86,2,4,4,14,12);
    if(loose>0) {
        gather=mix(gather,make(.14f,92,.945f,86,4,3,3,12,14),loose);gliding=mix(gliding,make(.155f,92,.96f,89,4,2,2,10,12),loose);braking=mix(braking,make(.18f,99,.79f,78,7,0,16,32,20),.8f*loose);
        gliding.look=(unit(m_script.seed,870)<.5?-1:1)*(7+13*float(unit(m_script.seed,871)))*loose; // towards the scoreboard
    }
    const bool sad=!m_script.practice && (resigned() || m_script.distance<m_script.k*.86 || m_quality<.45);
    if(resigned()){gliding.look*=.3f;for(Pose *pose:{&gather,&gliding,&standing}){pose->torso-=6;pose->curve+=4;pose->head-=5;}} // no interest in the scoreboard
    if(sad){for(Pose *pose:{&gliding,&standing}){pose->torso-=7;pose->curve+=7;pose->head-=17;pose->armOut-=3;}} // shoulders and eyes down

    // A late telemark: both feet touch together and the split only follows on the snow.
    if(m_script.landing==Landing::Telemark && m_flaws.late>0) {
        contact.stagger*=float(1-.85*m_flaws.late);contact.heelBack*=float(1-.85*m_flaws.late);
        deep.stagger*=float(1-.5*m_flaws.late);deep.heelBack*=float(1-.45*m_flaws.late);hold.stagger*=float(1-.2*m_flaws.late);
    }
    if(style.rightFootFirst)for(Pose *pose:{&contact,&deep,&hold})pose->stagger=-pose->stagger;
    if(const float drop=float(m_flaws.drop);drop>0){deep.extension-=.13f*drop;deep.torso-=22*drop;deep.armSwing+=24*drop;deep.armOut-=12*drop;hold.extension-=.05f*drop;hold.torso-=7*drop;}
    if(m_flaws.backwards>0){deep.lean+=float(13*m_flaws.backwards);deep.torso-=float(9*m_flaws.backwards);}
    // A high flight looks different from a low one. High: the skis come up steeply against
    // the air, the body stays more open and sinks under raised skis towards the end. Low: the
    // jumper presses flat over skis that lie almost along the path.
    const double airborne=std::max(.5,m_landing-m_takeoff),u=std::clamp((time-m_takeoff)/airborne,0.,1.);
    const float loft=float(FlightStyle::poseLoft(m_loft)),gust=float(std::clamp(double(s.head),-3.,3.));
    const float late=float(between(u,.35,.95));
    const float yielding=1-.65f*forward; // who lies flat does so in a high flight too
    flying.lean+=yielding*((5.5f+2.5f*late)*std::max(0.f,loft)+3.5f*std::min(0.f,loft));
    flying.torso+=yielding*(4.5f*loft+2.f*late*loft);flying.curve+=1.5f*loft;flying.head+=4.f*loft;
    flying.vHalf+=1.3f*loft;flying.heel-=3.f*loft;
    // Nobody keeps one position from the table to the landing. The jumper first presses close to the
    // skis, then lets the V grow and opens the body to the air; on the way the place over the
    // skis is searched for again and again, differently in every jump.
    {
        const quint64 seed=m_script.seed;const double t=std::max(0.,time-m_takeoff);
        const float alive=float((.36+.6*style.wobble+.5*std::min(1.,m_airLoss))*(.25+.75*m_life)*between(t,.25,1.1)*(1-.6*between(u,.86,.98)));
        const auto own=[&](int k){return float(.6+.8*unit(seed,quint64(120+k)));};
        const auto drift=[&](int stream,double frequency){return alive*float(.62*noise(seed,stream,t*frequency)+.38*noise(seed,stream+1,t*frequency*2.3));};
        const float early=float(1-between(u,.08,.45)),opening=float(between(u,.10,.55)),end=float(between(u,.55,.95));
        // After the push the hips stay bent for a while and open only with the growing pressure of the air.
        const float closed=float(1-between(t,.15+.35*unit(seed,quint64(130)),1.0+.9*unit(seed,quint64(131))));
        flying.lean+=yielding*(3.f+6.f*float(unit(seed,quint64(132))))*closed;flying.torso-=yielding*3.5f*float(unit(seed,quint64(134)))*closed;flying.extension-=(.006f+.018f*float(unit(seed,quint64(133))))*closed;
        flying.lean+=yielding*(-2.4f*own(0)*early+3.4f*own(1)*end)+3.6f*yielding*drift(60,.55);
        flying.torso+=yielding*(-1.5f*own(2)*early+2.8f*own(3)*end)+6.6f*yielding*drift(62,.60);
        // A second press towards the skis. The timing follows the athlete more than
        // the attempt. The head stays up and the hands settle after the torso.
        const double centre=.32+.29*unit(m_script.athleteSeed,822)+.22*(unit(seed,823)-.5);
        const auto press=[&](double phase){
            return float(between(phase,centre-.25,centre)*(1-between(phase,centre+.045,.96)));
        };
        const float reach=yielding*float((1.3+3.1*unit(seed,824))*between(t,.18,.72));
        flying.torso-=reach*press(u);
        flying.lean-=.36f*reach*press(u+.03);
        flying.head+=.55f*reach*press(u-.015);
        flying.armSwing-=.65f*reach*press(u-.035);
        flying.curve+=3.f*drift(64,.45);flying.head+=5.5f*drift(66,.70);
        flying.extension=std::min(.994f,flying.extension+.009f*drift(68,.65)-.008f*own(4)*end);
        flying.vHalf+=-.8f*own(5)*early+1.5f*own(6)*opening-.9f*own(7)*end+2.4f*drift(70,.50);
        flying.skiEdge+=3.2f*drift(72,.75);flying.heel+=2.6f*drift(74,.6);
        flying.armOut+=6.5f*drift(76,.8)+2.5f*own(8)*end;flying.armSwing+=6.f*drift(78,.65);
        if(style.armHeight>0){
            const double wind=std::hypot(s.head,s.cross)+s.turbulence;
            flying.armSwing+=float(between(t,.20,.75)*(1-between(u,.82,.98)))
                *style.armMotion(t,6.283185*unit(seed,841),wind);
        }
        // The jumper steers with the hands and the shoulders: each hand on its own, always a little.
        flying.armLeft+=8.f*drift(82,1.15);flying.armRight+=8.f*drift(84,1.05);flying.armSplit+=4.5f*drift(86,.9);flying.elbow+=7.f*std::max(0.f,drift(88,.8));
        flying.wristLeft+=16.f*drift(90,1.3);flying.wristRight+=16.f*drift(92,1.2);flying.twist+=2.6f*drift(94,.7);flying.look+=3.5f*drift(96,.5);
        if(style.parallelSkis>=0)flying.vHalf=std::max(2.2f,flying.vHalf);
    }
    constexpr float tail=Skeleton::skiLength-Skeleton::skiTip;
    flying.spacing=skiSpacing(style.parallelSkis,spread,flying.vHalf);
    flying.armOut+=4.f*std::max(0.f,loft)-3.f*std::max(0.f,-loft);flying.armSwing+=3.f*loft;
    const double flight=m_landing-m_takeoff,ready=std::min(m_touch.ready,flight*.30);
    const double disorder=m_disorder;
    const auto enter=[&](double t) {
        Pose p=flying;const Entry e=entry(t);
        const auto part=[&](float Pose::*member,float f){p.*member=pushed.*member+(flying.*member-pushed.*member)*f;};
        const float wide=std::min(e.left,e.right);
        part(&Pose::lean,e.lean);part(&Pose::extension,e.reach);
        for(auto member:{&Pose::torso,&Pose::curve})part(member,e.trunk);
        part(&Pose::head,e.skis); // the skis carry the zero of every angle: the eyes stay on the landing hill
        for(auto member:{&Pose::armSwing,&Pose::armOut,&Pose::elbow,&Pose::elbowTurn,&Pose::armLeft,&Pose::armRight,&Pose::armSplit,&Pose::wristLeft,&Pose::wristRight,&Pose::twist,&Pose::look})part(member,e.arms);
        for(auto member:{&Pose::heel,&Pose::heelBack})part(member,e.heel);
        for(auto member:{&Pose::vHalf,&Pose::skiEdge,&Pose::spacing})part(member,wide);
        p.torso+=e.unfold;p.armSwing+=e.trail;p.extension=std::min(p.extension,.992f);
        p.openLeft=(flying.vHalf-pushed.vHalf)*(e.left-wide);p.openRight=(flying.vHalf-pushed.vHalf)*(e.right-wide);
        // The arms search for balance before they come to rest.
        const double x=t-m_takeoff+.045;if(x<=0)return p;
        const double search=disorder*std::exp(-x/.40)*smooth(x/.22);
        p.armLeft+=float(search*(9+15*unit(m_script.seed,70))*(.5+.5*std::sin(x*(8+3.5*unit(m_script.seed,71)))));
        p.armRight+=float(search*(9+15*unit(m_script.seed,72))*(.5+.5*std::sin(x*(8+3.5*unit(m_script.seed,73))+.8)));
        p.armSwing+=float(search*9*(unit(m_script.seed,74)-.35));
        return p;
    };
    Pose inAir;
    const bool fall=m_script.landing==Landing::Fall;
    const bool propped=m_support.kind!=NoSupport;const double lowest=m_landing+m_touch.deep+.25*m_flaws.late;
    const double together=std::max(m_landing+m_touch.gather,propped?m_support.until+1.:0.);
    struct Key {double time;const Pose *pose;};
    const Key keys[]{
        {0,&sitting},{m_departure-.62,&sitting},{m_departure-.02,&leaning},{m_departure+.26,&released},{m_departure+.70,&rising},{m_departure+1.45,&crouch},{m_takeoff-.31,&crouch},{m_takeoff+.005,&inAir},
        {m_landing-ready,&inAir},{m_landing-.10,&raising},{m_landing+.03,&contact},{lowest,&deep},{propped?m_support.until:lowest+1e-5,propped?&resting:&deep},{std::max(m_landing+m_touch.hold,propped?m_support.until+.42:0.),&hold},
        {fall?m_stop:together,fall?&hold:&gather},{together+.75,fall?&hold:&gliding},{together+1.,fall?&hold:&gliding},{std::max(together+1.1,m_stop-2.5),fall?&hold:&gliding},{std::max(together+1.2,m_stop-1.3),fall?&hold:&braking},
        {m_stop+.05,fall?&hold:&braking},{m_stop+.8,fall?&hold:&standing}};
    constexpr int count=int(sizeof(keys)/sizeof(keys[0]));
    const auto keyed=[&](double t) {
        inAir=enter(t);
        int i=0;while(i+1<count && keys[i+1].time<=t)++i;
        if(i+1>=count)return *keys[count-1].pose;
        const double f=(t-keys[i].time)/std::max(1e-6,keys[i+1].time-keys[i].time);
        Pose p=mix(*keys[i].pose,*keys[i+1].pose,float(smooth(f)));
        if(keys[i+1].pose==&inAir && keys[i].pose==&crouch) {
            // The push goes through the body from the hips to the feet, fastest just before the edge.
            const auto later=[&](float Pose::*member,double power){p.*member=crouch.*member+(inAir.*member-crouch.*member)*float(smooth(std::pow(f,power)));};
            later(&Pose::torso,.84);later(&Pose::curve,.84);later(&Pose::lean,1.08);later(&Pose::extension,1.05);later(&Pose::heel,1.6);
        }
        return p;
    };
    Pose p=keyed(time);
    if(m_cheer.kind!=NoCheer && time>m_cheer.from && time<m_cheer.to)celebrate(p,time);
    if(m_letGo.from>0 && time>m_letGo.from && time<m_letGo.from+m_letGo.length)letGo(p,time);
    if(m_script.landing==Landing::TwoFeet && time>m_landing) {
        // The knees give way a second time, and the weight goes from one foot to the other.
        const double since=time-m_landing,again=(since-m_touch.deep-.16)/.46;
        if(m_touch.dip>0 && again>0 && again<1)p.extension-=m_touch.dip*float(std::pow(std::sin(pi*again),2));
        const float sway=m_touch.wave*float(std::sin(since*(4.1+1.5*unit(m_script.seed,441)))*smooth(since/.25)*std::exp(-since*.75));
        p.shift+=.030f*sway;p.bodyRoll+=2.6f*sway;p.bend-=3.2f*sway;p.raiseLeft+=.035f*std::max(0.f,sway-.35f);p.raiseRight+=.035f*std::max(0.f,-sway-.35f);
    }

    // Skis: glued to the track, then lifted against the airflow, then back to the slope.
    const float ground=time>m_takeoff-2*step && time<m_takeoff?float(m_tablePitch):-s.angle*degrees;
    constexpr float behind=Skeleton::skiLength-Skeleton::skiTip;float nearly=0; // how close the touchdown is
    if(time<m_takeoff || time>=m_landing)p.skiPitch=ground;
    else {
        const double t=time-m_takeoff;
        // Angle of the skis against the direction of flight. High flyers pull the tips up sooner
        // and further, and keep them up while the path bends down; headwind lifts them a little more.
        const double swing=disorder*std::exp(-t/.30)*std::sin(t*(11+5*unit(m_script.seed,75)))*(unit(m_script.seed,76)<.5?-1:1)*(2.5+3.5*unit(m_script.seed,77))*smooth(t/.2);
        const float steer=float((.33+.5*style.wobble+.5*std::min(1.,m_airLoss))*m_life*between(t,.3,1.2)*(2.6*noise(m_script.seed,80,t*.6)+1.3*noise(m_script.seed,81,t*1.4)));
        const float attack=float(27.5+3.5*(1-std::exp(-t/.5))+2.5*between(u,.15,.8)+loft*(6.5+4.5*late)+.9*gust+swing+steer);
        // They leave the table in its direction; the air lifts them while the body leans over them.
        const Entry part=entry(time-.012*m_loft);const float rising=part.skis,leaving=float(m_tablePitch),way=ground+std::clamp(attack,4.f,46.f)-leaving;
        // With the table gone the tips drop for a moment before the feet catch them, one after the other.
        const float dropped=float((1.6+3.0*unit(m_script.seed,78))*std::pow(std::sin(pi*std::clamp(t/.20,0.,1.)),2));
        const float attackPitch=leaving+way*rising-dropped;
        p.skiLeft+=way*(part.raiseLeft-rising);p.skiRight+=way*(part.raiseRight-rising);
        // Landing slope estimated from the last sample on the snow.
        const float slope=-sample(m_landing+2*step).angle*degrees;
        nearly=float(between(time,m_landing-ready*1.05,m_landing-.02));
        p.skiPitch=attackPitch+(slope-attackPitch)*nearly;
        // Close to the snow there is only room for flatter skis: neither tails nor tips touch it.
        const float under=-s.slope*degrees,high=s.height*std::cos(s.slope),room=std::max(0.f,high-std::min(.16f,.35f*high))/m_size;
        const float most=std::asin(std::min(1.f,room/(Skeleton::skiLength-Skeleton::skiTip)))*degrees,least=-std::asin(std::min(1.f,room/Skeleton::skiTip))*degrees;
        const float over=p.skiPitch-under,knee=6; // rounded limit, so the movement stays soft
        const float limited=over>most-knee?most-knee*std::exp(-(over-most+knee)/knee):over;
        p.skiPitch=under+std::max(least,limited);
    }
    // Suspension: the legs absorb the impact computed in buildReactions().
    if(!fall){p.extension-=s.squat/.875f;p.torso-=s.squat*95;p.armSwing+=s.squat*70;}
    if(!fall) {
        // What the jumper does on purpose, and the legs that follow their skis.
        p.armSwing+=s.swing;p.armSplit+=s.split;p.elbowLeft+=s.elbowLeft;p.elbowRight+=s.elbowRight;p.twist+=s.twist;p.look+=s.look;p.torso+=s.hip;p.extension+=s.knee;
        const float hang=time<m_takeoff?0.f:time<m_landing?float(1-between(time,m_landing-.28,m_landing-.02)):0.f;
        p.raiseLeft+=hang*s.legLeft;p.raiseRight+=hang*s.legRight;p.stagger+=(time<m_takeoff?1.f:hang)*(s.aheadLeft-s.aheadRight);
    }
    p.hanging=time<m_landing?float(between(time,m_takeoff+.12,m_takeoff+.40)*(1-between(time,m_landing-.40,m_landing-.08))):0.f;
    // The centrifugal force in both transitions presses the jumper down: the legs give way, the
    // trunk sinks and the hands get heavy. The muscles need a moment to answer.
    if(time>m_departure+1 && (time<m_takeoff || (time>m_landing+.5 && !fall))) {
        const float weight=float(std::clamp(load(time-.05)-.95,-.2,1.2)*(time<m_takeoff?between(time,m_departure+1,m_departure+1.8)*(1-.6*between(time,m_takeoff-.35,m_takeoff)):between(time,m_landing+.5,m_landing+1.3)));
        p.extension-=.060f*weight;p.torso-=4.2f*weight;p.head-=3.f*weight;p.armOut-=4.f*weight*(time<m_takeoff?0.f:1.f);
    }
    p.head-=s.nod*degrees;p.wristLeft+=s.wristLeft*degrees;p.wristRight+=s.wristRight*degrees;
    // Small continuous movements keep the figure alive on the beam and in the track.
    const double idle=time<m_takeoff?1:0;
    p.bodyPitch+=float(idle*(.5*noise(m_script.seed,21,time*.9)+.35*noise(m_script.seed,22,time*7)*between(time,m_departure+1,m_departure+3)));
    if(time<m_departure)p.head+=float(7*noise(m_script.seed,24,time*.6));

    if(style.skiAsymmetry!=0 && time>m_takeoff && time<m_landing){
        const auto seed=m_script.seed;
        const double elapsed=time-m_takeoff;
        const double opened=between(style.entryTime(elapsed),.05,.48+.24*unit(seed,829));
        const double release=1-between(time,m_landing-.65,m_landing-.08);
        const double habit=.82+.25*unit(seed,830)+.14*noise(seed,831,elapsed*.85);
        style.openSkis(p,float(opened*release*habit));
    }
    if(style.asymmetry!=0 && time<m_landing) {
        const auto seed=m_script.seed;
        const double at=time-m_takeoff;
        const double entry=between(at,-.12,.60+.23*unit(seed,707));
        const double landing=1-between(time,m_landing-.58,m_landing-.04);
        const double motion=.54+.42*unit(seed,708)+.42*noise(seed,709,at*.96)+.25*noise(seed,710,at*1.72);
        const float amount=float(style.asymmetry*entry*landing*motion);
        bendFlightPose(p,amount);
        p.bodyRoll+=float(4.6*(.45+.55*noise(seed,711,at*.75)))*amount;
        p.heading+=float((1.1+2.7*noise(seed,712,at*.64))*amount);
    }
    p.bodyPitch+=s.pitch*degrees;p.bodyRoll+=s.roll*degrees;p.heading+=s.yaw*degrees;
    p.raiseLeft+=s.raiseLeft;p.raiseRight+=s.raiseRight;
    const float taken=time<m_landing?float(between(time,m_takeoff,m_takeoff+.10))*float(1-.65*between(time,m_landing-.45,m_landing-.03)):.35f; // the skis are taken under control for the touchdown
    p.skiLeft+=taken*s.skiLeft*degrees;p.skiRight+=taken*s.skiRight*degrees;p.twistLeft+=taken*s.twistLeft*degrees;p.twistRight+=taken*s.twistRight*degrees;
    p.armLeft+=s.armLeft*degrees;p.armRight+=s.armRight*degrees;
    if(time<m_landing) { // a ski that opens keeps its tail clear of the other one
        const float open=float(1-between(time,m_landing-.40,m_landing-.02));
        p.openLeft+=open*s.openLeft*degrees;p.openRight+=open*s.openRight*degrees;p.spacing+=open*tail*std::max({0.f,s.openLeft,s.openRight});
    }
    if(time<m_landing){const float more=s.spread*float(between(time,m_takeoff+.1,m_takeoff+.5)*(1-between(time,m_landing-.40,m_landing-.02)));p.vHalf+=more*degrees;p.spacing+=std::max(0.f,more);}
    else p.spacing+=std::max(-.03f,s.spread*.32f)*float(between(time,m_landing,m_landing+.25)); // skis drifting apart on the snow
    if(time>=m_landing && !fall) { // skis lie on the snow
        const float keep=float(1-between(time,m_landing,m_landing+.12));
        p.skiLeft*=keep;p.skiRight*=keep;p.twistLeft*=keep;p.twistRight*=keep;
        const float turn=float(between(time,m_stop-1.9,m_stop-.5));
        // The skis are thrown across the track, the shoulders stay towards the valley and the body
        // leans against the turn until the speed is gone.
        const float across=float(m_flaws.side),over=float(1-between(time,m_stop-.3,m_stop+.5));
        p.heading+=across*64*turn;p.skiEdge*=keep;p.twistLeft-=across*19*turn*over;p.twistRight-=across*19*turn*over;
        p.bodyRoll-=across*15*turn*over;p.twist-=across*30*turn*(.35f+.65f*over);p.look-=across*22*turn;
        // Running out: the weight wanders from ski to ski, the arms balance it, the head looks around.
        const double t=time-m_landing;const float free=float(between(t,2.2,3.2)*(1-between(time,m_stop-2.4,m_stop-1.5))),easy=float(between(t,2.4,3.4));
        const float weight=float(.80*noise(m_script.seed,231,t*.85)+.55*noise(m_script.seed,232,t*2.1)),calm=1-.65f*float(between(time,m_stop-1.8,m_stop+.6));
        p.bodyRoll+=2.4f*weight*free;p.twist+=4.5f*float(noise(m_script.seed,233,t*.7))*free;p.heading+=1.6f*weight*free;
        p.armSplit+=7.f*float(noise(m_script.seed,239,t*.95))*free;p.armLeft+=5.f*float(noise(m_script.seed,234,t*1.1))*free;p.armRight+=5.f*float(noise(m_script.seed,235,t))*free;
        p.extension-=.026f*float(std::max(0.,noise(m_script.seed,245,t*1.3)))*free;p.torso+=3.f*float(noise(m_script.seed,236,t*.6))*easy*calm;
        // The result appears: a long look at the board beside the outrun, then ahead again.
        const float board=float(between(t,3.1,3.7)*(1-between(t,5.0,5.8))*(1-between(time,m_stop-2.2,m_stop-1.6)));
        p.look+=-46*board;p.twist+=-9*board;p.head+=(sad?6.f:9.f)*board;
        p.look+=float(16*noise(m_script.seed,237,t*.55))*easy*(1-board)*calm;
        // The landing hill is never quite even. The knees swallow it, the trunk answers.
        const float ride=float(std::min(1.1,std::pow(s.speed/24.,2))*between(t,.12,.6));
        p.extension+=ride*float(.011*noise(m_script.seed,240,t*2.7)+.011*noise(m_script.seed,241,t*6.1)+.0050*noise(m_script.seed,246,t*12.));p.torso+=ride*float(1.4*noise(m_script.seed,240,t*2.7-.18)+1.2*noise(m_script.seed,242,t*4.4)+.6*noise(m_script.seed,247,t*9.5));
        p.armLeft+=ride*2.2f*float(noise(m_script.seed,248,t*5.3));p.armRight+=ride*2.2f*float(noise(m_script.seed,249,t*5.7));
        p.stagger*=1+.10f*float(noise(m_script.seed,243,t*1.3));p.heelBack*=1+.12f*float(noise(m_script.seed,244,t*1.9));
        // Breathing hard after the jump.
        if(time>m_stop-.5){const float breath=float(std::sin(time*3.4)*between(time,m_stop-.5,m_stop+.5));p.curve+=1.6f*breath;p.torso+=1.1f*breath;p.armOut+=1.2f*breath;p.look+=float(18*noise(m_script.seed,238,time*.45))*float(between(time,m_stop+.3,m_stop+1.4));}
    }
    if(!fall && time>m_landing-.9 && time<m_landing+.5) {
        // The tails come down first, the skis fall flat one after the other. A foot stays as high as its ski needs.
        const float under=time<m_landing?-s.slope*degrees:ground,high=time<m_landing?s.height*std::cos(s.slope)/m_size:0.f;
        for(int i=0;i<2;++i) {
            const bool other=(i==1)!=m_touch.rightFirst;float &own=i?p.skiRight:p.skiLeft,&raise=i?p.raiseRight:p.raiseLeft;
            const double late=other?m_touch.late:0,since=time-m_landing-late;
            own+=(i?m_touch.tiltRight:m_touch.tiltLeft)*(time<m_landing?nearly:float(1-smooth(since/(i?m_touch.slapRight:m_touch.slapLeft))));
            {   // The tail touches first and the ski falls flat while the binding comes down: the foot is not
                // pushed up into the knee. A little of the angle stays and the leg takes it.
                const float room=std::max(0.f,high)+.012f,flat=p.skiPitch-under,most=std::asin(std::min(1.f,room/behind))*degrees-flat,least=-std::asin(std::min(1.f,room/Skeleton::skiTip))*degrees-flat;
                if(own>most)own=most+(own-most)*.22f;else if(own<least)own=least+(own-least)*.22f;
            }
            const float over=(p.skiPitch+own-under)*.0174533f,needed=(over>0?behind*std::sin(over):-Skeleton::skiTip*std::sin(over))-high;
            if(needed>-.02f)raise+=needed>.02f?needed:(needed+.02f)*(needed+.02f)/.08f;
            if(other)raise+=float((.006+.6*late)*(time<m_landing?between(time,m_landing-.30,m_landing-.02):1-between(time,m_landing,m_landing+late+.03)));
        }
    }
    if(fall && time>m_landing) {
        const double slide=between(time,m_landing+.25,m_stop);
        const double side=unit(m_script.seed,5)<.5?-1:1;
        p.heading+=float(side*205*slide);p.bodyRoll+=float(14*noise(m_script.seed,25,time*1.7)*(1-slide));
        p.skiLeft+=float(12*noise(m_script.seed,26,time*2.1)*(1-slide)+8);p.skiRight+=float(12*noise(m_script.seed,27,time*1.9)*(1-slide)+14);
    }
    return p;
}

SkierTransforms JumpAnimation::skier(const Frame &frame) const
{
    if(m_tumble.isEmpty() || frame.time<m_landing) {
        auto body=solvePose(frame.pose,frame.position);
        for(int i=0;i<2;++i)if(frame.hand[i].weight>0) {
            const float pitch=frame.pose.skiPitch/degrees;const QVector3D along(std::cos(pitch),std::sin(pitch),0),above(-along.y(),along.x(),0);
            lean(body,i,frame.position+along*frame.hand[i].ahead+QVector3D(0,0,frame.hand[i].side),above,frame.hand[i].weight);
        }
        for(int i=0;i<2 && frame.helmet>0;++i) {
            const QVector3D normal=(body.up*.46f+QVector3D::crossProduct(body.gaze,body.up)*(i?.80f:-.80f)-body.gaze*.30f).normalized();
            lean(body,i,body.bones[Bone::Head].map(Skeleton::joint(Bone::Head)+QVector3D(0,.125f,0))+normal*.088f,normal,frame.helmet);
        }
        resize(body,frame.position,m_size);return body;
    }
    // A falling body grows from the snow below it; at the touchdown still from the feet.
    auto body=m_tumble.at(frame.time-m_landing);const float own=float(between(frame.time,m_landing,m_landing+.35));
    QVector3D below=frame.position;below.setZ(below.z()+(body.pelvis.z()-below.z())*own);
    resize(body,below,m_size);return body;
}

Frame JumpAnimation::waiting(double seconds) const
{
    Frame f=at(0);const double t=std::max(0.,seconds);auto &p=f.pose;const auto seed=m_script.seed;
    const float breath=float(std::sin(t*1.75)),calm=float(between(t,0,1.2));
    p.torso+=calm*(.9f*breath+3.2f*float(noise(seed,61,t*.23)));p.curve+=calm*(1.3f*breath+2.f*float(noise(seed,62,t*.31)));
    // Now and then a longer look down the track, then up to the coach.
    p.head+=calm*float(10*noise(seed,63,t*.42)+4*noise(seed,64,t*1.3));
    const float shuffle=calm*float(std::max(0.,noise(seed,65,t*.19)-.15)*std::sin(t*2.6)); // the skis slide in the tracks by turns
    p.stagger+=.10f*shuffle;p.armSplit+=calm*3.f*float(noise(seed,66,t*.35));p.elbow+=calm*4.f*float(noise(seed,67,t*.27));
    p.bodyRoll+=calm*1.1f*float(noise(seed,68,t*.21));
    // Glances to the coach beside the hill, between them the eyes stay on the track.
    const double glance=noise(seed,69,t*.28);p.look+=calm*float(38*between(std::abs(glance),.35,.62)*(glance<0?-1:1));p.twist+=p.look*.12f;
    return f;
}

QVector3D JumpAnimation::groundPosition(double time) const
{
    const auto s=sample(time);
    return {s.x,s.y,s.z};
}

Frame JumpAnimation::at(double time) const
{
    const Sample s=sample(time);Frame f;
    f.time=time;f.position=QVector3D(s.x,s.y,s.z);
    if(time>m_takeoff && time<m_landing && m_balance.size()>1) {
        const double place=std::min((time-m_takeoff)/balanceStep,double(m_balance.size()-1)-1e-6);const int i=int(place);f.position+=m_balance[i]+(m_balance[i+1]-m_balance[i])*float(place-i);
    }
    f.pathAngle=s.angle;f.speed=s.speed;f.height=s.height;f.distance=s.distance;
    f.wind={s.head,s.cross};f.turbulence=s.turbulence;
    f.phase=time<m_departure?Phase::Waiting:time<m_takeoff?Phase::Inrun:time<m_landing?Phase::Flight:time<m_stop?Phase::Landed:Phase::Finished;
    f.groundAngle=s.angle;
    f.pose=poseAt(time,s);
    for(float *wrist:{&f.pose.wristLeft,&f.pose.wristRight})if(const float over=std::abs(*wrist)-26;over>0)*wrist=std::copysign(26+12*std::tanh(over/12),*wrist); // a wrist stops gently
    f.bendLeft=s.bendLeft;f.bendRight=s.bendRight;f.tailLeft=s.tailLeft;f.tailRight=s.tailRight;
    f.load=float(load(time));
    if(time>=m_landing && m_script.landing!=Landing::Fall){const double t=time-m_landing;f.slap=float(.040*std::clamp(m_impact/3.6,.4,1.4)*std::exp(-t*6.5)*std::sin(t*2*pi*5.2+.25));}
    {   // A hand that slides over rough snow. When it touches twice, it moves from one place to the next.
        float most[2]{},sum[2]{},ahead[2]{},aside[2]{};
        for(int i=0;i<m_support.count;++i) {
            const auto &touch=m_support.touch[i];const float weight=float(smooth((time-touch.from+.15)/.15)*(1-smooth((time-touch.to)/.24)));if(weight<=0)continue;
            const double since=time-touch.from;const int r=touch.right?1:0;most[r]=std::max(most[r],weight);sum[r]+=weight;
            ahead[r]+=weight*(touch.ahead-float(.16*(since-(touch.to-touch.from)*.5))+.016f*float(noise(m_script.seed,250+i,time*9)));aside[r]+=weight*(touch.side+.012f*float(noise(m_script.seed,254+i,time*7)));
        }
        for(int r=0;r<2;++r)if(sum[r]>0)f.hand[r]={most[r],ahead[r]/sum[r],aside[r]/sum[r]};
    }
    if(m_cheer.kind==HandsOnHelmet){const double t=time-m_cheer.from,length=m_cheer.to-m_cheer.from;f.helmet=float(between(t,.10,.62)*(1-between(t,length-.62,length-.10)));}
    // Skis tremble on the hard track and even more on the rough landing hill.
    f.chatter=f.phase==Phase::Inrun?float(.0024*std::min(1.,s.speed/25.)):f.phase==Phase::Landed?float((.0030+.0060*std::exp(-(time-m_landing)*3.5))*std::min(1.,s.speed/25.)):0.f;
    if(time>=m_landing) {
        const double t=time-m_landing;
        const bool fall=m_script.landing==Landing::Fall;
        if(fall)f.scrape=float(m_tumble.motion(t).contact);
        f.spray=float(std::exp(-t*2.6)+(fall?.75*f.scrape:.12)*std::min(1.0,s.speed/14.));
        if(!fall)f.spray+=float(between(time,m_stop-1.8,m_stop-1)*std::min(1.,s.speed/6.)*1.3);
        f.spray*=float(std::min(1.0,s.speed/2.));
    }
    return f;
}

}
