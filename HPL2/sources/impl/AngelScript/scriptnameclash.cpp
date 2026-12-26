#include "impl/AngelScript/scriptnameclash.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// PARSING
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

namespace
{

class cToken
{
public:
    cToken(size_t alPos, const std::string& asText, bool abIdentifier)
        : mlPos(alPos), msText(asText), mbIdentifier(abIdentifier) {}

    size_t mlPos;
    std::string msText;
    bool mbIdentifier;
};

typedef std::vector<cToken> tTokenVec;

enum eNameUse
{
    eNameUse_Function,    //A global function with a body
    eNameUse_Method,      //A method in a class or interface
    eNameUse_Call,
};

//A name followed by parentheses
class cNameUse
{
public:
    eNameUse mType;
    size_t mlToken;
    //The parameter types without const, references and names, or the number of arguments of a call
    std::vector<std::string> mvParams;
    int mlParamNum;
    //A call inside a class, that could be to a method
    bool mbMaybeMethod;
};

typedef std::vector<cNameUse> tNameUseVec;

}

//-----------------------------------------------------------------------

static void GetTokens(asIScriptEngine *apEngine, const std::string& asCode, tTokenVec& avTokens)
{
    size_t lPos = 0;
    while(lPos < asCode.size())
    {
        int lLen = 0;
        asETokenClass type = apEngine->ParseToken(&asCode[lPos], asCode.size() - lPos, &lLen);
        if(lLen <= 0)
        {
            lLen = 1;
        }

        if(type != asTC_WHITESPACE && type != asTC_COMMENT)
        {
            avTokens.push_back(cToken(lPos, asCode.substr(lPos, (size_t)lLen), type == asTC_IDENTIFIER));
        }
        lPos += (size_t)lLen;
    }
}

//-----------------------------------------------------------------------

//"const string &in asName" -> "string". Functions that only differ in what is left out here
//either can not both exist, or every call to them is ambiguous.
static std::string GetParamType(const tTokenVec& avTokens, size_t alStart, size_t alEnd)
{
    std::string sType;
    for(size_t i = alStart; i < alEnd; ++i)
    {
        const std::string& sText = avTokens[i].msText;
        if(sText == "const" || sText == "&" || sText == "@" || sText == "in" || sText == "out" || sText == "inout")
        {
            continue;
        }

        if(sType.empty())
        {
            sType = sText;
            if(sType == "int32")
            {
                sType = "int";
            }
            else if(sType == "uint32")
            {
                sType = "uint";
            }
        }
        else if(sText == "[" || sText == "]")
        {
            sType += sText;
        }
        else
        {
            //The name of the parameter
            break;
        }
    }
    return sType;
}

//-----------------------------------------------------------------------

//Reads what is between the parentheses. alOpen is the first one, returns the last one or 0 if it is missing.
static size_t GetParams(const tTokenVec& avTokens, size_t alOpen, cNameUse& aUse)
{
    int lLevel = 0;
    size_t lStart = alOpen + 1;
    for(size_t i = alOpen; i < avTokens.size(); ++i)
    {
        const std::string& sText = avTokens[i].msText;
        if(sText == "(" || sText == "[" || sText == "{")
        {
            ++lLevel;
        }
        else if(sText == ")" || sText == "]" || sText == "}")
        {
            --lLevel;
            if(lLevel == 0)
            {
                //Nothing between the parentheses, or only "void", means no parameters
                bool bNone = i == alOpen + 1 || (i == alOpen + 2 && avTokens[alOpen + 1].msText == "void");
                if(bNone == false)
                {
                    aUse.mvParams.push_back(GetParamType(avTokens, lStart, i));
                }
                aUse.mlParamNum = (int)aUse.mvParams.size();
                return i;
            }
        }
        else if(sText == "," && lLevel == 1)
        {
            aUse.mvParams.push_back(GetParamType(avTokens, lStart, i));
            lStart = i + 1;
        }
    }
    return 0;
}

//-----------------------------------------------------------------------

static void GetNameUses(const tTokenVec& avTokens, tNameUseVec& avUses)
{
    int lDepth = 0;
    bool bInClass = false;

    for(size_t i = 0; i < avTokens.size(); ++i)
    {
        const std::string& sText = avTokens[i].msText;

        ////////////////////////
        // Keep track of where this is
        if(sText == "{")
        {
            ++lDepth;
            continue;
        }
        if(sText == "}" || (sText == ";" && lDepth == 0))
        {
            if(sText == "}" && lDepth > 0)
            {
                --lDepth;
            }
            if(lDepth == 0)
            {
                bInClass = false;
            }
            continue;
        }
        if(lDepth == 0 && (sText == "class" || sText == "interface"))
        {
            bInClass = true;
        }

        ////////////////////////
        // A name with parentheses after it?
        if(avTokens[i].mbIdentifier == false || i + 1 >= avTokens.size() || avTokens[i + 1].msText != "(")
        {
            continue;
        }

        cNameUse use;
        use.mlToken = i;
        use.mlParamNum = 0;
        use.mbMaybeMethod = false;
        size_t lClose = GetParams(avTokens, i + 1, use);
        if(lClose == 0)
        {
            continue;
        }

        if(bInClass && lDepth == 1)
        {
            use.mType = eNameUse_Method;
        }
        else if(lDepth == 0 && lClose + 1 < avTokens.size() && avTokens[lClose + 1].msText == "{")
        {
            use.mType = eNameUse_Function;
        }
        else
        {
            if(i > 0)
            {
                const cToken& prev = avTokens[i - 1];
                //A method of an object, or a variable ("cVector3f vPos(0, 1, 0)")
                if(prev.msText == "." || prev.msText == "]" || prev.mbIdentifier)
                {
                    continue;
                }
                use.mbMaybeMethod = bInClass && prev.msText != "::";
            }
            use.mType = eNameUse_Call;
        }
        avUses.push_back(use);
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cScriptNameClash::Clear()
{
    m_mapFuncs.clear();
    m_setMethods.clear();
}

//-----------------------------------------------------------------------

bool cScriptNameClash::Find(asIScriptEngine *apEngine, const std::vector<std::string>& avCode)
{
    typedef std::multimap<std::string, std::vector<std::string> > tParamsMap;
    typedef std::set<std::string> tNameSet;

    Clear();

    ////////////////////////
    // The functions of the script
    tParamsMap mapScriptFuncs;
    tNameSet setNames;
    for(size_t i = 0; i < avCode.size(); ++i)
    {
        tTokenVec vTokens;
        GetTokens(apEngine, avCode[i], vTokens);
        for(size_t j = 0; j < vTokens.size(); ++j)
        {
            if(vTokens[j].mbIdentifier)
            {
                setNames.insert(vTokens[j].msText);
            }
        }

        tNameUseVec vUses;
        GetNameUses(vTokens, vUses);
        for(size_t j = 0; j < vUses.size(); ++j)
        {
            const std::string& sName = vTokens[vUses[j].mlToken].msText;
            if(vUses[j].mType == eNameUse_Function)
            {
                mapScriptFuncs.insert(tParamsMap::value_type(sName, vUses[j].mvParams));
            }
            else if(vUses[j].mType == eNameUse_Method)
            {
                m_setMethods.insert(sName);
            }
        }
    }

    ////////////////////////
    // Compare with the functions of the game
    for(int i = 0; i < apEngine->GetGlobalFunctionCount(); ++i)
    {
        asIScriptFunction *pFunc = apEngine->GetFunctionDescriptorById(apEngine->GetGlobalFunctionIdByIndex(i));
        if(pFunc == NULL || pFunc->GetName() == NULL)
        {
            continue;
        }

        const std::string sName = pFunc->GetName();
        setNames.insert(sName);

        std::pair<tParamsMap::iterator, tParamsMap::iterator> range = mapScriptFuncs.equal_range(sName);
        if(range.first == range.second)
        {
            continue;
        }

        const char *pDecl = pFunc->GetDeclaration();
        tTokenVec vTokens;
        GetTokens(apEngine, pDecl ? pDecl : "", vTokens);
        for(size_t j = 0; j + 1 < vTokens.size(); ++j)
        {
            if(vTokens[j].msText != sName || vTokens[j + 1].msText != "(")
            {
                continue;
            }

            cNameUse decl;
            if(GetParams(vTokens, j + 1, decl) == 0)
            {
                break;
            }
            for(tParamsMap::iterator it = range.first; it != range.second; ++it)
            {
                if(it->second == decl.mvParams)
                {
                    m_mapFuncs[sName].m_setParamNums.insert((int)decl.mvParams.size());
                }
            }
            break;
        }
    }

    ////////////////////////
    // Pick names that are not used by anything
    for(tFuncMap::iterator it = m_mapFuncs.begin(); it != m_mapFuncs.end(); ++it)
    {
        std::string sNewName = "ixi" + it->first;
        while(setNames.find(sNewName) != setNames.end())
        {
            sNewName = "ixi" + sNewName;
        }
        setNames.insert(sNewName);
        it->second.msNewName = sNewName;
    }

    return m_mapFuncs.empty() == false;
}

//-----------------------------------------------------------------------

void cScriptNameClash::Rename(asIScriptEngine *apEngine, std::string& asCode) const
{
    if(m_mapFuncs.empty())
    {
        return;
    }

    tTokenVec vTokens;
    GetTokens(apEngine, asCode, vTokens);
    tNameUseVec vUses;
    GetNameUses(vTokens, vUses);

    //From the end, so the positions before it stay right
    for(size_t i = vUses.size(); i > 0; --i)
    {
        const cNameUse& use = vUses[i - 1];
        const cToken& token = vTokens[use.mlToken];
        if(use.mType == eNameUse_Method)
        {
            continue;
        }
        if(use.mbMaybeMethod && m_setMethods.find(token.msText) != m_setMethods.end())
        {
            continue;
        }

        std::string sNewName = GetName(token.msText, use.mlParamNum);
        if(sNewName != token.msText)
        {
            asCode.replace(token.mlPos, token.msText.size(), sNewName);
        }
    }
}

//-----------------------------------------------------------------------

std::string cScriptNameClash::GetName(const std::string& asName, int alParamNum) const
{
    tFuncMap::const_iterator it = m_mapFuncs.find(asName);
    if(it == m_mapFuncs.end())
    {
        return asName;
    }

    const std::set<int>& setNums = it->second.m_setParamNums;
    if(alParamNum >= 0 && setNums.find(alParamNum) == setNums.end())
    {
        return asName;
    }
    return it->second.msNewName;
}

//-----------------------------------------------------------------------

std::string cScriptNameClash::ToString() const
{
    std::string sText;
    for(tFuncMap::const_iterator it = m_mapFuncs.begin(); it != m_mapFuncs.end(); ++it)
    {
        if(sText != "")
        {
            sText += ", ";
        }
        sText += "'" + it->first + "' to '" + it->second.msNewName + "'";
    }
    return sText;
}

//-----------------------------------------------------------------------

}
