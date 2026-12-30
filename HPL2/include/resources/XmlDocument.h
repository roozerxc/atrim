#ifndef HPL_XML_DOCUMENT_H
#define HPL_XML_DOCUMENT_H

#include "system/SystemTypes.h"
#include "graphics/GraphicsTypes.h"
#include "math/MathTypes.h"

#include "impl/pugixml/pugixml.hpp"

namespace hpl
{

//-------------------------------------

class cXmlNodeListIterator;

/**
 * Handle to an element in a parsed document. It reads and writes the pugixml tree
 * directly, nothing is copied out of it, so pass it by value.
 * Only valid as long as the iXmlDocument it came from.
 *
 * It is used like a pointer: "->" calls a method and an element that was not found
 * tests as false / == NULL. Calling a getter on such an element gives the default.
 */
class cXmlElement
{
public:
    typedef void (*tUnspecifiedBool)(cXmlElement ***);

    cXmlElement() {}
    explicit cXmlElement(const pugi::xml_node& aNode) : mNode(aNode) {}

    cXmlElement *operator->()
    {
        return this;
    }

    //Not a plain bool, so an element can not be used as a number by mistake.
    operator tUnspecifiedBool() const;

    //By value: comparing a const char* with a string literal would compare pointers.
    tString GetValue() const
    {
        return mNode.name();
    }
    void SetValue(const tString& asValue)
    {
        mNode.set_name(asValue.c_str());
    }

    cXmlElement GetFirstElement() const;
    cXmlElement GetFirstElement(const tString& asName) const;
    cXmlElement CreateChildElement(const tString& asName = "");

    cXmlNodeListIterator GetChildIterator() const;

    //NULL if the attribute does not exist
    const char *GetAttribute(const tString& asName) const;

    tString GetAttributeString(const tString& asName, const tString& asDefault = "") const;
    float GetAttributeFloat(const tString& asName, float afDefault = 0) const;
    int GetAttributeInt(const tString& asName, int alDefault = 0) const;
    bool GetAttributeBool(const tString& asName, bool abDefault = false) const;
    cVector2f GetAttributeVector2f(const tString& asName, const cVector2f& avDefault = 0) const;
    cVector3f GetAttributeVector3f(const tString& asName, const cVector3f& avDefault = 0) const;
    cColor GetAttributeColor(const tString& asName, const cColor& aDefault = cColor(0, 0)) const;

    void SetAttribute(const tString& asName, const char* asVal);

    void SetAttributeString(const tString& asName, const tString& asVal);
    void SetAttributeFloat(const tString& asName, float afVal);
    void SetAttributeInt(const tString& asName, int alVal);
    void SetAttributeBool(const tString& asName, bool abVal);
    void SetAttributeVector2f(const tString& asName, const cVector2f& avVal);
    void SetAttributeVector3f(const tString& asName, const cVector3f& avVal);
    void SetAttributeColor(const tString& asName, const cColor& aVal);

protected:
    pugi::xml_node mNode;

private:
    pugi::xml_attribute FindAttribute(const tString& asName) const;

    //Not implemented: would otherwise compile and compare the bool conversions.
    bool operator==(const cXmlElement&) const;
    bool operator!=(const cXmlElement&) const;
};

//-------------------------------------

//Time spent on XML documents, in seconds. Only used from the main thread.
class cXmlLoadTimes
{
public:
    cXmlLoadTimes() : mlDocuments(0), mdParse(0), mdFree(0) {}

    int mlDocuments;
    double mdParse; //Read the file and parse it
    double mdFree;  //Free the parsed data
};

//-------------------------------------

//Goes through the child elements, text is skipped.
class cXmlNodeListIterator
{
public:
    explicit cXmlNodeListIterator(const pugi::xml_node& aParent);

    bool HasNext() const
    {
        return !mNext.empty();
    }
    cXmlElement Next();

private:
    pugi::xml_node mNext;
};

//-------------------------------------

//The document is also the handle to its root element.
class iXmlDocument : public cXmlElement
{
public:
    static void ResetLoadTimes()
    {
        mLoadTimes = cXmlLoadTimes();
    }
    static const cXmlLoadTimes& GetLoadTimes()
    {
        return mLoadTimes;
    }

    iXmlDocument();
    virtual ~iXmlDocument();

    void SetPath(const tWString& asPath)
    {
        msFile = asPath;
    }
    const tWString &GetPath()
    {
        return msFile;
    }

    bool CreateFromFile(const tWString& asPath);
    bool Save();
    bool SaveToFile(const tWString& asPath);

    const tString &GetErrorDesc()
    {
        return msErrorDesc;
    }
    int GetErrorRow()
    {
        return mlErrorRow;
    }
    int GetErrorCol()
    {
        return mlErrorCol;
    }

    virtual void SaveToString(tString *apDestData) = 0;
    virtual bool CreateFromString(const tString& asData) = 0;

protected:
    void SaveErrorInfo(const tString& asDesc, int alRow, int alCol)
    {
        msErrorDesc = asDesc;
        mlErrorRow = alRow;
        mlErrorCol = alCol;
    }

    static cXmlLoadTimes mLoadTimes;

private:
    virtual bool LoadDataFromFile(const tWString& asPath) = 0;
    virtual bool SaveDataToFile(const tWString& asPath) = 0;

    //A copy would point into the tree of the original
    iXmlDocument(const iXmlDocument&);
    iXmlDocument& operator=(const iXmlDocument&);

    tWString msFile;

    tString msErrorDesc;
    int        mlErrorRow;
    int        mlErrorCol;
};

};
#endif // HPL_XML_DOCUMENT_H
