#pragma once
#include "JumpAnimation.h"
#include <QHash>
#include <QMutex>
#include <QString>
#include <QVector>
#include <random>

namespace Jump3D {

// What supporters of a country bring with them, 0..1 each.
struct Supporters {float horns=.3f,bells=.2f,drums=.2f;};
Supporters supportersOf(const QString &country); // three letters, ISO

// What the audience is doing at the moment. Everything the mixer plays follows from it.
struct CrowdMood {
    int people=0;        // on the stands
    float cheer=0;       // how loud they are, 0..1, the same number that moves them in the picture
    float own=0;         // how many of them support the jumper, 0..1; 1 for the hosts
    bool home=false;     // an athlete of the hosts
    float flight=0;      // 0 on the ground, grows to 1 in a long flight
    bool applause=false; // after the landing and at the ceremony; never before a jump or during it
    bool waiting=false;  // the athlete sits on the beam or is on the inrun
    bool ceremony=false;
    bool quiet=false;    // the picture stands still
    Supporters supporters; // of the jumper
    float volume=.6f;    // chosen by the user, 0..1
    float amid=0;        // the ear stands among the people: 1 in the middle of the stands
};

// Sounds of the stands, mixed from short recordings. It knows nothing about the sound card:
// render() may be called from any thread and never waits or allocates.
class CrowdMixer {
public:
    static constexpr int rate=48000;
    enum Event {Landed=1,TookLead=2,Fell=4,Bang=8}; // Bang: a firework
    CrowdMixer();
    bool load(QString &error);       // decodes the recordings, takes a moment
    void set(const CrowdMood &mood);
    // The viewer among the fans makes noise of their own: an instrument near the ear, the neighbours join in.
    enum Own {OwnHorn,OwnDrum,OwnShout};
    void play(Own sound,bool on=true); // the horn sounds until it is switched off
    void happen(int events);         // adds to the events that were not heard yet
    void render(float *stereo,int frames);
    int voices() const;              // single sounds in the air now
    bool clapping() const;           // applause or cheers with applause can be heard now
    static float loudness(int people); // 0..1
private:
    enum Sample {Murmur,Applause,Cheer,Swell,Hurray,Ooh,Airhorn,Vuvuzela,Cowbell,Drum,Claps,Samples};
    struct Clip {QVector<float> data;int channels=1,frames=0;};
    struct Loop {Sample sample=Murmur;double at=0;float gain=0,wanted=0;};
    struct Voice {Sample sample=Claps;double at=0,speed=1,end=0;float left=0,right=0;int release=0,delay=0;bool active=false,own=false;};
    struct Clapper {double next=0;float pace=.26f,pan=0,gain=1;int hand=0;};
    float random() {return m_unit(m_random);}
    Voice *start(Sample sample,float gain,float pan,double speed=1,double from=0,double seconds=0,int delay=0);
    void act(int frames);            // decides what starts during the next moment
    void mix(float *stereo,int frames);
    Clip m_clips[Samples];
    Loop m_loops[4];
    Voice m_voices[72];
    Clapper m_clappers[26];
    std::mt19937 m_random{20261213};std::uniform_real_distribution<float> m_unit{0,1};
    mutable QMutex m_mutex;          // guards what comes from the other threads
    CrowdMood m_next;int m_events=0,m_ownDrums=0,m_ownShouts=0;bool m_ownHorn=false;
    CrowdMood m_mood;float m_cheer=0,m_applause=0,m_volume=0,m_master=0;double m_beat=0;int m_step=0;bool m_resting=false;
    Voice *m_horn=nullptr;float m_breath=0; // of the viewer
    static constexpr int echoes=4,longest=4800;
    float m_echo[echoes][longest]{};int m_echoAt=0;float m_dry[2048]{};
    float m_damp[echoes]{};
};

}
