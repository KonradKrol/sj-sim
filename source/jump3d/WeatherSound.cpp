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
        }
        if(m_gain[Howl]>1e-5f) {
            const float a=m_howl[0].band(common),b=m_howl[1].band(m_noise()),d=m_howl[2].band(m_noise());
            out[0]+=(a*.8f+b*1.f+d*.25f)*m_gain[Howl]*2.f;out[1]+=(a*.8f+b*.35f+d*.8f)*m_gain[Howl]*2.f;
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
        if(rain>.01f || drip>0) {
            m_untilDrop-=1.f/rate;
            if(m_untilDrop<=0) {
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
