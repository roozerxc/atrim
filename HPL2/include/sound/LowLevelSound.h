#ifndef HPL_LOWLEVELSOUND_H
#define HPL_LOWLEVELSOUND_H

#include "system/SystemTypes.h"
#include "math/MathTypes.h"

#include "system/LowLevelSystem.h"

namespace hpl
{

class iSoundData;
class iSoundEnvironment;
//class iSoundFilter;

typedef std::list<iSoundEnvironment *> tSoundEnvList;
typedef tSoundEnvList::iterator tSoundEnvListIt;

//---------------------------------------

class iSoundDeviceIdentifier
{
public:
    virtual ~iSoundDeviceIdentifier() {}

    virtual int    GetID() = 0;
    /**
     * OpenAL name of the device, the one that is opened (without hardware acceleration) and saved in the settings
     */
    virtual const tString &GetName() = 0;
    /**
     * Name to show the player: the sound card's name for the built-in OpenAL, else the OpenAL name
     */
    virtual const tString &GetDisplayName() = 0;
    /**
     * OpenAL name of the same device with hardware acceleration, empty if it has none (only the built-in
     * OpenAL has this: "Generic Hardware on <card>", on cards with accelerated DirectSound3D)
     */
    virtual const tString &GetHardwareName() = 0;
    bool HasHardwareAcceleration()
    {
        return GetHardwareName().empty() == false;
    }
    virtual bool IsDefault() = 0;
    /**
     * True for the built-in OpenAL's device that follows Windows' default sound device
     */
    virtual bool IsSystemDefault() = 0;
    /**
     * True for the stand-in device used while there is no sound (see iLowLevelSound::IsSilent()),
     * which has no OpenAL name
     */
    bool IsNoSound()
    {
        return GetName().empty();
    }
};

//---------------------------------------

typedef std::vector<iSoundDeviceIdentifier *> tSoundDeviceVec;

//---------------------------------------

class iLowLevelSound
{
public:
    iLowLevelSound();
    virtual ~iLowLevelSound();

    /**
     * Get the formats supported
     * \param &alstFormats
     */
    virtual void GetSupportedFormats(tStringList &alstFormats) = 0;

    virtual iSoundData *LoadSoundData(const tString& asName, const tWString& asFilePath,
                                      const tString& asType, bool abStream, bool abLoopStream) = 0;

    virtual void UpdateSound(double adFixedDelta) = 0;

    virtual void SetListenerAttributes (const cVector3f &avPos, const cVector3f &avVel,
                                        const cVector3f &avForward, const cVector3f &avUp) = 0;
    virtual void SetListenerPosition(const cVector3f &avPos) = 0;
    const cMatrixf &GetListenerMatrix()
    {
        return m_mtxListener;
    }

    virtual void SetListenerAttenuation (bool abEnabled) = 0;

    virtual void SetSetRolloffFactor(float afFactor) = 0;

    virtual void SetVolume(float afVolume) = 0;

    /**
     * Silences all sound without touching the master volume (GetVolume() keeps the user's value,
     * so it is still saved and shown right). Used while the window has no input focus.
     */
    virtual void SetMuted(bool abX)
    {
        mbMuted = abX;
    }
    bool GetMuted()
    {
        return mbMuted;
    }

    cVector3f &GetListenerPosition()
    {
        return mvListenerPosition;
    }
    cVector3f &GetListenerVelocity()
    {
        return mvListenerVelocity;
    }
    cVector3f &GetListenerForward()
    {
        return mvListenerForward;
    }
    cVector3f &GetListenerUp()
    {
        return mvListenerUp;
    }
    bool GetListenerAttenuation()
    {
        return mbListenerAttenuation;
    }

    float GetVolume()
    {
        return mfVolume;
    }

    //virtual void LogSoundStatus() {}
    /**
     * asSoundDeviceName is the device's GetName() (empty = default device). abHardwareAcceleration opens its
     * GetHardwareName() instead when it has one; IsHardwareAccelerated() tells if that happened.
     * abNoSound (-nosound) opens no device and runs silent, as when no device can be opened.
     */
    virtual void Init(const tString& asSoundDeviceName, bool abHardwareAcceleration, bool abNoSound, bool abUseEnvAudio, int alMaxChannels,
                      int alStreamUpdateFreq, bool abUseThreading, bool abUseVoiceManagement,
                      int alMaxMonoSourceHint, int alMaxStereoSourceHint,
                      int alStreamingBufferSize, int alStreamingBufferCount, bool abEnableLowLevelLog) = 0;

    bool IsHardwareAccelerated ()
    {
        return mbHardwareAcc;
    }
    /**
     * No sound device is open (-nosound, or none could be opened). Sounds still load and "play" for
     * their length, without being heard, so the game runs the same.
     */
    bool IsSilent()
    {
        return mbSilent;
    }
    bool IsEnvAudioAvailable ()
    {
        return mbEnvAudioEnabled;
    }

    virtual void SetEnvVolume(float afVolume) = 0;
    float GetEnvVolume ()
    {
        return mfEnvVolume;
    }

    virtual iSoundEnvironment *LoadSoundEnvironment (const tString& asFilePath) = 0;

    virtual void SetSoundEnvironment ( iSoundEnvironment* apSoundEnv ) = 0;
    virtual void FadeSoundEnvironment( iSoundEnvironment* apSourceSoundEnv, iSoundEnvironment* apDestSoundEnv, float afT ) = 0;

    iSoundEnvironment *GetSoundEnvironmentFromFileName (const tString& asName);
    //void DestroySoundEnvironment( iSoundEnvironment* apSoundEnv);

    virtual iSoundDeviceIdentifier *GetCurrentSoundDevice() = 0;

    //static tStringVec GetAvailableSoundDevices();
    static void SetSoundDeviceNameFilter(const tString& asFilter)
    {
        mbSoundDeviceNameFilterChanged = true;
        msSoundDeviceNameFilter = asFilter;
    }
    static void PopulateAvailableSoundDevices(tSoundDeviceVec& avSoundDeviceVec);
    static const tSoundDeviceVec &GetAvailableSoundDevices();
    static const tSoundDeviceVec &GetFilteredSoundDevices();

protected:
    float mfVolume;
    bool mbMuted;
    float mfEnvVolume;
    bool mbListenerAttenuation;

    bool mbHardwareAcc;
    bool mbSilent;
    bool mbEnvAudioEnabled;

    cVector3f mvListenerUp;
    cVector3f mvListenerForward;
    cVector3f mvListenerRight;
    cVector3f mvListenerPosition;
    cVector3f mvListenerVelocity;

    cMatrixf m_mtxListener;

    static tSoundDeviceVec mvSoundDevices;
    static tString msSoundDeviceNameFilter;
    static bool mbSoundDeviceNameFilterChanged;
    static tSoundDeviceVec mvFilteredSoundDevices;

    tSoundEnvList mlstSoundEnv;
};
};
#endif // HPL_LOWLEVELSOUND_H
