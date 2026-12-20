/**
 * OpenAL cross platform audio library
 * Copyright (C) 1999-2000 by authors.
 * This library is free software; you can redistribute it and/or
 *  modify it under the terms of the GNU Library General Public
 *  License as published by the Free Software Foundation; either
 *  version 2 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 *  Library General Public License for more details.
 *
 * You should have received a copy of the GNU Library General Public
 *  License along with this library; if not, write to the
 *  Free Software Foundation, Inc., 59 Temple Place - Suite 330,
 *  Boston, MA  02111-1307, USA.
 * Or go to http://www.gnu.org/copyleft/lgpl.html
 */

#include <windows.h>
#include "alBuffer.h"
#include "alThunk.h"

CRITICAL_SECTION g_mutex;

static BOOL gbBALInitialized = FALSE;

/*
 * Built into the game as a static library (OpenALWin), so there is no DllMain: the game calls
 * BAL_Init once, before the first AL/ALC call (OAL_Dispatch.cpp in HPL2 does it).
 *
 * What DllMain did at DLL_PROCESS_DETACH (ReleaseALBuffers, ALTHUNK_EXIT, DeleteCriticalSection)
 * is left to process exit: the game can still close OpenAL from atexit, which needs the lock alive.
 */
void BAL_Init(void)
{
	if (gbBALInitialized)
		return;

	ALTHUNK_INIT();
	InitializeCriticalSection(&g_mutex);
	gbBALInitialized = TRUE;
}
