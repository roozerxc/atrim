#include "impl/XmlDocumentPugi.h"

#include "system/LowLevelSystem.h"
#include "system/Platform.h"
#include "system/String.h"

#include "impl/XmlPugi.h"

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

//-----------------------------------------------------------------------

void cXmlDocumentPugi::SaveToString(tString *apDestData)
{
    Xml::SaveString(mXmlDoc, apDestData);
}

//-----------------------------------------------------------------------

bool cXmlDocumentPugi::CreateFromString(const tString& asData)
{
    tString sOldName = GetValue();
    tString sErrorDesc;
    int lErrorRow = 0, lErrorCol = 0;
    bool bRet = Xml::LoadFromMemory(mXmlDoc, asData.c_str(), asData.size(), &sErrorDesc, &lErrorRow, &lErrorCol);
    if(bRet == false)
    {
        SaveErrorInfo(sErrorDesc, lErrorRow, lErrorCol);
    }

    OnParsed(bRet, sOldName);
    return bRet;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool cXmlDocumentPugi::LoadDataFromFile(const tWString& asPath)
{
    tString sOldName = GetValue();
    tString sErrorDesc;
    int lErrorRow = 0, lErrorCol = 0;
    bool bRet = Xml::LoadFile(mXmlDoc, asPath, &sErrorDesc, &lErrorRow, &lErrorCol);
    if(bRet == false)
    {
        SaveErrorInfo(sErrorDesc, lErrorRow, lErrorCol);
    }

    OnParsed(bRet, sOldName);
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
