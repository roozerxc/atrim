#include "impl/pugixml/XmlDocumentPugi.h"

#include "system/LowLevelSystem.h"
#include "system/LoadTimer.h"
#include "system/Platform.h"
#include "system/String.h"

#include "impl/pugixml/XmlPugi.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cXmlDocumentPugi::cXmlDocumentPugi(const tString &asName)
{
    mNode = mXmlDoc.append_child(asName.c_str());
}

cXmlDocumentPugi::~cXmlDocumentPugi()
{
    cLoadTimerScope loadTimer(eLoadTimer_Xml);

    //Would be freed anyway, done here to time it
    double dStartTime = cPlatform::GetApplicationTimeX();
    mXmlDoc.reset();
    mLoadTimes.mdFree += cPlatform::GetApplicationTimeX() - dStartTime;
}

//-----------------------------------------------------------------------

void cXmlDocumentPugi::SaveToString(tString *apDestData)
{
    Xml::SaveString(mXmlDoc, apDestData);
}

//-----------------------------------------------------------------------

bool cXmlDocumentPugi::CreateFromString(const tString& asData)
{
    cLoadTimerScope loadTimer(eLoadTimer_Xml);

    tString sOldName = GetValue();
    tString sErrorDesc;
    int lErrorRow = 0, lErrorCol = 0;
    double dStartTime = cPlatform::GetApplicationTimeX();
    bool bRet = Xml::LoadFromMemory(mXmlDoc, asData.c_str(), asData.size(), &sErrorDesc, &lErrorRow, &lErrorCol);
    if(bRet == false)
    {
        SaveErrorInfo(sErrorDesc, lErrorRow, lErrorCol);
    }

    OnParsed(bRet, sOldName);

    if(bRet)
    {
        ++mLoadTimes.mlDocuments;
    }
    mLoadTimes.mdParse += cPlatform::GetApplicationTimeX() - dStartTime;

    return bRet;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cXmlDocumentPugi::LoadDataFromFile(const tWString& asPath)
{
    cLoadTimerScope loadTimer(eLoadTimer_Xml);

    tString sOldName = GetValue();
    tString sErrorDesc;
    int lErrorRow = 0, lErrorCol = 0;
    double dStartTime = cPlatform::GetApplicationTimeX();
    bool bRet = Xml::LoadFile(mXmlDoc, asPath, &sErrorDesc, &lErrorRow, &lErrorCol);
    if(bRet == false)
    {
        SaveErrorInfo(sErrorDesc, lErrorRow, lErrorCol);
    }

    OnParsed(bRet, sOldName);

    if(bRet)
    {
        ++mLoadTimes.mlDocuments;
    }
    mLoadTimes.mdParse += cPlatform::GetApplicationTimeX() - dStartTime;

    return bRet;
}

//-----------------------------------------------------------------------

bool cXmlDocumentPugi::SaveDataToFile(const tWString& asPath)
{
    return Xml::SaveFile(mXmlDoc, asPath);
}

//-----------------------------------------------------------------------

void cXmlDocumentPugi::OnParsed(bool abSuccess, const tString& asOldName)
{
    //Failed parsing can leave half a tree, do not let anyone read that.
    if(abSuccess == false)
    {
        mXmlDoc.reset();
    }

    //There is always a root, so a document can be filled in by hand.
    mNode = Xml::FirstElem(mXmlDoc);
    if(!mNode)
    {
        mNode = mXmlDoc.append_child(asOldName.c_str());
    }
}

//-----------------------------------------------------------------------
}
