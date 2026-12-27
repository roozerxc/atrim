#ifndef HPL_MUSICHANDLER_H
#define HPL_MUSICHANDLER_H

#include <list>
#include "system/SystemTypes.h"

namespace hpl
{

class iLowLevelSound;
class iSoundChannel;


////////////////////////////////////////////////////
//////////// MUSIC LOCK ///////////////////////////
////////////////////////////////////////////////////

class cMusicLock
{
public:
    cMusicLock() : msFileName(""), mfVolume(0) {}

    tString msFileName;
    float mfVolume;
    bool mbLoop;
};

////////////////////////////////////////////////////
//////////// MUSIC ENTRY ///////////////////////////
////////////////////////////////////////////////////

class cMusicEntry
{
public:
    cMusicEntry() : msFileName(""), mpStream(NULL), mfMaxVolume(1),
        mfVolume(0), mfVolumeAdd(0.01f) {}

    tString msFileName;
    iSoundChannel *mpStream;
    float mfMaxVolume;
    float mfVolume;
    float mfVolumeAdd;
    bool mbLoop;
};

typedef std::vector<cMusicEntry *> tMusicEntryList;
typedef tMusicEntryList::iterator tMusicEntryListIt;

////////////////////////////////////////////////////
//////////// RESUME ENTRY ///////////////////////////
////////////////////////////////////////////////////

class cMusicResumeEntry
{
public:
    tString msFileName;
    double mfCurrentPos;
};

typedef std::vector<cMusicResumeEntry *> tMusicResumeEntryList;
typedef tMusicResumeEntryList::iterator tMusicResumeEntryListIt;

////////////////////////////////////////////////////
//////////// MUSIC HANDLER ///////////////////////
////////////////////////////////////////////////////

class cResources;

class cMusicHandler
{
public:
    cMusicHandler(iLowLevelSound* apLowLevelSound, cResources* apResources);
    ~cMusicHandler();

    /**
     * Play a song. Playing a song that is already playing updates it's properties.
     * \param asFileName file to be played
     * \param afVolume volume to be played at
     * \param afFadeStepSize volume increse/decrease per app step when fading to new volume.
     * \param abLoop If the music should be looped or not.
     * \return
     */
    bool Play(const tString& asFileName, float afVolume, float afFadeStepSize, bool abLoop, bool abResume);

    /**
     * Stop playing the current music.
     * \param afFadeStepSize volume increse/decrease per app step when fading volume to 0.
     */
    void Stop(float afFadeStepSize);
    void Pause();
    void Resume();

    void FadeVolumeMul(float afDest, float afSpeed);
    void SetVolumeMul(float afMul);
    float GetVolumeMul()
    {
        return mfVolumeMul;
    }

    /**
     * Playback speed of all music (fast forward).
     */
    void SetSpeedMul(float afMul);
    float GetSpeedMul()
    {
        return mfSpeedMul;
    }

    /**
     * Music volume set by the player (Options > Sound), 0 - 1. Separate from the
     * volume mul that scripts and effects fade.
     */
    void SetUserVolume(float afVolume);
    float GetUserVolume()
    {
        return mfUserVolume;
    }


    /**
     * No more music can be played when locked. Latest song that has been tried to be palyed is saved in lock.
     * \param apLock
     */
    void Lock(cMusicLock* apLock);
    /**
     * Remove lock.
     */
    void UnLock();
    tString GetCurrentSongName();
    float GetCurrentSongVolume();

    cMusicEntry *GetCurrentSong();

    void Update(double adFixedDelta);

    void ResetResumeData();

private:
    iLowLevelSound *mpLowLevelSound;
    cResources *mpResources;

    tMusicEntryList mlstFadingSongs;
    cMusicEntry *mpMainSong;
    cMusicLock *mpLock;
    bool mbIsPaused;

    float mfVolumeMul;
    float mfVolumeMulFadeGoal;
    float mfVolumeMulFadeSpeed;

    float mfSpeedMul;
    float mfUserVolume;

    tMusicResumeEntryList mlstResumeEntries;

    cMusicResumeEntry *GetResumeEntry(const tString& asFileName);
    void UpdateResumeEntry(cMusicEntry* apSong, float afFadeStepSize);
    bool LoadAndStart(const tString& asFileName, cMusicEntry* apSong, float afVolume, bool abLoop, bool abResume);
};

};
#endif // HPL_MUSICHANDLER_H
