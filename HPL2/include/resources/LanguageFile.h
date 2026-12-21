#ifndef HPL_LANGUAGE_FILE_H
#define HPL_LANGUAGE_FILE_H

#include <map>
#include "system/SystemTypes.h"

namespace hpl
{

class cResources;

//--------------------------------

class cLanguageEntry
{
public:
    tWString mwsText;
    int mlFileIdx;    // Which added file the entry comes from, a lower index has higher priority
};

typedef std::map<tString, cLanguageEntry *> tLanguageEntryMap;
typedef tLanguageEntryMap::iterator tLanguageEntryMapIt;

//--------------------------------

class cLanguageCategory
{
public:
    ~cLanguageCategory()
    {
        STLMapDeleteAll(m_mapEntries);
    }

    tLanguageEntryMap m_mapEntries;
};

typedef std::map<tString, cLanguageCategory *> tLanguageCategoryMap;
typedef tLanguageCategoryMap::iterator tLanguageCategoryMapIt;

//--------------------------------

class cLanguageFile
{
public:
    cLanguageFile(cResources *apResources);
    ~cLanguageFile();

    bool AddFromFile(const tWString& asFile, bool abAddResourceDirs, const tWString& asAltPath = _W(""));

    const tWString &Translate(const tString& asCat, const tString& asName);

    /**
     * Gets a more specific version of an entry, or the normal entry if there is none. A variant from a file with
     * lower priority is skipped, so a fallback language or patch never replaces the text of the selected language or mod.
     */
    const tWString &TranslateVariant(const tString& asCat, const tString& asName, const tString& asVariantName);

    tLanguageCategoryMap *GetCategoryMap()
    {
        return &m_mapCategories;
    }

private:
    cLanguageEntry *GetEntry(const tString& asCat, const tString& asName);

    tLanguageCategoryMap m_mapCategories;
    int mlFileCount;
    tWString mwsEmpty;

    cResources *mpResources;
};

};
#endif // HPL_LANGUAGE_FILE_H
