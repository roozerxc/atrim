#ifndef HPL_SQ_SCRIPT_H
#define HPL_SQ_SCRIPT_H

#include "system/Script.h"
#include "impl/SDL/LowLevelSystemSDL.h"
#include "impl/AngelScript/scriptnameclash.h"
#include <angelscript.h>
#include <map>


namespace hpl
{

class cSqScript;

class cSqScriptObject : public iScriptObject
{
public:
    cSqScriptObject(cSqScript *apScript, asIScriptObject *apObject, const tString& asClassName);
    ~cSqScriptObject();

    const tString& GetClassName()
    {
        return msClassName;
    }
    bool HasMethod(const tString& asName);
    bool RunMethod(const tString& asName, const cScriptArgs& aArgs, bool *apReturnBool = NULL);
    int GetMethodHandle(const tString& asName, const cScriptArgs& aArgs);
    bool RunMethodHandle(int alHandle, const cScriptArgs& aArgs, bool *apReturnBool = NULL);

    int GetVarNum();
    tString GetVarName(int alIdx);
    tString GetVarTypeName(int alIdx);
    void *GetVarAddress(int alIdx);

private:
    cSqScript *mpScript;
    asIScriptObject *mpObject;
    tString msClassName;
};

class cSqScript : public iScript
{
    friend class cSqScriptObject;
public:
    /**
     * \param apLegacyScriptEngine engine with only the script API from before the atrim script types,
     * used for old scripts that declare the same names (see CreateFromFile). Can be the same engine.
     */
    cSqScript(const tString& asName, asIScriptEngine *apScriptEngine, asIScriptEngine *apLegacyScriptEngine,
              cScriptOutput *apScriptOutput, int alHandle);
    ~cSqScript();

    bool CreateFromFile(const tWString& asFileName, tString *apCompileMessages = NULL);

    int GetFuncHandle(const tString& asFunc);
    void AddArg(const tString& asArg);

    bool Run(const tString& asFuncLine);
    bool Run(int alHandle);
    bool RunFuncString(const tString& asFuncName, tString& asStringArg0);
    bool RunFuncFloat(const tString& asFuncName, float asFloatArg0);
    bool RunFunc(const tString& asFuncName, const cScriptArgs& aArgs, bool abWarnIfMissing = true);
    iScriptObject *CreateObject(const tString& asClassName);
private:
    //The engine the module was built in, mpFullScriptEngine unless the legacy one was needed
    asIScriptEngine *mpScriptEngine;
    asIScriptEngine *mpFullScriptEngine;
    asIScriptEngine *mpLegacyScriptEngine;
    cScriptOutput *mpScriptOutput;

    asIScriptContext *mpContext;
    asIScriptModule *mpModule;

    int mlHandle;
    tString msModuleName;

    //Function ids looked up by RunFunc, keyed by name and argument signature.
    //Values below 0 are one of the eSqFuncLookup codes.
    std::map<tString, int> m_mapFuncIds;
    int mlStringTypeId;

    //Functions of the script that were renamed, empty unless the script needed it to build
    cScriptNameClash mNameClash;

    char *LoadCharBuffer(const tWString& asFileName, int &alLength);
    int BuildModule(asIScriptEngine *apEngine, const std::string& asScriptData, const std::string& asFileName, bool abRenameClashes);
    void UseScriptEngine(asIScriptEngine *apEngine);
    int GetFuncId(const tString& asFuncName, const cScriptArgs& aArgs, bool abWarnIfMissing);
    int FindFuncId(const tString& asFuncName, const cScriptArgs& aArgs);
    int GetMethodId(asIObjectType *apType, const tString& asMethodName, const cScriptArgs& aArgs);
    bool ParamsMatch(asIScriptFunction *apFunc, const cScriptArgs& aArgs);
    bool CallFunc(int alFuncId, const tString& asFuncName, const cScriptArgs& aArgs,
                  asIScriptObject *apObject = NULL, bool *apReturnBool = NULL);
    int ExecuteContext(asIScriptContext *apContext, const tString& asFuncName);
};
};
#endif // HPL_SCRIPT_H
