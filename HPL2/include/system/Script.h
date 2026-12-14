#ifndef HPL_SCRIPT_H
#define HPL_SCRIPT_H

#include "resources/ResourceBase.h"
#include "system/String.h"
#include <vector>

#ifdef __GNUC__
#if defined __ppc__ || defined(__LP64__)
#define __stdcall
#else
#define __stdcall __attribute__((stdcall))
#endif
#endif

namespace hpl
{

enum eScriptArgType
{
    eScriptArgType_String,
    eScriptArgType_Int,
    eScriptArgType_Float,
    eScriptArgType_Bool,
};

/**
 * Arguments for iScript::RunFunc, in call order.
 */
class cScriptArgs
{
public:
    cScriptArgs() {}

    cScriptArgs& AddString(const tString& asX)
    {
        cArg arg(eScriptArgType_String);
        arg.msString = asX;
        mvArgs.push_back(arg);
        return *this;
    }
    cScriptArgs& AddInt(int alX)
    {
        cArg arg(eScriptArgType_Int);
        arg.mlInt = alX;
        mvArgs.push_back(arg);
        return *this;
    }
    cScriptArgs& AddFloat(float afX)
    {
        cArg arg(eScriptArgType_Float);
        arg.mfFloat = afX;
        mvArgs.push_back(arg);
        return *this;
    }
    cScriptArgs& AddBool(bool abX)
    {
        cArg arg(eScriptArgType_Bool);
        arg.mbBool = abX;
        mvArgs.push_back(arg);
        return *this;
    }

    size_t GetNum() const
    {
        return mvArgs.size();
    }
    eScriptArgType GetType(size_t alIdx) const
    {
        return mvArgs[alIdx].mType;
    }
    const tString& GetString(size_t alIdx) const
    {
        return mvArgs[alIdx].msString;
    }
    int GetInt(size_t alIdx) const
    {
        return mvArgs[alIdx].mlInt;
    }
    float GetFloat(size_t alIdx) const
    {
        return mvArgs[alIdx].mfFloat;
    }
    bool GetBool(size_t alIdx) const
    {
        return mvArgs[alIdx].mbBool;
    }

    /**
     * Short text for the argument types, for example "sib", used to cache lookups.
     */
    tString GetSignature() const
    {
        tString sSig;
        for(size_t i = 0; i < mvArgs.size(); ++i)
        {
            switch(mvArgs[i].mType)
            {
            case eScriptArgType_String:
                sSig += 's';
                break;
            case eScriptArgType_Int:
                sSig += 'i';
                break;
            case eScriptArgType_Float:
                sSig += 'f';
                break;
            case eScriptArgType_Bool:
                sSig += 'b';
                break;
            }
        }
        return sSig;
    }

    /**
     * The call as a line of script code, for example Func("door", 1).
     * Quotes and backslashes in strings are escaped.
     */
    tString ToFuncLine(const tString& asFunc) const
    {
        tString sLine = asFunc + "(";
        for(size_t i = 0; i < mvArgs.size(); ++i)
        {
            if(i > 0)
            {
                sLine += ", ";
            }

            const cArg& arg = mvArgs[i];
            switch(arg.mType)
            {
            case eScriptArgType_String:
                sLine += '"';
                for(size_t c = 0; c < arg.msString.size(); ++c)
                {
                    char ch = arg.msString[c];
                    if(ch == '"' || ch == '\\')
                    {
                        sLine += '\\';
                    }
                    sLine += ch;
                }
                sLine += '"';
                break;
            case eScriptArgType_Int:
                sLine += cString::ToString(arg.mlInt);
                break;
            case eScriptArgType_Float:
                sLine += cString::ToString(arg.mfFloat);
                break;
            case eScriptArgType_Bool:
                sLine += arg.mbBool ? "true" : "false";
                break;
            }
        }
        sLine += ")";
        return sLine;
    }

private:
    class cArg
    {
    public:
        cArg(eScriptArgType aType) : mType(aType), mlInt(0), mfFloat(0), mbBool(false) {}

        eScriptArgType mType;
        tString msString;
        int mlInt;
        float mfFloat;
        bool mbBool;
    };

    std::vector<cArg> mvArgs;
};

class iScript : public iResourceBase
{
public:
    iScript(const tString& asName, const tWString& asFullPath) : iResourceBase(asName, asFullPath, 0) {}
    virtual ~iScript() {}

    bool Reload()
    {
        return false;
    }
    void Unload() {}
    void Destroy() {}

    virtual bool CreateFromFile(const tWString& asFile, tString *apCompileMessages = NULL) = 0;

    virtual int GetFuncHandle(const tString& asFunc) = 0;

    virtual void AddArg(const tString& asArg) = 0;

    /**
     * Runs a func in the script, for example "test(15)"
     * \param asFuncLine the line of code
     * \return true if everything was ok, else false
     */
    virtual bool Run(const tString& asFuncLine) = 0;
    virtual bool Run(int alHandle) = 0;
    virtual bool RunFuncString(const tString& asFuncName, tString& asStringArg0) = 0;
    virtual bool RunFuncFloat(const tString& asFuncName, float asFloatArg0) = 0;

    /**
     * Calls a function in the script by name, for callbacks.
     * The function is looked up once and called directly with the arguments. Functions
     * that only match through conversions or overloads not handled here (or names that
     * are not plain function names) are run as a line of code instead, as before.
     * \param abWarnIfMissing log a warning (once per name) when no such function exists
     * \return true if the function was run
     */
    virtual bool RunFunc(const tString& asFuncName, const cScriptArgs& aArgs, bool abWarnIfMissing = true) = 0;
};
};
#endif // HPL_SCRIPT_H
