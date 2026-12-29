#ifndef HPL_XML_PACK_H
#define HPL_XML_PACK_H

#include "system/SystemTypes.h"

namespace hpl
{

class cFileSearcher;

/**
 * Loading a map reads hundreds of tiny .ent, .mat, .ps and .snt files. When they are not in memory yet,
 * nearly all of that time is the disk looking for them. So the text of the files a map used is saved
 * in one file, the pack, that is read at once the next time.
 *
 * - A file is only taken from the pack if its date and size are the same as when it was packed. These come
 *   from the folder listing made at the start (see cFileSearcher), so the check needs no disk access.
 * - If a file was loaded before since the start, it can have been edited meanwhile. So its current date and
 *   size are checked too, which does not open the file.
 * - Everything that is not in the pack is read normally and added to it.
 *
 * Only for the main thread.
 */
class cXmlPack
{
public:
    /**
     * \param asFolder Where the packs are saved, created when needed. "" turns packs off.
     */
    static void SetFolder(const tWString& asFolder);

    /**
     * Starts to use the pack of a map. It is read when the first file is needed.
     * \param asMapFile As passed to cScene::LoadWorld
     */
    static void Begin(cFileSearcher *apFileSearcher, const tString& asMapFile);
    /**
     * Saves the pack if files were added or changed, and frees it.
     */
    static void End();

    /**
     * Gets a file from the pack. The data is valid until the next call to any function here.
     * \return false if the file has to be read from disk
     */
    static bool GetFile(const tWString& asPath, const char *&apData, size_t &alSize);
    /**
     * Must be called for files that were read from disk, does nothing for those that are not packed.
     */
    static void AddFile(const tWString& asPath, const char *apData, size_t alSize);
};

//---------------------------------------------

class cXmlPackScope
{
public:
    cXmlPackScope(cFileSearcher *apFileSearcher, const tString& asMapFile)
    {
        cXmlPack::Begin(apFileSearcher, asMapFile);
    }
    ~cXmlPackScope()
    {
        cXmlPack::End();
    }
};

};
#endif // HPL_XML_PACK_H
