//
// Script math types
//
// Registers cVector3f as a value type for scripts, with the same name, members and
// operators as in the engine (and HPL3 scripts), plus a few cMath_ helper functions.
// Everything uses the generic calling convention, so it works the same on every
// compiler and platform.
//

#ifndef SCRIPTMATH_H
#define SCRIPTMATH_H

#include <angelscript.h>

namespace hpl
{

void RegisterScriptMath(asIScriptEngine *apEngine);

};

#endif // SCRIPTMATH_H
