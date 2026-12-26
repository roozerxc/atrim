//
// Script name clashes
//
// A script can have a function of its own with the name and parameters of a function the
// game has added since the script was made. AngelScript refuses to build it then. This
// finds these functions, and renames them (and the calls to them) to a name that starts
// with "ixi", so the script keeps using its own ones.
//

#ifndef SCRIPTNAMECLASH_H
#define SCRIPTNAMECLASH_H

#include <angelscript.h>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace hpl
{

class cScriptNameClash
{
public:
    void Clear();

    /**
     * Finds the functions of a script that clash with the functions registered in the engine.
     * \param avCode all sections of the script (the script itself and its includes)
     * \return false if there are none
     */
    bool Find(asIScriptEngine *apEngine, const std::vector<std::string>& avCode);

    /**
     * Renames the functions found, and the calls to them, in a piece of script.
     */
    void Rename(asIScriptEngine *apEngine, std::string& asCode) const;

    /**
     * The name that a function has in the renamed script, the same name if it was not renamed.
     * \param alParamNum number of parameters, -1 = any
     */
    std::string GetName(const std::string& asName, int alParamNum) const;

    bool IsEmpty() const
    {
        return m_mapFuncs.empty();
    }

    /**
     * The renamed functions as text for the log.
     */
    std::string ToString() const;

private:
    class cFunc
    {
    public:
        std::string msNewName;
        //Overloads with other parameter counts are left alone, they can be calls to the game
        std::set<int> m_setParamNums;
    };
    typedef std::map<std::string, cFunc> tFuncMap;

    tFuncMap m_mapFuncs;
    //Methods of the script's classes, inside a class these come before the functions
    std::set<std::string> m_setMethods;
};

};

#endif // SCRIPTNAMECLASH_H
