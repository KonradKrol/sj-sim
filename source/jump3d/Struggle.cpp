#include "Struggle.h"
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
constexpr float degrees=57.2957795f;
quint64 scramble(quint64 x) {x+=0x9e3779b97f4a7c15ull;x=(x^(x>>30))*0xbf58476d1ce4e5b9ull;x=(x^(x>>27))*0x94d049bb133111ebull;return x^(x>>31);}
double ease(double x) {x=std::clamp(x,0.,1.);return x*x*(3-2*x);}
struct Joint { // follows its aim with the mass of the limb behind it
    double value=0,speed=0,aim=0;
    void move(double hertz,double damping,double dt) {const double w=hertz*6.2831853;speed+=(w*w*(aim-value)-2*damping*w*speed)*dt;value+=speed*dt;}
};
struct Blow {double time,length;int part;double speed;};       // changes the speed of a part within a few hundredths of a second
struct Throw {double time,out,swing,elbow,hold;};              // what one arm does next
struct Arm {Joint out,swing,elbow;QVector<Throw> next;double until=0,hertz=2.6,damping=.6,wantOut=0,wantSwing=0,wantElbow=0;};
struct Step {double from=-1,length=.2,height=0,tilt=0,open=0,wide=0,ahead=0;bool landed=true;};
}

void Struggle::build(const Cause &cause,quint64 seed)
{
    m_states.clear();m_stamps.clear();
    if(cause.amount<.01)return;
    int drawn=0;const auto any=[&]{return double(scramble(scramble(seed^0x5bd1e995u)^scramble(quint64(++drawn)*104729))>>11)/9007199254740992.;};
    const auto both=[&]{return 2*any()-1;};const auto from=[&](double a,double b){return a+(b-a)*any();};
    const double amount=cause.amount,hard=std::clamp(cause.impact/3.4,.6,1.5),side=cause.side;
    // This jumper, today: how late the answers come, how badly they are measured and how soon it is over.
    const double delay=from(.10,.17),clumsy=from(.35,.95),skill=from(.62,1.15),over=from(.75,1.2)+amount*from(.5,2.1),steps=from(.15,1),armed=from(.55,1.15);
    const int length=int((over+2.2)/step);m_states.reserve(length);

    constexpr double falling=7.4; // gravity over the height of the body, 1/s2, less what the width of the skis holds
    struct Tilt {double value=0,speed=0,answer=0,wanted=0;};Tilt roll,pitch;
    QVector<Blow> blows;const auto blow=[&](double t,int part,double speed,double within=.05){blows.append({t,within,part,speed});};
    blow(0,Roll,side*amount*cause.sideways*from(1.05,1.75)*hard+amount*.35*both());
    blow(from(0,.03),Pitch,amount*(cause.backwards*from(.95,1.55)-(1-cause.backwards)*from(-.25,.65))*hard);
    blow(from(0,.04),Twist,amount*from(30,130)*both());
    // Blows of the snow: an edge that catches, a hole, the wake of another jumper. They come when they come.
    for(double t=from(.12,.5);t<over;t+=.07+.62*std::pow(any(),1.6)) {
        const double size=amount*std::exp(-t/1.5)*(any()<.25?1.7:.75);
        if(any()<.72)blow(t,Roll,size*(any()<.74?side:-side)*any()*1.05,from(.02,.06));
        if(any()<.45)blow(t,Pitch,size*both()*.75,from(.02,.06));
        if(any()<.45)blow(t,Sink,size*from(.25,1.0),.04);
        if(any()<.35)blow(t,Twist,size*both()*95,.05);
        if(any()<.40)blow(t,any()<.5?OpenL:OpenR,size*from(-25,70),.05);
    }
    Arm arms[2];for(Arm &a:arms){a.hertz=from(1.9,3.0);a.damping=from(.48,.85);}
    Step feet[2];double nextStep=from(.10,.45),decide=delay;
    Joint fold,bend,shift,sink,twist,look,nod,wide,ahead,open[2],lift[2],tilt[2];const double crouch=amount*from(.03,.15),folded=amount*from(-2,17);double came=0,stands=over*from(.55,1.05),flutter[2]{from(5,9),from(5,9)},phase[2]{6*any(),6*any()};
    const int late=std::max(1,int(delay/step));QVector<std::array<double,4>> felt(late,{0,0,0,0});
    for(int i=0;i<length;++i) {
        const double t=i*step,calm=ease((t-over)/.7);
        for(auto &b:blows)if(t>=b.time && t<b.time+b.length) {
            const double now=b.speed*step/b.length;
            switch(b.part){case Roll:roll.speed+=now;break;case Pitch:pitch.speed+=now;break;case Sink:sink.speed+=now;break;case Twist:twist.speed+=now;break;default:open[b.part==OpenR].speed+=now;break;}
        }
        auto &memory=felt[i%late];const auto known=memory;memory={roll.value,roll.speed,pitch.value,pitch.speed};
        if(t>=decide) {
            // One answer for what was felt a moment ago. It stays until the next one, whatever happens meanwhile.
            const double measure=1+clumsy*both()*(1-calm),lazy=std::abs(known[0])+.13*std::abs(known[1])<.030*(1-calm)?.15:1;
            roll.wanted=-(14*(known[0]+.6*delay*known[1])+5.2*known[1])*(.72+.28*skill)*measure*lazy;
            pitch.wanted=-(14*(known[2]+.6*delay*known[3])+5.2*known[3])*(.72+.28*skill)*(1+clumsy*both()*(1-calm));
            roll.wanted=std::clamp(roll.wanted,-6.6,6.6);pitch.wanted=std::clamp(pitch.wanted,-6.,6.);
            const double effort=std::min(1.25,std::hypot(roll.wanted,.8*pitch.wanted)/3.6);
            for(int k=0;k<2;++k)if(effort>.05 && any()<.45+.45*effort) {
                // Each arm does what it finds to do. The one away from the fall usually goes up, the other one reaches out.
                const bool away=(k==1)!=(known[0]>0);const double much=armed*effort*from(.45,1.3);
                arms[k].next.append({t+from(0,.11),much*(away?from(.15,1.25):from(-.75,.75)),much*(pitch.wanted<-1?from(-.1,1.25):from(-.95,1.05)),much*from(-.1,1.1),from(.08,.42)});
            }
            bend.aim=std::clamp(roll.wanted*from(.8,3.4)-known[0]*from(4,30),-27.,27.);shift.aim=std::clamp(-roll.wanted*.010*any()+known[0]*from(.0,.14),-.07,.07);
            ahead.aim=std::clamp(pitch.wanted*from(1.,3.6),-19.,13.);look.aim=12*both()*effort;nod.aim=effort*from(-12,5);
            if(t>nextStep && std::abs(roll.value)>.085 && any()<steps) {
                // Out of reach of the muscles: a foot has to go under the body.
                const int k=roll.value>0;if(feet[k].from<0){feet[k]={t,from(.13,.27),from(.03,.11)*(.5+amount),from(-5,8),from(1,8),from(.03,.13),both()*.10,false};nextStep=t+from(.22,.95);}
            }
            decide=t+from(.05,.21);
        }
        for(Tilt *a:{&roll,&pitch}){a->answer+=(a->wanted-a->answer)*step/.035;a->speed+=(falling*std::sin(a->value)+a->answer-.5*a->speed)*step;a->value+=a->speed*step;}
        // On the way back nobody falls over to the other side just as far: the legs already wait there.
        if(std::abs(roll.value)>.06 && roll.value*roll.speed<0)came=roll.value;
        if(roll.value*came<0 && roll.value*roll.speed>0)roll.speed-=roll.speed*14*step;
        if(std::abs(roll.value)>.30)roll.speed-=(6*(roll.value-std::copysign(.30,roll.value))+1.5*roll.speed)*step*3;
        // Once the worst is over, the body comes back for good.
        roll.speed-=calm*(9*roll.value+4.5*roll.speed)*step;pitch.speed-=calm*(9*pitch.value+4.5*pitch.speed)*step;
        const double lean=.34*std::tanh(roll.value/.34),back=.25*std::tanh(pitch.value/.25);

        double stride=0,strideAhead=0;
        for(int k=0;k<2;++k) {
            Step &s=feet[k];double height=0,point=0;const double out=k?1:-1;
            // The ski that carries nothing leaves the snow by itself.
            const double free=std::max(0.,std::abs(lean)-.10)*((k==1)==(lean<0)?1:0);height=std::min(.17,.95*free);point=free*28*std::sin(t*flutter[k]+phase[k]);
            if(s.from>=0) {
                const double x=(t-s.from)/s.length;
                if(x<1){const double up=x<.42?ease(x/.42):1-std::pow((x-.42)/.58,2);height=std::max(height,s.height*up);point+=s.tilt*up;wide.aim=s.wide*ease(x);strideAhead=s.ahead;open[k].aim=s.open*ease(x);}
                else if(!s.landed) {
                    s.landed=true;m_stamps.append({t,k==1,float(std::clamp(s.height*9+.2,.2,1.)*(.5+.5*amount))});
                    // The stamp stops the fall, sometimes too well, sometimes hardly.
                    roll.speed-=lean*from(.8,4.2);sink.speed+=from(.15,.75)*amount;nod.speed-=from(20,90)*amount;twist.speed+=both()*60*amount;bend.speed+=out*from(-60,90)*amount;
                } else if(t>s.from+s.length+.35){s.from=-1;wide.aim*=.4;open[k].aim=0;}
            }
            lift[k].aim=height;tilt[k].aim=point;lift[k].move(7.5,.82,step);tilt[k].move(4.6,.5,step);open[k].move(1.5,.75,step);stride+=strideAhead*out;
            Arm &a=arms[k];
            if(t>a.until){const double loose=std::exp(-step/.34);a.wantOut*=loose;a.wantSwing*=loose;a.wantElbow*=loose;}
            for(int n=int(a.next.size())-1;n>=0;--n)if(t>=a.next[n].time){a.wantOut=a.next[n].out;a.wantSwing=a.next[n].swing;a.wantElbow=a.next[n].elbow;a.until=t+a.next[n].hold;a.next.remove(n);}
            // The muscles need a few hundredths of a second to change what they pull for: the hand is never jerked.
            const double gather=std::min(1.,step/.06);a.out.aim+=(a.wantOut-a.out.aim)*gather;a.swing.aim+=(a.wantSwing-a.swing.aim)*gather;a.elbow.aim+=(a.wantElbow-a.elbow.aim)*gather;
            a.out.move(a.hertz,a.damping,step);a.swing.move(a.hertz*.92,a.damping,step);a.elbow.move(a.hertz*1.15,.7,step);
        }
        // Who fights for the balance stays low and gets up in one go when it feels safe, not along a curve.
        const bool low=t>.18 && t<stands;
        sink.aim=(low?crouch:0)+.05*std::abs(lean)/.36;sink.move(2.1,.55,step);
        fold.aim=low?folded:0;fold.move(1.7,.6,step);wide.move(3.2,.9,step);ahead.move(2.5,.62,step);bend.move(2.7,.55,step);shift.move(2.9,.7,step);twist.aim=-.25*lean*degrees+4*amount*std::sin(phase[0]);twist.move(1.9,.5,step);look.move(2.2,.6,step);nod.move(3.,.5,step);
        if(t>over)for(Joint *j:{&bend,&shift,&ahead,&look,&nod,&wide})j->aim*=1-step/.3;
        const double left=1-ease((t-over-1.2)/1.);const auto f=[&](double v){return float(v*left);};
        std::array<float,Count> out{};
        out[Roll]=f(lean*degrees);out[Pitch]=f(back*degrees);out[Bend]=f(std::clamp(bend.value,-32.,32.));out[Shift]=f(shift.value);out[Sink]=f(std::clamp(sink.value,-.05,.22));
        out[Twist]=f(std::clamp(twist.value,-24.,24.));out[Look]=f(look.value-.5*twist.value);out[Nod]=f(nod.value);
        for(int k=0;k<2;++k) {
            out[OutL+k]=f(arms[k].out.value*degrees);out[SwingL+k]=f(arms[k].swing.value*degrees);out[ElbowL+k]=f(arms[k].elbow.value*degrees);
            out[RaiseL+k]=f(std::max(0.,lift[k].value));out[TiltL+k]=f(tilt[k].value*std::min(1.,std::max(0.,lift[k].value)/.04));out[OpenL+k]=f(std::clamp(open[k].value,-2.,11.));
        }
        out[Wide]=f(wide.value);out[Ahead]=f(ahead.value-fold.value);
        m_states.append(out);
    }
}

void Struggle::apply(Pose &p,double seconds) const
{
    if(m_states.isEmpty() || seconds<0)return;
    const double at=seconds/step;const int i=int(at);if(i+1>=m_states.size())return;
    const auto &a=m_states[i],&b=m_states[i+1];const float f=float(at-i);const auto v=[&](int part){return a[std::size_t(part)]+(b[std::size_t(part)]-a[std::size_t(part)])*f;};
    p.bodyRoll+=v(Roll);p.bodyPitch+=v(Pitch);p.bend+=v(Bend);p.shift+=v(Shift);p.extension-=v(Sink);p.torso+=v(Ahead)-55*v(Sink);p.twist+=v(Twist);p.look+=v(Look);p.head+=v(Nod);
    p.armLeft+=v(OutL);p.armRight+=v(OutR);const float left=v(SwingL),right=v(SwingR);p.armSwing+=.5f*(left+right);p.armSplit+=.5f*(right-left);p.elbowLeft+=v(ElbowL);p.elbowRight+=v(ElbowR);
    p.raiseLeft+=v(RaiseL);p.raiseRight+=v(RaiseR);p.skiLeft+=v(TiltL);p.skiRight+=v(TiltR);p.openLeft+=v(OpenL);p.openRight+=v(OpenR);
    p.spacing+=.5f*v(Wide);p.twistLeft+=.30f*v(Roll);p.twistRight+=.30f*v(Roll); // stiff boots take the skis with them
}

}
