#pragma once
#include "../../jump3d/CrowdSound.h"
#include "../../jump3d/Jingle.h"
#include "../../jump3d/JumperSound.h"
#include "../../jump3d/SoundDevice.h"
#include "../../jump3d/WeatherSound.h"
#include <atomic>
#include <thread>

// Plays the sounds of the stands, of the weather and of the jumper. Loading and opening of the sound card happen in the background.
class Jump3DSound {
public:
    Jump3DSound()=default;
    ~Jump3DSound();
    void open();   // does nothing when it is already open
    void close();
    bool failed() const {return m_state==Failed;} // no sound card; tried again after close()
    bool playing() const {return m_state==Playing;}
    Jump3D::CrowdMixer &mixer() {return m_mixer;}
    Jump3D::JumperSound &jumper() {return m_jumper;}
    Jump3D::WeatherSound &weather() {return m_weather;}
    Jump3D::Jingle &jingle() {return m_jingle;}
private:
    enum State {Closed,Opening,Playing,Failed};
    std::atomic<int> m_state{Closed};
    std::thread m_worker;
    bool m_loaded=false;
    Jump3D::CrowdMixer m_mixer;
    Jump3D::WeatherSound m_weather;
    Jump3D::Jingle m_jingle;
    Jump3D::JumperSound m_jumper; // the last one: it keeps the sum from being too loud
    Jump3D::SoundDevice m_device;
};
