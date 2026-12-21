#include "impl/OpenAL/SilentSound.h"

#include "system/LowLevelSystem.h"
#include "system/String.h"

#include "OpenAL/OAL_Loaders.h"

#include <math.h>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// SOUND DATA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cSilentSoundData::cSilentSoundData(const tString& asName, bool abStream) : iSoundData(asName, _W(""), abStream)
{
    mlChannels = 0;
    mfTotalTime = 0;
}

cSilentSoundData::~cSilentSoundData()
{
}

//-----------------------------------------------------------------------

bool cSilentSoundData::CreateFromFile(const tWString &asFile)
{
    SetFullPath(asFile);

    if(OAL_File_GetInfo(asFile, mlChannels, mfTotalTime) == false)
    {
        Error("Couldn't load sound data '%s'\n", cString::To8Char(asFile).c_str());
        return false;
    }

    return true;
}

//-----------------------------------------------------------------------

iSoundChannel *cSilentSoundData::CreateChannel(int alPriority)
{
    return hplNew( cSilentSoundChannel, (this, alPriority, mpSoundManger) );
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SOUND CHANNEL
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

double cSilentSoundChannel::mfClock = 0;

//-----------------------------------------------------------------------

cSilentSoundChannel::cSilentSoundChannel(cSilentSoundData* apData, int alPriority, cSoundManager* apSoundManger)
    : iSoundChannel(apData, apSoundManger)
{
    mfTotalTime = apData->GetTotalTime();
    mfElapsedTime = 0;
    mfLastClock = mfClock;
    mbFinished = false;
    mlPriority = 0;
    SetPriority(alPriority);
}

cSilentSoundChannel::~cSilentSoundChannel()
{
    DestroyData();
}

//-----------------------------------------------------------------------

void cSilentSoundChannel::Play()
{
    SetPaused(false);
    mbStopUsed = false;
}

void cSilentSoundChannel::Stop()
{
    mbFinished = true;
    mbStopUsed = true;
}

//-----------------------------------------------------------------------

void cSilentSoundChannel::SetPaused(bool abX)
{
    UpdatePosition();
    mbPaused = abX;
}

void cSilentSoundChannel::SetSpeed(float afSpeed)
{
    UpdatePosition();
    mfSpeed = afSpeed;
}

void cSilentSoundChannel::SetLooping(bool abLoop)
{
    UpdatePosition();
    mbLooping = abLoop;
}

//-----------------------------------------------------------------------

void cSilentSoundChannel::SetPriority(int alX)
{
    //Same as the OpenAL channel: the modifier is added, capped at 255
    int lPrio = alX + mlPriorityModifier;
    if(lPrio > 255)
    {
        lPrio = 255;
    }
    mlPriority = lPrio;
}

//-----------------------------------------------------------------------

bool cSilentSoundChannel::IsPlaying()
{
    //Like an OpenAL source: playing until it ends or is stopped, also while paused
    UpdatePosition();
    return mbFinished == false;
}

//-----------------------------------------------------------------------

double cSilentSoundChannel::GetElapsedTime()
{
    UpdatePosition();
    return mfElapsedTime;
}

void cSilentSoundChannel::SetElapsedTime(double afTime)
{
    UpdatePosition();

    if(afTime < 0)
    {
        afTime = 0;
    }
    if(afTime > mfTotalTime)
    {
        afTime = mfTotalTime - 0.0001;
        if(afTime < 0)
        {
            afTime = 0;
        }
    }
    mfElapsedTime = afTime;
}

//-----------------------------------------------------------------------

void cSilentSoundChannel::UpdatePosition()
{
    double fDelta = mfClock - mfLastClock;
    mfLastClock = mfClock;

    if(mbFinished || mbPaused || fDelta <= 0)
    {
        return;
    }

    float fSpeed = mfSpeed > 0 ? mfSpeed : 0;
    mfElapsedTime += fDelta * fSpeed;

    if(mfElapsedTime < mfTotalTime)
    {
        return;
    }

    ////////////////////////////
    // Reached the end: loop (a looping stream loops through its data, like OpenAL), or finish.
    // A looping sound of unknown length (0) never ends.
    bool bLoop = mbLooping || (mpData->IsStream() && mpData->GetLoopStream());
    if(bLoop)
    {
        mfElapsedTime = mfTotalTime > 0 ? fmod(mfElapsedTime, mfTotalTime) : 0;
    }
    else
    {
        mfElapsedTime = mfTotalTime;
        mbFinished = true;
    }
}

//-----------------------------------------------------------------------

}
