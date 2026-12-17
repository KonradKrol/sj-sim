#include "Jingle.h"
#include "SoundParts.h"

namespace Jump3D {
using namespace SoundParts;
namespace {
struct Sheet {
    std::vector<float> left,right;
    explicit Sheet(double seconds):left(size_t(seconds*rate)),right(size_t(seconds*rate)) {}
    void put(size_t i,float value,float pan) {if(i<left.size()){left[i]+=value*(1-pan*.6f);right[i]+=value*(1+pan*.6f);}}
};
// A horn: a few partials that open with the breath and a small vibrato of the hand.
void horn(Sheet &sheet,double from,double lasts,double note,float loud,float pan)
{
    const double frequency=440*std::pow(2.,(note-69)/12);const size_t start=size_t(from*rate),count=size_t((lasts+.35)*rate);double phase=0;
    for(size_t i=0;i<count;++i) {
        const double t=double(i)/rate;const float rise=ease(0,.045f,float(t)),fall=1-ease(float(lasts),float(lasts+.33),float(t)),breath=rise*fall*(.72f+.28f*ease(0,.5f,float(t)));
        phase+=tau*frequency*(1+.0032*std::sin(tau*5.3*t)*ease(.18f,.6f,float(t))-.012*std::exp(-t*38))/rate;
        float sum=0;for(int k=1;k<=9;++k){if(frequency*k>13000)break;sum+=float(std::sin(phase*k+k*.4))*std::pow(breath,.55f*float(k-1))*(k==1?.62f:k==2?.80f:k==3?.62f:1.7f/float(k*k)*2.4f);}
        sheet.put(start+i,sum*breath*loud*.16f,pan);
    }
}
void drum(Sheet &sheet,double from,double frequency,float loud)
{
    Noise noise;Filter skin;skin.tune(210,.8f);double phase=0;const size_t start=size_t(from*rate);
    for(size_t i=0;i<size_t(1.3*rate);++i) {
        const double t=double(i)/rate;phase+=tau*frequency*(1+.42*std::exp(-t*26))/rate;
        sheet.put(start+i,(float(std::sin(phase)*std::exp(-t*3.6)+.42*std::sin(phase*1.51)*std::exp(-t*6.5))+skin.band(noise())*1.7f*float(std::exp(-t*24)))*loud*.40f,0);
    }
}
// Air that rises to the beat and hisses away after it.
void swish(Sheet &sheet,double peak,double before,double after,float loud,unsigned seed)
{
    Noise noise[2];noise[0].state=seed;noise[1].state=seed*7919u+5u;Filter air[2],top[2];const size_t from=size_t(std::max(0.,peak-before)*rate),to=size_t((peak+after)*rate);
    for(size_t i=from;i<to;++i) {
        const double t=double(i)/rate-peak;const float force=t<0?std::pow(float(1+t/before),2.6f):float(std::exp(-t*4.6/after))*(1-ease(float(after*.7),float(after),float(t)));
        for(int k=0;k<2;++k){if(i%32==0){air[k].tune(900+5200*force,.7f);top[k].tune(7200,.8f);}const float n=noise[k]();const float v=(air[k].band(n)*.55f+top[k].band(n)*.45f)*force*loud*.34f;auto &side=k?sheet.right:sheet.left;if(i<side.size())side[i]+=v;}
    }
}
void bell(Sheet &sheet,double from,double note,float loud,float pan)
{
    const double frequency=440*std::pow(2.,(note-69)/12);const size_t start=size_t(from*rate);
    for(size_t i=0;i<size_t(1.5*rate);++i) {
        const double t=double(i)/rate;const float hit=ease(0,.002f,float(t));
        sheet.put(start+i,hit*loud*.20f*float(std::sin(tau*frequency*t)*std::exp(-t*3.2)+.42*std::sin(tau*frequency*2.756*t)*std::exp(-t*7)+.16*std::sin(tau*frequency*5.404*t)*std::exp(-t*13)),pan);
    }
}
// The hall: a few echoes that grow darker, and an even loudness at the end.
std::vector<float> finished(Sheet &sheet,float peak)
{
    constexpr double delays[]{.031,.047,.071,.113,.173,.241};float dark[2]{};const auto dryLeft=sheet.left,dryRight=sheet.right;
    for(size_t i=0;i<dryLeft.size();++i) {
        float a=0,b=0,gain=.20f;for(double d:delays){const size_t back=size_t(d*rate);if(i>=back){a+=dryRight[i-back]*gain;b+=dryLeft[i-back]*gain;}gain*=.80f;}
        dark[0]+=(a-dark[0])*.30f;dark[1]+=(b-dark[1])*.30f;sheet.left[i]+=dark[0];sheet.right[i]+=dark[1];
    }
    float most=.0001f;for(size_t i=0;i<sheet.left.size();++i)most=std::max({most,std::abs(sheet.left[i]),std::abs(sheet.right[i])});
    std::vector<float> wave(sheet.left.size()*2);const size_t count=sheet.left.size(),tail=size_t(.25*rate);
    for(size_t i=0;i<count;++i){const float end=count-i<tail?float(count-i)/float(tail):1;wave[i*2]=sheet.left[i]*peak/most*end;wave[i*2+1]=sheet.right[i]*peak/most*end;}
    return wave;
}
}

void Jingle::prepare()
{
    if(!m_waves[0].empty())return;
    // Up a fifth and an octave like a call over a valley, then the chord of D with the drum.
    Sheet full(4.2);swish(full,.62,.60,1.1,.7f,77u);
    horn(full,.10,.15,62,.8f,-.3f);horn(full,.28,.15,69,.85f,.2f);horn(full,.46,.13,74,.9f,-.1f);
    drum(full,.62,73.4,1);drum(full,1.02,73.4,.45f);drum(full,1.20,98,.5f);drum(full,1.38,73.4,.95f);
    horn(full,.62,.62,78,1,.0f);horn(full,.62,.62,69,.62f,-.6f);horn(full,.62,.62,62,.6f,.6f);
    horn(full,1.38,1.35,81,.95f,.0f);horn(full,1.38,1.35,78,.60f,.5f);horn(full,1.38,1.35,74,.62f,-.5f);horn(full,1.38,1.45,62,.66f,.2f);horn(full,1.38,1.45,50,.62f,-.2f);
    bell(full,1.38,93,.8f,.4f);bell(full,1.56,98,.45f,-.4f);swish(full,1.38,.20,1.7,.55f,1234u);
    m_waves[0]=finished(full,.50f);
    Sheet card(1.9);swish(card,.20,.19,.75,.8f,99u);bell(card,.20,86,.9f,-.3f);bell(card,.31,93,.7f,.35f);
    m_waves[1]=finished(card,.22f);
}

void Jingle::play(bool entrance,float volume)
{
    m_volume=volume;const int last=m_wanted;m_wanted=((last/4+1)%100000)*4+(entrance?1:2);
}

void Jingle::add(float *stereo,int frames)
{
    if(const int wanted=m_wanted;wanted!=m_heard){m_heard=wanted;m_kind=wanted%4-1;m_at=0;m_level=m_volume;}
    if(m_kind<0)return;
    const auto &wave=m_waves[m_kind];const size_t count=size_t(frames)*2;
    for(size_t i=0;i<count && m_at<wave.size();++i,++m_at)stereo[i]+=wave[m_at]*m_level;
    if(m_at>=wave.size())m_kind=-1;
}

}
