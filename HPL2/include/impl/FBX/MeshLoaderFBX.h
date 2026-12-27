#ifndef HPL_MESH_LOADER_FBX_H
#define HPL_MESH_LOADER_FBX_H

#include "resources/MeshLoader.h"

namespace hpl
{

class cMeshLoaderMSH;

//----------------------------------------------------------

/**
 * Loads .fbx meshes and animations with ufbx (HPL2/depends/sources/ufbx). Used by the characters
 * and enemies of A Machine for Pigs. The .msh / .anm cache next to the .fbx is used if there is one.
 */
class cMeshLoaderFBX : public iMeshLoader
{
public:
    cMeshLoaderFBX(iLowLevelGraphics *apLowLevelGraphics, cMeshLoaderMSH *apMeshLoaderMSH, bool abLoadAndSaveMSHFormat);
    ~cMeshLoaderFBX();

    cMesh *LoadMesh(const tWString& asFile, tMeshLoadFlag aFlags);
    bool SaveMesh(cMesh* apMesh, const tWString& asFile)
    {
        return false;
    }

    cAnimation *LoadAnimation(const tWString& asFile);
    bool SaveAnimation(cAnimation* apAnimation, const tWString& asFile)
    {
        return false;
    }

private:
    cMeshLoaderMSH *mpMeshLoaderMSH;
    bool mbLoadAndSaveMSHFormat;
};

};
#endif // HPL_MESH_LOADER_FBX_H
