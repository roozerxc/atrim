#ifndef HPL_SOUND_H
#define HPL_SOUND_H

#include "engine/Updateable.h"

namespace hpl
{

class iLowLevelSound;
class cResources;
class cSoundHandler;
class cMusicHandler;

class cSound : public iUpdateable
{
public:
    cSound(iLowLevelSound *apLowLevelSound);
    ~cSound();

    void Init(    cResources *apResources, const tString& asSoundDeviceName, bool abHardwareAcceleration, bool abNoSound, bool abUseEnvAudio, int alMaxChannels,
                  int alStreamUpdateFreq, bool abUseThreading, bool abUseVoiceManagement,
                  int alMaxMonoSourceHint, int alMaxStereoSourceHint,
                  int alStreamingBufferSize, int alStreamingBufferCount, bool abEnableLowLevelLog);

    void Update(double adFixedDelta);

    iLowLevelSound *GetLowLevel()
    {
        return mpLowLevelSound;
    }
    cSoundHandler *GetSoundHandler()
    {
        return mpSoundHandler;
    }
    cMusicHandler *GetMusicHandler()
    {
        return mpMusicHandler;
    }

private:
    iLowLevelSound *mpLowLevelSound;
    cResources *mpResources;
    cSoundHandler *mpSoundHandler;
    cMusicHandler *mpMusicHandler;
};

};
#endif // HPL_SOUND_H
