#include "CrowdSound.h"
#include "SoundDevice.h"
#include <QFile>
#include <algorithm>
#include <cmath>

namespace Jump3D {
namespace {
float ease(float a,float b,float x) {x=std::clamp((x-a)/(b-a),0.f,1.f);return x*x*(3-2*x);}
constexpr int block=256; // frames between two decisions
}

Supporters supportersOf(const QString &country)
{
    // Known from the hills: trumpets and drums of the Poles, cowbells in the Alps and in the
    // north, drums of the Japanese.
    static const QHash<QString,Supporters> known{
        {"POL",{1.f,.15f,.9f}},{"SVN",{.65f,.45f,.6f}},{"CZE",{.6f,.3f,.5f}},{"SVK",{.6f,.3f,.5f}},{"AUT",{.35f,.9f,.3f}},{"DEU",{.45f,.7f,.4f}},{"CHE",{.25f,1.f,.2f}},{"ITA",{.45f,.7f,.3f}},
        {"NOR",{.25f,.8f,.2f}},{"FIN",{.25f,.6f,.2f}},{"SWE",{.25f,.6f,.2f}},{"JPN",{.2f,.1f,1.f}},{"KOR",{.2f,.1f,.9f}},{"CHN",{.2f,.1f,.8f}},{"FRA",{.4f,.7f,.3f}},{"USA",{.4f,.6f,.2f}},{"CAN",{.3f,.7f,.2f}},
        {"RUS",{.5f,.1f,.4f}},{"UKR",{.5f,.1f,.4f}},{"ROU",{.6f,.2f,.4f}},{"BGR",{.6f,.2f,.5f}},{"TUR",{.6f,.1f,.8f}},{"KAZ",{.4f,.1f,.5f}}};
    return known.value(country.toUpper());
}

CrowdMixer::CrowdMixer()
{
    const Sample loops[]{Murmur,Applause,Cheer,Swell};
    for(int i=0;i<4;++i)m_loops[i].sample=loops[i];
    for(auto &c:m_clappers){c.pace=.21f+.11f*random();c.pan=random()*1.6f-.8f;c.gain=.45f+.55f*random();c.hand=int(random()*5.99f);c.next=random()*.4;}
}

float CrowdMixer::loudness(int people) {return people<=0?0.f:std::clamp(float(std::pow(people/18000.,.30)),.12f,1.f);}

bool CrowdMixer::load(QString &error)
{
    static const char *names[Samples]{"murmur","applause","cheer","swell","hurray","ooh","airhorn","vuvuzela","cowbell","drum","claps"};
    for(int i=0;i<Samples;++i) {
        QFile file(QString(":/jump3d/sounds/%1.mp3").arg(names[i]));
        if(!file.open(QIODevice::ReadOnly) || !decodeSound(file.readAll(),rate,m_clips[i].data,m_clips[i].channels)){error=names[i];return false;}
        m_clips[i].frames=int(m_clips[i].data.size()/m_clips[i].channels);
        if(m_clips[i].frames<rate/4){error=names[i];return false;}
    }
    for(auto &loop:m_loops)loop.at=random()*(m_clips[loop.sample].frames-rate-2);
    return true;
}

void CrowdMixer::set(const CrowdMood &mood) {QMutexLocker lock(&m_mutex);m_next=mood;}
void CrowdMixer::happen(int events) {QMutexLocker lock(&m_mutex);m_events|=events;}
void CrowdMixer::play(Own sound,bool on)
{
    QMutexLocker lock(&m_mutex);
    if(sound==OwnHorn)m_ownHorn=on;else if(sound==OwnDrum)++m_ownDrums;else ++m_ownShouts;
}
int CrowdMixer::voices() const {return int(std::count_if(std::begin(m_voices),std::end(m_voices),[](const Voice &v){return v.active;}));}

bool CrowdMixer::clapping() const
{
    for(const auto &loop:m_loops)if((loop.sample==Applause || loop.sample==Cheer) && loop.gain>.004f)return true;
    return std::any_of(std::begin(m_voices),std::end(m_voices),[](const Voice &v){return v.active && (v.sample==Claps || v.sample==Hurray);});
}

CrowdMixer::Voice *CrowdMixer::start(Sample sample,float gain,float pan,double speed,double from,double seconds,int delay)
{
    const auto &clip=m_clips[sample];
    for(auto &v:m_voices)if(!v.active) {
        const float angle=(std::clamp(pan,-1.f,1.f)+1)*.785398f;
        v.sample=sample;v.at=from*rate;v.speed=speed;v.end=seconds>0?std::min<double>(clip.frames-2,v.at+seconds*rate*speed):clip.frames-2;
        v.left=gain*std::cos(angle);v.right=gain*std::sin(angle);v.delay=delay;v.release=seconds>0?rate/28:64;v.active=true;v.own=false;return &v;
    }
    return nullptr;
}

void CrowdMixer::act(int frames)
{
    int events=0,drums=0,shouts=0;bool horn=m_horn;
    if(m_mutex.tryLock()){m_mood=m_next;events=m_events;m_events=0;horn=m_ownHorn;drums=m_ownDrums;shouts=m_ownShouts;m_ownDrums=m_ownShouts=0;m_mutex.unlock();}
    const auto &m=m_mood;const float time=float(frames)/rate,loud=loudness(m.people),crowd=loud*loud;
    // The instruments of the viewer, close to the ear. A breath lasts as long as the recording, then comes the next one.
    m_breath-=time;if(m_horn && (!m_horn->active || m_horn->sample!=Vuvuzela))m_horn=nullptr;
    if(horn && !m_horn && m_breath<=0){m_horn=start(Vuvuzela,.34f,.05f,.965+.02*random(),.02);if(m_horn)m_horn->release=rate/14;m_breath=.32f;}
    else if(!horn && m_horn){m_horn->end=std::min(m_horn->end,m_horn->at+.07*rate*m_horn->speed);m_horn=nullptr;m_breath=.05f;}
    else if(m_horn)m_breath=.32f;
    for(int i=0;i<std::min(drums,2);++i) {
        const auto mine=[](Voice *v){if(v)v->own=true;};
        start(Drum,.40f+.05f*random(),-.06f,.93+.03*random());
        if(m.people>200)for(int k=0;k<3;++k)if(random()<.5f)mine(start(Claps,.07f,random()*1.4f-.7f,.9+.2*random(),.15*int(random()*5.99f),.13,int(random()*1500)));
    }
    for(int i=0;i<std::min(shouts,1);++i) {
        const auto mine=[](Voice *v){if(v)v->own=true;};
        mine(start(Hurray,.30f,0,.98+.06*random()));
        if(m.people>60)for(int k=0;k<2+int(3*loud);++k)mine(start(Hurray,.05f+.07f*random(),random()*1.7f-.85f,.88+.24*random(),0,0,int(rate*(.25+.55*random()))));
    }
    // Joy breaks out at once and fades slowly.
    const float wanted=m.quiet?0:m.cheer;m_cheer+=(wanted-m_cheer)*(1-std::exp(-time*(wanted>m_cheer?5.f:.9f)));
    m_applause+=((m.applause?1.f:0.f)-m_applause)*(1-std::exp(-time*(m.applause?9.f:5.f)));
    const float own=m.own*(m.home?1.f:.75f),cheer=std::clamp(m_cheer*(.62f+.38f*own),0.f,1.f),noise=m.home?1.30f:1.f;
    // A handful of people claps one by one, thousands sound like rain.
    const float mass=ease(60,420,float(m.people)),clapping=m.applause || m_applause>.02f?ease(.17f,.46f,cheer)*m_applause:0.f;
    m_loops[0].wanted=m.people<=0?0:loud*(.62f-.28f*cheer*m_applause)*(.35f+.65f*mass)*(m.quiet?.6f:1.f);
    m_loops[1].wanted=1.15f*std::pow(loud,1.1f)*clapping*(1-.30f*ease(.7f,1,cheer))*mass;
    m_loops[2].wanted=2.05f*std::pow(loud,1.35f)*std::pow(ease(.30f,1.f,cheer),1.15f)*(.45f+.55f*own)*noise*(.25f+.75f*mass)*(m_applause>.02f?m_applause:0.f);
    m_loops[3].wanted=m.quiet?0:1.05f*std::pow(loud,1.3f)*m.flight*(.30f+.70f*own)*mass;
    if(!m.applause)for(auto &v:m_voices)if(v.active && !v.own && (v.sample==Claps || v.sample==Hurray) && v.end>v.at+.3*rate*v.speed){v.end=v.at+.3*rate*v.speed;v.release=int(.3*rate);} // the next athlete gets ready
    if(m.people<=0)return;
    const int few=std::min<int>(int(std::size(m_clappers)),std::max(1,int(m.people*.32f)));
    if(mass<1 && m.applause && clapping>.02f)for(int i=0;i<few;++i) {
        auto &c=m_clappers[i];c.next-=time;
        if(c.next<=0){c.next+=c.pace*(.86+.28*random());if(c.next<0)c.next=c.pace;if(random()<.35f+.65f*clapping)start(Claps,.34f*c.gain*(1-mass)*(.4f+.6f*clapping),c.pan,.92+.16*random(),.15*c.hand,.13,int(random()*block));}
    }
    if(m.quiet)return;
    const auto often=[&](float perSecond){return random()<perSecond*time;};
    const auto side=[&]{return random()*1.8f-.9f;};
    // Trumpets: more of them for the own jumper, most when the hosts jump on a full hill.
    const float spirit=(.10f+.90f*cheer)*(.25f+.75f*own)*noise,brought=m.ceremony?std::max(.7f,m.supporters.horns):m.supporters.horns;
    // Among the people the ones nearby stand out: more single sounds, and louder.
    const float among=1+m.amid; // among the people they are heard more often
    if(often(8.5f*brought*crowd*crowd*spirit*among))start(Vuvuzela,(.085f+.140f*random())*(.7f+.5f*cheer)*(1+.5f*m.amid),side(),.88+.34*random(),0,random()<.4f?.22+.3*random():.7+1.7*random());
    if(often(4.2f*m.supporters.bells*crowd*spirit*among))start(Cowbell,(.05f+.10f*random())*(.7f+.5f*cheer)*(1+.5f*m.amid),side(),.72+.75*random(),0,.6+1.8*random());
    // The drummers keep the beat while their jumper gets ready and after a good jump.
    const float drumming=m.supporters.drums*own*ease(.30f,.60f,loud)*(m.waiting?1.f:ease(.35f,.7f,cheer));
    m_beat-=time;
    if(m_beat<=0) {
        m_beat+=.1339;if(m_beat<0)m_beat=0; // sixteenths at 112 beats a minute
        static const bool beat[32]{1,0,0,0,1,0,0,0,1,0,1,0,1,0,0,0, 1,0,0,0,1,0,0,0,1,1,1,0,1,0,0,0};
        if(drumming>.12f && !m_resting && beat[m_step]) {
            const int players=1+int(2.5f*drumming*loud);
            for(int i=0;i<players;++i)start(Drum,(.13f+.06f*random())*drumming*loud,-.5f+.45f*i+.2f*random(),.90+.09*i,0,0,int(random()*520));
            if(m.applause && m_step%4==0)for(int i=0;i<int(7*drumming*loud);++i)start(Claps,.10f*(.5f+.5f*random())*loud,side(),.9+.2*random(),.15*int(random()*5.99f),.13,int(random()*1100));
        }
        if(++m_step==32){m_step=0;m_resting=!m_resting && random()<.55f;} // after two bars they often take a breath
    }
    if(events&Landed && cheer>.2f) {
        const float joy=std::max(m.cheer,events&TookLead?.95f:0.f);
        if(joy>.42f && m.people>60)start(Hurray,.62f*loud*joy*(.45f+.55f*own)*noise,0,.94+.1*random());
        if((m.home || own>.5f) && joy>.6f && loud>.45f)for(int i=0;i<1+int(2*random()*noise);++i)start(Airhorn,.17f*loud*(.6f+.6f*random()),side(),.90+.25*random(),0,.6+2.4*random(),int((.2f+1.8f*random())*rate));
    }
    if(events&TookLead){if(m.people>60)start(Hurray,.62f*loud*(.5f+.5f*own)*noise,-.2f+.4f*random(),.86+.1*random(),0,0,int(.45f*rate));}
    if(events&Fell)start(Ooh,1.15f*loud*(.55f+.45f*own),0,.97+.06*random());
    if(events&Bang)start(Drum,.34f+.2f*random(),side()*.6f,.42+.2*random());
}

void CrowdMixer::mix(float *stereo,int frames)
{
    std::fill(stereo,stereo+2*frames,0.f);std::fill(m_dry,m_dry+frames,0.f);
    const float smooth=1-std::exp(-1.f/(.11f*rate));
    for(auto &loop:m_loops) {
        const auto &clip=m_clips[loop.sample];if(clip.frames<=rate || (loop.gain<1e-4f && loop.wanted<1e-4f)){loop.gain=0;continue;}
        // The end of a recording melts into its beginning for one second.
        const int length=clip.frames-rate;const float *d=clip.data.constData();int at=int(loop.at);
        for(int i=0;i<frames;++i) {
            loop.gain+=(loop.wanted-loop.gain)*smooth;
            const float *p=d+at*2;float l=p[0],r=p[1];
            if(at<rate){const float f=float(at)/rate,in=std::sqrt(f),out=std::sqrt(1-f);const float *q=d+(length+at)*2;l=l*in+q[0]*out;r=r*in+q[1]*out;}
            stereo[2*i]+=l*loop.gain;stereo[2*i+1]+=r*loop.gain;
            if(++at>=length)at=0;
        }
        loop.at=at;
    }
    for(auto &v:m_voices)if(v.active) {
        const auto &clip=m_clips[v.sample];const float *d=clip.data.constData();const int channels=clip.channels;
        for(int i=0;i<frames;++i) {
            if(v.delay>0){--v.delay;continue;}
            if(v.at>=v.end){v.active=false;break;}
            const int at=int(v.at);const float f=float(v.at-at),left=float((v.end-v.at)/v.speed),fade=left<v.release?left/v.release:1;
            float l=d[at*channels]*(1-f)+d[(at+1)*channels]*f,r=channels==2?d[at*2+1]*(1-f)+d[at*2+3]*f:l;
            l*=v.left*fade;r*=v.right*fade;if(channels==2){l*=1.414f;r*=1.414f;}
            stereo[2*i]+=l;stereo[2*i+1]+=r;m_dry[i]+=(l+r)*.5f;v.at+=v.speed;
        }
    }
    // Single sounds come back from the forest and the hill, so they do not stand next to the ear.
    static const int delays[echoes]{1693,2311,3169,4451};const float echo=.55f*(1-.5f*m_mood.amid);
    for(int i=0;i<frames;++i) {
        float back[echoes];
        for(int k=0;k<echoes;++k){back[k]=m_echo[k][(m_echoAt+longest-delays[k])%longest];m_damp[k]+=(back[k]-m_damp[k])*.42f;}
        const float sum=(m_damp[0]+m_damp[1]+m_damp[2]+m_damp[3])*.5f;
        for(int k=0;k<echoes;++k)m_echo[k][m_echoAt]=m_dry[i]*.5f+(m_damp[k]-sum)*.66f;
        m_echoAt=(m_echoAt+1)%longest;
        stereo[2*i]+=(back[0]-back[2])*echo;stereo[2*i+1]+=(back[1]-back[3])*echo;
    }
    // In the middle of the stands the crowd is much louder and closer: less of it comes from the forest.
    const float volume=m_mood.volume*m_mood.volume*2.2f*(1+1.6f*m_mood.amid);
    for(int i=0;i<frames;++i) {
        m_volume+=(volume-m_volume)*smooth;
        for(int c=0;c<2;++c){float &x=stereo[2*i+c];x=std::tanh(x*m_volume);} // the loudest moments stay clean
    }
}

void CrowdMixer::render(float *stereo,int frames)
{
    if(m_clips[Samples-1].frames==0){std::fill(stereo,stereo+2*frames,0.f);return;}
    while(frames>0){const int part=std::min(frames,block);act(part);mix(stereo,part);stereo+=2*part;frames-=part;}
}

}
