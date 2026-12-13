#include "SoundDevice.h"
#include <QtGlobal>
#include <algorithm>

#define MA_ENABLE_ONLY_SPECIFIC_BACKENDS
#define MA_ENABLE_WASAPI
#define MA_ENABLE_DSOUND
#define MA_ENABLE_COREAUDIO
#define MA_ENABLE_PULSEAUDIO
#define MA_ENABLE_ALSA
#define MA_NO_ENCODING
#define MA_NO_WAV
#define MA_NO_FLAC
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE
#define MINIAUDIO_IMPLEMENTATION
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wunused-function"
#endif
#include "../../third_party/miniaudio/miniaudio.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace Jump3D {

bool decodeSound(const QByteArray &file,int rate,QVector<float> &samples,int &channels)
{
    samples.clear();channels=0;
    const ma_decoder_config config=ma_decoder_config_init(ma_format_f32,0,ma_uint32(rate));
    ma_decoder decoder;if(file.isEmpty() || ma_decoder_init_memory(file.constData(),size_t(file.size()),&config,&decoder)!=MA_SUCCESS)return false;
    ma_uint32 count=0;ma_decoder_get_data_format(&decoder,nullptr,&count,nullptr,nullptr,0);channels=int(count);
    float part[4096];
    while(channels>0 && channels<=2) {
        ma_uint64 read=0;const ma_result result=ma_decoder_read_pcm_frames(&decoder,part,ma_uint64(4096/channels),&read);
        const int before=int(samples.size()),added=int(read)*channels;samples.resize(before+added);std::copy(part,part+added,samples.begin()+before);
        if(result!=MA_SUCCESS || read==0)break;
    }
    ma_decoder_uninit(&decoder);return !samples.isEmpty();
}

struct SoundDevice::Data {
    ma_device device;Source source;bool ready=false;
    static void play(ma_device *device,void *output,const void *,ma_uint32 frames)
    {
        auto *data=static_cast<Data *>(device->pUserData);
        if(data->source)data->source(static_cast<float *>(output),int(frames));
    }
};

SoundDevice::SoundDevice()=default;
SoundDevice::~SoundDevice() {stop();}
bool SoundDevice::running() const {return m_data && m_data->ready;}

bool SoundDevice::start(int rate,Source source)
{
    stop();m_data=std::make_unique<Data>();m_data->source=std::move(source);
    auto config=ma_device_config_init(ma_device_type_playback);
    config.playback.format=ma_format_f32;config.playback.channels=2;config.sampleRate=ma_uint32(rate);
    config.periodSizeInMilliseconds=20;config.dataCallback=&Data::play;config.pUserData=m_data.get();config.pulse.pStreamNamePlayback="Sj.Sim 3D";
    if(ma_device_init(nullptr,&config,&m_data->device)!=MA_SUCCESS){m_data.reset();return false;}
    m_data->ready=true;
    if(ma_device_start(&m_data->device)!=MA_SUCCESS){stop();return false;}
    return true;
}

void SoundDevice::stop()
{
    if(!m_data)return;
    if(m_data->ready)ma_device_uninit(&m_data->device); // waits for the thread of the sound card
    m_data.reset();
}

}
