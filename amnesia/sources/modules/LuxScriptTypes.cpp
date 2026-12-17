#include "LuxScriptTypes.h"
#include "LuxMap.h"
#include "LuxMapHandler.h"
#include "LuxEntity.h"
#include "LuxEnemy.h"
#include "LuxPlayer.h"

#include <angelscript.h>
#include "impl/AngelScript/scriptstring.h"
#include <new>

//////////////////////////////////////////////////////////////////////////
// ENTITY REFERENCE
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLuxScriptEntityRef cLuxScriptEntityRef::FromEntity(iLuxEntity *apEntity)
{
    cLuxScriptEntityRef ref;
    if(apEntity && apEntity->GetMap())
    {
        ref.mlID = apEntity->GetID();
        ref.mlMapInstance = apEntity->GetMap()->GetInstanceNum();
    }
    return ref;
}

//-----------------------------------------------------------------------

iLuxEntity *cLuxScriptEntityRef::GetEntity() const
{
    if(mlID < 0)
    {
        return NULL;
    }

    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    if(pMap == NULL || pMap->GetInstanceNum() != mlMapInstance)
    {
        return NULL;
    }

    return pMap->GetEntityByID(mlID);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// HELPERS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static cLuxScriptEntityRef *GetSelfRef(asIScriptGeneric *apGen)
{
    return static_cast<cLuxScriptEntityRef*>(apGen->GetObject());
}

static iLuxEntity *GetSelfEntity(asIScriptGeneric *apGen)
{
    return GetSelfRef(apGen)->GetEntity();
}

static const tString &GetStringArg(asIScriptGeneric *apGen, int alArg)
{
    //String arguments are declared 'const string &in'
    return static_cast<CScriptString*>(apGen->GetArgAddress(alArg))->buffer;
}

static void ReturnString(asIScriptGeneric *apGen, const tString &asText)
{
    //Declared as 'string@', the engine takes over the reference
    apGen->SetReturnAddress(new CScriptString(asText));
}

static void ReturnVec(asIScriptGeneric *apGen, const cVector3f &avVec)
{
    cVector3f vRet = avVec;
    apGen->SetReturnObject(&vRet);
}

static void ReturnRef(asIScriptGeneric *apGen, iLuxEntity *apEntity)
{
    cLuxScriptEntityRef ref = cLuxScriptEntityRef::FromEntity(apEntity);
    apGen->SetReturnObject(&ref);
}

//-----------------------------------------------------------------------

/**
 * World position used by entity scripts: feet for enemies, the first body for anything
 * with physics, else the entity the others attach to.
 */
static cVector3f GetEntityPosition(iLuxEntity *apEntity)
{
    if(apEntity->GetEntityType() == eLuxEntityType_Enemy)
    {
        iLuxEnemy *pEnemy = static_cast<iLuxEnemy*>(apEntity);
        if(pEnemy->GetCharacterBody())
        {
            return pEnemy->GetCharacterBody()->GetFeetPosition();
        }
    }

    if(apEntity->GetBodyNum() > 0 && apEntity->GetBody(0))
    {
        return apEntity->GetBody(0)->GetWorldPosition();
    }

    iEntity3D *pAttach = apEntity->GetAttachEntity();
    if(pAttach)
    {
        return pAttach->GetWorldPosition();
    }

    return 0;
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// cEntity
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static void Entity_Construct(asIScriptGeneric *apGen)
{
    new(apGen->GetObject()) cLuxScriptEntityRef();
}

static void Entity_ConstructCopy(asIScriptGeneric *apGen)
{
    new(apGen->GetObject()) cLuxScriptEntityRef(*static_cast<cLuxScriptEntityRef*>(apGen->GetArgAddress(0)));
}

static void Entity_Assign(asIScriptGeneric *apGen)
{
    *GetSelfRef(apGen) = *static_cast<cLuxScriptEntityRef*>(apGen->GetArgAddress(0));
    apGen->SetReturnAddress(GetSelfRef(apGen));
}

static void Entity_Equals(asIScriptGeneric *apGen)
{
    //Two invalid references are equal, whatever they used to point at
    iLuxEntity *pA = GetSelfEntity(apGen);
    iLuxEntity *pB = static_cast<cLuxScriptEntityRef*>(apGen->GetArgAddress(0))->GetEntity();
    apGen->SetReturnByte(pA == pB ? 1 : 0);
}

static void Entity_IsValid(asIScriptGeneric *apGen)
{
    apGen->SetReturnByte(GetSelfEntity(apGen) ? 1 : 0);
}

static void Entity_GetID(asIScriptGeneric *apGen)
{
    iLuxEntity *pEntity = GetSelfEntity(apGen);
    apGen->SetReturnDWord((asDWORD)(pEntity ? pEntity->GetID() : -1));
}

static void Entity_GetName(asIScriptGeneric *apGen)
{
    iLuxEntity *pEntity = GetSelfEntity(apGen);
    ReturnString(apGen, pEntity ? pEntity->GetName() : tString(""));
}

static void Entity_GetEntityType(asIScriptGeneric *apGen)
{
    iLuxEntity *pEntity = GetSelfEntity(apGen);
    apGen->SetReturnDWord((asDWORD)(pEntity ? pEntity->GetEntityType() : eLuxEntityType_LastEnum));
}

static void Entity_IsActive(asIScriptGeneric *apGen)
{
    iLuxEntity *pEntity = GetSelfEntity(apGen);
    apGen->SetReturnByte(pEntity && pEntity->IsActive() ? 1 : 0);
}

static void Entity_SetActive(asIScriptGeneric *apGen)
{
    iLuxEntity *pEntity = GetSelfEntity(apGen);
    if(pEntity)
    {
        pEntity->SetActive(apGen->GetArgByte(0) != 0);
    }
}

static void Entity_GetPosition(asIScriptGeneric *apGen)
{
    iLuxEntity *pEntity = GetSelfEntity(apGen);
    ReturnVec(apGen, pEntity ? GetEntityPosition(pEntity) : cVector3f(0));
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// GLOBAL FUNCTIONS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static void Map_GetEntity(asIScriptGeneric *apGen)
{
    //Exact names only, wildcards would make the result depend on entity order
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    ReturnRef(apGen, pMap ? pMap->GetEntityByName(GetStringArg(apGen, 0)) : NULL);
}

static void Map_GetEntityByID(asIScriptGeneric *apGen)
{
    cLuxMap *pMap = gpBase->mpMapHandler->GetCurrentMap();
    ReturnRef(apGen, pMap ? pMap->GetEntityByID((int)apGen->GetArgDWord(0)) : NULL);
}

static void Player_GetPosition(asIScriptGeneric *apGen)
{
    ReturnVec(apGen, gpBase->mpPlayer->GetCharacterBody()->GetPosition());
}

static void Player_GetFeetPosition(asIScriptGeneric *apGen)
{
    ReturnVec(apGen, gpBase->mpPlayer->GetCharacterBody()->GetFeetPosition());
}

static void Player_GetCameraPosition(asIScriptGeneric *apGen)
{
    ReturnVec(apGen, gpBase->mpPlayer->GetCamera()->GetPosition());
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// REGISTRATION
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

static void CheckReg(int alRet, const char *asWhat)
{
    if(alRet < 0)
    {
        Error("Couldn't register script type '%s' (%d)!\n", asWhat, alRet);
    }
}

#define REG_METHOD(obj, decl, func) CheckReg(pEngine->RegisterObjectMethod(obj, decl, asFUNCTION(func), asCALL_GENERIC), decl)
#define REG_BEHAVE(obj, beh, decl, func) CheckReg(pEngine->RegisterObjectBehaviour(obj, beh, decl, asFUNCTION(func), asCALL_GENERIC), decl)
#define REG_GLOBAL(decl, func) CheckReg(pEngine->RegisterGlobalFunction(decl, asFUNCTION(func), asCALL_GENERIC), decl)
#define REG_ENUM_VALUE(type, name, value) CheckReg(pEngine->RegisterEnumValue(type, name, value), name)

void LuxRegisterScriptTypes(iLowLevelSystem *apLowLevelSystem)
{
    asIScriptEngine *pEngine = apLowLevelSystem->GetScriptEngine();
    if(pEngine == NULL)
    {
        Error("No script engine to register script types in!\n");
        return;
    }

    ////////////////////////
    // eEntityType
    CheckReg(pEngine->RegisterEnum("eEntityType"), "eEntityType");
    REG_ENUM_VALUE("eEntityType", "eEntityType_Prop", eLuxEntityType_Prop);
    REG_ENUM_VALUE("eEntityType", "eEntityType_Area", eLuxEntityType_Area);
    REG_ENUM_VALUE("eEntityType", "eEntityType_Enemy", eLuxEntityType_Enemy);
    REG_ENUM_VALUE("eEntityType", "eEntityType_Rope", eLuxEntityType_Rope);
    REG_ENUM_VALUE("eEntityType", "eEntityType_CommentaryIcon", eLuxEntityType_CommentaryIcon);
    REG_ENUM_VALUE("eEntityType", "eEntityType_None", eLuxEntityType_LastEnum);

    ////////////////////////
    // cEntity
    CheckReg(pEngine->RegisterObjectType("cEntity", sizeof(cLuxScriptEntityRef), asOBJ_VALUE | asOBJ_POD | asOBJ_APP_CLASS_C), "cEntity");
    REG_BEHAVE("cEntity", asBEHAVE_CONSTRUCT, "void f()", Entity_Construct);
    REG_BEHAVE("cEntity", asBEHAVE_CONSTRUCT, "void f(const cEntity &in)", Entity_ConstructCopy);
    REG_METHOD("cEntity", "cEntity &opAssign(const cEntity &in)", Entity_Assign);
    REG_METHOD("cEntity", "bool opEquals(const cEntity &in) const", Entity_Equals);

    REG_METHOD("cEntity", "bool IsValid() const", Entity_IsValid);
    REG_METHOD("cEntity", "int GetID() const", Entity_GetID);
    REG_METHOD("cEntity", "string@ GetName() const", Entity_GetName);
    REG_METHOD("cEntity", "eEntityType GetEntityType() const", Entity_GetEntityType);
    REG_METHOD("cEntity", "bool IsActive() const", Entity_IsActive);
    REG_METHOD("cEntity", "void SetActive(bool)", Entity_SetActive);
    REG_METHOD("cEntity", "cVector3f GetPosition() const", Entity_GetPosition);

    ////////////////////////
    // Global functions, named as in HPL3
    REG_GLOBAL("cEntity Map_GetEntity(const string &in)", Map_GetEntity);
    REG_GLOBAL("cEntity Map_GetEntityByID(int)", Map_GetEntityByID);
    REG_GLOBAL("cVector3f Player_GetPosition()", Player_GetPosition);
    REG_GLOBAL("cVector3f Player_GetFeetPosition()", Player_GetFeetPosition);
    REG_GLOBAL("cVector3f Player_GetCameraPosition()", Player_GetCameraPosition);
}

//-----------------------------------------------------------------------
