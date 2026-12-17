#pragma comment(lib, "newton.lib")

#include "impl/Newton/LowLevelPhysicsNewton.h"

#include "impl/Newton/PhysicsWorldNewton.h"
#include "system/LowLevelSystem.h"

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// CONSTRUCTORS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

cLowLevelPhysicsNewton::cLowLevelPhysicsNewton()
{

}

//-----------------------------------------------------------------------

cLowLevelPhysicsNewton::~cLowLevelPhysicsNewton()
{

}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHOD
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------


iPhysicsWorld *cLowLevelPhysicsNewton::CreateWorld()
{
    cPhysicsWorldNewton* pWorld = hplNew( cPhysicsWorldNewton, () );
    return pWorld;
}

//-----------------------------------------------------------------------

}
