#include "system/Platform.h"
#include "impl/Win32/PlatformWin32.h"

#include "system/String.h"

#include "system/LowLevelSystem.h"

#define UNICODE
#include <windows.h>
#include <shlwapi.h>
#include <shlobj.h>
#include <psapi.h>

#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <malloc.h>
#include <wctype.h>
#include <time.h>
#include <sys/stat.h>
#include <fstream>
#include <string>
#include <io.h>
#include <direct.h>

#include "SDL/SDL.h"
#include "SDL/SDL_syswm.h"

#include "impl/SDL/TimerSDL.h"
#include "impl/Win32/ThreadWin32.h"
#include "impl/Win32/MutexWin32.h"

#include <algorithm>

// Declared here as <intrin.h> can conflict with <windows.h> in Visual Studio 2005
extern "C" void __cpuid(int apInfo[4], int alFunction);
#pragma intrinsic(__cpuid)

namespace hpl
{

static bool bTimerInitialized = false;
static LARGE_INTEGER lTimerFrequency;
static LARGE_INTEGER lTimerStart;
static const char *gpTimerLockStatus = "could not be locked to one processor";

//-----------------------------------------------------------------------

// Loads a DLL from System32 (SysWOW64 for a 32 bit process) only, never from the game folder
// or the PATH, so a planted copy is not picked up.
static HMODULE LoadSystemLibrary(const wchar_t *asName)
{
    wchar_t sysDir[MAX_PATH];
    if(GetSystemDirectoryW(sysDir, MAX_PATH) == 0)
    {
        return NULL;
    }

    wchar_t sPath[MAX_PATH];
    if(PathCombineW(sPath, sysDir, asName) == 0)
    {
        return NULL;
    }

    return LoadLibraryW(sPath);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// DWM COMPOSITOR CHECK
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cPlatformWin32::DWMCompositorActive()
{
    static bool bDwmChecked = false;
    static bool bDwmActive  = false;

    // This check might not be thread safe... but ok ig ;P
    if(bDwmChecked)
    {
        return bDwmActive;
    }
    bDwmChecked = true;

    HMODULE hDwmapi = LoadSystemLibrary(L"dwmapi.dll");
    if(!hDwmapi)
    {
        return false;
    }

    // Loading process and final check if its active, free library otherwise

    typedef HRESULT(WINAPI * DwmIsCompositionEnabledFunc)(BOOL*);

    DwmIsCompositionEnabledFunc pDwmIsCompositionEnabled =
        (DwmIsCompositionEnabledFunc)GetProcAddress(hDwmapi, "DwmIsCompositionEnabled");

    BOOL bDwmEnabled = FALSE;
    if(pDwmIsCompositionEnabled && SUCCEEDED(pDwmIsCompositionEnabled(&bDwmEnabled)))
    {
        bDwmActive = (bDwmEnabled != FALSE);
    }

    FreeLibrary(hDwmapi);
    return bDwmActive;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// DPI AWARENESS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cPlatformWin32::EnableDpiAwareness()
{
    static bool bDone = false;
    if(bDone)
    {
        return;
    }
    bDone = true;

    HMODULE hUser32 = GetModuleHandleW(L"user32.dll");

    // Windows 10 1703 and later: per monitor (v2). DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 is (HANDLE)-4.
    typedef BOOL (WINAPI * SetProcessDpiAwarenessContextFunc)(HANDLE);
    if(hUser32)
    {
        SetProcessDpiAwarenessContextFunc pSetContext =
            (SetProcessDpiAwarenessContextFunc)GetProcAddress(hUser32, "SetProcessDpiAwarenessContext");
        if(pSetContext && pSetContext((HANDLE)(LONG_PTR)-4))
        {
            Log(" DPI awareness: per monitor (v2)\n");
            return;
        }
    }

    // Windows 8.1 and later: per monitor. PROCESS_PER_MONITOR_DPI_AWARE is 2.
    typedef HRESULT (WINAPI * SetProcessDpiAwarenessFunc)(int);
    HMODULE hShcore = LoadSystemLibrary(L"shcore.dll");
    if(hShcore)
    {
        SetProcessDpiAwarenessFunc pSetAwareness =
            (SetProcessDpiAwarenessFunc)GetProcAddress(hShcore, "SetProcessDpiAwareness");
        HRESULT lResult = pSetAwareness ? pSetAwareness(2) : E_FAIL;
        FreeLibrary(hShcore);

        // E_ACCESSDENIED: set already, by a manifest or the compatibility settings of the exe.
        if(SUCCEEDED(lResult) || lResult == E_ACCESSDENIED)
        {
            Log(" DPI awareness: per monitor\n");
            return;
        }
    }

    // Vista and later: system wide.
    typedef BOOL (WINAPI * SetProcessDPIAwareFunc)(void);
    if(hUser32)
    {
        SetProcessDPIAwareFunc pSetAware = (SetProcessDPIAwareFunc)GetProcAddress(hUser32, "SetProcessDPIAware");
        if(pSetAware && pSetAware())
        {
            Log(" DPI awareness: system\n");
            return;
        }
    }

    Log(" DPI awareness: not available\n");
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// MEMORY HEAP
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cPlatformWin32::EnableLowFragmentationHeap()
{
    // Looked up by name; HeapCompatibilityInformation is 0
    typedef BOOL (WINAPI * HeapSetInformationFunc)(HANDLE, int, PVOID, SIZE_T);
    HMODULE hKernel32 = GetModuleHandleW(L"kernel32.dll");
    HeapSetInformationFunc pSetInformation =
        hKernel32 ? (HeapSetInformationFunc)GetProcAddress(hKernel32, "HeapSetInformation") : NULL;
    if(pSetInformation == NULL)
    {
        Log(" Low fragmentation heap: not available\n");
        return;
    }

    // Fails when the game is started from a debugger, as Windows then uses its debug heap.
    ULONG lLowFragmentation = 2;
    if(pSetInformation((HANDLE)_get_heap_handle(), 0, &lLowFragmentation, sizeof(lLowFragmentation)))
    {
        Log(" Low fragmentation heap: on\n");
    }
    else
    {
        Log(" Low fragmentation heap: could not be turned on (error %d)\n", (int)GetLastError());
    }
}

//-----------------------------------------------------------------------

bool cPlatformWin32::GetFullscreenMonitorRect(int &alX, int &alY, int &alWidth, int &alHeight)
{
    // The primary monitor always starts at 0,0. These are real pixels when the process is DPI aware.
    int lWidth = GetSystemMetrics(SM_CXSCREEN);
    int lHeight = GetSystemMetrics(SM_CYSCREEN);
    if(lWidth <= 0 || lHeight <= 0)
    {
        return false;
    }

    alX = 0;
    alY = 0;
    alWidth = lWidth;
    alHeight = lHeight;
    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// APP THREAD LOCK
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

// True if the time stamp counter runs at the same speed whatever the processor's clock speed is
static bool HasInvariantTsc()
{
    int vInfo[4];
    __cpuid(vInfo, 0x80000000);
    if((unsigned int)vInfo[0] < 0x80000007)
    {
        return false;
    }

    __cpuid(vInfo, 0x80000007);
    return (vInfo[3] & (1 << 8)) != 0;
}

//-----------------------------------------------------------------------

void LockApplicationThread()
{
    LARGE_INTEGER lFrequency;
    QueryPerformanceFrequency(&lFrequency);

    // Only Windows XP and older read the time stamp counter (TSC) of the processor directly, and the
    // frequency is then the processor's clock speed. Each core has its own TSC, which can differ on
    // old processors, so time could jump when the thread moves to another core.
    // The other timers are the same on all cores, and far slower: ACPI timer ~3.58 MHz,
    // Windows 7 and 8 ~2 to 4 MHz, Windows 10 10 MHz, HPET ~14.3 MHz.
    if(lFrequency.QuadPart < 100000000)
    {
        gpTimerLockStatus = "same on all processors, no thread lock needed";
        return;
    }

    if(HasInvariantTsc())
    {
        gpTimerLockStatus = "invariant TSC, no thread lock needed";
        return;
    }

    // Load the kernel32 stub for win9x/nt4/2k/xp and the affinity stuff
    // If not found, just return and execute anyway assuming the user's
    // cpu is a 1c1t single socket system on win9x to 2k...

    HMODULE hKernel32 = GetModuleHandleA("kernel32.dll");
    if(!hKernel32)
    {
        return;
    }

    typedef DWORD_PTR (WINAPI * SetThreadAffMaskFunc)(HANDLE, DWORD_PTR);
    typedef BOOL (WINAPI * GetProcAffMaskFunc)(HANDLE, PDWORD_PTR, PDWORD_PTR);

    SetThreadAffMaskFunc pSetThreadAffinity =
        (SetThreadAffMaskFunc)GetProcAddress(hKernel32, "SetThreadAffinityMask");
    GetProcAffMaskFunc pGetProcessAffinity =
        (GetProcAffMaskFunc)GetProcAddress(hKernel32, "GetProcessAffinityMask");

    if(pSetThreadAffinity && pGetProcessAffinity)
    {
        DWORD_PTR processMask = 0;
        DWORD_PTR systemMask = 0;

        if(pGetProcessAffinity(GetCurrentProcess(), &processMask, &systemMask))
        {
            // Find lowest available core mask
            DWORD_PTR coreMask = 1;

            while(coreMask != 0 && (coreMask & processMask) == 0)
            {
                coreMask <<= 1;
            }

            if(coreMask != 0 && pSetThreadAffinity(GetCurrentThread(), coreMask) != 0)
            {
                gpTimerLockStatus = "TSC, main thread locked to one processor";
            }
        }
    }
}

//-----------------------------------------------------------------------

void cPlatformWin32::LogTimerInfo()
{
    // Starts the timer if nothing has used it yet
    cPlatform::GetApplicationTimeX();

    Log(" Timer: %.3f MHz (%s)\n", (double)lTimerFrequency.QuadPart / 1000000.0, gpTimerLockStatus);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// FILE HANDLING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

unsigned long cPlatform::GetFileSize(const tWString& asFileName)
{
    /*__stat64 fileStat;
    int lErr = _wstat64( asFileName.c_str(), &fileStat );
    if (lErr != 0) return 0;
    return (unsigned long)fileStat.st_size; */

    FILE *pFile = _wfopen(asFileName.c_str(), _W("rb"));
    if(pFile == NULL)
    {
        return 0;
    }

    fseek(pFile, 0, SEEK_END);
    long lFileSize = ftell(pFile);
    rewind(pFile);

    fclose(pFile);
    return (unsigned long)lFileSize;
}

//-----------------------------------------------------------------------

bool cPlatform::CopyFileToBuffer(const tWString& asFileName, void *apBuffer, unsigned long alSize)
{
    FILE *pFile = _wfopen(asFileName.c_str(), _W("rb"));
    if(pFile == NULL)
    {
        return false;
    }

    fread(apBuffer, sizeof(char), alSize, pFile);

    fclose(pFile);
    return true;
}

//-----------------------------------------------------------------------

bool cPlatform::FileExists(const tWString& asFileName)
{
    FILE *f = _wfopen(asFileName.c_str(), _W("rb"));
    if(f == NULL)
    {
        return false;
    }

    fclose(f);
    return true;
}

//-----------------------------------------------------------------------

void cPlatform::RemoveFile(const tWString& asFilePath)
{
    _wremove(asFilePath.c_str());
}

//-----------------------------------------------------------------------

bool cPlatform::RenameFile(const tWString& asOldName, const tWString& asNewName)
{
    //Windows does not rename over an existing file
    _wremove(asNewName.c_str());
    return _wrename(asOldName.c_str(), asNewName.c_str()) == 0;
}

//-----------------------------------------------------------------------

bool cPlatform::CloneFile(    const tWString& asSrcFileName, const tWString& asDestFileName,
                              bool abFailIfExists)
{
    return CopyFile(asSrcFileName.c_str(), asDestFileName.c_str(), abFailIfExists) == TRUE;
}

//-----------------------------------------------------------------------

bool cPlatform::CreateFolder(const tWString& asPath)
{
    tWString sPath = cString::ReplaceCharToW(asPath, _W("/"), _W("\\"));

    return CreateDirectory(sPath.c_str(), NULL) == TRUE;
}

//-----------------------------------------------------------------------

bool cPlatform::RemoveFolder(const tWString& asPath, bool abDeleteAllFiles, bool abDeleteAllSubFolders)
{
    tWString sPath = cString::ReplaceCharToW(asPath, _W("/"), _W("\\"));

    ////////////////////
    // Remove any files in the directory
    if(abDeleteAllFiles)
    {
        tWStringList lstFiles;
        FindFilesInDir(lstFiles, sPath, _W("*.*"), true);
        for(tWStringListIt it = lstFiles.begin(); it != lstFiles.end(); ++it)
        {
            tWString sFilePath = cString::SetFilePathW(*it, sPath);
            RemoveFile(sFilePath);
        }
    }

    ////////////////////
    // Remove any sub folders in the directory
    if(abDeleteAllSubFolders)
    {
        tWStringList lstFolders;
        FindFoldersInDir(lstFolders, sPath, true, false);
        for(tWStringListIt it = lstFolders.begin(); it != lstFolders.end(); ++it)
        {
            tWString sFolderPath = cString::SetFilePathW(*it, sPath);

            DWORD dwAttrs = GetFileAttributesW(sFolderPath.c_str());
            if (dwAttrs != INVALID_FILE_ATTRIBUTES &&
                    (dwAttrs & FILE_ATTRIBUTE_REPARSE_POINT))
            {
                if(dwAttrs & FILE_ATTRIBUTE_READONLY)
                {
                    SetFileAttributesW(sFolderPath.c_str(), dwAttrs & ~FILE_ATTRIBUTE_READONLY);
                }

                RemoveDirectoryW(sFolderPath.c_str());
            }
            else
            {
                RemoveFolder(sFolderPath, abDeleteAllFiles, abDeleteAllSubFolders);
            }
        }
    }

    ////////////////////
    // Clear read only bit on the folder to be removed
    {
        DWORD dwAttrs = GetFileAttributesW(sPath.c_str());

        if(dwAttrs != INVALID_FILE_ATTRIBUTES && (dwAttrs & FILE_ATTRIBUTE_READONLY))
        {
            SetFileAttributesW(sPath.c_str(), dwAttrs & ~FILE_ATTRIBUTE_READONLY);
        }
    }

    if(RemoveDirectoryW(sPath.c_str()) != TRUE)
    {
        wchar_t sTempString[2048];
        FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM, 0, GetLastError(), 0, sTempString, sizeof(sTempString), NULL);
        Error("Could not remove folder: '%s': %s", cString::To8Char(sPath).c_str(), cString::To8Char(sTempString).c_str());
        return false;
    }
    return true;
}

//-----------------------------------------------------------------------

bool cPlatform::FolderExists(const tWString& asPath)
{
    tWString sDir = cString::ReplaceCharToW(asPath, _W("/"), _W("\\"));
    DWORD lFileAttributes = GetFileAttributes(sDir.c_str());

    return (lFileAttributes != INVALID_FILE_ATTRIBUTES && (lFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0);
}

//-----------------------------------------------------------------------

tWString cPlatform::GetFullFilePath(const tWString& asFilePath)
{
    wchar_t sOutFilePath[2048];
    int x = GetFullPathNameW(asFilePath.c_str(), 2048, sOutFilePath, NULL);

    return sOutFilePath;
}

//-----------------------------------------------------------------------

bool cPlatform::GetMemoryUse(int &alUsedMB, int &alPeakMB, int &alLargestFreeMB)
{
    //Not in Windows 9x, so it can not be linked to
    HMODULE hPsapi = LoadSystemLibrary(L"psapi.dll");
    if(hPsapi == NULL)
    {
        return false;
    }

    typedef BOOL (WINAPI * GetProcessMemoryInfoFunc)(HANDLE, PPROCESS_MEMORY_COUNTERS, DWORD);
    GetProcessMemoryInfoFunc pGetInfo = (GetProcessMemoryInfoFunc)GetProcAddress(hPsapi, "GetProcessMemoryInfo");

    PROCESS_MEMORY_COUNTERS info;
    memset(&info, 0, sizeof(info));
    info.cb = sizeof(info);
    bool bRet = pGetInfo && pGetInfo(GetCurrentProcess(), &info, sizeof(info));
    FreeLibrary(hPsapi);
    if(bRet == false)
    {
        return false;
    }

    //Go through the address space, a 32 bit program can lack a large block long before memory is full
    SIZE_T lLargestFree = 0;
    MEMORY_BASIC_INFORMATION region;
    const char *pAddress = NULL;
    while(VirtualQuery(pAddress, &region, sizeof(region)) == sizeof(region))
    {
        if(region.State == MEM_FREE && region.RegionSize > lLargestFree)
        {
            lLargestFree = region.RegionSize;
        }

        const char *pNext = (const char*)region.BaseAddress + region.RegionSize;
        if(pNext <= pAddress)
        {
            break;
        }
        pAddress = pNext;
    }

    const SIZE_T lMB = 1024 * 1024;
    alUsedMB = (int)(info.PagefileUsage / lMB);
    alPeakMB = (int)(info.PeakPagefileUsage / lMB);
    alLargestFreeMB = (int)(lLargestFree / lMB);
    return true;
}

//-----------------------------------------------------------------------

int cPlatform::GetPhysicalMemory()
{
    //The Ex version is not in Windows 9x
    MEMORYSTATUS status;
    memset(&status, 0, sizeof(status));
    status.dwLength = sizeof(status);
    GlobalMemoryStatus(&status);
    return (int)(status.dwTotalPhys / (1024 * 1024));
}

//-----------------------------------------------------------------------

FILE *cPlatform::OpenFile(const tWString& asFileName, const tWString asMode)
{
    return _wfopen(asFileName.c_str(), asMode.c_str());
}

//-----------------------------------------------------------------------

static cDate DateFromLocalTime(struct tm* apClock)
{
    if(!apClock)
    {
        return cDate();
    }

    cDate date;

    date.seconds = apClock->tm_sec;
    date.minutes = apClock->tm_min;
    date.hours = apClock->tm_hour;
    date.month_day = apClock->tm_mday;
    date.month = apClock->tm_mon;
    date.year = 1900 + apClock->tm_year;
    date.week_day = apClock->tm_wday;
    date.year_day = apClock->tm_yday;

    return date;
}

//-----------------------------------------------------------------------

cDate cPlatform::FileModifiedDate(const tWString& asFilePath)
{
    struct _stat attrib;
    if(_wstat(asFilePath.c_str(), &attrib) != 0)
    {
        Error("Cannot create attrib time struct for file '%s'!\n", cString::To8Char(asFilePath).c_str());
        return cDate();
    }

    // Get the last modified time and put it into the time structure
    struct tm* pClock = localtime(&(attrib.st_mtime));
    if(!pClock)
    {
        Error("Failed to get last modified time for file '%s'!\n", cString::To8Char(asFilePath).c_str());
        return cDate();
    }

    cDate date = DateFromLocalTime(pClock);

#ifdef _DEBUG
    Log("DEBUG: Modified time for file '%s': %02d-%02d-%04d %02d:%02d:%02d\n",
        cString::To8Char(asFilePath).c_str(),
        date.month + 1, date.month_day, date.year,
        date.hours, date.minutes, date.seconds);
#endif

    return date;
}

//-----------------------------------------------------------------------

cDate cPlatform::FileCreationDate(const tWString& asFilePath)
{
    struct _stat attrib;
    if(_wstat(asFilePath.c_str(), &attrib) != 0)
    {
        Error("Cannot create attrib time struct for file '%s'!\n", cString::To8Char(asFilePath).c_str());
        return cDate();
    }

    // Get the last created time and put it into the time structure
    struct tm* pClock = localtime(&(attrib.st_ctime));
    if(!pClock)
    {
        Error("Failed to get last created time for file '%s'!\n", cString::To8Char(asFilePath).c_str());
        return cDate();
    }

    cDate date = DateFromLocalTime(pClock);

#ifdef _DEBUG
    Log("DEBUG: Creation time for file '%s': %02d-%02d-%04d %02d:%02d:%02d\n",
        cString::To8Char(asFilePath).c_str(),
        date.month + 1, date.month_day, date.year,
        date.hours, date.minutes, date.seconds);
#endif

    return date;
}

//-----------------------------------------------------------------------

static void AddFoundFile(tWStringList &alstStrings, tFileListInfoMap *apInfos, const struct _wfinddata_t& aFileInfo)
{
    alstStrings.push_back(aFileInfo.name);
    if(apInfos)
    {
        cFileListInfo& info = (*apInfos)[aFileInfo.name];
        info.mlDate = (long long)aFileInfo.time_write;
        info.mlSize = (long long)aFileInfo.size;
    }
}

//-----------------------------------------------------------------------

bool cPlatform::GetFileListInfo(const tWString& asPath, cFileListInfo& aInfo)
{
    const tWString sPath = cString::ReplaceCharToW(asPath, _W("/"), _W("\\"));

    struct _wfinddata_t fileInfo;
    const intptr_t lHandle = _wfindfirst(sPath.c_str(), &fileInfo);
    if(lHandle == -1)
    {
        return false;
    }
    _findclose(lHandle);

    if(fileInfo.attrib & _A_SUBDIR)
    {
        return false;
    }
    aInfo.mlDate = (long long)fileInfo.time_write;
    aInfo.mlSize = (long long)fileInfo.size;
    return true;
}

//-----------------------------------------------------------------------

void cPlatform::FindFilesInDir(tWStringList &alstStrings, const tWString& asDir, const tWString& asMask, bool abAddHidden,
                               tFileListInfoMap *apInfos)
{
    //these windows functions only works with "\".. sucks ...
    tWString sDir = cString::ReplaceCharToW(asDir, _W("/"), _W("\\"));

    int lLastMaskAsteriskPos = cString::GetLastStringPosW(asMask, _W("*"));
    tWString sMaskExt = cString::ToLowerCaseW(cString::SubW(asMask, lLastMaskAsteriskPos + 2));
    bool bMaskNotNull = (sMaskExt != _W(""));

    //Get the search string
    wchar_t sSpec[256];

    if (sDir.empty())
    {
        swprintf(sSpec, 256, _W("%s"), asMask.c_str());
    }
    else
    {
        wchar_t end = sDir[sDir.size() - 1];
        if (end == _W('\\') || end == _W('/'))
        {
            swprintf(sSpec, 256, _W("%s%s"), sDir.c_str(), asMask.c_str());
        }
        else
        {
            //these windows functions only works with "\".. sucks ...
            swprintf(sSpec, 256, _W("%s\\%s"), sDir.c_str(), asMask.c_str());
        }
    }

    //The needed structs
    intptr_t lHandle;
    struct _wfinddata_t FileInfo;


    //Find the first file:
    lHandle = _wfindfirst(sSpec, &FileInfo );
    if(lHandle == -1L)
    {
        return;
    }

    //Check so it is not a subdir
    if((FileInfo.attrib & _A_SUBDIR) == 0 && (abAddHidden || (FileInfo.attrib & _A_HIDDEN) == 0) )
    {
        if(bMaskNotNull)
        {
            if(cString::ToLowerCaseW(cString::GetFileExtW(FileInfo.name)) == sMaskExt)
            {
                AddFoundFile(alstStrings, apInfos, FileInfo);
            }
        }
        else
        {
            AddFoundFile(alstStrings, apInfos, FileInfo);
        }
    }

    //Get the other files.
    while( _wfindnext( lHandle, &FileInfo ) == 0 )
    {
        if((FileInfo.attrib & _A_SUBDIR) == 0 && (abAddHidden || (FileInfo.attrib & _A_HIDDEN) == 0) )
        {
            if(bMaskNotNull)
            {
                if(cString::ToLowerCaseW(cString::GetFileExtW(FileInfo.name)) == sMaskExt)
                {
                    AddFoundFile(alstStrings, apInfos, FileInfo);
                }
            }
            else
            {
                AddFoundFile(alstStrings, apInfos, FileInfo);
            }
        }
    }

    //Close the handle to release reosuces and unlock files
    _findclose(lHandle);
}

//-----------------------------------------------------------------------

static bool IsGoodFolder(struct _wfinddata_t* pFileInfo, bool abAddHidden, bool abAddUpFolder)
{
    if( (pFileInfo->attrib & _A_SUBDIR) == 0)
    {
        return false;
    }
    if( abAddHidden == false && (pFileInfo->attrib & _A_HIDDEN))
    {
        return false;
    }

    tWString sName = pFileInfo->name;
    if( sName == _W("..") )
    {
        return abAddUpFolder;
    }
    if( sName == _W(".") )
    {
        return false;
    }

    return true;
}

void cPlatform::FindFoldersInDir(tWStringList &alstStrings, const tWString& asDir, bool abAddHidden, bool abAddUpFolder)
{
    //these windows functions only works with "\".. sucks ...
    tWString sDir = cString::ReplaceCharToW(asDir, _W("/"), _W("\\"));

    //Get the search string
    wchar_t sSpec[256];
    wchar_t end = sDir[sDir.size() - 1];

    if(end == _W('\\') || end == _W('/'))
    {
        swprintf(sSpec, 256, _W("%s%s"), sDir.c_str(), _W("*.*"));
    }
    else
    {
        //these windows functions only works with "\".. sucks ...
        swprintf(sSpec, 256, _W("%s\\%s"), sDir.c_str(), _W("*.*"));
    }

    //The needed structs
    intptr_t lHandle;
    struct _wfinddata_t FileInfo;

    //Find the first file:
    lHandle = _wfindfirst(sSpec, &FileInfo );
    if(lHandle == -1L)
    {
        return;
    }

    //Check so it IS a sub dir
    if( IsGoodFolder(&FileInfo, abAddHidden, abAddUpFolder))
    {
        alstStrings.push_back(FileInfo.name);
    }

    //Get the other files.
    while( _wfindnext( lHandle, &FileInfo ) == 0 )
    {
        if( IsGoodFolder(&FileInfo, abAddHidden, abAddUpFolder) )
        {
            alstStrings.push_back(FileInfo.name);
        }

    }

    //Close the handle to release reosuces and unlock files
    _findclose(lHandle);
}

//-----------------------------------------------------------------------

tWString cPlatform::GetWorkingDir()
{
    tWString sDir = tWString( _wgetcwd(NULL, 0));

    return sDir;
}

//-----------------------------------------------------------------------

bool cPlatform::GetSecureRandomBytes(unsigned char *apData, size_t alSize)
{
    HMODULE hAdvapi = LoadSystemLibrary(L"advapi32.dll");
    if(hAdvapi == NULL)
    {
        return false;
    }

    bool bOk = false;

    typedef BOOLEAN (WINAPI *tRtlGenRandomFunc)(PVOID, ULONG);
    tRtlGenRandomFunc pRtlGenRandom = (tRtlGenRandomFunc)GetProcAddress(hAdvapi, "SystemFunction036");
    if(pRtlGenRandom && alSize <= 0xFFFFFFFF)
    {
        bOk = pRtlGenRandom(apData, (ULONG)alSize) != FALSE;
    }

    if(bOk == false)
    {
        typedef BOOL (WINAPI *tCryptAcquireContextFunc)(ULONG_PTR*, LPCWSTR, LPCWSTR, DWORD, DWORD);
        typedef BOOL (WINAPI *tCryptGenRandomFunc)(ULONG_PTR, DWORD, BYTE*);
        typedef BOOL (WINAPI *tCryptReleaseContextFunc)(ULONG_PTR, DWORD);
        tCryptAcquireContextFunc pAcquire = (tCryptAcquireContextFunc)GetProcAddress(hAdvapi, "CryptAcquireContextW");
        tCryptGenRandomFunc pGenRandom = (tCryptGenRandomFunc)GetProcAddress(hAdvapi, "CryptGenRandom");
        tCryptReleaseContextFunc pRelease = (tCryptReleaseContextFunc)GetProcAddress(hAdvapi, "CryptReleaseContext");

        const DWORD lProvRsaFull = 1;            //PROV_RSA_FULL
        const DWORD lVerifyContext = 0xF0000000; //CRYPT_VERIFYCONTEXT
        ULONG_PTR hProv = 0;
        if(pAcquire && pGenRandom && pRelease && alSize <= 0xFFFFFFFF &&
           pAcquire(&hProv, NULL, NULL, lProvRsaFull, lVerifyContext))
        {
            bOk = pGenRandom(hProv, (DWORD)alSize, apData) != FALSE;
            pRelease(hProv, 0);
        }
    }

    FreeLibrary(hAdvapi);
    return bOk;
}

//-----------------------------------------------------------------------

bool cPlatform::NarrowFilePathToWide(const tString& asPath, tWString& asOutPath)
{
    asOutPath = _W("");
    if(asPath.empty())
    {
        return true;
    }

    //fopen passes a narrow path to CreateFileA, which reads it in this code page. (mbstowcs in the
    //C locale would read every byte as one character, and on a double byte code page a trail byte
    //of 0x5C would then look like a backslash that is not there when the file is opened.)
    UINT lCodePage = AreFileApisANSI() ? CP_ACP : CP_OEMCP;
    int lLength = MultiByteToWideChar(lCodePage, MB_ERR_INVALID_CHARS, asPath.c_str(), (int)asPath.size(), NULL, 0);
    if(lLength <= 0)
    {
        return false;
    }
    asOutPath.resize(lLength);
    if(MultiByteToWideChar(lCodePage, MB_ERR_INVALID_CHARS, asPath.c_str(), (int)asPath.size(), &asOutPath[0], lLength) != lLength)
    {
        asOutPath = _W("");
        return false;
    }
    return true;
}

//-----------------------------------------------------------------------

bool cPlatform::GetNormalizedFullPath(const tWString& asPath, tWString& asOutPath)
{
    //GetFullPathNameW only works on the text (it resolves '.', '..' and repeated separators the
    //same way opening the file would) and does not touch the disk or the network.
    const DWORD lBufferSize = 2048;
    wchar_t sBuffer[lBufferSize];
    DWORD lLength = GetFullPathNameW(asPath.c_str(), lBufferSize, sBuffer, NULL);
    if(lLength == 0 || lLength >= lBufferSize)
    {
        return false;
    }

    tWString sPath(sBuffer, lLength);
    for(size_t i = 0; i < sPath.size(); ++i)
    {
        if(sPath[i] == _W('/'))
        {
            sPath[i] = _W('\\');
        }
        else
        {
            sPath[i] = towlower(sPath[i]);
        }
    }

    //Keep the separator of a drive's top folder ("c:\")
    while(sPath.size() > 3 && sPath[sPath.size() - 1] == _W('\\'))
    {
        sPath.resize(sPath.size() - 1);
    }

    asOutPath = sPath;
    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// APPLICATION
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

double cPlatform::GetApplicationTimeX()
{
    if(!bTimerInitialized)
    {
        LockApplicationThread();

        QueryPerformanceFrequency(&lTimerFrequency);
        QueryPerformanceCounter(&lTimerStart);
        bTimerInitialized = true;
    }

    LARGE_INTEGER lCurrentTime;
    QueryPerformanceCounter(&lCurrentTime);

    return (double)(lCurrentTime.QuadPart - lTimerStart.QuadPart) /
           (double)lTimerFrequency.QuadPart;
}

//-----------------------------------------------------------------------

unsigned int cPlatform::GetMicroSeconds()
{
    static LONGLONG lFrequency = 0;
    if(lFrequency == 0)
    {
        LARGE_INTEGER lTemp;
        QueryPerformanceFrequency(&lTemp);
        lFrequency = lTemp.QuadPart;
    }

    LARGE_INTEGER lCurrentTime;
    QueryPerformanceCounter(&lCurrentTime);

    //In two parts, the counter times a million can be too large for 64 bits
    LONGLONG lSeconds = lCurrentTime.QuadPart / lFrequency;
    LONGLONG lRest = lCurrentTime.QuadPart % lFrequency;

    return (unsigned int)(lSeconds * 1000000 + lRest * 1000000 / lFrequency);
}

//-----------------------------------------------------------------------

unsigned long cPlatform::GetApplicationTime()
{
    return SDL_GetTicks();
}

//-----------------------------------------------------------------------

void cPlatform::Sleep ( const unsigned int alMillisecs )
{
    SDL_Delay ( alMillisecs );
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// DIALOG
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

// The SDL game window, or NULL if there is none (yet, or any more).
static HWND GetGameWindow()
{
    if(SDL_WasInit(SDL_INIT_VIDEO) == 0 || SDL_GetVideoSurface() == NULL)
    {
        return NULL;
    }

    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if(SDL_GetWMInfo(&info) <= 0)
    {
        return NULL;
    }
    return info.window;
}

//-----------------------------------------------------------------------

void cPlatform::CreateMessageBoxBase(eMsgBoxType eType, const wchar_t* asCaption, const wchar_t* fmt, va_list ap)
{
    wchar_t text[2048];

    if (fmt == NULL)
    {
        return;
    }
    vswprintf(text, 2047, fmt, ap);

    tWString sMess = _W("");

    sMess += text;

    // Always in front, even of a game window covering the monitor.
    UINT lType = MB_OK | MB_SETFOREGROUND | MB_TOPMOST;

    switch (eType)
    {
    case eMsgBoxType_Info:
        lType += MB_ICONINFORMATION;
        break;
    case eMsgBoxType_Error:
        lType += MB_ICONERROR;
        break;
    case eMsgBoxType_Warning:
        lType += MB_ICONWARNING;
        break;
    default:
        break;
    }

    //////////////////////////////
    // Get the game window out of the way. A borderless or exclusive fullscreen window covers the
    // monitor, the box could end up behind it (or behind its last picture, still on screen), with
    // the mouse locked to the window and hidden over it.
    HWND hGameWnd = GetGameWindow();
    bool bOwnThread = false;
    bool bHidden = false;
    if(hGameWnd && IsWindowVisible(hGameWnd))
    {
        bOwnThread = (GetWindowThreadProcessId(hGameWnd, NULL) == GetCurrentThreadId());

        // Mouse grab (SDL locks the mouse inside the window)
        ClipCursor(NULL);

        // Borderless and exclusive fullscreen windows have no caption, windowed mode has one.
        bool bCoversMonitor = (GetWindowLong(hGameWnd, GWL_STYLE) & WS_CAPTION) == 0;
        if(bCoversMonitor)
        {
            // Hiding also deactivates the window, so SDL lets go of the mouse and, in exclusive
            // fullscreen, gives back the desktop resolution. From another thread do not wait for
            // the window's thread, it may be waiting for this one.
            if(bOwnThread)
            {
                ShowWindow(hGameWnd, SW_HIDE);
            }
            else
            {
                ShowWindowAsync(hGameWnd, SW_HIDE);
            }
            bHidden = true;
        }
    }

    // A box owned by the (windowed) game window always stays above it. Only from the window's own
    // thread: the box disables its owner, which waits for the owner's thread.
    HWND hOwner = (hGameWnd && bOwnThread && bHidden == false) ? hGameWnd : NULL;

    MessageBox( hOwner, sMess.c_str(), asCaption, lType );

    //////////////////////////////
    // Bring the game back, unless the program exits now.
    if(bHidden && mbMessageBoxBeforeExit == false)
    {
        if(bOwnThread)
        {
            ShowWindow(hGameWnd, SW_SHOW);
            SetForegroundWindow(hGameWnd);
        }
        else
        {
            ShowWindowAsync(hGameWnd, SW_SHOW);
        }
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SYSTEM STATS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

ePlatform cPlatform::GetPlatform()
{
    return ePlatform_Win32;
}

//-----------------------------------------------------------------------

bool cPlatform::IsRunningOnWine()
{
    // Wine's ntdll exports wine_get_version, Windows' never has
    HMODULE hNtDll = GetModuleHandleW(L"ntdll.dll");
    return hNtDll != NULL && GetProcAddress(hNtDll, "wine_get_version") != NULL;
}

//-----------------------------------------------------------------------

#if defined(_WIN64)
tString cPlatform::msName = "Win64";
#elif defined(_WIN32)
tString cPlatform::msName = "Win32";
#else
tString cPlatform::msName = "Unknown";
#endif

//-----------------------------------------------------------------------

iTimer *cPlatform::CreateTimer()
{
    return hplNew(cTimerSDL, () );
}

//-----------------------------------------------------------------------

cDate cPlatform::GetDate()
{
    time_t lTime;
    time(&lTime);

    struct tm* pClock;
    pClock = localtime(&lTime);

    return DateFromLocalTime(pClock);
}

//-----------------------------------------------------------------------

void cPlatform::CopyTextToClipboard(const tWString &asText)
{
    if(!OpenClipboard(NULL))
    {
        return;
    }

    EmptyClipboard();

    HGLOBAL clipbuffer = GlobalAlloc(GMEM_MOVEABLE, (asText.size() + 1) * sizeof(wchar_t));
    if(clipbuffer)
    {
        wchar_t *pBuffer = (wchar_t*)GlobalLock(clipbuffer);
        if(pBuffer)
        {
            wcscpy(pBuffer, asText.c_str());
            GlobalUnlock(clipbuffer);
            SetClipboardData(CF_UNICODETEXT, clipbuffer);
        }
    }

    CloseClipboard();
}

//-----------------------------------------------------------------------

tWString cPlatform::LoadTextFromClipboard()
{
    tWString sText = _W("");
    OpenClipboard(NULL);

    HGLOBAL clipbuffer = GetClipboardData(CF_UNICODETEXT);

    wchar_t *pBuffer = (wchar_t*)GlobalLock(clipbuffer);

    if(pBuffer != NULL)
    {
        sText = pBuffer;
    }

    GlobalUnlock(clipbuffer);

    CloseClipboard();

    return sText;
}

//-----------------------------------------------------------------------

unsigned long cPlatform::GetSystemAvailableDrives()
{
    return _getdrives();
}

//-----------------------------------------------------------------------

void cPlatform::GetAvailableVideoModes(tVideoModeVec &avDestVidModes, int alMinBpp, int alMinRefreshRate)
{
    bool bSkipBppCheck = (alMinBpp == -1);
    bool bSkipRateCheck = (alMinRefreshRate == -1);

    avDestVidModes.clear();

    DEVMODE mode = {};
    mode.dmSize = sizeof(DEVMODE);
    int lModeCounter = 0;
    while(EnumDisplaySettings(NULL, lModeCounter, &mode))
    {
        if((bSkipBppCheck || alMinBpp <= (int)mode.dmBitsPerPel) &&
                (bSkipRateCheck || alMinRefreshRate <= (int)mode.dmDisplayFrequency))
        {
            avDestVidModes.push_back(cVideoMode(cVector2l(mode.dmPelsWidth, mode.dmPelsHeight),
                                                mode.dmBitsPerPel,
                                                mode.dmDisplayFrequency));
        }

        ++lModeCounter;
    }

    sort(avDestVidModes.begin(), avDestVidModes.end(), VideoComp());
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// THREADING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

iThread *cPlatform::CreateThread(iThreadClass* apThreadClass)
{
    iThread* pThread = hplNew(cThreadWin32, ());
    pThread->SetThreadClass(apThreadClass);

    return pThread;
}

//-----------------------------------------------------------------------

iMutex *cPlatform::CreateMutEx()
{
    return hplNew(cMutexWin32, ());
}

//-----------------------------------------------------------------------

}
