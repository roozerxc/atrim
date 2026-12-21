#ifndef HPL_SILENT_SOUND_H
#define HPL_SILENT_SOUND_H

#include "sound/SoundData.h"
#include "sound/SoundChannel.h"

namespace hpl
{

//-----------------------------------------------

/**
 * Sound used when there is no sound device (none could be opened, or the game was started with
 * -nosound). Nothing is decoded or played, but the length of each file is read from its header,
 * so a sound "plays" for as long as the real one would: voices, subtitles and scripts that wait
 * for a sound to end keep their timing.
 */
class cSilentSoundData : public iSoundData
{
public:
    cSilentSoundData(const tString& asName, bool abStream);
    ~cSilentSoundData();

    bool CreateFromFile(const tWString &asFile);

    iSoundChannel *CreateChannel(int alPriority);

    bool IsStereo()
    {
        return mlChannels == 2;
    }

    double GetTotalTime()
    {
        return mfTotalTime;
    }

private:
    int mlChannels;
    double mfTotalTime;
};

//-----------------------------------------------

/**
 * Keeps the play position of a silent sound. Time moves with the sound update (game time), the
 * same steps the sound handler uses to check if sounds are still playing.
 */
class cSilentSoundChannel : public iSoundChannel
{
public:
    cSilentSoundChannel(cSilentSoundData* apData, int alPriority, cSoundManager* apSoundManger);
    ~cSilentSoundChannel();

    void Play();
    void Stop();

    void SetPaused(bool abX);
    void SetSpeed(float afSpeed);
    void SetVolume (float afVolume)
    {
        mfVolume = afVolume;
    }
    void SetLooping (bool abLoop);
    void SetPan (float afPan)
    {
        mfPan = afPan;
    }
    void Set3D(bool ab3D)
    {
        mb3D = ab3D;
    }

    void SetPriority(int alX);
    int GetPriority()
    {
        return mlPriority;
    }

    void SetPositionIsRelative(bool abRelative)
    {
        mbPositionRelative = abRelative;
    }
    void SetPosition(const cVector3f &avPos)
    {
        mvPosition = avPos;
    }
    void SetVelocity(const cVector3f &avVel)
    {
        mvVelocity = avVel;
    }

    void SetMinDistance(float afMin)
    {
        mfMinDistance = afMin;
    }
    void SetMaxDistance(float afMax)
    {
        mfMaxDistance = afMax;
    }

    bool IsPlaying();
    bool IsBufferUnderrun()
    {
        return false;
    }
    double GetElapsedTime();
    double GetTotalTime()
    {
        return mfTotalTime;
    }
    void SetElapsedTime(double afTime);

    void SetFiltering(bool abEnabled, int alFlags) {}
    void SetFilterGain(float afGain) {}
    void SetFilterGainHF(float afGainHF) {}

    /**
     * Moves the time of all silent sounds forward, called by the sound update.
     */
    static void AdvanceClock(double afTime)
    {
        mfClock += afTime;
    }

private:
    void UpdatePosition();

    double mfTotalTime;
    double mfElapsedTime;
    double mfLastClock;
    bool mbFinished;

    static double mfClock;
};

//-----------------------------------------------

};
#endif // HPL_SILENT_SOUND_H
