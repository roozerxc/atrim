#include "impl/SqScript.h"
#include "system/LowLevelSystem.h"
#include "system/String.h"
#include "system/Platform.h"
#include "math/Math.h"
#include <stdio.h>
#include "impl/scripthelper.h"
#include "impl/scriptbuilder.h"
#include "impl/scriptstring.h"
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

int cSqScript::BuildModule(asIScriptEngine *apEngine, const std::string& asScriptData, const std::string& asFileName)
{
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
    //Built with the full script API first. Scripts from before atrim may declare classes or
    //functions with the same names as the atrim script types (cVector3f, cEntity...), which
    //fails to build. Those are built again with the API they were written for.
    UseScriptEngine(mpFullScriptEngine);
    mpScriptOutput->Clear();
    int lBuildOutput = BuildModule(mpScriptEngine, sScriptData, sFileName);

    if(lBuildOutput < 0 && mpLegacyScriptEngine != mpFullScriptEngine)
    {
        tString sFullMessages = mpScriptOutput->GetMessage();
        mpScriptOutput->Clear();
        mpScriptEngine->DiscardModule(msModuleName.c_str());

        UseScriptEngine(mpLegacyScriptEngine);
        lBuildOutput = BuildModule(mpScriptEngine, sScriptData, sFileName);

        if(lBuildOutput >= 0)
        {
            Log("Script '%s' only builds without the atrim script types, so they are not available in it. "
                "It probably declares a class or function with the same name.\n", sFileName.c_str());
        }
        else
        {
            //A script that does not build either way: report the errors from the full API,
            //which also lists any name conflicts
            mpScriptEngine->DiscardModule(msModuleName.c_str());
            UseScriptEngine(mpFullScriptEngine);
            mpScriptOutput->Clear();
            mpScriptOutput->GetMessage() = sFullMessages;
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
    return mpModule->GetFunctionIdByName(asFunc.c_str());
}

//-----------------------------------------------------------------------

void cSqScript::AddArg(const tString& asArg)
{

}

//-----------------------------------------------------------------------

bool cSqScript::Run(const tString& asFuncLine)
{
    int lRet = ExecuteString(mpScriptEngine, asFuncLine.c_str(), mpModule);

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

    return Run(aArgs.ToFuncLine(asFuncName));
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

    bool bFoundName = false;
    for(int i = 0; i < mpModule->GetFunctionCount(); ++i)
    {
        asIScriptFunction *pFunc = mpModule->GetFunctionDescriptorByIndex(i);
        if(pFunc == NULL || asFuncName != pFunc->GetName())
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
        if(pFunc && asFuncName == pFunc->GetName())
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

bool cSqScript::CallFunc(int alFuncId, const tString& asFuncName, const cScriptArgs& aArgs)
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

    if(pContext->Prepare(alFuncId) < 0)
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
        }

        bArgsOk = lRet >= 0;
    }

    if(bArgsOk)
    {
        ExecuteContext(pContext, asFuncName);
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

void cSqScript::ExecuteContext(asIScriptContext *apContext, const tString& asFuncName)
{
    int lRet = apContext->Execute();
    if(lRet == asEXECUTION_EXCEPTION)
    {
        const char *pException = apContext->GetExceptionString();
        Error("Script exception in '%s' (%s): %s\n", asFuncName.c_str(), GetName().c_str(),
              pException ? pException : "");
    }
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
