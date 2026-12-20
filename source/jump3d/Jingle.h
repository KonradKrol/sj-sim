#pragma once
#include <atomic>
#include <cstddef>
#include <vector>

namespace Jump3D {

// The signal of the programme before and after a competition: a short fanfare with a drum at the entrance
// and a soft swish with two bells at an important card. Made here from a few waves, not taken from anywhere.
class Jingle {
public:
    void prepare();                       // makes both, before the sound card starts
    void play(bool entrance,float volume);// from any thread
    void add(float *stereo,int frames);   // the thread of the sound card
    const std::vector<float> &wave(bool entrance) const {return m_waves[entrance?0:1];} // left and right by turns
private:
    std::vector<float> m_waves[2];
    std::atomic<int> m_wanted{0};         // kind+1 and a number that changes with every order
    std::atomic<float> m_volume{0};
    int m_heard=0,m_kind=-1;size_t m_at=0;float m_level=0;
};

}
