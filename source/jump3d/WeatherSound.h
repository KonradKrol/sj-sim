#pragma once
#include "SoundParts.h"
#include <QMutex>

namespace Jump3D {

// What the weather on the hill sounds like now.
struct WeatherMood {
    float volume=0;              // 0..1
    float wind=0;                // m/s beside the hill at this moment, gusts included
    float rain=0,snow=0,fog=0;   // 0..1
    bool summer=false;           // leaves and grass instead of snow
    bool still=false;            // the picture stands still: everything goes on quietly
    bool operator==(const WeatherMood &o) const {return volume==o.volume && wind==o.wind && rain==o.rain && snow==o.snow && fog==o.fog && summer==o.summer && still==o.still;}
};

// Wind, the masts and flags it plays on, the forest, rain and falling snow. Computed while it is
// heard: the wind follows the one that blows on the hill and nothing ever repeats.
class WeatherSound {
public:
    static constexpr int rate=SoundParts::rate;
    void set(const WeatherMood &mood);  // from the thread of the window
    void add(float *stereo,int frames); // to what is there already; never waits
private:
    void act(float seconds);
    void mix(float *stereo,int frames);
    QMutex m_mutex;WeatherMood m_next,m_mood;bool m_changed=false;
    SoundParts::Noise m_noise;
    enum Layer {Breath,Rush,Howl,Forest,Flags,Rain,Patter,Snow,Layers};
    float m_aim[Layers]{},m_gain[Layers]{},m_volume=0,m_wind=0,m_seconds=0;
    SoundParts::Drift m_gusts,m_calm,m_side,m_pitch[3],m_leaves;
    SoundParts::Filter m_breath[2],m_rush[2],m_howl[3],m_forest[2],m_rain[2],m_patter[2],m_snow[2],m_flag[2];
    float m_brown[2]{};                 // deep noise that the wind is made of
    struct Drop {SoundParts::Ring ring;float left=0,right=0,kick=0;} m_drops[12];int m_drop=0;float m_untilDrop=0;
    struct Cloth {float until=0,level=0,fall=0,thud=0,phase=0,left=.7f,right=.7f;} m_cloth[2]; // two flags, one on each side
};

}
