#ifndef HPL_SOUND_ENTITY_MANAGER_H
#define HPL_SOUND_ENTITY_MANAGER_H

#include "resources/ResourceManager.h"

#include <set>

namespace hpl
{

class cSound;
class cResources;
class cSoundEntityData;

class cSoundEntityManager : public iResourceManager
{
public:
    cSoundEntityManager(cSound* apSound, cResources *apResources);
    ~cSoundEntityManager();

    void Preload(const tString& asFile);
    //Only the .snt file, not the sounds in it. False if it is missing or broken.
    bool PreloadFile(const tString& asFile);
    //Adds the names of the sounds in the .snt file, none if it is missing or streamed.
    void AddSampleNames(const tString& asFile, std::set<tString>& a_setNames);

    cSoundEntityData *CreateSoundEntity(const tString& asName);

    void Destroy(iResourceBase* apResource);
    void Unload(iResourceBase* apResource);

    //Names of the files used since the last clear, for preloading.
    const std::set<tString>& GetUsedFiles()
    {
        return msetUsedFiles;
    }
    void ClearUsedFiles()
    {
        msetUsedFiles.clear();
    }

private:
    cSoundEntityData *LoadSoundEntity(const tString& asName);

    std::set<tString> msetUsedFiles;

    cSound *mpSound;
    cResources *mpResources;
};

};
#endif // HPL_SOUND_ENTITY_MANAGER_H
