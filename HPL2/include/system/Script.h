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
    eScriptArgType_Object,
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
    /**
     * An object of a registered script type, for example AddObject("cEntity", &ref).
     * Matches parameters of that type passed by value or as &in. The object must stay alive
     * during the call. Calls with objects are never run as a line of code.
     */
    cScriptArgs& AddObject(const tString& asTypeName, void *apObject)
    {
        cArg arg(eScriptArgType_Object);
        arg.msString = asTypeName;
        arg.mpObject = apObject;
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
    const tString& GetObjectTypeName(size_t alIdx) const
    {
        return mvArgs[alIdx].msString;
    }
    void *GetObject(size_t alIdx) const
    {
        return mvArgs[alIdx].mpObject;
    }
    bool HasObjects() const
    {
        for(size_t i = 0; i < mvArgs.size(); ++i)
        {
            if(mvArgs[i].mType == eScriptArgType_Object)
            {
                return true;
            }
        }
        return false;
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
            case eScriptArgType_Object:
                sSig += "o:" + mvArgs[i].msString + ";";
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
            case eScriptArgType_Object:
                //Can not be written as code, see HasObjects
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
        cArg(eScriptArgType aType) : mType(aType), mlInt(0), mfFloat(0), mbBool(false), mpObject(NULL) {}

        eScriptArgType mType;
        tString msString;
        int mlInt;
        float mfFloat;
        bool mbBool;
        void *mpObject;
    };

    std::vector<cArg> mvArgs;
};

/**
 * An instance of a class declared in a script. Delete it with hplDelete before the
 * script it came from is destroyed.
 */
class iScriptObject
{
public:
    virtual ~iScriptObject() {}

    virtual const tString& GetClassName() = 0;

    /**
     * True if the class has a method with this name (any parameters).
     */
    virtual bool HasMethod(const tString& asName) = 0;

    /**
     * Calls a method with arguments that match exactly, as RunFunc does for direct calls.
     * Methods are never run as a line of code. A missing method is not an error.
     * \param apReturnBool set to the return value when the method returns bool
     * \return true if the method was run
     */
    virtual bool RunMethod(const tString& asName, const cScriptArgs& aArgs, bool *apReturnBool = NULL) = 0;

    /**
     * Looks a method up once for calls made often (every frame). The arguments only need
     * the right types here, the values are given to RunMethodHandle.
     * \return a handle, or -1 if there is no matching method
     */
    virtual int GetMethodHandle(const tString& asName, const cScriptArgs& aArgs) = 0;
    /**
     * Calls a method from GetMethodHandle, with arguments of the same types.
     */
    virtual bool RunMethodHandle(int alHandle, const cScriptArgs& aArgs, bool *apReturnBool = NULL) = 0;

    //Member variables, for saving
    virtual int GetVarNum() = 0;
    virtual tString GetVarName(int alIdx) = 0;
    /**
     * Declaration of the type, for example "int", "string" or "cVector3f".
     * Handles end in '@'.
     */
    virtual tString GetVarTypeName(int alIdx) = 0;
    /**
     * Address of the value: the object itself for object types (a CScriptString for 'string'),
     * the handle for handles.
     */
    virtual void *GetVarAddress(int alIdx) = 0;
};

//----------------------------------------------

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

    /**
     * Creates an instance of a class declared in the script, running its default constructor.
     * \return NULL if there is no such class or it can not be created
     */
    virtual iScriptObject *CreateObject(const tString& asClassName) = 0;
};
};
#endif // HPL_SCRIPT_H
