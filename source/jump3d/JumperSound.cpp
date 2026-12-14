#include "JumperSound.h"
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
constexpr int block=64;              // frames between two decisions
constexpr float tau=6.2831853f;
constexpr double early=.030;         // the sound card needs longer than the screen
float ease(float a,float b,float x) {x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}
float fall(double age,double seconds) {return age>seconds*9?0.f:float(std::exp(-age/seconds));}
}

std::shared_ptr<const JumpScore> JumpScore::of(const JumpAnimation &animation,bool plastic)
{
    auto score=std::make_shared<JumpScore>();score->plastic=plastic;score->seed=animation.script().seed;
    score->departure=animation.departure();score->takeoff=animation.takeoff();score->landing=animation.landing();score->stop=animation.standstill();
    score->impact=float(animation.impact());score->fall=animation.script().landing==Landing::Fall;
    for(int i=0;i<2;++i)score->touch[i]=animation.touchdown(i==1);
    for(const auto &s:animation.stamps())score->taps.append({score->landing+s.time,s.right?1:0,s.strength});
    for(const auto &t:animation.touches())score->taps.append({t.from,-1,.5f});
    const int count=int(animation.duration()/step)+2;score->moments.reserve(count);
    for(int i=0;i<count;++i) {
        const auto frame=animation.at(i*step);Moment m;m.speed=float(frame.speed);m.load=frame.load;m.rough=float(frame.turbulence);m.scrape=frame.scrape;
        m.scrape=std::max(m.scrape,.30f*std::max(frame.hand[0].weight,frame.hand[1].weight)); // a hand ploughs the snow
        if(frame.time>score->landing && !score->fall)m.skid=std::min(1.f,std::abs(std::sin(frame.pose.heading*.0174533f))*1.15f);
        score->moments.append(m);
    }
    return score;
}

void JumperSound::Filter::tune(float frequency,float q) {g=std::tan(3.14159265f*std::clamp(frequency,20.f,20000.f)/rate);k=1/q;h=1/(1+g*(g+k));}
void JumperSound::Ring::tune(float frequency,float seconds) {const float r=std::exp(-1.f/(seconds*rate));c=2*r*std::cos(tau*frequency/rate);d=r*r;e=std::sin(tau*frequency/rate);}

void JumperSound::play(const std::shared_ptr<const JumpScore> &score,double second,bool moving,const Ear &ear,float volume)
{
    QMutexLocker lock(&m_mutex);
    if(score!=m_next){m_kept[1]=m_kept[0];m_kept[0]=m_next;m_next=score;}
    m_second=second;m_nextMoving=moving && score;m_nextEar=ear;m_nextVolume=volume;m_synced=true;
}

void JumperSound::strike(int ski,float strength)
{
    // Two and a half metres of a hollow ski hit the hard snow. No two of them sound alike.
    const float high=1+.10f*noise(),size=1+.12f*noise();static const float tones[4]{265,690,1480,2900},lasting[4]{.050f,.030f,.016f,.007f};
    for(int i=0;i<4;++i)m_ski[ski][i].tune(tones[i]*high*(1+.03f*noise()),lasting[i]*size);
    m_hit[ski]={0,strength,high};
}

void JumperSound::act(int frames)
{
    const double time=double(frames)/rate;
    if(m_mutex.tryLock()) {
        if(m_synced) {
            m_synced=false;const bool other=m_score!=m_next;m_score=m_next;m_moving=m_nextMoving;m_ear=m_nextEar;m_wanted=m_nextVolume*m_nextVolume;
            // Runs on its own clock and only listens to the picture: small differences are evened out.
            const double wanted=m_second+(m_moving?early:0),apart=wanted-m_at;
            if(other || std::abs(apart)>.20)m_at=wanted;else m_at+=std::clamp(apart*.10,-.004,.004);
        }
        m_mutex.unlock();
    }
    const double before=m_at;if(m_moving)m_at+=time;
    for(float &aim:m_aim)aim=0;
    m_alive+=((m_moving?1.f:0.f)-m_alive)*(1-std::exp(-float(time)*(m_moving?60.f:28.f)));
    m_volume+=(m_wanted-m_volume)*(1-std::exp(-float(time)*14));
    // Air over an empty hill, always there.
    const float sway=m_sway[0].next(float(time)*.45f,noise()),other=m_sway[1].next(float(time)*.31f,noise());
    m_aim[Air]=.020f*(1+.5f*sway);
    for(int c=0;c<2;++c)m_air[c].tune(300+90*(c?other:sway),.7f);
    if(!m_score || m_score->moments.isEmpty())return;
    const auto &s=*m_score;
    const double place=std::clamp(m_at/JumpScore::step,0.,double(s.moments.size()-1)-1e-6);const int i=int(place);const float f=float(place-i);
    const auto &a=s.moments[i],&b=s.moments[std::min(i+1,int(s.moments.size())-1)];const auto between=[&](float JumpScore::Moment::*v){return a.*v+(b.*v-a.*v)*f;};
    const float speed=between(&JumpScore::Moment::speed),load=between(&JumpScore::Moment::load),rough=between(&JumpScore::Moment::rough),skid=between(&JumpScore::Moment::skid),scrape=between(&JumpScore::Moment::scrape);
    const float q=speed/26,doppler=343/(343-std::clamp(m_ear.approach,-30.f,30.f));m_turbulence=rough;
    const bool track=m_at>=s.departure && m_at<s.takeoff,air=m_at>=s.takeoff && m_at<s.landing,snow=m_at>=s.landing && m_at<s.stop+.2;
    if(track) {
        const float pressed=std::pow(std::clamp(load,.3f,2.6f),.7f);
        m_aim[Hiss]=.46f*std::pow(q,1.5f);m_aim[Roar]=1.10f*std::pow(q,1.25f)*pressed;m_aim[Rattle]=(.10f+.55f*q)*ease(.4f,4,speed)*std::sqrt(pressed);
        m_hiss.tune((1700+2500*q)*doppler,.55f);m_roar.tune((210+230*q)*doppler,.85f);m_tickPace=std::max(.6f,speed/.62f);
        m_trackTone=doppler;
    }
    if(air || track || snow) {
        // The wind belongs to the speed, the suit flaps in it. In the track it hides behind the skis.
        const float free=air?ease(0,.35f,float(m_at-s.takeoff))*.85f+.15f:.30f,power=q*q*free*(1+.55f*m_ear.onboard);
        m_aim[Wind]=.84f*power*(1+.35f*sway+.5f*rough);m_aim[Gust]=.42f*power*(1+.55f*other+.9f*rough);m_aim[Cloth]=air?.40f*power*(.45f+.9f*rough+.25f*other):0;
        for(int c=0;c<2;++c){const float turn=c?other:sway;m_wind[c].tune((270+70*turn+110*q)*doppler,.9f);m_gust[c].tune((900+260*turn+260*q)*doppler,1.3f);}
        m_cloth.tune(1500*doppler,.6f);
    }
    if(snow) {
        // The first second the skis are pressed into the snow, then they only run.
        const float since=float(m_at-s.landing),pressed=1+1.5f*std::exp(-since*2.6f),run=std::pow(std::max(0.f,q),1.15f);
        m_aim[Snow]=(s.fall?.16f:.42f)*run*pressed;m_aim[Rumble]=(s.fall?.18f:.62f)*run*std::sqrt(pressed)*(s.plastic?.6f:1.f);
        m_snow.tune((s.plastic?2900+1300*q:1250+1500*q)*doppler,.5f);m_rumble.tune((170+110*q)*doppler,.9f);
        const float hard=skid*ease(.5f,9,speed);m_aim[Skid]=1.55f*hard;m_skid.tune((1300+900*hard+300*q)*doppler,.75f);m_skidLow.tune(310,1.1f);
        m_aim[Body]=.85f*scrape*std::min(1.f,q*1.5f);m_body.tune((420+420*q)*doppler,.55f);
        m_grainPace=1.f/std::max(60.f,rate/(50+16*speed));m_gritPace=1.f/(rate/(34.f+26*hard));
    }
    // What happens once.
    const auto passed=[&](double moment){return m_moving && before<moment && m_at>=moment && m_at-moment<.25;};
    if(passed(s.departure))m_start={0,1,1};
    if(passed(s.takeoff))m_push={0,1,1+.08f*noise()};
    const float hard=std::clamp(s.impact/3.4f,.50f,1.5f);
    if(s.fall){if(passed(s.landing)){strike(0,.9f*hard);strike(1,.7f*hard);m_thump={0,1.1f*hard,1};}
        if(scrape-m_scraped>.10f && m_at>s.landing+.15 && m_thump.age>.22)m_thump={0,.9f*std::min(1.f,.35f+q),.85f+.15f*noise()}; // the body hits the snow again
        m_scraped+=(scrape-m_scraped)*(1-std::exp(-float(time)*9));
    } else for(int ski=0;ski<2;++ski)if(passed(s.touch[ski])) {
        const bool first=s.touch[ski]<=s.touch[1-ski] || m_hit[1-ski].age>.5;
        strike(ski,hard*(first?1.f:.80f)*(1+.12f*noise()));if(first)m_thump={0,hard,1+.07f*noise()};else m_thump.strength*=1.12f;
    }
    for(const auto &tap:s.taps)if(passed(tap.time)){if(tap.ski>=0)strike(tap.ski,.75f*tap.strength);else m_thump={0,tap.strength,1.25f+.15f*noise()};}
    // How near it is. A broadcast has microphones along the whole hill, so it never gets silent.
    const float close=1.60f/std::pow(1+std::max(0.f,m_ear.distance)/42,.85f),angle=(std::clamp(m_ear.pan*.75f,-.85f,.85f)+1)*.785398f;
    m_leftAim=close*std::cos(angle);m_rightAim=close*std::sin(angle);
    for(auto &filter:m_far)filter.tune(19000/(1+std::max(0.f,m_ear.distance)/85),.707f);
}

void JumperSound::mix(float *stereo,int frames)
{
    const float smooth=1-std::exp(-1.f/(.010f*rate)),slow=1-std::exp(-1.f/(.030f*rate));
    const JumpScore *s=m_score.get();const bool plastic=s && s->plastic;
    m_crunch.tune(plastic?3600:2300,.5f);m_slap.tune(plastic?620:470,.8f);m_back[0].tune(1700,.6f);m_back[1].tune(1250,.6f);
    for(int i=0;i<frames;++i) {
        for(int l=0;l<Layers;++l)m_gain[l]+=(m_aim[l]-m_gain[l])*(l==Wind || l==Gust || l==Air?slow:smooth);
        m_left+=(m_leftAim-m_left)*slow;m_right+=(m_rightAim-m_right)*slow;
        const float white=noise();float x=0;
        if(m_gain[Roar]>1e-4f || m_gain[Rattle]>1e-4f) { // skis in the iced track
            const float bumps=m_bumps.next(19.f/rate,noise());
            x+=m_hiss.band(white)*m_gain[Hiss]*(1+.25f*bumps)+m_roar.band(noise())*m_gain[Roar]*(1+.45f*bumps);
            float tick=0;m_untilTick-=m_tickPace/rate;
            if(m_untilTick<=0){m_untilTick+=.45f+.55f*(1+noise());if(m_untilTick<0)m_untilTick=.5f;const float r=noise();tick=r*std::abs(r);
                static const float tones[3]{390,1080,2350},lasting[3]{.0085f,.0050f,.0030f};const float own=m_trackTone*(1+.30f*noise());for(int k=0;k<3;++k)m_track[k].tune(tones[k]*own,lasting[k]);}
            x+=(m_track[0].run(tick)*.50f+m_track[1].run(tick)*.42f+m_track[2].run(tick)*.30f)*m_gain[Rattle];
        }
        if(m_gain[Snow]>1e-4f || m_gain[Rumble]>1e-4f) { // running over the snow: grains
            const float grain=m_grain.next(m_grainPace,noise());
            x+=m_snow.band(white)*m_gain[Snow]*(.75f+.85f*grain*grain*2)+m_rumble.band(noise())*m_gain[Rumble];
        }
        if(m_gain[Skid]>1e-4f){const float grit=m_grit.next(m_gritPace,noise());x+=(m_skid.band(white)*(.55f+.75f*std::abs(grit))+m_skidLow.band(noise())*.45f*(1+grit))*m_gain[Skid];}
        if(m_gain[Body]>1e-4f)x+=m_body.band(noise())*m_gain[Body];
        if(m_gain[Cloth]>1e-4f) { // the suit flaps like a flag
            const float uneven=m_flap.next(9.f/rate,noise());m_flapPhase+=(21+9*uneven+8*m_turbulence)/rate;if(m_flapPhase>=1)m_flapPhase-=1;
            x+=m_cloth.band(white)*m_gain[Cloth]*(.30f+1.9f*std::exp(-5.5f*m_flapPhase)*(.8f+.6f*uneven));
        }
        const auto advance=[](Blow &b){b.age+=1./rate;};
        if(m_start.age<.5){const float e=fall(m_start.age,.030);x+=(m_crunch.band(white)*.25f*e+.16f*std::sin(tau*(130*float(m_start.age)))*fall(m_start.age,.045));advance(m_start);}
        if(m_push.age<1.2) { // the tails leave the track, the body rushes into the air
            const float t=float(m_push.age);m_whoosh.tune((520+1500*std::min(1.f,t/.22f))*m_push.tone,.8f);
            x+=.50f*std::sin(tau*(62*t+1.9f*(1-std::exp(-t/.030f))))*fall(t,.060)+white*.34f*fall(t,.010)+m_whoosh.band(noise())*.46f*ease(0,.05f,t)*fall(t,.17);advance(m_push);
        }
        for(int ski=0;ski<2;++ski)if(m_hit[ski].age<1.6) {
            auto &h=m_hit[ski];const double t=h.age;const float blow=t<.0030?noise()*(1-float(t/.0030)*.4f):noise()*.10f*fall(t,.022); // the ski rings as long as it is being pressed flat
            auto &r=m_ski[ski];const float ring=r[0].run(blow)*.060f+r[1].run(blow)*.075f+r[2].run(blow)*.085f+r[3].run(blow)*.085f;
            const float crack=white*fall(t,.0065)*.85f+m_slap.band(noise())*1.9f*fall(t,.034)+m_crunch.band(noise())*(.95f*fall(t,.055)+.30f*fall(t,.28)); // thrown snow rains down
            x+=h.strength*((plastic?.6f:1.f)*ring*1.5f+crack*(plastic?1.1f:.80f));advance(h);
        }
        if(m_thump.age<1) {
            const float t=float(m_thump.age);x+=1.05f*m_thump.strength*std::sin(tau*m_thump.tone*(54*t+2.3f*(1-std::exp(-t/.034f))))*fall(t,.105);advance(m_thump);
        }
        x*=m_alive;
        // The stands and the forest answer.
        const float back0=m_back[0].low(m_echo[(m_echoAt+longest-9350)%longest]),back1=m_back[1].low(m_echo[(m_echoAt+longest-15900)%longest]);
        m_echo[m_echoAt]=x*.8f+.16f*back1;if(++m_echoAt==longest)m_echoAt=0;
        float out[2]{m_far[0].low(x)*m_left+.17f*back0+.07f*back1,m_far[1].low(x)*m_right+.07f*back0+.14f*back1};
        for(int c=0;c<2;++c) {
            const float own=noise(),wind=(m_wind[c].band(own)*m_gain[Wind]+m_gust[c].band(own)*m_gain[Gust])*m_alive*.5f*(m_left+m_right);
            float &y=stereo[2*i+c];y+=(out[c]+wind+m_air[c].band(own)*m_gain[Air])*m_volume*1.25f;
            if(const float size=std::abs(y);size>.62f)y=std::copysign(.62f+.38f*std::tanh((size-.62f)/.38f),y); // the loudest moments stay clean
        }
    }
}

void JumperSound::add(float *stereo,int frames)
{
    while(frames>0){const int part=std::min(frames,block);act(part);mix(stereo,part);stereo+=2*part;frames-=part;}
}

}
