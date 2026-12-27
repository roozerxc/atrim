#ifndef HPL_FRAME_PROFILER_H
#define HPL_FRAME_PROFILER_H

#include "system/SystemTypes.h"

namespace hpl
{

//---------------------------------------------

typedef void (*tFrameProfilerGpuSyncFunc)();

enum eFrameProfilerItem
{
    eFrameProfilerItem_Light,
    eFrameProfilerItem_Object,
    eFrameProfilerItem_LastEnum
};

//---------------------------------------------

/**
 * Frame profiler for finding what a frame is spent on, on CPU and GPU.
 *
 * Frames are measured in two alternating windows:
 *  - plain: sections are timed as they are, gives the CPU time (game logic, driver work).
 *  - synced: the GPU is flushed (glFinish) at the border of sections marked as GPU sections,
 *            so their time is CPU + GPU. Works on any card, no timer queries needed.
 * After both windows a report is written to the log. GPU cost of a section is roughly synced - plain.
 *
 * Items (single lights and objects) are only timed in the synced window and listed by cost.
 */
class cFrameProfiler
{
public:
    static void SetActive(bool abX);
    static inline bool IsActive()
    {
        return mbActive;
    }

    //Frames in each of the two windows.
    static void SetFramesPerWindow(int alX);
    //Number of reports to write before turning itself off, 0 = no limit.
    static void SetMaxReports(int alX);
    //Plain frames slower than this (ms) are logged right away with their slowest sections.
    //0 = auto (3x the window average, at least 12 ms), < 0 = off.
    static void SetSpikeThreshold(float afMs);

    //Only log spikes: no synced frames and no reports, so the game runs at its normal speed.
    static void SetSpikesOnly(bool abX);

    //Log which threads, programs and drivers used the CPU during a spike (Windows 2000 and later).
    static void SetCpuUsage(bool abX);
    //Name of the calling thread in that line. NULL when the thread ends. apName must be a literal.
    static void SetThreadName(const char *apName);

    static void SetGpuSyncFunc(tFrameProfilerGpuSyncFunc apFunc);

    static void BeginFrame();
    static void EndFrame(bool abDiscard);

    static void Begin(const char *apName, bool abGpu);
    static void End();

    static void BeginItem(eFrameProfilerItem aType, const char *apName);
    static void EndItem();

    static void AddDrawCall(int alTriangles);

    //A number shown in the spike line, the highest value of the frame is used.
    static void SetSpikeInfo(const char *apName, int alValue);

    //Lines written below the spike line. If set several times in a frame, the text with the longest time is used.
    static void SetSpikeText(const tString &asText, double adTime);

    //Something with a name (script function, loaded file...) that took time. The slowest are shown in the spike line.
    static void AddSlowPart(const char *apType, const tString &asName, double adTime);
    static double GetTime();

    static inline bool InSyncedWindow()
    {
        return mbActive && mlWindow == 1;
    }

    /**
     * Render trace: every section, light and object is written to a file as it starts.
     * The file is restarted each frame, so after a lock-up in the video driver it holds
     * the last frame up to the thing that was being drawn. Independent of the profiler.
     * An empty file name turns it off.
     */
    static void SetTraceFile(const tWString &asFile);
    static inline bool IsTraceActive()
    {
        return mbTrace;
    }
    //abCommit: force the file to disk, so it survives a hard power off (slow).
    static void Trace(const char *apName, bool abCommit);
    /**
     * Sync mode: the GPU is made to finish everything before each name is written, and
     * every line is forced to disk. If the GPU hangs, the last line is the work it hung on
     * (in normal mode the last line is only where the CPU was). Very slow.
     */
    static void SetTraceSync(bool abX);

private:
    static bool mbActive;
    static int mlWindow;
    static bool mbTrace;
};

//---------------------------------------------

//Section that ends when leaving the scope.
class cFrameProfilerScope
{
public:
    inline cFrameProfilerScope(const char *apName, bool abGpu) : mbStarted(cFrameProfiler::IsActive())
    {
        if(cFrameProfiler::IsTraceActive())
        {
            cFrameProfiler::Trace(apName, true);
        }
        if(mbStarted)
        {
            cFrameProfiler::Begin(apName, abGpu);
        }
    }
    inline ~cFrameProfilerScope()
    {
        if(mbStarted)
        {
            cFrameProfiler::End();
        }
    }
private:
    bool mbStarted;
};

//Item that ends when leaving the scope.
class cFrameProfilerItemScope
{
public:
    inline cFrameProfilerItemScope(eFrameProfilerItem aType, const tString &asName) : mbStarted(cFrameProfiler::InSyncedWindow())
    {
        if(cFrameProfiler::IsTraceActive())
        {
            cFrameProfiler::Trace(asName.c_str(), aType == eFrameProfilerItem_Light);
        }
        if(mbStarted)
        {
            cFrameProfiler::BeginItem(aType, asName.c_str());
        }
    }
    inline ~cFrameProfilerItemScope()
    {
        if(mbStarted)
        {
            cFrameProfiler::EndItem();
        }
    }
private:
    bool mbStarted;
};

//Times something by name for the spike line, see AddSlowPart. asName must live as long as the scope.
class cFrameProfilerNamedScope
{
public:
    inline cFrameProfilerNamedScope(const char *apType, const tString &asName) :
        mpType(apType), msName(asName), mbStarted(cFrameProfiler::IsActive()), mdStart(0)
    {
        if(mbStarted)
        {
            mdStart = cFrameProfiler::GetTime();
        }
    }
    inline ~cFrameProfilerNamedScope()
    {
        if(mbStarted)
        {
            cFrameProfiler::AddSlowPart(mpType, msName, cFrameProfiler::GetTime() - mdStart);
        }
    }
private:
    cFrameProfilerNamedScope(const cFrameProfilerNamedScope&);
    cFrameProfilerNamedScope& operator=(const cFrameProfilerNamedScope&);

    const char *mpType;
    const tString &msName;
    bool mbStarted;
    double mdStart;
};

//---------------------------------------------

#define HPL_PROFILE_JOIN2(a, b) a##b
#define HPL_PROFILE_JOIN(a, b) HPL_PROFILE_JOIN2(a, b)

#define HPL_PROFILE_SCOPE(asName)       hpl::cFrameProfilerScope HPL_PROFILE_JOIN(profileScope_, __LINE__)(asName, false)
#define HPL_PROFILE_SCOPE_GPU(asName)   hpl::cFrameProfilerScope HPL_PROFILE_JOIN(profileScope_, __LINE__)(asName, true)
#define HPL_PROFILE_NAMED(asType, asName) hpl::cFrameProfilerNamedScope HPL_PROFILE_JOIN(profileNamed_, __LINE__)(asType, asName)
#define HPL_PROFILE_ITEM(aType, asName) hpl::cFrameProfilerItemScope HPL_PROFILE_JOIN(profileItem_, __LINE__)(aType, asName)

//---------------------------------------------

};
#endif // HPL_FRAME_PROFILER_H
