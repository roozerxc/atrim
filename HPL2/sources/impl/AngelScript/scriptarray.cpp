#include "impl/AngelScript/scriptarray.h"
#include "impl/AngelScript/scriptstring.h"
#include "system/LowLevelSystem.h"
#include <algorithm>
#include <functional>
#include <string>
#include <vector>
#include <string.h>

namespace hpl
{

//-----------------------------------------------------------------------

#define kArrayDecl "_builtin_array_<T>"

static asIScriptArray *GetSelf(asIScriptGeneric *apGen)
{
    return static_cast<asIScriptArray*>(apGen->GetObject());
}

static void SetScriptException(const char *asMessage)
{
    asIScriptContext *pContext = asGetActiveContext();
    if(pContext)
    {
        pContext->SetException(asMessage);
    }
}

//-----------------------------------------------------------------------

static bool IsHandleType(int alTypeId)
{
    return (alTypeId & asTYPEID_OBJHANDLE) != 0;
}

static bool IsObjectType(int alTypeId)
{
    return IsHandleType(alTypeId) == false && (alTypeId & asTYPEID_MASK_OBJECT) != 0;
}

static bool IsStringType(asIScriptArray *apArray)
{
    return apArray->GetElementTypeId() == apArray->GetEngine()->GetTypeIdByDecl("string");
}

static const std::string &GetStringElement(asIScriptArray *apArray, asUINT alIdx)
{
    return static_cast<CScriptString*>(apArray->GetElementPointer(alIdx))->buffer;
}

//-----------------------------------------------------------------------

//For objects the element pointer is the object itself, for everything else it is the place the value is kept in
static void SetElement(asIScriptArray *apArray, asUINT alIdx, void *apValue)
{
    asIScriptEngine *pEngine = apArray->GetEngine();
    int lTypeId = apArray->GetElementTypeId();
    void *pElement = apArray->GetElementPointer(alIdx);

    if(IsObjectType(lTypeId))
    {
        pEngine->CopyScriptObject(pElement, apValue, lTypeId);
    }
    else if(IsHandleType(lTypeId))
    {
        void *pOld = *static_cast<void**>(pElement);
        void *pNew = *static_cast<void**>(apValue);
        if(pNew)
        {
            pEngine->AddRefScriptObject(pNew, lTypeId);
        }
        *static_cast<void**>(pElement) = pNew;
        if(pOld)
        {
            pEngine->ReleaseScriptObject(pOld, lTypeId);
        }
    }
    else
    {
        memcpy(pElement, apValue, pEngine->GetSizeOfPrimitiveType(lTypeId));
    }
}

//-----------------------------------------------------------------------

static void InsertElement(asIScriptArray *apArray, asUINT alIdx, void *apValue)
{
    asUINT lCount = apArray->GetElementCount();
    if(alIdx > lCount)
    {
        SetScriptException("Index out of bounds");
        return;
    }

    //The value can be an element of this same array, which moves below, so work on a copy
    asIScriptEngine *pEngine = apArray->GetEngine();
    int lTypeId = apArray->GetElementTypeId();
    const bool bObject = IsObjectType(lTypeId);
    const bool bHandle = IsHandleType(lTypeId);

    void *pObjectCopy = NULL;
    asQWORD lValueCopy = 0;
    void *pValue = &lValueCopy;
    if(bObject)
    {
        pObjectCopy = pEngine->CreateScriptObjectCopy(apValue, lTypeId);
        if(pObjectCopy == NULL)
        {
            return;
        }
        pValue = pObjectCopy;
    }
    else
    {
        memcpy(&lValueCopy, apValue, bHandle ? sizeof(void*) : (size_t)pEngine->GetSizeOfPrimitiveType(lTypeId));
        if(bHandle && *static_cast<void**>(pValue))
        {
            pEngine->AddRefScriptObject(*static_cast<void**>(pValue), lTypeId);
        }
    }

    apArray->Resize(lCount + 1);

    //The array stays as it was if the new size is too large
    if(apArray->GetElementCount() == lCount + 1)
    {
        for(asUINT i = lCount; i > alIdx; --i)
        {
            SetElement(apArray, i, apArray->GetElementPointer(i - 1));
        }
        SetElement(apArray, alIdx, pValue);
    }

    if(bObject)
    {
        pEngine->ReleaseScriptObject(pObjectCopy, lTypeId);
    }
    else if(bHandle && *static_cast<void**>(pValue))
    {
        pEngine->ReleaseScriptObject(*static_cast<void**>(pValue), lTypeId);
    }
}

//-----------------------------------------------------------------------

static void RemoveElement(asIScriptArray *apArray, asUINT alIdx)
{
    asUINT lCount = apArray->GetElementCount();
    if(alIdx >= lCount)
    {
        SetScriptException("Index out of bounds");
        return;
    }

    for(asUINT i = alIdx; i + 1 < lCount; ++i)
    {
        SetElement(apArray, i, apArray->GetElementPointer(i + 1));
    }
    apArray->Resize(lCount - 1);
}

//-----------------------------------------------------------------------

static int FindElement(asIScriptArray *apArray, asUINT alStart, void *apValue)
{
    const int lTypeId = apArray->GetElementTypeId();
    const asUINT lCount = apArray->GetElementCount();

    if(IsStringType(apArray))
    {
        const std::string& sValue = static_cast<CScriptString*>(apValue)->buffer;
        for(asUINT i = alStart; i < lCount; ++i)
        {
            if(GetStringElement(apArray, i) == sValue)
            {
                return (int)i;
            }
        }
        return -1;
    }

    if(IsObjectType(lTypeId))
    {
        SetScriptException("find() only works on arrays of strings, numbers and handles");
        return -1;
    }

    for(asUINT i = alStart; i < lCount; ++i)
    {
        void *pElement = apArray->GetElementPointer(i);
        bool bEqual;
        //Compared as numbers, 0.0 and -0.0 are equal but not the same bytes
        if(lTypeId == asTYPEID_FLOAT)
        {
            bEqual = *static_cast<float*>(pElement) == *static_cast<float*>(apValue);
        }
        else if(lTypeId == asTYPEID_DOUBLE)
        {
            bEqual = *static_cast<double*>(pElement) == *static_cast<double*>(apValue);
        }
        else
        {
            size_t lSize = IsHandleType(lTypeId) ? sizeof(void*) : (size_t)apArray->GetEngine()->GetSizeOfPrimitiveType(lTypeId);
            bEqual = memcmp(pElement, apValue, lSize) == 0;
        }
        if(bEqual)
        {
            return (int)i;
        }
    }
    return -1;
}

//-----------------------------------------------------------------------

template<class T>
static void SortValues(void *apFirst, asUINT alCount, bool abAscending)
{
    T *pFirst = static_cast<T*>(apFirst);
    if(abAscending)
    {
        std::sort(pFirst, pFirst + alCount, std::less<T>());
    }
    else
    {
        std::sort(pFirst, pFirst + alCount, std::greater<T>());
    }
}

static void SortElements(asIScriptArray *apArray, asUINT alStart, asUINT alCount, bool abAscending)
{
    const asUINT lSize = apArray->GetElementCount();
    if(alStart > lSize || alCount > lSize - alStart)
    {
        SetScriptException("Index out of bounds");
        return;
    }
    if(alCount < 2)
    {
        return;
    }

    if(IsStringType(apArray))
    {
        std::vector<std::string> vStrings;
        vStrings.reserve(alCount);
        for(asUINT i = 0; i < alCount; ++i)
        {
            vStrings.push_back(GetStringElement(apArray, alStart + i));
        }
        SortValues<std::string>(&vStrings[0], alCount, abAscending);
        for(asUINT i = 0; i < alCount; ++i)
        {
            static_cast<CScriptString*>(apArray->GetElementPointer(alStart + i))->buffer = vStrings[i];
        }
        return;
    }

    //Numbers are kept one after the other
    void *pFirst = apArray->GetElementPointer(alStart);
    switch(apArray->GetElementTypeId())
    {
    case asTYPEID_INT8:
        SortValues<signed char>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_INT16:
        SortValues<short>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_INT32:
        SortValues<int>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_INT64:
        SortValues<asINT64>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_UINT8:
        SortValues<asBYTE>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_UINT16:
        SortValues<asWORD>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_UINT32:
        SortValues<asUINT>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_UINT64:
        SortValues<asQWORD>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_FLOAT:
        SortValues<float>(pFirst, alCount, abAscending);
        break;
    case asTYPEID_DOUBLE:
        SortValues<double>(pFirst, alCount, abAscending);
        break;
    default:
        SetScriptException("Only arrays of strings and numbers can be sorted");
        break;
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// SCRIPT METHODS
//////////////////////////////////////////////////////////////////////////

static void Array_InsertAt(asIScriptGeneric *apGen)
{
    InsertElement(GetSelf(apGen), apGen->GetArgDWord(0), apGen->GetArgAddress(1));
}

static void Array_InsertLast(asIScriptGeneric *apGen)
{
    asIScriptArray *pSelf = GetSelf(apGen);
    InsertElement(pSelf, pSelf->GetElementCount(), apGen->GetArgAddress(0));
}

static void Array_RemoveAt(asIScriptGeneric *apGen)
{
    RemoveElement(GetSelf(apGen), apGen->GetArgDWord(0));
}

static void Array_RemoveLast(asIScriptGeneric *apGen)
{
    //An empty array gives an index that is out of bounds
    asIScriptArray *pSelf = GetSelf(apGen);
    RemoveElement(pSelf, pSelf->GetElementCount() - 1);
}

static void Array_Find(asIScriptGeneric *apGen)
{
    apGen->SetReturnDWord((asDWORD)FindElement(GetSelf(apGen), 0, apGen->GetArgAddress(0)));
}

static void Array_FindFrom(asIScriptGeneric *apGen)
{
    apGen->SetReturnDWord((asDWORD)FindElement(GetSelf(apGen), apGen->GetArgDWord(0), apGen->GetArgAddress(1)));
}

static void Array_IsEmpty(asIScriptGeneric *apGen)
{
    apGen->SetReturnByte(GetSelf(apGen)->GetElementCount() == 0 ? 1 : 0);
}

static void Array_Reserve(asIScriptGeneric *apGen)
{
    //Only there to save time in the newer versions, there is nothing to do here
}

static void Array_GetLength(asIScriptGeneric *apGen)
{
    apGen->SetReturnDWord(GetSelf(apGen)->GetElementCount());
}

static void Array_SetLength(asIScriptGeneric *apGen)
{
    GetSelf(apGen)->Resize(apGen->GetArgDWord(0));
}

static void Array_SortAsc(asIScriptGeneric *apGen)
{
    SortElements(GetSelf(apGen), 0, GetSelf(apGen)->GetElementCount(), true);
}

static void Array_SortAscRange(asIScriptGeneric *apGen)
{
    SortElements(GetSelf(apGen), apGen->GetArgDWord(0), apGen->GetArgDWord(1), true);
}

static void Array_SortDesc(asIScriptGeneric *apGen)
{
    SortElements(GetSelf(apGen), 0, GetSelf(apGen)->GetElementCount(), false);
}

static void Array_SortDescRange(asIScriptGeneric *apGen)
{
    SortElements(GetSelf(apGen), apGen->GetArgDWord(0), apGen->GetArgDWord(1), false);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// REGISTRATION
//////////////////////////////////////////////////////////////////////////

static void RegisterMethod(asIScriptEngine *apEngine, const char *asDecl, void (*apFunc)(asIScriptGeneric*))
{
    if(apEngine->RegisterObjectMethod(kArrayDecl, asDecl, asFUNCTION(apFunc), asCALL_GENERIC) < 0)
    {
        Error("Couldn't add script array method '%s'\n", asDecl);
    }
}

void RegisterScriptArrayMethods(asIScriptEngine *apEngine)
{
    RegisterMethod(apEngine, "void insertAt(uint, const T &in)", Array_InsertAt);
    RegisterMethod(apEngine, "void insertLast(const T &in)", Array_InsertLast);
    RegisterMethod(apEngine, "void removeAt(uint)", Array_RemoveAt);
    RegisterMethod(apEngine, "void removeLast()", Array_RemoveLast);
    RegisterMethod(apEngine, "int find(const T &in) const", Array_Find);
    RegisterMethod(apEngine, "int find(uint, const T &in) const", Array_FindFrom);
    RegisterMethod(apEngine, "bool isEmpty() const", Array_IsEmpty);
    RegisterMethod(apEngine, "void reserve(uint)", Array_Reserve);
    RegisterMethod(apEngine, "uint get_length() const", Array_GetLength);
    RegisterMethod(apEngine, "void set_length(uint)", Array_SetLength);
    RegisterMethod(apEngine, "void sortAsc()", Array_SortAsc);
    RegisterMethod(apEngine, "void sortAsc(uint, uint)", Array_SortAscRange);
    RegisterMethod(apEngine, "void sortDesc()", Array_SortDesc);
    RegisterMethod(apEngine, "void sortDesc(uint, uint)", Array_SortDescRange);
}

//-----------------------------------------------------------------------

};
