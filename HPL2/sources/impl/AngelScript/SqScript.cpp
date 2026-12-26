#include "impl/AngelScript/SqScript.h"
#include "system/LowLevelSystem.h"
#include "system/String.h"
#include "system/Platform.h"
#include "system/FrameProfiler.h"
#include "math/Math.h"
#include <stdio.h>
#include "impl/AngelScript/scripthelper.h"
#include "impl/AngelScript/scriptbuilder.h"
#include "impl/AngelScript/scriptstring.h"
#include "resources/BinaryBuffer.h"
#include "resources/Resources.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// PUBLIC DATA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

#define kEncryptKey 0x4516FFDD

//Codes for function lookups that did not give a function to call directly
enum eSqFuncLookup
{
    //No function with this name in the script or the engine, nothing is run
    eSqFuncLookup_Missing = -1,
    //Run the call as a line of code (conversions, overloads, engine functions...)
    eSqFuncLookup_UseText = -2,
};

//-----------------------------------------------------------------------

static bool IsPlainFuncName(const tString& asName)
{
    if(asName.empty())
    {
        return false;
    }
    for(size_t i = 0; i < asName.size(); ++i)
    {
        char ch = asName[i];
        bool bAlpha = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || ch == '_';
        bool bDigit = ch >= '0' && ch <= '9';
        if(bAlpha == false && (bDigit == false || i == 0))
        {
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cSqScript::cSqScript(const tString& asName, asIScriptEngine *apScriptEngine, asIScriptEngine *apLegacyScriptEngine,
                     cScriptOutput *apScriptOutput, int alHandle)
    : iScript(asName, _W(""))
{
    mpScriptEngine = apScriptEngine;
    mpFullScriptEngine = apScriptEngine;
    mpLegacyScriptEngine = apLegacyScriptEngine ? apLegacyScriptEngine : apScriptEngine;
    mpScriptOutput = apScriptOutput;
    mlHandle = alHandle;

    mpContext = mpScriptEngine->CreateContext();
    mpModule = NULL;
    mlStringTypeId = mpScriptEngine->GetTypeIdByDecl("string");

    //Create a unique module name
    msModuleName = "Module_" + cString::ToString(cMath::RandRectl(0, 1000000)) +
                   "_" + cString::ToString(mlHandle);

}

cSqScript::~cSqScript()
{
    mpScriptEngine->DiscardModule(msModuleName.c_str());
    mpContext->Release();
}

//-----------------------------------------------------------------------

void cSqScript::UseScriptEngine(asIScriptEngine *apEngine)
{
    if(apEngine == mpScriptEngine)
    {
        return;
    }

    mpContext->Release();
    mpScriptEngine = apEngine;
    mpContext = mpScriptEngine->CreateContext();
    mlStringTypeId = mpScriptEngine->GetTypeIdByDecl("string");
}

//-----------------------------------------------------------------------

int cSqScript::BuildModule(asIScriptEngine *apEngine, const std::string& asScriptData, const std::string& asFileName, bool abRenameClashes)
{
    mNameClash.Clear();

    CScriptBuilder builder;
    if(builder.StartNewModule(apEngine, msModuleName.c_str()) < 0)
    {
        Error("Couldn't start new module '%s'!\n", msModuleName.c_str());
        return -1;
    }

    builder.DefineWord("ATRIM");
    builder.DefineWord("REMODDED");

    if(builder.AddSectionFromMemory(asScriptData.c_str(), asFileName.c_str()) < 0)
    {
        Error("Couldn't add script section '%s'!\n", asFileName.c_str());
        return -1;
    }

    if(abRenameClashes && builder.RenameNameClashes(mNameClash) == false)
    {
        //Nothing to rename, it would be the same build again
        return -1;
    }

    return builder.BuildModule();
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cSqScript::CreateFromFile(const tWString& asFileName, tString *apCompileMessages)
{
    SetFullPath(asFileName);
    m_mapFuncIds.clear();

    tWString sExt = cString::ToLowerCaseW(cString::GetFileExtW(asFileName));

    /////////////////////////////////////////
    // Load file
    int lLength = 0;
    char *pCharBuffer = NULL;

    /////////////////////////////////////
    // Normal load
    if(sExt == _W("hps"))
    {
        pCharBuffer = LoadCharBuffer(asFileName, lLength);
        if(pCharBuffer == NULL)
        {
            Error("Couldn't load script '%s'!\n", asFileName.c_str());
            return false;
        }
    }
    /////////////////////////////////////
    // Compressed load
    else if(cResources::GetCreateAndLoadCompressedMaps())
    {
        cBinaryBuffer compBuffer;
        if(compBuffer.Load(asFileName) == false)
        {
            //Log("Could not load compressed map!\n");
            return false;
        }

        int lKey = kEncryptKey;
        compBuffer.XorTransform((char*)&lKey, sizeof(lKey));

        cBinaryBuffer textBuff;
        if(textBuff.DecompressAndAddFromBuffer(&compBuffer, false) == false)
        {
            //Log("Could not decompress map!\n");
            return false;
        }

        textBuff.SetPos(0);
        lLength = (int)textBuff.GetSize();
        pCharBuffer = hplNewArray(char, lLength);
        textBuff.GetCharArray(pCharBuffer, lLength);
    }

    /////////////////////////////////////////
    // Save compressed
    if(sExt == _W("hps") && cResources::GetCreateAndLoadCompressedMaps())
    {
        tWString sCompFile = cString::SetFileExtW(asFileName, _W("chps"));

        //Only recreate if file does not exist or if out of date.
        if(    cPlatform::FileExists(sCompFile) == false ||
                cPlatform::FileModifiedDate(sCompFile) < cPlatform::FileModifiedDate(asFileName))
        {
            cBinaryBuffer textBuff;
            textBuff.AddCharArray(pCharBuffer, lLength);

            cBinaryBuffer compBuff;
            compBuff.CompressAndAdd(textBuff.GetDataPointer(), textBuff.GetSize());

            int lKey = kEncryptKey;
            compBuff.XorTransform((char*)&lKey, sizeof(lKey));

            compBuff.Save(sCompFile);
        }
    }

    std::string sFileName = cString::To8Char(asFileName);
    std::string sScriptData(pCharBuffer, lLength);
    hplDeleteArray(pCharBuffer);

    /////////////////////////////////////////
    // Create module
    //Built with the full script API first. Two things can stop a script that was made for an
    //older version from building:
    // - It has a function with the name and parameters of a function the game has now. Its
    //   functions are renamed, so it keeps using its own.
    // - It declares classes or functions with the same names as the atrim script types (cVector3f,
    //   cEntity...). It is built with the API it was written for.
    //Only done when needed, since a script can also add an overload to a function of the game.
    asIScriptEngine *vEngines[2] = {mpFullScriptEngine, mpLegacyScriptEngine};
    int lEngineNum = mpLegacyScriptEngine != mpFullScriptEngine ? 2 : 1;
    int lBuildOutput = -1;
    bool bLegacy = false;
    tString sErrors;

    for(int i = 0; i < lEngineNum * 2 && lBuildOutput < 0; ++i)
    {
        bool bRenameClashes = (i % 2) == 1;
        bLegacy = i >= 2;

        if(i > 0)
        {
            mpScriptEngine->DiscardModule(msModuleName.c_str());
        }
        UseScriptEngine(vEngines[bLegacy ? 1 : 0]);
        mpScriptOutput->Clear();

        lBuildOutput = BuildModule(mpScriptEngine, sScriptData, sFileName, bRenameClashes);

        //If nothing works, report what is wrong with the full API. Without the name clashes if
        //there are any, since those are not what stops the script.
        if(lBuildOutput < 0 && bLegacy == false && (bRenameClashes == false || mNameClash.IsEmpty() == false))
        {
            sErrors = mpScriptOutput->GetMessage();
        }
    }

    if(lBuildOutput < 0)
    {
        mpScriptEngine->DiscardModule(msModuleName.c_str());
        UseScriptEngine(mpFullScriptEngine);
        mNameClash.Clear();
        mpScriptOutput->Clear();
        mpScriptOutput->GetMessage() = sErrors;
    }
    else
    {
        if(mNameClash.IsEmpty() == false)
        {
            Log("Script '%s' has functions with the same name as functions of the game. "
                "They are renamed in it, so it uses its own: %s\n", sFileName.c_str(), mNameClash.ToString().c_str());
        }
        if(bLegacy)
        {
            Log("Script '%s' only builds without the atrim script types, so they are not available in it. "
                "It probably declares a class or function with the same name.\n", sFileName.c_str());
        }
    }

    // do not pass GM_ALWAYS_CREATE, only if it exists...
    mpModule = mpScriptEngine->GetModule(msModuleName.c_str());

    if(apCompileMessages)
    {
        *apCompileMessages = mpScriptOutput->GetMessage();
    }

    if(lBuildOutput < 0)
    {
        Error("Couldn't build script '%s'!\n", sFileName.c_str());
        Log("------- SCRIPT OUTPUT BEGIN --------------------------\n");
        mpScriptOutput->Display();
        mpScriptOutput->Clear();
        Log("------- SCRIPT OUTPUT END ----------------------------\n");

        return false;
    }
    mpScriptOutput->Clear();

    return true;
}

//-----------------------------------------------------------------------

int cSqScript::GetFuncHandle(const tString& asFunc)
{
    return mpModule->GetFunctionIdByName(mNameClash.GetName(asFunc, -1).c_str());
}

//-----------------------------------------------------------------------

void cSqScript::AddArg(const tString& asArg)
{

}

//-----------------------------------------------------------------------

bool cSqScript::Run(const tString& asFuncLine)
{
    HPL_PROFILE_NAMED("script", asFuncLine);
    tString sLine = asFuncLine;
    mNameClash.Rename(mpScriptEngine, sLine);
    int lRet = ExecuteString(mpScriptEngine, sLine.c_str(), mpModule);

    //Compile messages from the line were never shown or cleared, so they piled up in the
    //output and came out in the compile messages of the next script.
    if(lRet < 0)
    {
        Warning("Couldn't run script line '%s' in '%s'\n", asFuncLine.c_str(), GetName().c_str());
    }
    mpScriptOutput->Clear();

    return lRet >= 0;
}

//-----------------------------------------------------------------------

bool cSqScript::RunFuncString(const tString& asFuncName, tString& asStringArg0)
{
    //Only direct calls: the caller has its own fallback
    cScriptArgs args;
    args.AddString(asStringArg0);
    int lFuncId = GetFuncId(asFuncName, args, false);
    if(lFuncId < 0)
    {
        return false;
    }

    return CallFunc(lFuncId, asFuncName, args);
}

//-----------------------------------------------------------------------

bool cSqScript::RunFuncFloat(const tString& asFuncName, float asFloatArg0)
{
    //Only direct calls, a missing function is fine (OnUpdate is optional)
    cScriptArgs args;
    args.AddFloat(asFloatArg0);
    int lFuncId = GetFuncId(asFuncName, args, false);
    if(lFuncId < 0)
    {
        return false;
    }

    return CallFunc(lFuncId, asFuncName, args);
}

//-----------------------------------------------------------------------

bool cSqScript::RunFunc(const tString& asFuncName, const cScriptArgs& aArgs, bool abWarnIfMissing)
{
    if(mpModule == NULL || asFuncName == "")
    {
        return false;
    }

    int lFuncId = GetFuncId(asFuncName, aArgs, abWarnIfMissing);
    if(lFuncId == eSqFuncLookup_Missing)
    {
        return false;
    }

    if(lFuncId >= 0 && CallFunc(lFuncId, asFuncName, aArgs))
    {
        return true;
    }

    //Objects can not be written into a line of code
    if(aArgs.HasObjects())
    {
        if(lFuncId == eSqFuncLookup_UseText && abWarnIfMissing)
        {
            Warning("Script function '%s' in '%s' does not take the arguments it is called with\n",
                    asFuncName.c_str(), GetName().c_str());
        }
        return false;
    }

    return Run(aArgs.ToFuncLine(asFuncName));
}

//-----------------------------------------------------------------------

iScriptObject *cSqScript::CreateObject(const tString& asClassName)
{
    if(mpModule == NULL || IsPlainFuncName(asClassName) == false)
    {
        return NULL;
    }

    int lTypeId = mpModule->GetTypeIdByDecl(asClassName.c_str());
    if(lTypeId < 0)
    {
        Error("Script class '%s' does not exist in '%s'\n", asClassName.c_str(), GetName().c_str());
        return NULL;
    }

    asIObjectType *pType = mpScriptEngine->GetObjectTypeById(lTypeId);
    if(pType == NULL || (pType->GetFlags() & asOBJ_SCRIPT_OBJECT) == 0)
    {
        Error("'%s' in '%s' is not a script class\n", asClassName.c_str(), GetName().c_str());
        return NULL;
    }

    asIScriptObject *pObject = static_cast<asIScriptObject*>(mpScriptEngine->CreateScriptObject(lTypeId));
    if(pObject == NULL)
    {
        Error("Couldn't create script class '%s' in '%s'\n", asClassName.c_str(), GetName().c_str());
        return NULL;
    }

    return hplNew(cSqScriptObject, (this, pObject, asClassName));
}

//-----------------------------------------------------------------------

bool cSqScript::Run(int alHandle)
{
    mpContext->Prepare(alHandle);

    /* Set all the args here */

    mpContext->Execute();

    return true;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

int cSqScript::GetMethodId(asIObjectType *apType, const tString& asMethodName, const cScriptArgs& aArgs)
{
    tString sKey = tString("@") + apType->GetName() + "::" + asMethodName + "|" + aArgs.GetSignature();
    std::map<tString, int>::iterator it = m_mapFuncIds.find(sKey);
    if(it != m_mapFuncIds.end())
    {
        return it->second;
    }

    int lFuncId = eSqFuncLookup_Missing;
    bool bFoundName = false;
    for(int i = 0; i < apType->GetMethodCount(); ++i)
    {
        asIScriptFunction *pFunc = apType->GetMethodDescriptorByIndex(i);
        if(pFunc == NULL || asMethodName != pFunc->GetName())
        {
            continue;
        }

        bFoundName = true;
        if(ParamsMatch(pFunc, aArgs))
        {
            lFuncId = pFunc->GetId();
            break;
        }
    }

    if(lFuncId < 0 && bFoundName)
    {
        Warning("Method '%s::%s' in '%s' does not take the arguments it is called with\n",
                apType->GetName(), asMethodName.c_str(), GetName().c_str());
    }

    m_mapFuncIds.insert(std::map<tString, int>::value_type(sKey, lFuncId));
    return lFuncId;
}

//-----------------------------------------------------------------------

int cSqScript::GetFuncId(const tString& asFuncName, const cScriptArgs& aArgs, bool abWarnIfMissing)
{
    if(mpModule == NULL)
    {
        return eSqFuncLookup_Missing;
    }

    tString sKey = asFuncName + "|" + aArgs.GetSignature();
    std::map<tString, int>::iterator it = m_mapFuncIds.find(sKey);
    if(it != m_mapFuncIds.end())
    {
        return it->second;
    }

    int lFuncId = FindFuncId(asFuncName, aArgs);
    m_mapFuncIds.insert(std::map<tString, int>::value_type(sKey, lFuncId));

    if(lFuncId == eSqFuncLookup_Missing && abWarnIfMissing)
    {
        Warning("Script function '%s' called with %d argument(s) does not exist in '%s'\n",
                asFuncName.c_str(), (int)aArgs.GetNum(), GetName().c_str());
    }

    return lFuncId;
}

//-----------------------------------------------------------------------

int cSqScript::FindFuncId(const tString& asFuncName, const cScriptArgs& aArgs)
{
    //Anything but a plain name (old scripts may have relied on the line being pasted
    //together) is left to the compiler
    if(IsPlainFuncName(asFuncName) == false)
    {
        return eSqFuncLookup_UseText;
    }

    //Callbacks are given by the name they have in the script file
    const tString sFuncName = mNameClash.GetName(asFuncName, (int)aArgs.GetNum());

    bool bFoundName = false;
    for(int i = 0; i < mpModule->GetFunctionCount(); ++i)
    {
        asIScriptFunction *pFunc = mpModule->GetFunctionDescriptorByIndex(i);
        if(pFunc == NULL || sFuncName != pFunc->GetName())
        {
            continue;
        }

        bFoundName = true;
        if(ParamsMatch(pFunc, aArgs))
        {
            return pFunc->GetId();
        }
    }

    //Overloads that need conversions are resolved by the compiler
    if(bFoundName)
    {
        return eSqFuncLookup_UseText;
    }

    //The line could also have called an engine function
    for(int i = 0; i < mpScriptEngine->GetGlobalFunctionCount(); ++i)
    {
        asIScriptFunction *pFunc = mpScriptEngine->GetFunctionDescriptorById(mpScriptEngine->GetGlobalFunctionIdByIndex(i));
        if(pFunc && sFuncName == pFunc->GetName())
        {
            return eSqFuncLookup_UseText;
        }
    }

    return eSqFuncLookup_Missing;
}

//-----------------------------------------------------------------------

bool cSqScript::ParamsMatch(asIScriptFunction *apFunc, const cScriptArgs& aArgs)
{
    if(apFunc->GetParamCount() != (int)aArgs.GetNum())
    {
        return false;
    }

    for(size_t i = 0; i < aArgs.GetNum(); ++i)
    {
        asDWORD lFlags = 0;
        int lTypeId = apFunc->GetParamTypeId((int)i, &lFlags);

        if(aArgs.GetType(i) == eScriptArgType_String)
        {
            //'string', 'string &in' and 'const string &in'. Not handles or out references.
            if(lTypeId != mlStringTypeId || (lFlags & asTM_OUTREF))
            {
                return false;
            }
            continue;
        }

        if(aArgs.GetType(i) == eScriptArgType_Object)
        {
            //By value, &in or const &in
            int lObjTypeId = mpScriptEngine->GetTypeIdByDecl(aArgs.GetObjectTypeName(i).c_str());
            if(lObjTypeId < 0 || lTypeId != lObjTypeId || (lFlags & asTM_OUTREF))
            {
                return false;
            }
            continue;
        }

        //Primitives only by value, references take an address
        if(lFlags != 0)
        {
            return false;
        }

        switch(aArgs.GetType(i))
        {
        case eScriptArgType_Int:
            if(lTypeId != asTYPEID_INT32 && lTypeId != asTYPEID_UINT32 &&
               lTypeId != asTYPEID_FLOAT && lTypeId != asTYPEID_DOUBLE)
            {
                return false;
            }
            break;
        case eScriptArgType_Float:
            if(lTypeId != asTYPEID_FLOAT && lTypeId != asTYPEID_DOUBLE)
            {
                return false;
            }
            break;
        case eScriptArgType_Bool:
            if(lTypeId != asTYPEID_BOOL)
            {
                return false;
            }
            break;
        default:
            return false;
        }
    }

    return true;
}

//-----------------------------------------------------------------------

bool cSqScript::CallFunc(int alFuncId, const tString& asFuncName, const cScriptArgs& aArgs,
                         asIScriptObject *apObject, bool *apReturnBool)
{
    asIScriptFunction *pFunc = mpScriptEngine->GetFunctionDescriptorById(alFuncId);
    if(pFunc == NULL)
    {
        return false;
    }

    //A callback can fire while a script is running (a script function moving the player into
    //an area, say). The running context can not be reused, so the call gets its own.
    asIScriptContext *pContext = mpContext;
    bool bTempContext = false;
    if(pContext->GetState() == asEXECUTION_ACTIVE || pContext->GetState() == asEXECUTION_SUSPENDED)
    {
        pContext = mpScriptEngine->CreateContext();
        if(pContext == NULL)
        {
            return false;
        }
        bTempContext = true;
    }

    if(pContext->Prepare(alFuncId) < 0 || (apObject && pContext->SetObject(apObject) < 0))
    {
        if(bTempContext)
        {
            pContext->Release();
        }
        return false;
    }

    std::vector<CScriptString*> vStrings;
    bool bArgsOk = true;
    for(size_t i = 0; i < aArgs.GetNum() && bArgsOk; ++i)
    {
        int lTypeId = pFunc->GetParamTypeId((int)i);
        int lRet = 0;

        switch(aArgs.GetType(i))
        {
        case eScriptArgType_String:
        {
            //The script 'string' is the ref counted CScriptString (see RegisterScriptString)
            CScriptString *pArg = new CScriptString(aArgs.GetString(i));
            vStrings.push_back(pArg);
            lRet = pContext->SetArgObject((asUINT)i, pArg);
            break;
        }
        case eScriptArgType_Int:
            if(lTypeId == asTYPEID_FLOAT)
            {
                lRet = pContext->SetArgFloat((asUINT)i, (float)aArgs.GetInt(i));
            }
            else if(lTypeId == asTYPEID_DOUBLE)
            {
                lRet = pContext->SetArgDouble((asUINT)i, (double)aArgs.GetInt(i));
            }
            else
            {
                lRet = pContext->SetArgDWord((asUINT)i, (asDWORD)aArgs.GetInt(i));
            }
            break;
        case eScriptArgType_Float:
            if(lTypeId == asTYPEID_DOUBLE)
            {
                lRet = pContext->SetArgDouble((asUINT)i, (double)aArgs.GetFloat(i));
            }
            else
            {
                lRet = pContext->SetArgFloat((asUINT)i, aArgs.GetFloat(i));
            }
            break;
        case eScriptArgType_Bool:
            lRet = pContext->SetArgByte((asUINT)i, aArgs.GetBool(i) ? 1 : 0);
            break;
        case eScriptArgType_Object:
            //Copied by the engine for by value parameters, referenced for &in
            lRet = aArgs.GetObject(i) ? pContext->SetArgObject((asUINT)i, aArgs.GetObject(i)) : -1;
            break;
        }

        bArgsOk = lRet >= 0;
    }

    if(bArgsOk)
    {
        int lRet = ExecuteContext(pContext, asFuncName);
        if(lRet == asEXECUTION_FINISHED && apReturnBool && pFunc->GetReturnTypeId() == asTYPEID_BOOL)
        {
            *apReturnBool = pContext->GetReturnByte() != 0;
        }
    }

    for(size_t i = 0; i < vStrings.size(); ++i)
    {
        vStrings[i]->Release();
    }
    if(bTempContext)
    {
        pContext->Release();
    }

    return bArgsOk;
}

//-----------------------------------------------------------------------

int cSqScript::ExecuteContext(asIScriptContext *apContext, const tString& asFuncName)
{
    HPL_PROFILE_NAMED("script", asFuncName);
    int lRet = apContext->Execute();
    if(lRet == asEXECUTION_EXCEPTION)
    {
        const char *pException = apContext->GetExceptionString();
        asIScriptFunction *pFunc = mpScriptEngine->GetFunctionDescriptorById(apContext->GetExceptionFunction());
        const char *pDecl = pFunc ? pFunc->GetDeclaration() : NULL;
        Error("Script exception in '%s' (%s), in '%s' line %d: %s\n", asFuncName.c_str(), GetName().c_str(),
              pDecl ? pDecl : "", apContext->GetExceptionLineNumber(), pException ? pException : "");
    }
    return lRet;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SCRIPT OBJECT
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cSqScriptObject::cSqScriptObject(cSqScript *apScript, asIScriptObject *apObject, const tString& asClassName)
{
    mpScript = apScript;
    mpObject = apObject;
    msClassName = asClassName;
}

cSqScriptObject::~cSqScriptObject()
{
    if(mpObject)
    {
        mpObject->Release();
    }
}

//-----------------------------------------------------------------------

bool cSqScriptObject::HasMethod(const tString& asName)
{
    asIObjectType *pType = mpObject->GetObjectType();
    for(int i = 0; i < pType->GetMethodCount(); ++i)
    {
        asIScriptFunction *pFunc = pType->GetMethodDescriptorByIndex(i);
        if(pFunc && asName == pFunc->GetName())
        {
            return true;
        }
    }
    return false;
}

//-----------------------------------------------------------------------

bool cSqScriptObject::RunMethod(const tString& asName, const cScriptArgs& aArgs, bool *apReturnBool)
{
    int lFuncId = mpScript->GetMethodId(mpObject->GetObjectType(), asName, aArgs);
    if(lFuncId < 0)
    {
        return false;
    }

    return mpScript->CallFunc(lFuncId, msClassName + "::" + asName, aArgs, mpObject, apReturnBool);
}

//-----------------------------------------------------------------------

int cSqScriptObject::GetMethodHandle(const tString& asName, const cScriptArgs& aArgs)
{
    int lFuncId = mpScript->GetMethodId(mpObject->GetObjectType(), asName, aArgs);
    return lFuncId >= 0 ? lFuncId : -1;
}

//-----------------------------------------------------------------------

bool cSqScriptObject::RunMethodHandle(int alHandle, const cScriptArgs& aArgs, bool *apReturnBool)
{
    if(alHandle < 0)
    {
        return false;
    }

    //Only methods of this class, a handle from another object type would run on the wrong object
    asIScriptFunction *pFunc = mpScript->mpScriptEngine->GetFunctionDescriptorById(alHandle);
    if(pFunc == NULL || pFunc->GetObjectType() != mpObject->GetObjectType() ||
       (int)aArgs.GetNum() != pFunc->GetParamCount())
    {
        return false;
    }

    //The exception log names the function, so no name is built for every call
    return mpScript->CallFunc(alHandle, msClassName, aArgs, mpObject, apReturnBool);
}

//-----------------------------------------------------------------------

int cSqScriptObject::GetVarNum()
{
    return mpObject->GetPropertyCount();
}

tString cSqScriptObject::GetVarName(int alIdx)
{
    const char *pName = mpObject->GetPropertyName((asUINT)alIdx);
    return pName ? pName : "";
}

tString cSqScriptObject::GetVarTypeName(int alIdx)
{
    const char *pDecl = mpScript->mpScriptEngine->GetTypeDeclaration(mpObject->GetPropertyTypeId((asUINT)alIdx));
    return pDecl ? pDecl : "";
}

void *cSqScriptObject::GetVarAddress(int alIdx)
{
    return mpObject->GetAddressOfProperty((asUINT)alIdx);
}

//-----------------------------------------------------------------------

char *cSqScript::LoadCharBuffer(const tWString& asFileName, int &alLength)
{
    FILE *pFile = cPlatform::OpenFile(asFileName, _W("rb"));
    if(pFile == NULL)
    {
        return NULL;
    }

    fseek(pFile, 0, SEEK_END);
    int lLength = (int)ftell(pFile);
    rewind(pFile);

    alLength = lLength;

    char *pBuffer = hplNewArray(char, lLength);
    fread(pBuffer, lLength, 1, pFile);

    fclose(pFile);

    return pBuffer;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// STATIC PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//-----------------------------------------------------------------------

}
