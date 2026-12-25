#include "system/Thread.h"

#include "math/Math.h"
#include "system/FrameProfiler.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iThread::iThread()
{
    mlSleepTime = 0;
    mbThreadActive = false;
    mPrio = eThreadPrio_Normal;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void iThread::SetUpdateRate(float afUpdateRate)
{
    SetSleepTime(cMath::RoundToInt(1000.0f / afUpdateRate));
}

//-----------------------------------------------------------------------

void iThread::SetPriority(eThreadPrio aPrio)
{
    mPrio = aPrio;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// MAIN THREAD CODE
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

int iThread::MainThreadFunc(void* apThread)
{
    if(apThread == NULL)
    {
        return -1;
    }

    iThread* pThread = (iThread*)apThread;
    iThreadClass* pThreadClass = pThread->mpThreadClass;

    cFrameProfiler::SetThreadName(pThreadClass->GetThreadName());

    while(pThread->IsActive())
    {
        pThreadClass->UpdateThread();
        pThread->Sleep(pThread->GetSleepTime());
    }

    cFrameProfiler::SetThreadName(NULL);

    return 0;
}

}
