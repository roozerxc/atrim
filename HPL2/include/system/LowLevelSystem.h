#ifndef HPL_LOWLEVELSYSTEM_H
#define HPL_LOWLEVELSYSTEM_H

#include "system/MemoryManager.h"
#include "system/SystemTypes.h"
#if defined(__clang__) || defined(__GNUC__)
#define NORETURN __attribute((__noreturn__))
#else
#define NORETURN
#endif

class asIScriptEngine;

namespace hpl
{

//--------------------------------------------------------
#define UPDATE_TIMING_ENABLED
#ifdef UPDATE_TIMING_ENABLED
#define START_TIMING_EX(x,y)    LogUpdate("Updating %s in file %s at line %d\n",x,__FILE__,__LINE__); \
                                double y##_dTime = cPlatform::GetApplicationTimeX();
#define START_TIMING(x)         LogUpdate("Updating %s in file %s at line %d\n",#x,__FILE__,__LINE__); \
                                double x##_dTime = cPlatform::GetApplicationTimeX();
#define STOP_TIMING(x)          LogUpdate(" Time spent: %.3f ms\n",(cPlatform::GetApplicationTimeX() - x##_dTime) * 1000.0);
#define START_TIMING_TAB(x)     LogUpdate("\tUpdating %s in file %s at line %d\n",#x,__FILE__,__LINE__); \
                                double x##_dTime = cPlatform::GetApplicationTimeX();
#define STOP_TIMING_TAB(x)      LogUpdate("\t Time spent: %.3f ms\n",(cPlatform::GetApplicationTimeX() - x##_dTime) * 1000.0);
#else
#define START_TIMING_EX(x,y)
#define START_TIMING(x)
#define STOP_TIMING(x)
#define START_TIMING_TAB(x)
#define STOP_TIMING_TAB(x)
#endif

//--------------------------------------------------------

class iScript;

//--------------------------------------------------------

extern void SetLogFile(const tWString &asFile);
extern void FatalError(const char* fmt, ... ) NORETURN;
extern void Error(const char* fmt, ...);
extern void Warning(const char* fmt, ...);
extern void Log(const char* fmt, ...);

extern void SetUpdateLogFile(const tWString &asFile);
extern void ClearUpdateLogFile();
extern void SetUpdateLogActive(bool abX);
extern bool GetUpdateLogActive();
extern void LogUpdate(const char* fmt, ...);

//--------------------------------------------------------

enum eLogOutputType
{
    eLogOutputType_Normal,
    eLogOutputType_Warning,
    eLogOutputType_Error,
    eLogOutputType_FatalError,
    eLogOutputType_Update,
    eLogOutputType_LastEnum
};

typedef void(*tLogMessageCallbackFunc)(eLogOutputType aType, const char* asMessage);

extern void SetLogMessageCallback(tLogMessageCallbackFunc apFunc);

//--------------------------------------------------------

class iLowLevelSystem
{
public:
    virtual ~iLowLevelSystem() {}

    /**
     * Creates a ne script
     * \param asName name of the script.
     * \return
     */
    virtual iScript *CreateScript(const tString& asName) = 0;

    /**
     * Add a function to the script vm. Example: "void test(float x)". must be __stdcall
     * \param asFuncDecl the declaration.
     * \return
     */
    virtual bool AddScriptFunc(const tString& asFuncDecl, void* pFunc) = 0;

    /**
     * Add a variable to the script vm. Example: "int MyVar"
     * \param asVarDecl the declartion
     * \param *pVar the variable
     * \return
     */
    virtual bool AddScriptVar(const tString& asVarDecl, void *pVar) = 0;

    /**
     * The AngelScript engine, for registering object types and methods that AddScriptFunc
     * can not express. Register before any script is built. What is registered here directly
     * is left out of the legacy engine that old scripts fall back to, so new names can not
     * break them. Functions added with AddScriptFunc go to both.
     */
    virtual asIScriptEngine *GetScriptEngine() = 0;

};
};
#endif // HPL_LOWLEVELSYSTEM_H
