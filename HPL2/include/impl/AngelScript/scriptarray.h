//
// Script array methods
//
// Adds the array methods from newer AngelScript versions (insertLast, removeAt, find...)
// to the array type built into this version. Scripts from A Machine for Pigs use them.
// The array<T> way of writing T[] is handled in CScriptBuilder.
//

#ifndef SCRIPTARRAY_H
#define SCRIPTARRAY_H

#include <angelscript.h>

namespace hpl
{

//Must be called before any function that uses arrays is registered
void RegisterScriptArrayMethods(asIScriptEngine *apEngine);

};

#endif // SCRIPTARRAY_H
