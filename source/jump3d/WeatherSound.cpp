#include "WeatherSound.h"

namespace Jump3D {
using namespace SoundParts;
namespace {constexpr int block=64;} // frames between two decisions

void WeatherSound::set(const WeatherMood &mood)
{
    QMutexLocker lock(&m_mutex);
    if(mood==m_next)return;
    m_next=mood;m_changed=true;
}

void WeatherSound::act(float seconds)
{
    if(m_mutex.tryLock()){if(m_changed){m_mood=m_next;m_changed=false;}m_mutex.unlock();}
    const auto &w=m_mood;m_seconds+=seconds;
    const float wanted=2.7f*w.volume*w.volume*(w.still?.30f:1.f);
    m_volume+=(wanted-m_volume)*(1-std::exp(-seconds*(wanted>m_volume?1.6f:9.f)));
    // The wind on the hill, and around the microphone its own eddies: a gust comes quickly and leaves slowly.
    const float eddies=m_gusts.next(seconds*.55f,m_noise()),longer=m_calm.next(seconds*.13f,m_noise());
    const float here=std::max(0.f,w.wind)*(1+.42f*eddies+.24f*longer)+.25f;
    m_wind+=(here-m_wind)*(1-std::exp(-seconds*(here>m_wind?3.4f:1.3f)));
    const float v=std::clamp(m_wind,0.f,14.f),strong=v/7,side=m_side.next(seconds*.21f,m_noise());
    const float force=std::pow(strong,1.20f),dull=1-.35f*w.fog-.25f*w.snow;
    m_aim[Breath]=.150f*force+.006f;
    m_aim[Rush]=.075f*std::pow(strong,1.5f)*dull;
    m_aim[Howl]=.060f*ease(2.6f,8.5f,v)*strong;
    m_aim[Forest]=(w.summer?.060f:.030f)*std::pow(strong,1.3f)*dull*(1+.5f*m_leaves.next(seconds*1.7f,m_noise()));
    m_aim[Flags]=.115f*ease(1.4f,6.5f,v);
    m_aim[Rain]=.052f*w.rain*(1+.18f*eddies);
    m_aim[Patter]=.085f*w.rain;
    m_aim[Snow]=.016f*w.snow*(.5f+strong);
    for(int c=0;c<2;++c) {
        const float lean=(c?1:-1)*side;
        m_breath[c].tune(120+46*v+30*lean,.62f);m_rush[c].tune(420+95*v+90*lean,.60f);
        m_forest[c].tune((w.summer?3300:1500)+150*v+260*lean,.45f);
        m_rain[c].tune(5200+500*lean,.36f);m_patter[c].tune(1150+160*lean,.55f);m_snow[c].tune(3900+300*lean,.5f);
    }
    m_aim[Insects]=.020f*w.heat*(w.night?.75f:1.f);
    for(int i=0;i<4;++i) {
        // Grasshoppers by day: dry rustling that swells and stops. Crickets at night: short, even calls.
        auto &n=m_insects[i];n.until-=seconds;
        if(n.until<=0) {
            n.on=n.on>0?0.f:.45f+.55f*std::abs(m_noise());n.until=w.night?(n.on>0?.16f+.05f*i:.35f+.8f*std::abs(m_noise())):(n.on>0?1.2f+4*std::abs(m_noise()):.5f+3*std::abs(m_noise()));
            n.speed=w.night?24+3*i:34+17*i+6*m_noise();n.voice.tune((w.night?4100:5200)+640*i+120*m_noise(),w.night?9.f:2.2f);
        }
        n.level+=(n.on*(.7f+.3f*n.swell.next(seconds*2.3f,m_noise()))-n.level)*(1-std::exp(-seconds*(w.night?60.f:7.f)));
    }
    auto &b=m_thunder;b.age+=seconds;
    if(w.thunder>0 && w.thunder!=b.number) {
        b.number=w.thunder;b.age=0;b.close=w.close;const float near_=w.close;float at=0;
        for(int i=0;i<9;++i) { // the channel is kilometres long: its parts are heard one after another
            b.at[i]=at;b.size[i]=(i==0?.55f+.45f*near_:.25f+.65f*std::abs(m_noise()))*std::exp(-.17f*i);b.fall[i]=(.22f+.75f*std::abs(m_noise()))*(1.6f-.6f*near_);
            at+=(.10f+.75f*std::abs(m_noise()))*(1.5f-.7f*near_);
        }
    }
    b.level=b.crack=0;
    if(b.age<14) {
        for(int i=0;i<9;++i)if(const float t=b.age-b.at[i];t>0)b.level+=b.size[i]*std::min(1.f,t/(.26f-.22f*b.close))*std::exp(-t/b.fall[i]);
        b.level*=.62f+.50f*b.close;b.crack=b.close*b.close*(std::exp(-b.age/.07f)+.6f*std::exp(-std::abs(b.age-b.at[1])/.05f)+.4f*std::exp(-std::abs(b.age-b.at[2])/.06f));
        for(int c=0;c<2;++c){b.low[c].tune(62+(130+1250*b.close*b.close)*std::exp(-b.age/.75f),.60f);b.tear[c].tune(1900-900*std::min(1.f,b.age*3),.5f);}
    }
    // Wires, railings and the lattice of the masts: each has its own voice and slides with the speed of the air.
    static const float wires[3]{205,338,512};
    for(int i=0;i<3;++i)m_howl[i].tune(wires[i]*(.62f+.065f*v)*(1+.05f*m_pitch[i].next(seconds*(.5f+.2f*i),m_noise())),i==2?13.f:10.f);
}

void WeatherSound::mix(float *stereo,int frames)
{
    const float follow=1-std::exp(-1.f/(.040f*rate)),v=std::clamp(m_wind,.1f,14.f),rain=m_mood.rain,drip=m_mood.fog*.012f;
    for(int i=0;i<frames;++i) {
        for(int l=0;l<Layers;++l)m_gain[l]+=(m_aim[l]-m_gain[l])*follow;
        float out[2];const float common=m_noise();
        for(int c=0;c<2;++c) {
            const float white=.8f*m_noise()+.35f*common;m_brown[c]+=(white-m_brown[c])*.035f;
            out[c]=m_breath[c].low(m_brown[c]*3.4f)*m_gain[Breath]*2.2f+m_rush[c].band(white)*m_gain[Rush]+m_forest[c].band(m_noise())*m_gain[Forest];
            if(m_gain[Rain]>1e-5f)out[c]+=m_rain[c].band(m_noise())*m_gain[Rain]*1.3f+m_patter[c].band(m_noise())*m_gain[Patter]*.26f;
            if(m_gain[Snow]>1e-5f)out[c]+=m_snow[c].band(m_noise())*m_gain[Snow];
            if(m_thunder.level>1e-4f)out[c]+=m_thunder.low[c].low(m_brown[c]*3.4f)*m_thunder.level*1.05f+m_thunder.tear[c].band(white)*m_thunder.crack*.55f;
        }
        if(m_gain[Howl]>1e-5f) {
            const float a=m_howl[0].band(common),b=m_howl[1].band(m_noise()),d=m_howl[2].band(m_noise());
            out[0]+=(a*.8f+b*1.f+d*.25f)*m_gain[Howl]*2.f;out[1]+=(a*.8f+b*.35f+d*.8f)*m_gain[Howl]*2.f;
        }
        if(m_gain[Insects]>1e-5f)for(int n=0;n<4;++n) {
            auto &s=m_insects[n];s.phase+=s.speed/rate;if(s.phase>=1)s.phase-=1;
            const float pulse=s.phase<.5f?4*s.phase*(1-2*s.phase)*2:0.f,x=s.voice.band(m_noise())*s.level*pulse*m_gain[Insects],place=.14f+.24f*n;out[0]+=x*(1-place);out[1]+=x*place;
        }
        // Flags: the cloth runs to its end, snaps and starts again, quicker in a stronger wind and never evenly.
        for(int f=0;f<2;++f) {
            auto &k=m_cloth[f];k.until-=1.f/rate;
            if(k.until<=0) {
                const float often=1.6f+.95f*v;k.until=(.45f+1.1f*std::abs(m_noise()))/often;k.level=.25f+.75f*m_noise()*m_noise()+(m_noise()>.75f?.5f:0.f);
                k.fall=std::exp(-1.f/((.010f+.030f*std::abs(m_noise()))*rate));k.thud=k.level*.7f;k.phase=0;const float place=(f?.72f:.24f)+.10f*m_noise();k.left=1-place;k.right=place;
                m_flag[f].tune(520+900*std::abs(m_noise())+50*v,.8f);
            }
            if(m_gain[Flags]<1e-5f)continue;
            k.level*=k.fall;k.thud*=1-1.f/(.022f*rate);k.phase+=(150+34*f)*tau/rate;if(k.phase>tau)k.phase-=tau;
            const float snap=(m_flag[f].band(m_noise())*k.level*1.5f+std::sin(k.phase)*k.thud*.30f)*m_gain[Flags];out[0]+=snap*k.left;out[1]+=snap*k.right;
        }
        // Single drops on the boards, the hoods and the cable covers; in the fog only now and then one from a roof.
        if(m_mood.frost>0) { // frozen wood cracks in the forest
            m_untilCrack-=1.f/rate;
            if(m_untilCrack<=0){m_untilCrack=3+7*std::abs(m_noise());auto &d=m_drops[m_drop=(m_drop+1)%12];const float place=.5f+.45f*m_noise();d.ring.tune(520+420*std::abs(m_noise()),.0035f);d.kick=1.1f*m_mood.frost*(.5f+.5f*std::abs(m_noise()));d.left=1-place;d.right=place;}
        }
        if(rain>.01f || drip>0 || m_mood.frost>0) {
            if(rain>.01f || drip>0)m_untilDrop-=1.f/rate;
            if(m_untilDrop<=0 && (rain>.01f || drip>0)) {
                const float often=rain>.01f?14+120*rain:150*drip;m_untilDrop=-std::log(std::max(1e-4f,std::abs(m_noise())))/often;
                auto &d=m_drops[m_drop=(m_drop+1)%12];const float size=std::abs(m_noise()),place=.5f+.48f*m_noise();
                d.ring.tune(950+4200*(1-size)*(1-size)+300*m_noise(),.0016f+.0045f*size);d.kick=(.25f+.75f*size*size)*(rain>.01f?rain:.55f);d.left=1-place;d.right=place;
            }
            for(auto &d:m_drops) {
                const float x=d.ring.run(d.kick>0?d.kick*(.6f+.4f*m_noise()):0.f);d.kick=0;
                out[0]+=x*d.left*.055f;out[1]+=x*d.right*.055f;
            }
        }
        for(int c=0;c<2;++c){const float x=out[c]*m_volume;stereo[2*i+c]+=x/std::sqrt(1+x*x*3.f);} // a storm presses on the microphone instead of tearing it
    }
}

void WeatherSound::add(float *stereo,int frames)
{
    while(frames>0) {
        const int now=std::min(frames,block);act(float(now)/rate);
        if(m_volume>1e-5f)mix(stereo,now);
        stereo+=now*2;frames-=now;
    }
}

}
