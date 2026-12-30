#include "resources/XmlDocument.h"

#include "impl/pugixml/XmlPugi.h"
#include "system/LowLevelSystem.h"
#include "system/String.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// ELEMENT
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static void UnspecifiedBoolTrue(cXmlElement ***)
{
}

cXmlElement::operator cXmlElement::tUnspecifiedBool() const
{
    return mNode.empty() ? NULL : UnspecifiedBoolTrue;
}

//-----------------------------------------------------------------------

cXmlElement cXmlElement::GetFirstElement() const
{
    return cXmlElement(Xml::FirstElem(mNode));
}

cXmlElement cXmlElement::GetFirstElement(const tString& asName) const
{
    return cXmlElement(Xml::FirstElem(mNode, asName.c_str()));
}

cXmlElement cXmlElement::CreateChildElement(const tString& asName)
{
    return cXmlElement(Xml::AddElem(mNode, asName.c_str()));
}

//-----------------------------------------------------------------------

cXmlNodeListIterator cXmlElement::GetChildIterator() const
{
    return cXmlNodeListIterator(mNode);
}

cXmlNodeListIterator::cXmlNodeListIterator(const pugi::xml_node& aParent) : mNext(Xml::FirstElem(aParent))
{
}

cXmlElement cXmlNodeListIterator::Next()
{
    cXmlElement elem(mNext);
    mNext = Xml::NextElem(mNext);
    return elem;
}

//-----------------------------------------------------------------------

pugi::xml_attribute cXmlElement::FindAttribute(const tString& asName) const
{
    //Backwards: if a file has the same attribute twice, the last one is used.
    pugi::xml_attribute attr = mNode.last_attribute();
    while(attr && asName != attr.name())
    {
        attr = attr.previous_attribute();
    }
    return attr;
}

const char *cXmlElement::GetAttribute(const tString& asName) const
{
    pugi::xml_attribute attr = FindAttribute(asName);
    return attr ? attr.value() : NULL;
}

//-----------------------------------------------------------------------

tString cXmlElement::GetAttributeString(const tString& asName, const tString& asDefault) const
{
    const char *pString = GetAttribute(asName);
    if(pString)
    {
        return pString;
    }
    else
    {
        return asDefault;
    }
}

float cXmlElement::GetAttributeFloat(const tString& asName, float afDefault) const
{
    const char *pString = GetAttribute(asName);
    return cString::ToFloat(pString, afDefault);
}
int cXmlElement::GetAttributeInt(const tString& asName, int alDefault) const
{
    const char *pString = GetAttribute(asName);
    return cString::ToInt(pString, alDefault);
}
bool cXmlElement::GetAttributeBool(const tString& asName, bool abDefault) const
{
    const char *pString = GetAttribute(asName);
    return cString::ToBool(pString, abDefault);
}
cVector2f cXmlElement::GetAttributeVector2f(const tString& asName, const cVector2f& avDefault) const
{
    const char *pString = GetAttribute(asName);
    return cString::ToVector2f(pString, avDefault);

}
cVector3f cXmlElement::GetAttributeVector3f(const tString& asName, const cVector3f& avDefault) const
{
    const char *pString = GetAttribute(asName);
    return cString::ToVector3f(pString, avDefault);
}
cColor cXmlElement::GetAttributeColor(const tString& asName, const cColor& aDefault) const
{
    const char *pString = GetAttribute(asName);
    return cString::ToColor(pString, aDefault);
}

//-----------------------------------------------------------------------

void cXmlElement::SetAttribute(const tString& asName, const char* asVal)
{
    pugi::xml_attribute attr = FindAttribute(asName);
    if(!attr)
    {
        attr = mNode.append_attribute(asName.c_str());
    }
    attr.set_value(asVal);
}

//-----------------------------------------------------------------------

static char gvTempStringBuffer[512];

void cXmlElement::SetAttributeString(const tString& asName, const tString& asVal)
{
    SetAttribute(asName, asVal.c_str());
}
void cXmlElement::SetAttributeFloat(const tString& asName, float afVal)
{
    snprintf(gvTempStringBuffer, sizeof(gvTempStringBuffer), "%g", afVal);
    SetAttribute(asName, gvTempStringBuffer);
}
void cXmlElement::SetAttributeInt(const tString& asName, int alVal)
{
    snprintf(gvTempStringBuffer, sizeof(gvTempStringBuffer), "%d", alVal);
    SetAttribute(asName, gvTempStringBuffer);
}
void cXmlElement::SetAttributeBool(const tString& asName, bool abVal)
{
    SetAttribute(asName, abVal ? "true" : "false");
}
void cXmlElement::SetAttributeVector2f(const tString& asName, const cVector2f& avVal)
{
    SetAttribute(asName, avVal.ToFileString().c_str());
}
void cXmlElement::SetAttributeVector3f(const tString& asName, const cVector3f& avVal)
{
    SetAttribute(asName, avVal.ToFileString().c_str());
}
void cXmlElement::SetAttributeColor(const tString& asName, const cColor& aVal)
{
    SetAttribute(asName, aVal.ToFileString().c_str());
}

//-----------------------------------------------------------------------


//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cXmlLoadTimes iXmlDocument::mLoadTimes;

iXmlDocument::iXmlDocument()
{
    msFile = _W("");
}

iXmlDocument::~iXmlDocument()
{
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

bool iXmlDocument::CreateFromFile(const tWString& asPath)
{
    bool bRet = LoadDataFromFile(asPath);
    if(bRet == false)
    {
        Log("Failed parsing of XML document %s in line %d, column %d: %s\n", cString::To8Char(asPath).c_str(),
            mlErrorRow, mlErrorCol, msErrorDesc.c_str());
    }

    msFile = asPath;

    return bRet;
}

//-----------------------------------------------------------------------

bool iXmlDocument::Save()
{
    return SaveToFile(msFile);
}

bool iXmlDocument::SaveToFile(const tWString& asPath)
{
    return SaveDataToFile(asPath);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PRIVATE METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


//-----------------------------------------------------------------------
}
