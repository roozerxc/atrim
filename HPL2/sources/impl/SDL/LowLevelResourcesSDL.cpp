#include "impl/SDL/LowLevelResourcesSDL.h"
#include "impl/Collada/MeshLoaderMSH.h"
#include "impl/Collada/MeshLoaderCollada.h"
#include "impl/FBX/MeshLoaderFBX.h"
#include "impl/pugixml/XmlDocumentPugi.h"
#include "impl/Devil/BitmapLoaderDevilDDS.h"
#include "impl/Devil/BitmapLoaderDevilMisc.h"

#include "system/String.h"

#include "resources/MeshLoaderHandler.h"
#include "resources/BitmapLoaderHandler.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLowLevelResourcesSDL::cLowLevelResourcesSDL(iLowLevelGraphics *apLowLevelGraphics)
{
    mpLowLevelGraphics = apLowLevelGraphics;
}

//-----------------------------------------------------------------------

cLowLevelResourcesSDL::~cLowLevelResourcesSDL()
{

}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHOD
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cLowLevelResourcesSDL::AddBitmapLoaders(cBitmapLoaderHandler* apHandler)
{
    apHandler->AddLoader(hplNew( cBitmapLoaderDevilDDS, ()));
    apHandler->AddLoader(hplNew( cBitmapLoaderDevilMisc, ()));
}

//-----------------------------------------------------------------------

void cLowLevelResourcesSDL::AddMeshLoaders(cMeshLoaderHandler* apHandler)
{
    cMeshLoaderMSH *pLoaderMSH = hplNew( cMeshLoaderMSH, (mpLowLevelGraphics));
    apHandler->AddLoader(pLoaderMSH);
    apHandler->AddLoader(hplNew( cMeshLoaderCollada, (mpLowLevelGraphics, pLoaderMSH, true)));
    apHandler->AddLoader(hplNew( cMeshLoaderFBX, (mpLowLevelGraphics, pLoaderMSH, true)));
}

//-----------------------------------------------------------------------

iXmlDocument *cLowLevelResourcesSDL::CreateXmlDocument(const tString& asName)
{
    return hplNew( cXmlDocumentPugi, (asName) );
}

//-----------------------------------------------------------------------

}
