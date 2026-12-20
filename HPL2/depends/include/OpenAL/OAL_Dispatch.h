/**
	@file OAL_Dispatch.h
	Picks which OpenAL implementation the game talks to, once, before the first AL/ALC call:

	1. soft_oal.dll in the game folder (the folder of the exe)
	2. OpenAL32.dll in the game folder
	3. The built-in OpenAL (OpenALWin static library: Creative's OpenAL 1.1 "Generic Software" / "Generic Hardware")

	A DLL is only ever loaded by its full path in the game folder: never from System32, PATH or the
	current directory. So OpenAL does not have to be installed, and an installed one is never used
	unless its DLL is copied into the game folder.

	The alXxx/alcXxx functions of the 1.1 API are defined in OAL_Dispatch.cpp and forward to the
	chosen implementation. Extension functions (EFX) come from alGetProcAddress/alcGetProcAddress,
	which forward too, so they always belong to the same implementation.
*/

#ifndef _OAL_DISPATCH_H
#define _OAL_DISPATCH_H

/**
 * Picks the implementation if not done yet. Called by every AL/ALC function, so calling it is optional.
 */
void OAL_Dispatch_Init();

/**
 * Name of the implementation in use: "soft_oal.dll", "OpenAL32.dll" or "built-in". Picks it if needed.
 */
const char* OAL_Dispatch_GetImplementationName();

/**
 * True when the built-in OpenAL is used (no DLL from the game folder).
 */
bool OAL_Dispatch_IsBuiltIn();

#endif	// _OAL_DISPATCH_H
