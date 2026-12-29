#ifndef HPL_LOAD_TIMER_H
#define HPL_LOAD_TIMER_H

#include "system/SystemTypes.h"

namespace hpl
{

//---------------------------------------------

enum eLoadTimer
{
    eLoadTimer_Other,         //Everything without its own timer

    eLoadTimer_Xml,           //Read, parse, copy and free XML files
    eLoadTimer_FileSearch,    //Find the path of a file
    eLoadTimer_Mesh,          //Load mesh files
    eLoadTimer_Animation,     //Load animation files
    eLoadTimer_VertexBuffer,  //Create vertex buffers and upload them
    eLoadTimer_MeshEntity,    //Create mesh entities
    eLoadTimer_Material,      //Create materials
    eLoadTimer_ImageFile,     //Read and decode image files
    eLoadTimer_TextureUpload, //Send textures to the driver
    eLoadTimer_Texture,       //The rest of the texture loading
    eLoadTimer_Shader,        //Compile and link shaders
    eLoadTimer_Sound,         //Load sounds and sound entities
    eLoadTimer_Particle,      //Create particle systems
    eLoadTimer_Physics,       //Create shapes, bodies and joints
    eLoadTimer_GameObject,    //Game code for entities and areas
    eLoadTimer_CacheCheck,    //Check the signature of the map cache
    eLoadTimer_CacheSave,     //Save the map cache
    eLoadTimer_LoadScreen,    //Draw the loading screen

    eLoadTimer_LastEnum
};

//---------------------------------------------

/**
 * Shows what the time of a map load is spent on.
 *
 * The load is split in phases, and the time of each phase in the types above. Time always counts for
 * the innermost scope only (a texture loaded by a material is not material time), so the types
 * of a phase add up to the whole phase. Only used from the main thread.
 */
class cLoadTimer
{
public:
    static void Start(const char *apFirstPhase);
    static void Stop();
    static inline bool IsActive()
    {
        return mbActive;
    }

    //Ends the current phase and starts a new one. apName must be a literal.
    static void SetPhase(const char *apName);

    static void Push(eLoadTimer aType);
    static void Pop();

    //Time of one entity file, everything it loads included. Only the slowest are logged.
    static void AddEntity(const tString &asFile, double adTime);

    //Write the results to the log, after Stop.
    static void LogResults();

private:
    static void AddTime();
    static void EndPhase();

    static bool mbActive;
};

//---------------------------------------------

//Time until the end of the scope counts for the type.
class cLoadTimerScope
{
public:
    inline cLoadTimerScope(eLoadTimer aType) : mbStarted(cLoadTimer::IsActive())
    {
        if(mbStarted)
        {
            cLoadTimer::Push(aType);
        }
    }
    inline ~cLoadTimerScope()
    {
        if(mbStarted)
        {
            cLoadTimer::Pop();
        }
    }

private:
    bool mbStarted;
};

//---------------------------------------------

//A whole map load, stops the timer on every way out.
class cLoadTimerSession
{
public:
    cLoadTimerSession(const char *apFirstPhase)
    {
        cLoadTimer::Start(apFirstPhase);
    }
    ~cLoadTimerSession()
    {
        cLoadTimer::Stop();
    }
};

//---------------------------------------------

};
#endif // HPL_LOAD_TIMER_H
