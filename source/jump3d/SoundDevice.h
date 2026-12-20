#pragma once
#include <QByteArray>
#include <QVector>
#include <functional>
#include <memory>

namespace Jump3D {

// Decodes a whole MP3 recording to samples of the given rate.
bool decodeSound(const QByteArray &file,int rate,QVector<float> &samples,int &channels);

// The loudspeakers of the computer. Without a sound card start() fails and nothing else happens.
class SoundDevice {
public:
    using Source=std::function<void(float *stereo,int frames)>; // called from the thread of the sound card
    SoundDevice();
    ~SoundDevice();
    bool start(int rate,Source source);
    void stop();
    bool running() const;
private:
    struct Data;
    std::unique_ptr<Data> m_data;
};

}
