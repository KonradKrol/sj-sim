#pragma once
#include "../../jump3d/CrowdSound.h"
#include "../../jump3d/SoundDevice.h"
#include <atomic>
#include <thread>

// Plays the sounds of the stands. Loading and opening of the sound card happen in the background.
class Jump3DSound {
public:
    Jump3DSound()=default;
    ~Jump3DSound();
    void open();   // does nothing when it is already open
    void close();
    bool failed() const {return m_state==Failed;} // no sound card; tried again after close()
    bool playing() const {return m_state==Playing;}
    Jump3D::CrowdMixer &mixer() {return m_mixer;}
private:
    enum State {Closed,Opening,Playing,Failed};
    std::atomic<int> m_state{Closed};
    std::thread m_worker;
    bool m_loaded=false;
    Jump3D::CrowdMixer m_mixer;
    Jump3D::SoundDevice m_device;
};
