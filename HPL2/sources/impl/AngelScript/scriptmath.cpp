#include "impl/AngelScript/scriptmath.h"
#include "impl/AngelScript/scriptstring.h"
#include "math/MathTypes.h"
#include "math/Math.h"
#include "system/String.h"
#include "system/LowLevelSystem.h"
#include <new>

namespace hpl
{

//-----------------------------------------------------------------------

#define kVecDecl "cVector3f"

static cVector3f *GetSelf(asIScriptGeneric *apGen)
{
    return static_cast<cVector3f*>(apGen->GetObject());
}

static const cVector3f &GetVecArg(asIScriptGeneric *apGen, int alArg)
{
    //All vector arguments are declared 'const cVector3f &in'
    return *static_cast<cVector3f*>(apGen->GetArgAddress(alArg));
}

static void ReturnVec(asIScriptGeneric *apGen, const cVector3f &avVec)
{
    //Value types are copied by the engine
    cVector3f vRet = avVec;
    apGen->SetReturnObject(&vRet);
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

static void Vec3_Construct(asIScriptGeneric *apGen)
{
    new(apGen->GetObject()) cVector3f(0, 0, 0);
}

static void Vec3_ConstructFloat(asIScriptGeneric *apGen)
{
    float fX = apGen->GetArgFloat(0);
    new(apGen->GetObject()) cVector3f(fX, fX, fX);
}

static void Vec3_ConstructFloat3(asIScriptGeneric *apGen)
{
    new(apGen->GetObject()) cVector3f(apGen->GetArgFloat(0), apGen->GetArgFloat(1), apGen->GetArgFloat(2));
}

static void Vec3_ConstructCopy(asIScriptGeneric *apGen)
{
    new(apGen->GetObject()) cVector3f(GetVecArg(apGen, 0));
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// OPERATORS
//////////////////////////////////////////////////////////////////////////

static void Vec3_Assign(asIScriptGeneric *apGen)
{
    *GetSelf(apGen) = GetVecArg(apGen, 0);
    apGen->SetReturnAddress(GetSelf(apGen));
}

static void Vec3_AddAssign(asIScriptGeneric *apGen)
{
    *GetSelf(apGen) += GetVecArg(apGen, 0);
    apGen->SetReturnAddress(GetSelf(apGen));
}

static void Vec3_SubAssign(asIScriptGeneric *apGen)
{
    *GetSelf(apGen) -= GetVecArg(apGen, 0);
    apGen->SetReturnAddress(GetSelf(apGen));
}

static void Vec3_MulAssignFloat(asIScriptGeneric *apGen)
{
    *GetSelf(apGen) = *GetSelf(apGen) * apGen->GetArgFloat(0);
    apGen->SetReturnAddress(GetSelf(apGen));
}

static void Vec3_DivAssignFloat(asIScriptGeneric *apGen)
{
    float fX = apGen->GetArgFloat(0);
    if(fX != 0)
    {
        *GetSelf(apGen) = *GetSelf(apGen) / fX;
    }
    apGen->SetReturnAddress(GetSelf(apGen));
}

static void Vec3_Equals(asIScriptGeneric *apGen)
{
    apGen->SetReturnByte(*GetSelf(apGen) == GetVecArg(apGen, 0) ? 1 : 0);
}

static void Vec3_Add(asIScriptGeneric *apGen)
{
    ReturnVec(apGen, *GetSelf(apGen) + GetVecArg(apGen, 0));
}

static void Vec3_Sub(asIScriptGeneric *apGen)
{
    ReturnVec(apGen, *GetSelf(apGen) - GetVecArg(apGen, 0));
}

static void Vec3_MulVec(asIScriptGeneric *apGen)
{
    const cVector3f &vA = *GetSelf(apGen);
    const cVector3f &vB = GetVecArg(apGen, 0);
    ReturnVec(apGen, cVector3f(vA.x * vB.x, vA.y * vB.y, vA.z * vB.z));
}

static void Vec3_MulFloat(asIScriptGeneric *apGen)
{
    ReturnVec(apGen, *GetSelf(apGen) * apGen->GetArgFloat(0));
}

static void Vec3_DivFloat(asIScriptGeneric *apGen)
{
    float fX = apGen->GetArgFloat(0);
    ReturnVec(apGen, fX != 0 ? *GetSelf(apGen) / fX : *GetSelf(apGen));
}

static void Vec3_Neg(asIScriptGeneric *apGen)
{
    const cVector3f &vA = *GetSelf(apGen);
    ReturnVec(apGen, cVector3f(-vA.x, -vA.y, -vA.z));
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// METHODS
//////////////////////////////////////////////////////////////////////////

static void Vec3_Length(asIScriptGeneric *apGen)
{
    apGen->SetReturnFloat(GetSelf(apGen)->Length());
}

static void Vec3_SqrLength(asIScriptGeneric *apGen)
{
    apGen->SetReturnFloat(GetSelf(apGen)->SqrLength());
}

static void Vec3_Normalize(asIScriptGeneric *apGen)
{
    //Returns the length before normalizing, as in the engine. A zero vector stays zero.
    cVector3f *pVec = GetSelf(apGen);
    float fLength = pVec->Length();
    if(fLength > 0)
    {
        *pVec = *pVec / fLength;
    }
    apGen->SetReturnFloat(fLength);
}

static void Vec3_ToString(asIScriptGeneric *apGen)
{
    const cVector3f &vA = *GetSelf(apGen);
    tString sText = "(" + cString::ToString(vA.x, 3, true) + ", " + cString::ToString(vA.y, 3, true) +
                    ", " + cString::ToString(vA.z, 3, true) + ")";
    apGen->SetReturnAddress(new CScriptString(sText));
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// GLOBAL FUNCTIONS
//////////////////////////////////////////////////////////////////////////

static void Math_Vector3Dot(asIScriptGeneric *apGen)
{
    apGen->SetReturnFloat(cMath::Vector3Dot(GetVecArg(apGen, 0), GetVecArg(apGen, 1)));
}

static void Math_Vector3Cross(asIScriptGeneric *apGen)
{
    ReturnVec(apGen, cMath::Vector3Cross(GetVecArg(apGen, 0), GetVecArg(apGen, 1)));
}

static void Math_Vector3Normalize(asIScriptGeneric *apGen)
{
    cVector3f vRet = GetVecArg(apGen, 0);
    float fLength = vRet.Length();
    if(fLength > 0)
    {
        vRet = vRet / fLength;
    }
    ReturnVec(apGen, vRet);
}

static void Math_Vector3Dist(asIScriptGeneric *apGen)
{
    apGen->SetReturnFloat((GetVecArg(apGen, 0) - GetVecArg(apGen, 1)).Length());
}

static void Math_Vector3DistSqr(asIScriptGeneric *apGen)
{
    apGen->SetReturnFloat((GetVecArg(apGen, 0) - GetVecArg(apGen, 1)).SqrLength());
}

static void Math_Vector3Lerp(asIScriptGeneric *apGen)
{
    const cVector3f &vA = GetVecArg(apGen, 0);
    const cVector3f &vB = GetVecArg(apGen, 1);
    float fT = apGen->GetArgFloat(2);
    ReturnVec(apGen, vA + (vB - vA) * fT);
}

//-----------------------------------------------------------------------

static void CheckReg(int alRet, const char *asWhat)
{
    if(alRet < 0)
    {
        Error("Couldn't register script math '%s' (%d)!\n", asWhat, alRet);
    }
}

#define REG_METHOD(decl, func) CheckReg(apEngine->RegisterObjectMethod(kVecDecl, decl, asFUNCTION(func), asCALL_GENERIC), decl)
#define REG_BEHAVE(beh, decl, func) CheckReg(apEngine->RegisterObjectBehaviour(kVecDecl, beh, decl, asFUNCTION(func), asCALL_GENERIC), decl)
#define REG_GLOBAL(decl, func) CheckReg(apEngine->RegisterGlobalFunction(decl, asFUNCTION(func), asCALL_GENERIC), decl)

void RegisterScriptMath(asIScriptEngine *apEngine)
{
    //Offsets taken from an instance, offsetof is not allowed on classes with constructors
    cVector3f vTemp;
    int lOffsetX = (int)((char*)&vTemp.x - (char*)&vTemp);
    int lOffsetY = (int)((char*)&vTemp.y - (char*)&vTemp);
    int lOffsetZ = (int)((char*)&vTemp.z - (char*)&vTemp);

    CheckReg(apEngine->RegisterObjectType(kVecDecl, sizeof(cVector3f), asOBJ_VALUE | asOBJ_POD | asOBJ_APP_CLASS_CA), kVecDecl);
    CheckReg(apEngine->RegisterObjectProperty(kVecDecl, "float x", lOffsetX), "x");
    CheckReg(apEngine->RegisterObjectProperty(kVecDecl, "float y", lOffsetY), "y");
    CheckReg(apEngine->RegisterObjectProperty(kVecDecl, "float z", lOffsetZ), "z");

    REG_BEHAVE(asBEHAVE_CONSTRUCT, "void f()", Vec3_Construct);
    REG_BEHAVE(asBEHAVE_CONSTRUCT, "void f(float)", Vec3_ConstructFloat);
    REG_BEHAVE(asBEHAVE_CONSTRUCT, "void f(float, float, float)", Vec3_ConstructFloat3);
    REG_BEHAVE(asBEHAVE_CONSTRUCT, "void f(const cVector3f &in)", Vec3_ConstructCopy);

    REG_METHOD("cVector3f &opAssign(const cVector3f &in)", Vec3_Assign);
    REG_METHOD("cVector3f &opAddAssign(const cVector3f &in)", Vec3_AddAssign);
    REG_METHOD("cVector3f &opSubAssign(const cVector3f &in)", Vec3_SubAssign);
    REG_METHOD("cVector3f &opMulAssign(float)", Vec3_MulAssignFloat);
    REG_METHOD("cVector3f &opDivAssign(float)", Vec3_DivAssignFloat);
    REG_METHOD("bool opEquals(const cVector3f &in) const", Vec3_Equals);
    REG_METHOD("cVector3f opAdd(const cVector3f &in) const", Vec3_Add);
    REG_METHOD("cVector3f opSub(const cVector3f &in) const", Vec3_Sub);
    REG_METHOD("cVector3f opMul(const cVector3f &in) const", Vec3_MulVec);
    REG_METHOD("cVector3f opMul(float) const", Vec3_MulFloat);
    REG_METHOD("cVector3f opMul_r(float) const", Vec3_MulFloat);
    REG_METHOD("cVector3f opDiv(float) const", Vec3_DivFloat);
    REG_METHOD("cVector3f opNeg() const", Vec3_Neg);

    REG_METHOD("float Length() const", Vec3_Length);
    REG_METHOD("float SqrLength() const", Vec3_SqrLength);
    REG_METHOD("float Normalize()", Vec3_Normalize);
    REG_METHOD("string@ ToString() const", Vec3_ToString);

    REG_GLOBAL("float cMath_Vector3Dot(const cVector3f &in, const cVector3f &in)", Math_Vector3Dot);
    REG_GLOBAL("cVector3f cMath_Vector3Cross(const cVector3f &in, const cVector3f &in)", Math_Vector3Cross);
    REG_GLOBAL("cVector3f cMath_Vector3Normalize(const cVector3f &in)", Math_Vector3Normalize);
    REG_GLOBAL("float cMath_Vector3Dist(const cVector3f &in, const cVector3f &in)", Math_Vector3Dist);
    REG_GLOBAL("float cMath_Vector3DistSqr(const cVector3f &in, const cVector3f &in)", Math_Vector3DistSqr);
    REG_GLOBAL("cVector3f cMath_Vector3Lerp(const cVector3f &in, const cVector3f &in, float)", Math_Vector3Lerp);
}

//-----------------------------------------------------------------------

}
