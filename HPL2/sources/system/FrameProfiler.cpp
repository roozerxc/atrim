#include "system/FrameProfiler.h"

#include "system/LowLevelSystem.h"
#include "system/Platform.h"

#include <algorithm>
#include <map>
#include <vector>
#include <string.h>
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <io.h>
#else
#include <unistd.h>
#endif

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// DATA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

namespace
{
    struct cProfSection
    {
        tString msName;
        int mlParent;
        int mlDepth;
        bool mbGpu;

        double mdStart;

        //This frame
        double mdFrameTime;
        int mlFrameCalls;
        int mlFrameDraws;
        int mlFrameTris;

        //Sum over the frames of each window (0 = plain, 1 = synced)
        double mdTime[2];
        double mdMaxTime[2];
        int mlCalls[2];
        int mlDraws[2];
        int mlTris[2];
    };

    struct cProfItem
    {
        cProfItem() : mdTime(0), mlCalls(0), mlDraws(0), mlTris(0) {}
        double mdTime;
        int mlCalls;
        int mlDraws;
        int mlTris;
    };

    typedef std::map<tString, cProfItem> tProfItemMap;
    typedef std::pair<double, const tProfItemMap::value_type *> tProfItemSort;

    std::vector<cProfSection> gvSections;
    std::vector<int> gvStack;
    tProfItemMap gmItems[eFrameProfilerItem_LastEnum];

    tFrameProfilerGpuSyncFunc gpGpuSyncFunc = NULL;

    int glFramesPerWindow = 120;
    int glMaxReports = 0;
    int glReportsDone = 0;

    bool gbInFrame = false;
    int glWindowFrames = 0;
    double gdFrameStart = 0;
    double gdFrameTimeSum[2] = {0, 0};
    double gdFrameTimeMax[2] = {0, 0};
    int glFramesCounted[2] = {0, 0};

    int glItemDepth = 0;
    cProfItem *gpCurrentItem = NULL;
    double gdItemStart = 0;

    const int kMaxItemsInReport = 12;

    float gfSpikeThresholdMs = 0;
    int glSpikesThisWindow = 0;
    const int kMaxSpikesPerWindow = 4;
    const int kMaxSectionsInSpike = 16;
    bool gbSpikesOnly = false;
    double gdLastPlainAvg = 0;     //Of the window before, used until the new one has enough frames
    std::vector<std::pair<tString, int> > gvSpikeInfo;
    tString gsSpikeText;
    double gdSpikeTextTime = 0;

    struct cProfSlowPart
    {
        const char *mpType;
        tString msName;
        double mdTime;
    };
    std::vector<cProfSlowPart> gvSlowParts;     //Slowest first
    const size_t kMaxSlowParts = 6;
    const double kMinSlowPartTime = 0.002;

    typedef std::pair<double, int> tSpikeSort;
    bool SortSpike(const tSpikeSort &aA, const tSpikeSort &aB)
    {
        return aA.first > aB.first;
    }

    //One line per slow plain frame: where its time went. The window averages hide these.
    void LogSpike(double adFrameTime, double adAvg, int alWindowFrame)
    {
        std::vector<tSpikeSort> vSorted;
        for(size_t i = 0; i < gvSections.size(); ++i)
        {
            if(gvSections[i].mdFrameTime >= 0.0005)
            {
                vSorted.push_back(tSpikeSort(gvSections[i].mdFrameTime, (int)i));
            }
        }
        std::sort(vSorted.begin(), vSorted.end(), SortSpike);

        tString sLine;
        char vBuf[64];
        for(size_t i = 0; i < vSorted.size() && i < (size_t)kMaxSectionsInSpike; ++i)
        {
            const cProfSection &section = gvSections[vSorted[i].second];
            tString sName = section.msName;
            if(section.mlParent >= 0)
            {
                sName = gvSections[section.mlParent].msName + "/" + sName;
            }
            if(section.mlFrameCalls > 1)
            {
                sprintf(vBuf, " %.1f (%dx)", vSorted[i].first * 1000.0, section.mlFrameCalls);
            }
            else
            {
                sprintf(vBuf, " %.1f", vSorted[i].first * 1000.0);
            }
            sLine += (i > 0 ? ", " : " ") + sName + vBuf;
        }
        for(size_t i = 0; i < gvSpikeInfo.size(); ++i)
        {
            sprintf(vBuf, ": %d", gvSpikeInfo[i].second);
            sLine += (i > 0 ? ", " : " | ") + gvSpikeInfo[i].first + vBuf;
        }
        for(size_t i = 0; i < gvSlowParts.size(); ++i)
        {
            sprintf(vBuf, "' %.1f", gvSlowParts[i].mdTime * 1000.0);
            sLine += tString(i > 0 ? ", " : " | slow: ") + gvSlowParts[i].mpType + " '" + gvSlowParts[i].msName + vBuf;
        }

        Log("Frame profiler spike: %.1f ms (window avg %.1f ms, frame %d):%s\n", adFrameTime * 1000.0, adAvg * 1000.0,
            alWindowFrame, sLine.c_str());
        if(gsSpikeText != "")
        {
            Log("%s\n", gsSpikeText.c_str());
        }
    }

    //-----------------------------------------------------------------------

    bool gbCpuUsage = false;

#ifdef _WIN32
    //////////////////////////////////////////////////////////////////////////
    // CPU USAGE
    // What the CPU did during a spike, from the counters Task Manager uses. Windows counts whole
    // timer ticks (10 - 16 ms), so only longer times mean anything.
    //////////////////////////////////////////////////////////////////////////

    typedef LONG (WINAPI *tNtQuerySystemInformationFunc)(ULONG, PVOID, ULONG, PULONG);
    typedef LONG (WINAPI *tNtQueryInformationThreadFunc)(HANDLE, ULONG, PVOID, ULONG, PULONG);
    typedef HANDLE (WINAPI *tOpenThreadFunc)(DWORD, BOOL, DWORD);

    const ULONG kNtSystemProcesses = 5;
    const ULONG kNtSystemCpuTimes = 8;
    const ULONG kNtSystemModules = 11;
    const ULONG kNtThreadStartAddress = 9;
    const LONG kNtBufferTooSmall = (LONG)0xC0000004;

    struct cNtThread
    {
        LARGE_INTEGER mKernelTime;
        LARGE_INTEGER mUserTime;
        LARGE_INTEGER mCreateTime;
        ULONG mlWaitTime;
        PVOID mpStartAddress;
        HANDLE mProcessId;
        HANDLE mThreadId;
        LONG mlPriority;
        LONG mlBasePriority;
        ULONG mlSwitches;
        ULONG mlState;
        ULONG mlWaitReason;
    };

    //Followed by the threads. Same offsets on Windows 2000 and all later versions.
    struct cNtProcess
    {
        ULONG mlNextOffset;
        ULONG mlThreads;
        LARGE_INTEGER mvReserved1[3];
        LARGE_INTEGER mCreateTime;
        LARGE_INTEGER mUserTime;
        LARGE_INTEGER mKernelTime;
        USHORT mlNameBytes;
        USHORT mlNameMaxBytes;
        const WCHAR *mpName;
        LONG mlBasePriority;
        HANDLE mProcessId;
        HANDLE mParentId;
        ULONG mlHandles;
        ULONG mlReserved2;
        ULONG_PTR mlReserved3;
        SIZE_T mvVirtualSize[2];
        ULONG mlPageFaults;
        SIZE_T mvMemory[9];
        LARGE_INTEGER mvIO[6];
    };

    struct cNtCpuTimes
    {
        LARGE_INTEGER mIdleTime;
        LARGE_INTEGER mKernelTime;
        LARGE_INTEGER mUserTime;
        LARGE_INTEGER mDpcTime;
        LARGE_INTEGER mInterruptTime;
        ULONG mlInterrupts;
    };

    struct cNtModule
    {
        PVOID mvReserved[2];
        PVOID mpBase;
        ULONG mlSize;
        ULONG mlFlags;
        USHORT mvIndex[3];
        USHORT mlNameOffset;
        char msPath[256];
    };

    struct cNtModules
    {
        ULONG mlCount;
        cNtModule mvModules[1];
    };

    const int kMaxCpus = 32;

    struct cCpuSample
    {
        cCpuSample() : mbValid(false), mdTime(0), mlCpus(0) {}
        bool mbValid;
        double mdTime;
        int mlCpus;
        cNtCpuTimes mvCpus[kMaxCpus];
        std::vector<char> mvProcesses;
    };

    cCpuSample gvCpuSamples[2];     //0 = before the spike, 1 = after it
    double gdNextCpuSample = 0;
    bool gbCpuFuncsLoaded = false;
    tNtQuerySystemInformationFunc gpNtQuerySystem = NULL;
    tNtQueryInformationThreadFunc gpNtQueryThread = NULL;
    tOpenThreadFunc gpOpenThread = NULL;

    struct cThreadName
    {
        volatile LONG mlThreadId;
        const char * volatile mpName;
    };
    const int kMaxThreadNames = 16;
    cThreadName gvThreadNames[kMaxThreadNames];     //Zeroed at start

    //-----------------------------------------------------------------------

    inline double NtMs(LONGLONG alTime)
    {
        return (double)alTime / 10000.0;
    }

    void TakeCpuSample(cCpuSample &aSample)
    {
        aSample.mbValid = false;

        if(gbCpuFuncsLoaded == false)
        {
            gbCpuFuncsLoaded = true;
            HMODULE hNtdll = GetModuleHandleA("ntdll.dll");
            HMODULE hKernel32 = GetModuleHandleA("kernel32.dll");
            //Windows 98 and Me have an ntdll.dll without the counters
            if(hNtdll && (GetVersion() & 0x80000000) == 0 && (GetVersion() & 0xFF) >= 5)
            {
                gpNtQuerySystem = (tNtQuerySystemInformationFunc)GetProcAddress(hNtdll, "NtQuerySystemInformation");
                gpNtQueryThread = (tNtQueryInformationThreadFunc)GetProcAddress(hNtdll, "NtQueryInformationThread");
            }
            if(hKernel32)
            {
                gpOpenThread = (tOpenThreadFunc)GetProcAddress(hKernel32, "OpenThread");
            }
            if(gpNtQuerySystem == NULL)
            {
                Log("Frame profiler: CPU usage is not available on this Windows version.\n");
            }
        }
        if(gpNtQuerySystem == NULL)
        {
            return;
        }

        SYSTEM_INFO info;
        GetSystemInfo(&info);
        aSample.mlCpus = (int)info.dwNumberOfProcessors;
        if(aSample.mlCpus > kMaxCpus)
        {
            aSample.mlCpus = kMaxCpus;
        }
        if(gpNtQuerySystem(kNtSystemCpuTimes, aSample.mvCpus, (ULONG)(sizeof(cNtCpuTimes) * aSample.mlCpus), NULL) < 0)
        {
            aSample.mlCpus = 0;
        }

        if(aSample.mvProcesses.empty())
        {
            aSample.mvProcesses.resize(64 * 1024);
        }
        LONG lStatus;
        while((lStatus = gpNtQuerySystem(kNtSystemProcesses, &aSample.mvProcesses[0], (ULONG)aSample.mvProcesses.size(), NULL)) == kNtBufferTooSmall &&
                aSample.mvProcesses.size() < 8 * 1024 * 1024)
        {
            aSample.mvProcesses.resize(aSample.mvProcesses.size() * 2);
        }
        aSample.mdTime = cPlatform::GetApplicationTimeX();
        aSample.mbValid = lStatus >= 0;
    }

    //Before a frame. Taking a sample is slower the more programs are running (well under a ms on
    //Windows 2000, some ms on new versions), so it is done less often there: at most 2% of the time.
    void UpdateCpuSample()
    {
        double dStart = cPlatform::GetApplicationTimeX();
        if(dStart < gdNextCpuSample)
        {
            return;
        }
        TakeCpuSample(gvCpuSamples[0]);
        double dEnd = cPlatform::GetApplicationTimeX();
        gdNextCpuSample = dEnd + (dEnd - dStart) * 50.0;
    }

    //-----------------------------------------------------------------------

    const cNtProcess *FirstProcess(const cCpuSample &aSample)
    {
        return (const cNtProcess *)&aSample.mvProcesses[0];
    }

    const cNtProcess *NextProcess(const cNtProcess *apProcess)
    {
        if(apProcess->mlNextOffset == 0)
        {
            return NULL;
        }
        return (const cNtProcess *)((const char *)apProcess + apProcess->mlNextOffset);
    }

    const cNtThread *GetThreads(const cNtProcess *apProcess)
    {
        return (const cNtThread *)(apProcess + 1);
    }

    tString FileNameOnly(const char *apPath)
    {
        const char *pName = apPath;
        for(const char *pChar = apPath; *pChar; ++pChar)
        {
            if(*pChar == '\\' || *pChar == '/')
            {
                pName = pChar + 1;
            }
        }
        return pName;
    }

    //One of our threads: the name it was given, or the file its code is in.
    tString GetGameThreadName(DWORD alThreadId)
    {
        if(alThreadId == GetCurrentThreadId())
        {
            return "main";
        }
        for(int i = 0; i < kMaxThreadNames; ++i)
        {
            const char *pName = gvThreadNames[i].mpName;
            if((DWORD)gvThreadNames[i].mlThreadId == alThreadId && pName)
            {
                return pName;
            }
        }

        tString sName = "unknown thread";
        HANDLE hThread = gpOpenThread ? gpOpenThread(THREAD_QUERY_INFORMATION, FALSE, alThreadId) : NULL;
        if(hThread == NULL)
        {
            return sName;
        }
        PVOID pStart = NULL;
        MEMORY_BASIC_INFORMATION memInfo;
        char sPath[MAX_PATH + 1];
        if(gpNtQueryThread && gpNtQueryThread(hThread, kNtThreadStartAddress, &pStart, sizeof(pStart), NULL) >= 0 &&
                pStart && VirtualQuery(pStart, &memInfo, sizeof(memInfo)) && memInfo.AllocationBase)
        {
            DWORD lLength = GetModuleFileNameA((HMODULE)memInfo.AllocationBase, sPath, MAX_PATH);
            if(lLength > 0)
            {
                sPath[lLength < MAX_PATH ? lLength : MAX_PATH] = 0;
                sName = FileNameOnly(sPath);
            }
        }
        CloseHandle(hThread);
        return sName;
    }

    //The driver a thread of the System process belongs to. Empty if Windows does not tell.
    tString GetDriverName(PVOID apAddress, std::vector<char> &avModules)
    {
        if(avModules.empty())
        {
            avModules.resize(64 * 1024);
            LONG lStatus;
            while((lStatus = gpNtQuerySystem(kNtSystemModules, &avModules[0], (ULONG)avModules.size(), NULL)) == kNtBufferTooSmall &&
                    avModules.size() < 1024 * 1024)
            {
                avModules.resize(avModules.size() * 2);
            }
            if(lStatus < 0)
            {
                memset(&avModules[0], 0, sizeof(cNtModules));
            }
        }

        const cNtModules *pModules = (const cNtModules *)&avModules[0];
        for(ULONG i = 0; i < pModules->mlCount; ++i)
        {
            const cNtModule &module = pModules->mvModules[i];
            ULONG_PTR lBase = (ULONG_PTR)module.mpBase;
            ULONG_PTR lAddress = (ULONG_PTR)apAddress;
            if(lBase != 0 && lAddress >= lBase && lAddress - lBase < module.mlSize && module.mlNameOffset < 256)
            {
                return module.msPath + module.mlNameOffset;
            }
        }
        return "";
    }

    //-----------------------------------------------------------------------

    struct cCpuUser
    {
        tString msName;
        double mdTime;
        double mdKernelTime;
        LONG mlPriority;
        ULONG mlSwitches;
    };

    bool SortCpuUser(const cCpuUser &aA, const cCpuUser &aB)
    {
        return aA.mdTime > aB.mdTime;
    }

    tString CpuUsersToString(std::vector<cCpuUser> &avUsers)
    {
        if(avUsers.empty())
        {
            return " none";
        }
        std::sort(avUsers.begin(), avUsers.end(), SortCpuUser);

        tString sLine;
        char vBuf[128];
        for(size_t i = 0; i < avUsers.size() && i < 10; ++i)
        {
            const cCpuUser &user = avUsers[i];
            sprintf(vBuf, " %.0f (kernel %.0f, prio %d, %u turns)", user.mdTime, user.mdKernelTime,
                    (int)user.mlPriority, (unsigned int)user.mlSwitches);
            sLine += (i > 0 ? ", " : " ") + user.msName + vBuf;
        }
        return sLine;
    }

    //-----------------------------------------------------------------------

    void LogCpuUsage()
    {
        const cCpuSample &before = gvCpuSamples[0];
        cCpuSample &after = gvCpuSamples[1];
        if(before.mbValid == false)
        {
            return;
        }
        TakeCpuSample(after);
        if(after.mbValid == false)
        {
            return;
        }

        //////////////////////////////
        // Thread times before the spike
        typedef std::map<DWORD, const cNtThread *> tThreadMap;
        tThreadMap mapBefore;
        for(const cNtProcess *pProcess = FirstProcess(before); pProcess; pProcess = NextProcess(pProcess))
        {
            //All idle threads have id 0
            if(pProcess->mProcessId == 0)
            {
                continue;
            }
            const cNtThread *pThreads = GetThreads(pProcess);
            for(ULONG i = 0; i < pProcess->mlThreads; ++i)
            {
                mapBefore[(DWORD)(ULONG_PTR)pThreads[i].mThreadId] = &pThreads[i];
            }
        }

        //////////////////////////////
        // What each thread used since then
        std::vector<cCpuUser> vGame, vOthers;
        std::vector<char> vModules;
        double dThreadSum = 0;
        for(const cNtProcess *pProcess = FirstProcess(after); pProcess; pProcess = NextProcess(pProcess))
        {
            if(pProcess->mProcessId == 0)
            {
                continue;
            }
            bool bGame = (DWORD)(ULONG_PTR)pProcess->mProcessId == GetCurrentProcessId();
            const cNtThread *pThreads = GetThreads(pProcess);
            for(ULONG i = 0; i < pProcess->mlThreads; ++i)
            {
                const cNtThread &thread = pThreads[i];
                LONGLONG lKernel = thread.mKernelTime.QuadPart;
                LONGLONG lUser = thread.mUserTime.QuadPart;
                ULONG lSwitches = thread.mlSwitches;

                //Ids are used again, the start time tells if it is the same thread
                tThreadMap::const_iterator it = mapBefore.find((DWORD)(ULONG_PTR)thread.mThreadId);
                if(it != mapBefore.end() && it->second->mCreateTime.QuadPart == thread.mCreateTime.QuadPart)
                {
                    lKernel -= it->second->mKernelTime.QuadPart;
                    lUser -= it->second->mUserTime.QuadPart;
                    lSwitches -= it->second->mlSwitches;
                }

                //A thread that runs in short turns between the ticks shows no time, only turns
                if(lKernel + lUser <= 0 && lSwitches < 20)
                {
                    continue;
                }

                cCpuUser user;
                user.mdKernelTime = NtMs(lKernel);
                user.mdTime = NtMs(lKernel + lUser);
                user.mlPriority = thread.mlPriority;
                user.mlSwitches = lSwitches;
                dThreadSum += user.mdTime;

                if(bGame)
                {
                    user.msName = GetGameThreadName((DWORD)(ULONG_PTR)thread.mThreadId);
                    vGame.push_back(user);
                    continue;
                }

                for(int j = 0; pProcess->mpName && j < pProcess->mlNameBytes / 2; ++j)
                {
                    WCHAR lChar = pProcess->mpName[j];
                    user.msName += lChar >= 32 && lChar < 127 ? (char)lChar : '?';
                }
                //The System process: 8 on Windows 2000, 4 on later versions
                DWORD lProcessId = (DWORD)(ULONG_PTR)pProcess->mProcessId;
                if(lProcessId == 4 || lProcessId == 8)
                {
                    tString sDriver = GetDriverName(thread.mpStartAddress, vModules);
                    if(sDriver != "")
                    {
                        user.msName += "/" + sDriver;
                    }
                }
                vOthers.push_back(user);
            }
        }

        //////////////////////////////
        // Drivers answering the hardware, not part of any thread
        double dIdle = 0, dInterrupt = 0, dDpc = 0;
        if(before.mlCpus == after.mlCpus)
        {
            for(int i = 0; i < after.mlCpus; ++i)
            {
                dIdle += NtMs(after.mvCpus[i].mIdleTime.QuadPart - before.mvCpus[i].mIdleTime.QuadPart);
                dInterrupt += NtMs(after.mvCpus[i].mInterruptTime.QuadPart - before.mvCpus[i].mInterruptTime.QuadPart);
                dDpc += NtMs(after.mvCpus[i].mDpcTime.QuadPart - before.mvCpus[i].mDpcTime.QuadPart);
            }
        }

        tString sGame = CpuUsersToString(vGame);
        tString sOthers = CpuUsersToString(vOthers);
        Log("Frame profiler CPU use in the last %.0f ms (%d CPUs): threads %.0f, idle %.0f, interrupts %.0f, driver callbacks %.0f\n",
            (after.mdTime - before.mdTime) * 1000.0, after.mlCpus, dThreadSum, dIdle, dInterrupt, dDpc);
        Log("  Game:%s\n", sGame.c_str());
        Log("  Others:%s\n", sOthers.c_str());
    }
#else
    void UpdateCpuSample() {}
    void LogCpuUsage() {}
#endif

    //-----------------------------------------------------------------------

    inline void GpuSync()
    {
        if(gpGpuSyncFunc)
        {
            gpGpuSyncFunc();
        }
    }

    void ResetData()
    {
        gvSections.clear();
        gvStack.clear();
        for(int i = 0; i < eFrameProfilerItem_LastEnum; ++i)
        {
            gmItems[i].clear();
        }
        for(int i = 0; i < 2; ++i)
        {
            gdFrameTimeSum[i] = 0;
            gdFrameTimeMax[i] = 0;
            glFramesCounted[i] = 0;
        }
        glSpikesThisWindow = 0;
        glWindowFrames = 0;
        glItemDepth = 0;
        gpCurrentItem = NULL;
    }

    int FindOrAddSection(const char *apName, int alParent, bool abGpu)
    {
        for(size_t i = 0; i < gvSections.size(); ++i)
        {
            if(gvSections[i].mlParent == alParent && strcmp(gvSections[i].msName.c_str(), apName) == 0)
            {
                return (int)i;
            }
        }

        cProfSection section;
        section.msName = apName;
        section.mlParent = alParent;
        section.mlDepth = alParent >= 0 ? gvSections[alParent].mlDepth + 1 : 0;
        section.mbGpu = abGpu;
        section.mdStart = 0;
        section.mdFrameTime = 0;
        section.mlFrameCalls = 0;
        section.mlFrameDraws = 0;
        section.mlFrameTris = 0;
        for(int i = 0; i < 2; ++i)
        {
            section.mdTime[i] = 0;
            section.mdMaxTime[i] = 0;
            section.mlCalls[i] = 0;
            section.mlDraws[i] = 0;
            section.mlTris[i] = 0;
        }
        gvSections.push_back(section);

        return (int)gvSections.size() - 1;
    }

    //Prints a section and then its children, in the order they were first run.
    void PrintSection(int alIdx)
    {
        const cProfSection &section = gvSections[alIdx];
        double dFrames0 = glFramesCounted[0] > 0 ? (double)glFramesCounted[0] : 1.0;
        double dFrames1 = glFramesCounted[1] > 0 ? (double)glFramesCounted[1] : 1.0;

        double dPlain = section.mdTime[0] * 1000.0 / dFrames0;
        double dSynced = section.mdTime[1] * 1000.0 / dFrames1;

        tString sName = tString((size_t)(section.mlDepth * 2), ' ') + section.msName;

        //No snprintf in older MSVC, the value is a few ms so the buffer is plenty.
        char sGpu[64] = "       -";
        if(section.mbGpu)
        {
            sprintf(sGpu, "%8.2f", dSynced > dPlain ? dSynced - dPlain : 0.0);
        }

        Log(" %-34.34s %8.2f %8.2f %s %8.2f %7.1f %7.1f %9.0f\n",
            sName.c_str(), dPlain, dSynced, sGpu,
            section.mdMaxTime[1] * 1000.0,
            (double)section.mlCalls[1] / dFrames1,
            (double)section.mlDraws[1] / dFrames1,
            (double)section.mlTris[1] / dFrames1);

        for(size_t i = alIdx + 1; i < gvSections.size(); ++i)
        {
            if(gvSections[i].mlParent == alIdx)
            {
                PrintSection((int)i);
            }
        }
    }

    bool SortItems(const tProfItemSort &aA, const tProfItemSort &aB)
    {
        return aA.first > aB.first;
    }

    void PrintItems(eFrameProfilerItem aType, const char *apTitle)
    {
        tProfItemMap &mapItems = gmItems[aType];
        if(mapItems.empty())
        {
            return;
        }

        std::vector<tProfItemSort> vSorted;
        double dTotal = 0;
        for(tProfItemMap::iterator it = mapItems.begin(); it != mapItems.end(); ++it)
        {
            vSorted.push_back(tProfItemSort(it->second.mdTime, &(*it)));
            dTotal += it->second.mdTime;
        }
        std::sort(vSorted.begin(), vSorted.end(), SortItems);

        double dFrames = glFramesCounted[1] > 0 ? (double)glFramesCounted[1] : 1.0;

        Log(" %s: %d different, %.2f ms/frame in total. Most expensive (CPU+GPU):\n", apTitle, (int)vSorted.size(), dTotal * 1000.0 / dFrames);
        Log("   %-44s %8s %7s %7s %9s\n", "name", "ms/frame", "n/frame", "draws", "tris");
        for(size_t i = 0; i < vSorted.size() && i < (size_t)kMaxItemsInReport; ++i)
        {
            const cProfItem &item = vSorted[i].second->second;
            //n/frame is how many times it was rendered per frame, draws and tris are per time.
            double dCalls = item.mlCalls > 0 ? (double)item.mlCalls : 1.0;
            Log("   %-44.44s %8.3f %7.2f %7.1f %9.0f\n",
                vSorted[i].second->first.c_str(),
                item.mdTime * 1000.0 / dFrames,
                dCalls / dFrames,
                (double)item.mlDraws / dCalls,
                (double)item.mlTris / dCalls);
        }
    }

    void PrintReport()
    {
        double dFrames0 = glFramesCounted[0] > 0 ? (double)glFramesCounted[0] : 1.0;
        double dFrames1 = glFramesCounted[1] > 0 ? (double)glFramesCounted[1] : 1.0;
        double dPlain = gdFrameTimeSum[0] * 1000.0 / dFrames0;
        double dSynced = gdFrameTimeSum[1] * 1000.0 / dFrames1;

        Log("------------------ FRAME PROFILE ------------------\n");
        Log(" Frames: %d plain + %d synced. Times are ms per frame.\n", glFramesCounted[0], glFramesCounted[1]);
        Log(" Frame avg: %.2f ms (%.1f fps), worst %.2f ms. With GPU sync: %.2f ms, worst %.2f ms\n",
            dPlain, dPlain > 0 ? 1000.0 / dPlain : 0.0, gdFrameTimeMax[0] * 1000.0,
            dSynced, gdFrameTimeMax[1] * 1000.0);
        Log(" plain = CPU only, synced = CPU + GPU, gpu = synced - plain, worst/calls/draws/tris from the synced frames\n");
        Log(" %-34s %8s %8s %8s %8s %7s %7s %9s\n", "section", "plain", "synced", "gpu", "worst", "calls", "draws", "tris");

        for(size_t i = 0; i < gvSections.size(); ++i)
        {
            if(gvSections[i].mlParent < 0)
            {
                PrintSection((int)i);
            }
        }

        PrintItems(eFrameProfilerItem_Light, "Lights");
        PrintItems(eFrameProfilerItem_Object, "Objects");
        Log("---------------------------------------------------\n");
    }
}

//-----------------------------------------------------------------------

bool cFrameProfiler::mbActive = false;
int cFrameProfiler::mlWindow = 0;
bool cFrameProfiler::mbTrace = false;

static tWString gsTraceFile;
static FILE *gpTraceFile = NULL;
static unsigned int glTraceFrame = 0;
static bool gbTraceSync = false;

static void TraceOpen()
{
    if(gpTraceFile)
    {
        fclose(gpTraceFile);
    }
#ifdef _WIN32
    gpTraceFile = _wfopen(gsTraceFile.c_str(), L"w");
#else
    gpTraceFile = fopen(tString(gsTraceFile.begin(), gsTraceFile.end()).c_str(), "w");
#endif
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cFrameProfiler::SetActive(bool abX)
{
    if(mbActive == abX)
    {
        return;
    }

    //Takes effect at the next frame start, BeginFrame() resets everything.
    mbActive = abX;
    gbInFrame = false;
    mlWindow = 0;
    glReportsDone = 0;
    gdLastPlainAvg = 0;
    ResetData();
}

void cFrameProfiler::SetFramesPerWindow(int alX)
{
    glFramesPerWindow = alX < 1 ? 1 : alX;
}

void cFrameProfiler::SetMaxReports(int alX)
{
    glMaxReports = alX;
}

void cFrameProfiler::SetSpikeThreshold(float afMs)
{
    gfSpikeThresholdMs = afMs;
}

void cFrameProfiler::SetSpikesOnly(bool abX)
{
    gbSpikesOnly = abX;
}

void cFrameProfiler::SetCpuUsage(bool abX)
{
    gbCpuUsage = abX;
}

void cFrameProfiler::SetThreadName(const char *apName)
{
#ifdef _WIN32
    LONG lThreadId = (LONG)GetCurrentThreadId();

    //Threads only touch their own slot, and take a free one in one step
    for(int i = 0; i < kMaxThreadNames; ++i)
    {
        if(gvThreadNames[i].mlThreadId == lThreadId)
        {
            gvThreadNames[i].mpName = apName;
            if(apName == NULL)
            {
                InterlockedExchange(&gvThreadNames[i].mlThreadId, 0);
            }
            return;
        }
    }
    for(int i = 0; apName && i < kMaxThreadNames; ++i)
    {
        if(InterlockedCompareExchange(&gvThreadNames[i].mlThreadId, lThreadId, 0) == 0)
        {
            gvThreadNames[i].mpName = apName;
            return;
        }
    }
#endif
}

void cFrameProfiler::SetGpuSyncFunc(tFrameProfilerGpuSyncFunc apFunc)
{
    gpGpuSyncFunc = apFunc;
}

//-----------------------------------------------------------------------

void cFrameProfiler::SetTraceFile(const tWString &asFile)
{
    if(gpTraceFile)
    {
        fclose(gpTraceFile);
        gpTraceFile = NULL;
    }
    gsTraceFile = asFile;
    mbTrace = asFile.empty() == false;
}

//-----------------------------------------------------------------------

void cFrameProfiler::SetTraceSync(bool abX)
{
    gbTraceSync = abX;
}

//-----------------------------------------------------------------------

void cFrameProfiler::Trace(const char *apName, bool abCommit)
{
    if(mbTrace == false)
    {
        return;
    }

    //Everything before this name is done on the GPU once this returns.
    if(gbTraceSync)
    {
        GpuSync();
        abCommit = true;
    }
    if(gpTraceFile == NULL)
    {
        TraceOpen();
        if(gpTraceFile == NULL)
        {
            mbTrace = false;
            return;
        }
        fprintf(gpTraceFile, "frame %u\n", glTraceFrame);
    }

    fputs(apName, gpTraceFile);
    fputc('\n', gpTraceFile);
    fflush(gpTraceFile);
    if(abCommit)
    {
#ifdef _WIN32
        _commit(_fileno(gpTraceFile));
#else
        fsync(fileno(gpTraceFile));
#endif
    }
}

//-----------------------------------------------------------------------

void cFrameProfiler::BeginFrame()
{
    //Trace: start the file over, it only holds the frame in progress.
    if(mbTrace)
    {
        //Sync mode: the previous frame (including the buffer swap) is done before the file is restarted.
        if(gbTraceSync)
        {
            GpuSync();
        }
        ++glTraceFrame;
        TraceOpen();
        if(gpTraceFile)
        {
            fprintf(gpTraceFile, "frame %u\n", glTraceFrame);
            if(gbTraceSync)
            {
                fflush(gpTraceFile);
            }
        }
    }

    if(mbActive == false)
    {
        return;
    }

    gvStack.clear();
    glItemDepth = 0;
    gpCurrentItem = NULL;
    gvSpikeInfo.clear();
    gsSpikeText = "";
    gdSpikeTextTime = 0;
    gvSlowParts.clear();

    if(gbCpuUsage && mlWindow == 0)
    {
        UpdateCpuSample();
    }

    //Do not let work from before the frame end up in it.
    if(mlWindow == 1)
    {
        GpuSync();
    }

    gbInFrame = true;
    gdFrameStart = cPlatform::GetApplicationTimeX();
}

//-----------------------------------------------------------------------

void cFrameProfiler::EndFrame(bool abDiscard)
{
    if(mbActive == false || gbInFrame == false)
    {
        return;
    }

    //Close anything left open.
    while(gvStack.empty() == false)
    {
        End();
    }

    if(mlWindow == 1)
    {
        GpuSync();
    }
    double dFrameTime = cPlatform::GetApplicationTimeX() - gdFrameStart;
    gbInFrame = false;

    //////////////////////////////
    // Spikes (plain frames only, synced frames are slow by design)
    if(abDiscard == false && mlWindow == 0 && gfSpikeThresholdMs >= 0 && glSpikesThisWindow < kMaxSpikesPerWindow)
    {
        double dAvg = glFramesCounted[0] > 0 ? gdFrameTimeSum[0] / (double)glFramesCounted[0] : 0.0;
        if(glFramesCounted[0] < 10 && gdLastPlainAvg > 0)
        {
            dAvg = gdLastPlainAvg;
        }
        double dThreshold = gfSpikeThresholdMs / 1000.0;
        if(gfSpikeThresholdMs == 0)
        {
            dThreshold = dAvg * 3.0 > 0.012 ? dAvg * 3.0 : 0.012;
        }
        //Auto needs a few frames for the average
        if(dFrameTime > dThreshold && (gfSpikeThresholdMs > 0 || glFramesCounted[0] >= 10 || gdLastPlainAvg > 0))
        {
            LogSpike(dFrameTime, dAvg, glFramesCounted[0] + 1);
            if(gbCpuUsage)
            {
                LogCpuUsage();
                //The next frame starts from a new sample, also if it is a spike too
                gdNextCpuSample = 0;
            }
            ++glSpikesThisWindow;
        }
    }

    //////////////////////////////
    // Move the frame's values to the window (or drop them)
    for(size_t i = 0; i < gvSections.size(); ++i)
    {
        cProfSection &section = gvSections[i];
        if(abDiscard == false)
        {
            section.mdTime[mlWindow] += section.mdFrameTime;
            section.mlCalls[mlWindow] += section.mlFrameCalls;
            section.mlDraws[mlWindow] += section.mlFrameDraws;
            section.mlTris[mlWindow] += section.mlFrameTris;
            if(section.mdFrameTime > section.mdMaxTime[mlWindow])
            {
                section.mdMaxTime[mlWindow] = section.mdFrameTime;
            }
        }
        section.mdFrameTime = 0;
        section.mlFrameCalls = 0;
        section.mlFrameDraws = 0;
        section.mlFrameTris = 0;
    }

    if(abDiscard)
    {
        return;
    }

    gdFrameTimeSum[mlWindow] += dFrameTime;
    if(dFrameTime > gdFrameTimeMax[mlWindow])
    {
        gdFrameTimeMax[mlWindow] = dFrameTime;
    }
    glFramesCounted[mlWindow]++;

    //////////////////////////////
    // Next window or report
    if(++glWindowFrames < glFramesPerWindow)
    {
        return;
    }
    glWindowFrames = 0;

    if(mlWindow == 0)
    {
        gdLastPlainAvg = gdFrameTimeSum[0] / (double)glFramesCounted[0];
        if(gbSpikesOnly)
        {
            ResetData();
            return;
        }
        mlWindow = 1;
        return;
    }

    //Draw calls are counted where they happen, add them up to the parents (children always come after).
    for(int i = (int)gvSections.size() - 1; i >= 0; --i)
    {
        int lParent = gvSections[i].mlParent;
        if(lParent < 0)
        {
            continue;
        }
        for(int j = 0; j < 2; ++j)
        {
            gvSections[lParent].mlDraws[j] += gvSections[i].mlDraws[j];
            gvSections[lParent].mlTris[j] += gvSections[i].mlTris[j];
        }
    }

    PrintReport();

    mlWindow = 0;
    ResetData();

    ++glReportsDone;
    if(glMaxReports > 0 && glReportsDone >= glMaxReports)
    {
        Log("Frame profiler: wrote %d reports, turning off.\n", glReportsDone);
        mbActive = false;
    }
}

//-----------------------------------------------------------------------

void cFrameProfiler::Begin(const char *apName, bool abGpu)
{
    if(mbActive == false || gbInFrame == false)
    {
        return;
    }

    int lParent = gvStack.empty() ? -1 : gvStack.back();
    int lIdx = FindOrAddSection(apName, lParent, abGpu);
    gvStack.push_back(lIdx);

    if(abGpu && mlWindow == 1)
    {
        GpuSync();
    }

    gvSections[lIdx].mdStart = cPlatform::GetApplicationTimeX();
}

//-----------------------------------------------------------------------

void cFrameProfiler::End()
{
    if(mbActive == false || gbInFrame == false || gvStack.empty())
    {
        return;
    }

    cProfSection &section = gvSections[gvStack.back()];
    gvStack.pop_back();

    if(section.mbGpu && mlWindow == 1)
    {
        GpuSync();
    }

    section.mdFrameTime += cPlatform::GetApplicationTimeX() - section.mdStart;
    section.mlFrameCalls++;
}

//-----------------------------------------------------------------------

void cFrameProfiler::BeginItem(eFrameProfilerItem aType, const char *apName)
{
    if(mbActive == false || gbInFrame == false || mlWindow != 1)
    {
        return;
    }

    //Only the outermost item is measured (objects drawn into a light's shadow map belong to the light).
    if(glItemDepth++ > 0)
    {
        return;
    }

    gpCurrentItem = &gmItems[aType][apName];

    GpuSync();
    gdItemStart = cPlatform::GetApplicationTimeX();
}

//-----------------------------------------------------------------------

void cFrameProfiler::EndItem()
{
    if(mbActive == false || gbInFrame == false || mlWindow != 1 || glItemDepth <= 0)
    {
        return;
    }

    if(--glItemDepth > 0)
    {
        return;
    }

    GpuSync();
    if(gpCurrentItem)
    {
        gpCurrentItem->mdTime += cPlatform::GetApplicationTimeX() - gdItemStart;
        gpCurrentItem->mlCalls++;
    }
    gpCurrentItem = NULL;
}

//-----------------------------------------------------------------------

void cFrameProfiler::AddDrawCall(int alTriangles)
{
    if(mbActive == false || gbInFrame == false)
    {
        return;
    }

    if(gvStack.empty() == false)
    {
        cProfSection &section = gvSections[gvStack.back()];
        section.mlFrameDraws++;
        section.mlFrameTris += alTriangles;
    }

    if(gpCurrentItem)
    {
        gpCurrentItem->mlDraws++;
        gpCurrentItem->mlTris += alTriangles;
    }
}

//-----------------------------------------------------------------------

void cFrameProfiler::SetSpikeInfo(const char *apName, int alValue)
{
    if(mbActive == false || gbInFrame == false)
    {
        return;
    }

    for(size_t i = 0; i < gvSpikeInfo.size(); ++i)
    {
        if(strcmp(gvSpikeInfo[i].first.c_str(), apName) == 0)
        {
            if(gvSpikeInfo[i].second < alValue)
            {
                gvSpikeInfo[i].second = alValue;
            }
            return;
        }
    }
    gvSpikeInfo.push_back(std::pair<tString, int>(apName, alValue));
}

//-----------------------------------------------------------------------

void cFrameProfiler::SetSpikeText(const tString &asText, double adTime)
{
    if(mbActive == false || gbInFrame == false || adTime <= gdSpikeTextTime)
    {
        return;
    }

    gsSpikeText = asText;
    gdSpikeTextTime = adTime;
}

//-----------------------------------------------------------------------

void cFrameProfiler::AddSlowPart(const char *apType, const tString &asName, double adTime)
{
    if(mbActive == false || gbInFrame == false || adTime < kMinSlowPartTime)
    {
        return;
    }

    size_t lPos = 0;
    while(lPos < gvSlowParts.size() && gvSlowParts[lPos].mdTime >= adTime)
    {
        ++lPos;
    }
    if(lPos >= kMaxSlowParts)
    {
        return;
    }

    cProfSlowPart part;
    part.mpType = apType;
    part.msName = asName.substr(0, 80);
    part.mdTime = adTime;
    gvSlowParts.insert(gvSlowParts.begin() + lPos, part);
    if(gvSlowParts.size() > kMaxSlowParts)
    {
        gvSlowParts.pop_back();
    }
}

//-----------------------------------------------------------------------

double cFrameProfiler::GetTime()
{
    return cPlatform::GetApplicationTimeX();
}

//-----------------------------------------------------------------------

}
