#ifndef HPL_SQ_SCRIPT_H
#define HPL_SQ_SCRIPT_H

#include "system/Script.h"
#include "impl/LowLevelSystemSDL.h"
#include <angelscript.h>
#include <map>


namespace hpl
{

class cSqScript : public iScript
{
public:
    cSqScript(const tString& asName, asIScriptEngine *apScriptEngine, cScriptOutput *apScriptOutput, int alHandle);
    ~cSqScript();

    bool CreateFromFile(const tWString& asFileName, tString *apCompileMessages = NULL);

    int GetFuncHandle(const tString& asFunc);
    void AddArg(const tString& asArg);

    bool Run(const tString& asFuncLine);
    bool Run(int alHandle);
    bool RunFuncString(const tString& asFuncName, tString& asStringArg0);
    bool RunFuncFloat(const tString& asFuncName, float asFloatArg0);
    bool RunFunc(const tString& asFuncName, const cScriptArgs& aArgs, bool abWarnIfMissing = true);
private:
    asIScriptEngine *mpScriptEngine;
    cScriptOutput *mpScriptOutput;

    asIScriptContext *mpContext;
    asIScriptModule *mpModule;

    int mlHandle;
    tString msModuleName;

    //Function ids looked up by RunFunc, keyed by name and argument signature.
    //Values below 0 are one of the eSqFuncLookup codes.
    std::map<tString, int> m_mapFuncIds;
    int mlStringTypeId;

    char *LoadCharBuffer(const tWString& asFileName, int &alLength);
    int GetFuncId(const tString& asFuncName, const cScriptArgs& aArgs, bool abWarnIfMissing);
    int FindFuncId(const tString& asFuncName, const cScriptArgs& aArgs);
    bool ParamsMatch(asIScriptFunction *apFunc, const cScriptArgs& aArgs);
    bool CallFunc(int alFuncId, const tString& asFuncName, const cScriptArgs& aArgs);
    void ExecuteContext(asIScriptContext *apContext, const tString& asFuncName);
};
};
#endif // HPL_SCRIPT_H
