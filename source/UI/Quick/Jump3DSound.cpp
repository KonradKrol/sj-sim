#include "Jump3DSound.h"
#include <QDebug>
#include <QGuiApplication>

Jump3DSound::~Jump3DSound() {close();}

void Jump3DSound::open()
{
    if(m_state!=Closed)return;
    if(m_worker.joinable())m_worker.join();
    m_state=Opening;
    const bool silent=QGuiApplication::platformName()=="offscreen" && !qEnvironmentVariableIsSet("SJ_3D_SOUND"); // tests do not make noise
    m_worker=std::thread([this,silent]{
        QString error;
        if(!m_loaded){m_loaded=m_mixer.load(error);if(!m_loaded){qWarning().noquote()<<"3D sound:"<<error;m_state=Failed;return;}}
        m_jingle.prepare();
        m_state=silent || m_device.start(Jump3D::CrowdMixer::rate,[this](float *stereo,int frames){m_mixer.render(stereo,frames);m_weather.add(stereo,frames);m_jingle.add(stereo,frames);m_jumper.add(stereo,frames);})?Playing:Failed;
    });
}

void Jump3DSound::close()
{
    if(m_worker.joinable())m_worker.join();
    m_device.stop();m_state=Closed;
}
