#include <stdio.h>

#include "LuxBase.h"

//---------------------------------------

#ifdef _WIN32
#ifndef WINVER
#define WINVER 0x0500
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0500
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <vector>
#elif defined(__linux__)
#include <unistd.h>
#endif

//---------------------------------------

extern "C" {
    __declspec(dllexport) unsigned long NvOptimusEnablement = 0x00000001;
    __declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

//---------------------------------------

cLuxBase *gpBase = NULL;

//---------------------------------------

static const char *gsWaitForDebuggerArg = "-waitdebugger";
static const char *gsNoSoundArg = "-nosound";

//---------------------------------------

/**
 * Removes asFlag (any case, as a word of its own, not inside quotes) from the command line,
 * so the rest is parsed as before. Returns true if it was there.
 */
static bool RemoveCommandLineFlag(tString &asCommandline, const char *asFlag)
{
    const tString sFlag = cString::ToLowerCase(asFlag);
    const tString sLower = cString::ToLowerCase(asCommandline);

    size_t lPos = sLower.find(sFlag);
    while(lPos != tString::npos)
    {
        size_t lEnd = lPos + sFlag.size();
        bool bWordStart = lPos == 0 || sLower[lPos - 1] == ' ' || sLower[lPos - 1] == '\t';
        bool bWordEnd = lEnd == sLower.size() || sLower[lEnd] == ' ' || sLower[lEnd] == '\t';

        size_t lQuotes = 0;
        for(size_t i = 0; i < lPos; ++i)
        {
            if(sLower[i] == '"')
            {
                ++lQuotes;
            }
        }

        if(bWordStart && bWordEnd && (lQuotes % 2) == 0)
        {
            tString sBefore = asCommandline.substr(0, lPos);
            tString sAfter = asCommandline.substr(lEnd);
            while(sBefore.empty() == false && (sBefore[sBefore.size() - 1] == ' ' || sBefore[sBefore.size() - 1] == '\t'))
            {
                sBefore = sBefore.substr(0, sBefore.size() - 1);
            }
            size_t lRest = sAfter.find_first_not_of(" \t");
            sAfter = lRest == tString::npos ? tString("") : sAfter.substr(lRest);

            asCommandline = (sBefore.empty() || sAfter.empty()) ? sBefore + sAfter : sBefore + " " + sAfter;
            return true;
        }

        lPos = sLower.find(sFlag, lPos + 1);
    }

    return false;
}

#ifdef _WIN32
static void WaitForDebugger()
{
    if(IsDebuggerPresent())
    {
        return;
    }

    wchar_t sExePath[MAX_PATH];
    DWORD lLen = GetModuleFileNameW(NULL, sExePath, MAX_PATH);
    const wchar_t *pExeName = L"the game";
    if(lLen > 0 && lLen < MAX_PATH)
    {
        pExeName = sExePath;
        for(const wchar_t *p = sExePath; *p; ++p)
        {
            if(*p == L'\\' || *p == L'/')
            {
                pExeName = p + 1;
            }
        }
    }

    wchar_t sMessage[1024];
    _snwprintf(sMessage, 1023,
               L"The game restarted itself while it was being debugged.\n\n"
               L"Attach the debugger to the new process now:\n"
               L"%s (process ID %lu)\n\n"
               L"Then press OK to continue.",
               pExeName, (unsigned long)GetCurrentProcessId());
    sMessage[1023] = 0;

    MessageBoxW(NULL, sMessage, L"Attach debugger", MB_OK | MB_ICONINFORMATION | MB_TOPMOST | MB_SETFOREGROUND);
}
#endif

//---------------------------------------

/**
 * Starts a new instance of the game with the given command line. Used to switch between the
 * base game and a full conversion (started from the custom story menu) or Amnesia: Justine
 * ("ptest -returntobase", started from the Select Game window) and back.
 * Called after everything was shut down, so the new instance gets the window, sound device
 * and files to itself.
 */
static void RelaunchGame(const tString &asCommandline, bool abNoSound)
{
#ifdef _WIN32
    wchar_t sExePath[MAX_PATH];
    DWORD lLen = GetModuleFileNameW(NULL, sExePath, MAX_PATH);
    if(lLen == 0 || lLen >= MAX_PATH)
    {
        return;
    }

    //CreateProcessW wants a writable command line buffer: "exe" args
    tWString sCmd = _W("\"") + tWString(sExePath) + _W("\"");

    //Let the new process wait for the debugger
    if(IsDebuggerPresent())
    {
        sCmd += _W(" ") + cString::To16Char(gsWaitForDebuggerArg);
    }

    //Still without sound after the switch
    if(abNoSound)
    {
        sCmd += _W(" ") + cString::To16Char(gsNoSoundArg);
    }

    if(asCommandline != "")
    {
        sCmd += _W(" ") + cString::To16Char(asCommandline);
    }
    std::vector<wchar_t> vCmd(sCmd.begin(), sCmd.end());
    vCmd.push_back(0);

    STARTUPINFOW startInfo;
    PROCESS_INFORMATION procInfo;
    ZeroMemory(&startInfo, sizeof(startInfo));
    startInfo.cb = sizeof(startInfo);
    ZeroMemory(&procInfo, sizeof(procInfo));

    //NULL working dir = same as ours (the game folder)
    if(CreateProcessW(sExePath, &vCmd[0], NULL, NULL, FALSE, 0, NULL, NULL, &startInfo, &procInfo))
    {
        CloseHandle(procInfo.hThread);
        CloseHandle(procInfo.hProcess);
    }
    else
    {
        cPlatform::CreateMessageBox(_W("Error!"), _W("Could not restart the game!"));
    }

#elif defined(__linux__)
    //Replace this process. Arguments as separate argv entries (main() joins them again).
    if(asCommandline.size() >= 3 && asCommandline.substr(0, 3) == "-fc")
    {
        tString sRoot = asCommandline.substr(3);
        while(sRoot.empty() == false && (sRoot[0] == ' ' || sRoot[0] == '"'))
        {
            sRoot = sRoot.substr(1);
        }
        while(sRoot.empty() == false && sRoot[sRoot.size() - 1] == '"')
        {
            sRoot = sRoot.substr(0, sRoot.size() - 1);
        }
        execl("/proc/self/exe", "/proc/self/exe", "-cwd", "-fc", sRoot.c_str(), (char *)NULL);
    }
    else if(asCommandline == "ptest -returntobase")
    {
        execl("/proc/self/exe", "/proc/self/exe", "-cwd", "ptest", "-returntobase", (char *)NULL);
    }
    else
    {
        execl("/proc/self/exe", "/proc/self/exe", "-cwd", (char *)NULL);
    }
#endif
}

//---------------------------------------

int hplMain(const tString &asCommandlineIn)
{
    //////////////////////////
    // Restarted while debugging: wait for the debugger then go with the normal command line
    tString asCommandline = asCommandlineIn;
    {
        tString sArg = gsWaitForDebuggerArg;
        size_t lStart = asCommandline.find_first_not_of(" \t");
        if(lStart != tString::npos && asCommandline.compare(lStart, sArg.size(), sArg) == 0 &&
                (lStart + sArg.size() == asCommandline.size() || asCommandline[lStart + sArg.size()] == ' '))
        {
            asCommandline = asCommandline.substr(lStart + sArg.size());
            size_t lRest = asCommandline.find_first_not_of(" \t");
            asCommandline = lRest == tString::npos ? tString("") : asCommandline.substr(lRest);
#ifdef _WIN32
            WaitForDebugger();
#endif
        }
    }

    //////////////////////////
    // -nosound anywhere on the command line (the rest is parsed as before)
    bool bNoSound = RemoveCommandLineFlag(asCommandline, gsNoSoundArg);

    //////////////////////////
    // Game creation and exit
    gpBase = hplNew( cLuxBase, ());
    gpBase->mbNoSound = bNoSound;

    //Init and run if all okay
    if(gpBase->Init(asCommandline))
    {
        gpBase->Run();
        gpBase->Exit();
    }
    //Error occurred
    else
    {
        if(gpBase->msErrorMessage == _W(""))
        {
            gpBase->msErrorMessage = _W("Failed to initialize base engine!");
        }

        //The game exits (or restarts) after this, so the window does not come back.
        cPlatform::CreateFatalMessageBox(_W("Error!"), _W("%ls"), gpBase->msErrorMessage.c_str());
        //No Exit, since it was not sure everything was created as it should.

        //A full conversion (or Justine started from Select Game) that fails to start: go back
        //to the base game instead of leaving the player at the desktop.
        if(gpBase->ReturnsToBaseGameOnExit())
        {
            gpBase->mbRelaunchAtExit = true;
            gpBase->msRelaunchCommandLine = "";
        }
    }

    //Remember if we need to switch between base game and full conversion, gpBase is gone after this.
    bool bRelaunch = gpBase->mbRelaunchAtExit;
    tString sRelaunchCommandline = gpBase->msRelaunchCommandLine;

    hplDelete(gpBase);

    cMemoryManager::LogResults();

    if(bRelaunch)
    {
        RelaunchGame(sRelaunchCommandline, bNoSound);
    }

    return 0;
}
