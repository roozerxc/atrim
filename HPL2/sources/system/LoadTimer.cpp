#include "system/LoadTimer.h"

#include "system/LowLevelSystem.h"
#include "system/Platform.h"

#include <algorithm>
#include <map>
#include <stdio.h>
#include <vector>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// DATA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//Same order as eLoadTimer
static const char* const gvLoadTimerNames[eLoadTimer_LastEnum] =
{
    "other",
    "xml",
    "file search",
    "mesh files",
    "animation files",
    "vertex buffers",
    "mesh entities",
    "materials",
    "image files",
    "texture upload",
    "textures (rest)",
    "shaders",
    "sounds",
    "particles",
    "physics",
    "game objects",
    "map cache check",
    "map cache save",
    "loading screen"
};

static const int kMaxLoadTimerDepth = 64;
static const size_t kMaxLoggedEntities = 8;

struct cLoadTimerSum
{
    cLoadTimerSum() : mdTime(0), mlCount(0) {}

    double mdTime;
    int mlCount;
};

struct cLoadTimerLine
{
    double mdTime;
    int mlCount;
    tString msName;

    bool operator<(const cLoadTimerLine &aOther) const
    {
        return mdTime > aOther.mdTime; //Slowest first
    }
};

typedef std::map<tString, cLoadTimerSum> tLoadTimerSumMap;

bool cLoadTimer::mbActive = false;

static cLoadTimerSum gvLoadTimerSums[eLoadTimer_LastEnum];
static eLoadTimer gvLoadTimerStack[kMaxLoadTimerDepth];
static int glLoadTimerDepth = 0;
static double gdLoadTimerLast = 0;
static double gdLoadTimerPhaseStart = 0;
static const char *gpLoadTimerPhase = "";
static std::vector<tString> gvLoadTimerResults;
static tLoadTimerSumMap gmapLoadTimerEntities;

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLoadTimer::Start(const char *apFirstPhase)
{
    gvLoadTimerResults.clear();
    gmapLoadTimerEntities.clear();
    for(int i = 0; i < eLoadTimer_LastEnum; ++i)
    {
        gvLoadTimerSums[i] = cLoadTimerSum();
    }
    glLoadTimerDepth = 0;
    gpLoadTimerPhase = apFirstPhase;
    gdLoadTimerLast = cPlatform::GetApplicationTimeX();
    gdLoadTimerPhaseStart = gdLoadTimerLast;
    mbActive = true;
}

void cLoadTimer::Stop()
{
    if(mbActive == false)
    {
        return;
    }
    EndPhase();
    mbActive = false;
}

//-----------------------------------------------------------------------

void cLoadTimer::SetPhase(const char *apName)
{
    if(mbActive == false)
    {
        return;
    }
    EndPhase();
    gpLoadTimerPhase = apName;
}

//-----------------------------------------------------------------------

void cLoadTimer::Push(eLoadTimer aType)
{
    AddTime();
    if(glLoadTimerDepth < kMaxLoadTimerDepth)
    {
        gvLoadTimerStack[glLoadTimerDepth] = aType;
    }
    ++glLoadTimerDepth;
    ++gvLoadTimerSums[aType].mlCount;
}

void cLoadTimer::Pop()
{
    if(mbActive == false || glLoadTimerDepth <= 0)
    {
        return;
    }
    AddTime();
    --glLoadTimerDepth;
}

//-----------------------------------------------------------------------

void cLoadTimer::AddEntity(const tString &asFile, double adTime)
{
    if(mbActive == false)
    {
        return;
    }
    cLoadTimerSum &sum = gmapLoadTimerEntities[asFile];
    sum.mdTime += adTime;
    ++sum.mlCount;
}

//-----------------------------------------------------------------------

static tString GetLoadTimerLines(std::vector<cLoadTimerLine> &avLines, size_t alMax)
{
    std::sort(avLines.begin(), avLines.end());

    tString sText;
    for(size_t i = 0; i < avLines.size() && i < alMax; ++i)
    {
        char sTime[64];
        sprintf(sTime, " %.1f ms", avLines[i].mdTime * 1000.0);
        if(i > 0)
        {
            sText += ", ";
        }
        sText += avLines[i].msName + sTime;

        if(avLines[i].mlCount > 0)
        {
            sprintf(sTime, " (%d)", avLines[i].mlCount);
            sText += sTime;
        }
    }
    return sText;
}

void cLoadTimer::LogResults()
{
    Log("  Load time by type, with the number of times in brackets:\n");
    for(size_t i = 0; i < gvLoadTimerResults.size(); ++i)
    {
        Log("   %s\n", gvLoadTimerResults[i].c_str());
    }

    if(gmapLoadTimerEntities.empty())
    {
        return;
    }
    std::vector<cLoadTimerLine> vLines;
    for(tLoadTimerSumMap::iterator it = gmapLoadTimerEntities.begin(); it != gmapLoadTimerEntities.end(); ++it)
    {
        cLoadTimerLine line;
        line.mdTime = it->second.mdTime;
        line.mlCount = it->second.mlCount;
        line.msName = it->first;
        vLines.push_back(line);
    }
    Log("   Slowest entity files: %s\n", GetLoadTimerLines(vLines, kMaxLoggedEntities).c_str());
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLoadTimer::AddTime()
{
    double dTime = cPlatform::GetApplicationTimeX();

    eLoadTimer type = eLoadTimer_Other;
    if(glLoadTimerDepth > 0)
    {
        type = gvLoadTimerStack[glLoadTimerDepth <= kMaxLoadTimerDepth ? glLoadTimerDepth - 1 : kMaxLoadTimerDepth - 1];
    }

    gvLoadTimerSums[type].mdTime += dTime - gdLoadTimerLast;
    gdLoadTimerLast = dTime;
}

//-----------------------------------------------------------------------

void cLoadTimer::EndPhase()
{
    AddTime();

    std::vector<cLoadTimerLine> vLines;
    for(int i = 0; i < eLoadTimer_LastEnum; ++i)
    {
        if(gvLoadTimerSums[i].mdTime >= 0.00005) //Would be shown as 0.0 ms
        {
            cLoadTimerLine line;
            line.mdTime = gvLoadTimerSums[i].mdTime;
            line.mlCount = gvLoadTimerSums[i].mlCount;
            line.msName = gvLoadTimerNames[i];
            vLines.push_back(line);
        }
        gvLoadTimerSums[i] = cLoadTimerSum();
    }

    char sTotal[64];
    sprintf(sTotal, ": %.1f ms = ", (gdLoadTimerLast - gdLoadTimerPhaseStart) * 1000.0);
    gvLoadTimerResults.push_back(tString(gpLoadTimerPhase) + sTotal + GetLoadTimerLines(vLines, vLines.size()));

    gdLoadTimerPhaseStart = gdLoadTimerLast;
}

//-----------------------------------------------------------------------

}
