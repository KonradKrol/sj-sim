#pragma once
#include "JumpAnimation.h"
#include <QMutex>
#include <QPair>
#include <QVector>
#include <memory>

namespace Jump3D {

// What can be heard of one jump, taken from its movement before it starts.
struct JumpScore {
    struct Moment {float speed=0,load=1,rough=0,skid=0,scrape=0;}; // m/s; pressed by the legs; wind, skis across, body on the snow 0..1
    static constexpr double step=.02;
    QVector<Moment> moments;         // step seconds apart
    double departure=0,takeoff=0,landing=0,stop=0;
    double touch[2]{};               // when the left and the right ski fall flat on the snow
    struct Tap {double time;int ski;float strength;}; // a ski put down again while the jumper fights for the balance, -1: a hand on the snow
    QVector<Tap> taps;
    float impact=2;                  // speed against the snow, m/s
    bool fall=false,plastic=false;   // plastic: wet mats instead of snow
    quint64 seed=0;
    static std::shared_ptr<const JumpScore> of(const JumpAnimation &animation,bool plastic);
};

// Where the camera is, and the microphone with it.
struct Ear {
    float distance=30;               // to the jumper, metres
    float pan=0;                     // -1: left edge of the picture, 1: right
    float approach=0;                // m/s, positive when they come closer
    float onboard=0;                 // 1: carried by the jumper, the wind roars in it
};

// Skis in the track, the push, the wind in the flight, the landing and the braking, computed while
// they are heard. Like CrowdMixer it never waits or allocates when it is asked for sound.
class JumperSound {
public:
    static constexpr int rate=48000;
    // second: of the jump, now. moving: false when the picture stands still or nobody jumps.
    void play(const std::shared_ptr<const JumpScore> &score,double second,bool moving,const Ear &ear,float volume);
    void add(float *stereo,int frames); // to what is there already; the sum stays within -1..1
private:
    struct Filter {                  // state variable filter, stable while it is being tuned
        float g=0,k=1,h=0,a=0,b=0;
        void tune(float frequency,float q);
        float band(float x) {const float high=(x-(k+g)*a-b)*h,v=g*high;const float m=v+a;a=m+v;const float w=g*m,l=w+b;b=l+w;return m*k;}
        float low(float x) {const float before=b;band(x);return .5f*(b+before);}
    };
    struct Ring {float a=0,b=0,c=0,d=0,e=0;void tune(float frequency,float seconds);float run(float x) {const float y=x*e+c*a-d*b;b=a;a=y;return y;}}; // rings like a struck ski
    struct Drift {float from=0,to=0,at=1;float next(float step,float target) {at+=step;if(at>=1){from=to;to=target;at=0;}return from+(to-from)*at*at*(3-2*at);}}; // wanders smoothly
    struct Blow {double age=1e9;float strength=0,tone=1;};
    float noise() {m_state^=m_state<<13;m_state^=m_state>>17;m_state^=m_state<<5;return float(qint32(m_state))*4.6566e-10f;}
    void act(int frames);
    void mix(float *stereo,int frames);
    void strike(int ski,float strength);
    quint32 m_state=2463534242u;
    QMutex m_mutex;                  // guards what comes from the other threads
    std::shared_ptr<const JumpScore> m_next,m_kept[2]; // kept: the sound thread must not be the one that deletes
    Ear m_nextEar;double m_second=0;float m_nextVolume=0;bool m_nextMoving=false,m_synced=false;
    std::shared_ptr<const JumpScore> m_score;Ear m_ear;
    double m_at=0;bool m_moving=false;float m_volume=0,m_wanted=0,m_alive=0;
    // Loudness of every layer, followed smoothly: wanted and now.
    enum Layer {Hiss,Roar,Rattle,Snow,Rumble,Skid,Body,Wind,Gust,Cloth,Air,Layers};
    float m_aim[Layers]{},m_gain[Layers]{};
    Filter m_hiss,m_roar,m_snow,m_rumble,m_skid,m_skidLow,m_body,m_wind[2],m_gust[2],m_cloth,m_air[2],m_crunch,m_slap,m_whoosh,m_far[2],m_back[2];
    Ring m_track[3],m_ski[2][4];
    Drift m_bumps,m_sway[2],m_grain,m_grit,m_flap;
    float m_trackTone=1,m_untilTick=0,m_tickPace=1,m_flapPhase=0,m_turbulence=0,m_left=.7f,m_right=.7f,m_leftAim=.7f,m_rightAim=.7f,m_grainPace=.002f,m_gritPace=.001f;
    Blow m_hit[2],m_thump,m_push,m_start;float m_scraped=0;
    static constexpr int longest=24000;
    float m_echo[longest]{};int m_echoAt=0;
};

}
