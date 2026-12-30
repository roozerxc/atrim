#ifndef HPL_XML_DOCUMENT_PUGI_H
#define HPL_XML_DOCUMENT_PUGI_H

#include "resources/XmlDocument.h"

namespace hpl
{

//cXmlDocument backend using pugixml (was TinyXML, cXmlDocumentTiny).
//Keeps the parsed tree, which every cXmlElement of the document points into.
class cXmlDocumentPugi : public iXmlDocument
{
public:
    cXmlDocumentPugi(const tString &asName);
    ~cXmlDocumentPugi();

    void SaveToString(tString *apDestData);
    bool CreateFromString(const tString& asData);

private:
    bool LoadDataFromFile(const tWString& asPath);
    bool SaveDataToFile(const tWString& asPath);

    //Points the document at the root of what was just parsed
    void OnParsed(bool abSuccess, const tString& asOldName);

    pugi::xml_document mXmlDoc;
};

};
#endif // HPL_XML_DOCUMENT_PUGI_H
