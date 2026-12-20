/**
	@file OAL_Dispatch.cpp
	Defines the OpenAL 1.1 API (alXxx/alcXxx) and forwards every call to the implementation picked
	at the first call: soft_oal.dll or OpenAL32.dll from the game folder, else the built-in OpenAL
	(OpenALWin static library, whose functions carry a bal_ prefix). See OAL_Dispatch.h.

	Needs AL_LIBTYPE_STATIC, so AL/al.h and AL/alc.h declare these functions without dllimport.
*/

#include "OpenAL/OAL_Dispatch.h"

#include <AL/al.h>
#include <AL/alc.h>

#include "system/LowLevelSystem.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#if !defined(AL_LIBTYPE_STATIC)
#error "AL_LIBTYPE_STATIC must be defined for the whole project, or AL/al.h declares the AL functions as dllimport"
#endif

//////////////////////////////////////////////////////////////////////////
// THE API
//////////////////////////////////////////////////////////////////////////

// X(return type, name, parameters, arguments): every function of the AL 1.1 and ALC 1.1 API,
// with parameters exactly as AL/al.h and AL/alc.h declare them.
#define OAL_DISPATCH_FUNCS \
	X(void,         alEnable,               (ALenum capability), (capability)) \
	X(void,         alDisable,              (ALenum capability), (capability)) \
	X(ALboolean,    alIsEnabled,            (ALenum capability), (capability)) \
	X(void,         alDopplerFactor,        (ALfloat value), (value)) \
	X(void,         alDopplerVelocity,      (ALfloat value), (value)) \
	X(void,         alSpeedOfSound,         (ALfloat value), (value)) \
	X(void,         alDistanceModel,        (ALenum distanceModel), (distanceModel)) \
	X(const ALchar*, alGetString,           (ALenum param), (param)) \
	X(void,         alGetBooleanv,          (ALenum param, ALboolean *values), (param, values)) \
	X(void,         alGetIntegerv,          (ALenum param, ALint *values), (param, values)) \
	X(void,         alGetFloatv,            (ALenum param, ALfloat *values), (param, values)) \
	X(void,         alGetDoublev,           (ALenum param, ALdouble *values), (param, values)) \
	X(ALboolean,    alGetBoolean,           (ALenum param), (param)) \
	X(ALint,        alGetInteger,           (ALenum param), (param)) \
	X(ALfloat,      alGetFloat,             (ALenum param), (param)) \
	X(ALdouble,     alGetDouble,            (ALenum param), (param)) \
	X(ALenum,       alGetError,             (void), ()) \
	X(ALboolean,    alIsExtensionPresent,   (const ALchar *extname), (extname)) \
	X(void*,        alGetProcAddress,       (const ALchar *fname), (fname)) \
	X(ALenum,       alGetEnumValue,         (const ALchar *ename), (ename)) \
	X(void,         alListenerf,            (ALenum param, ALfloat value), (param, value)) \
	X(void,         alListener3f,           (ALenum param, ALfloat value1, ALfloat value2, ALfloat value3), (param, value1, value2, value3)) \
	X(void,         alListenerfv,           (ALenum param, const ALfloat *values), (param, values)) \
	X(void,         alListeneri,            (ALenum param, ALint value), (param, value)) \
	X(void,         alListener3i,           (ALenum param, ALint value1, ALint value2, ALint value3), (param, value1, value2, value3)) \
	X(void,         alListeneriv,           (ALenum param, const ALint *values), (param, values)) \
	X(void,         alGetListenerf,         (ALenum param, ALfloat *value), (param, value)) \
	X(void,         alGetListener3f,        (ALenum param, ALfloat *value1, ALfloat *value2, ALfloat *value3), (param, value1, value2, value3)) \
	X(void,         alGetListenerfv,        (ALenum param, ALfloat *values), (param, values)) \
	X(void,         alGetListeneri,         (ALenum param, ALint *value), (param, value)) \
	X(void,         alGetListener3i,        (ALenum param, ALint *value1, ALint *value2, ALint *value3), (param, value1, value2, value3)) \
	X(void,         alGetListeneriv,        (ALenum param, ALint *values), (param, values)) \
	X(void,         alGenSources,           (ALsizei n, ALuint *sources), (n, sources)) \
	X(void,         alDeleteSources,        (ALsizei n, const ALuint *sources), (n, sources)) \
	X(ALboolean,    alIsSource,             (ALuint source), (source)) \
	X(void,         alSourcef,              (ALuint source, ALenum param, ALfloat value), (source, param, value)) \
	X(void,         alSource3f,             (ALuint source, ALenum param, ALfloat value1, ALfloat value2, ALfloat value3), (source, param, value1, value2, value3)) \
	X(void,         alSourcefv,             (ALuint source, ALenum param, const ALfloat *values), (source, param, values)) \
	X(void,         alSourcei,              (ALuint source, ALenum param, ALint value), (source, param, value)) \
	X(void,         alSource3i,             (ALuint source, ALenum param, ALint value1, ALint value2, ALint value3), (source, param, value1, value2, value3)) \
	X(void,         alSourceiv,             (ALuint source, ALenum param, const ALint *values), (source, param, values)) \
	X(void,         alGetSourcef,           (ALuint source, ALenum param, ALfloat *value), (source, param, value)) \
	X(void,         alGetSource3f,          (ALuint source, ALenum param, ALfloat *value1, ALfloat *value2, ALfloat *value3), (source, param, value1, value2, value3)) \
	X(void,         alGetSourcefv,          (ALuint source, ALenum param, ALfloat *values), (source, param, values)) \
	X(void,         alGetSourcei,           (ALuint source, ALenum param, ALint *value), (source, param, value)) \
	X(void,         alGetSource3i,          (ALuint source, ALenum param, ALint *value1, ALint *value2, ALint *value3), (source, param, value1, value2, value3)) \
	X(void,         alGetSourceiv,          (ALuint source, ALenum param, ALint *values), (source, param, values)) \
	X(void,         alSourcePlayv,          (ALsizei n, const ALuint *sources), (n, sources)) \
	X(void,         alSourceStopv,          (ALsizei n, const ALuint *sources), (n, sources)) \
	X(void,         alSourceRewindv,        (ALsizei n, const ALuint *sources), (n, sources)) \
	X(void,         alSourcePausev,         (ALsizei n, const ALuint *sources), (n, sources)) \
	X(void,         alSourcePlay,           (ALuint source), (source)) \
	X(void,         alSourceStop,           (ALuint source), (source)) \
	X(void,         alSourceRewind,         (ALuint source), (source)) \
	X(void,         alSourcePause,          (ALuint source), (source)) \
	X(void,         alSourceQueueBuffers,   (ALuint source, ALsizei nb, const ALuint *buffers), (source, nb, buffers)) \
	X(void,         alSourceUnqueueBuffers, (ALuint source, ALsizei nb, ALuint *buffers), (source, nb, buffers)) \
	X(void,         alGenBuffers,           (ALsizei n, ALuint *buffers), (n, buffers)) \
	X(void,         alDeleteBuffers,        (ALsizei n, const ALuint *buffers), (n, buffers)) \
	X(ALboolean,    alIsBuffer,             (ALuint buffer), (buffer)) \
	X(void,         alBufferData,           (ALuint buffer, ALenum format, const ALvoid *data, ALsizei size, ALsizei samplerate), (buffer, format, data, size, samplerate)) \
	X(void,         alBufferf,              (ALuint buffer, ALenum param, ALfloat value), (buffer, param, value)) \
	X(void,         alBuffer3f,             (ALuint buffer, ALenum param, ALfloat value1, ALfloat value2, ALfloat value3), (buffer, param, value1, value2, value3)) \
	X(void,         alBufferfv,             (ALuint buffer, ALenum param, const ALfloat *values), (buffer, param, values)) \
	X(void,         alBufferi,              (ALuint buffer, ALenum param, ALint value), (buffer, param, value)) \
	X(void,         alBuffer3i,             (ALuint buffer, ALenum param, ALint value1, ALint value2, ALint value3), (buffer, param, value1, value2, value3)) \
	X(void,         alBufferiv,             (ALuint buffer, ALenum param, const ALint *values), (buffer, param, values)) \
	X(void,         alGetBufferf,           (ALuint buffer, ALenum param, ALfloat *value), (buffer, param, value)) \
	X(void,         alGetBuffer3f,          (ALuint buffer, ALenum param, ALfloat *value1, ALfloat *value2, ALfloat *value3), (buffer, param, value1, value2, value3)) \
	X(void,         alGetBufferfv,          (ALuint buffer, ALenum param, ALfloat *values), (buffer, param, values)) \
	X(void,         alGetBufferi,           (ALuint buffer, ALenum param, ALint *value), (buffer, param, value)) \
	X(void,         alGetBuffer3i,          (ALuint buffer, ALenum param, ALint *value1, ALint *value2, ALint *value3), (buffer, param, value1, value2, value3)) \
	X(void,         alGetBufferiv,          (ALuint buffer, ALenum param, ALint *values), (buffer, param, values)) \
	X(ALCcontext*,  alcCreateContext,       (ALCdevice *device, const ALCint *attrlist), (device, attrlist)) \
	X(ALCboolean,   alcMakeContextCurrent,  (ALCcontext *context), (context)) \
	X(void,         alcProcessContext,      (ALCcontext *context), (context)) \
	X(void,         alcSuspendContext,      (ALCcontext *context), (context)) \
	X(void,         alcDestroyContext,      (ALCcontext *context), (context)) \
	X(ALCcontext*,  alcGetCurrentContext,   (void), ()) \
	X(ALCdevice*,   alcGetContextsDevice,   (ALCcontext *context), (context)) \
	X(ALCdevice*,   alcOpenDevice,          (const ALCchar *devicename), (devicename)) \
	X(ALCboolean,   alcCloseDevice,         (ALCdevice *device), (device)) \
	X(ALCenum,      alcGetError,            (ALCdevice *device), (device)) \
	X(ALCboolean,   alcIsExtensionPresent,  (ALCdevice *device, const ALCchar *extname), (device, extname)) \
	X(ALCvoid*,     alcGetProcAddress,      (ALCdevice *device, const ALCchar *funcname), (device, funcname)) \
	X(ALCenum,      alcGetEnumValue,        (ALCdevice *device, const ALCchar *enumname), (device, enumname)) \
	X(const ALCchar*, alcGetString,         (ALCdevice *device, ALCenum param), (device, param)) \
	X(void,         alcGetIntegerv,         (ALCdevice *device, ALCenum param, ALCsizei size, ALCint *values), (device, param, size, values)) \
	X(ALCdevice*,   alcCaptureOpenDevice,   (const ALCchar *devicename, ALCuint frequency, ALCenum format, ALCsizei buffersize), (devicename, frequency, format, buffersize)) \
	X(ALCboolean,   alcCaptureCloseDevice,  (ALCdevice *device), (device)) \
	X(void,         alcCaptureStart,        (ALCdevice *device), (device)) \
	X(void,         alcCaptureStop,         (ALCdevice *device), (device)) \
	X(void,         alcCaptureSamples,      (ALCdevice *device, ALCvoid *buffer, ALCsizei samples), (device, buffer, samples))

//////////////////////////////////////////////////////////////////////////
// BUILT-IN OPENAL (OpenALWin static library)
//////////////////////////////////////////////////////////////////////////

extern "C"
{
	void BAL_Init(void);

#define X(ret, name, params, args) ret AL_APIENTRY bal_##name params;
	OAL_DISPATCH_FUNCS
#undef X
}

//////////////////////////////////////////////////////////////////////////
// DISPATCH TABLE
//////////////////////////////////////////////////////////////////////////

namespace
{
	struct cOAL_DispatchTable
	{
#define X(ret, name, params, args) ret (AL_APIENTRY *name) params;
		OAL_DISPATCH_FUNCS
#undef X
	};

	cOAL_DispatchTable gDispatch;
	bool gbDispatchReady = false;
	bool gbDispatchBuiltIn = false;
	const char* gsDispatchName = "";

	//-----------------------------------------------------------------------

	void SetupBuiltIn()
	{
		BAL_Init();

#define X(ret, name, params, args) gDispatch.name = &bal_##name;
		OAL_DISPATCH_FUNCS
#undef X

		gbDispatchBuiltIn = true;
		gsDispatchName = "built-in";
	}

	//-----------------------------------------------------------------------

	/**
	 * Loads asDllName from the game folder (the folder of the exe) only, by its full path, and fills
	 * the table from it. False (and nothing kept loaded) if the file is not there, does not load or
	 * lacks any function of the 1.1 API.
	 */
	bool SetupFromGameFolderDll(const wchar_t* asDllName, const char* asLogName)
	{
		////////////////////////////
		// Full path: <folder of the exe>\<dll>
		wchar_t sPath[MAX_PATH + 1];
		DWORD lLen = GetModuleFileNameW(NULL, sPath, MAX_PATH);
		if(lLen == 0 || lLen >= MAX_PATH)
		{
			return false;
		}
		sPath[lLen] = 0;

		wchar_t* pSlash = NULL;
		for(wchar_t* pC = sPath; *pC; ++pC)
		{
			if(*pC == L'\\' || *pC == L'/')
			{
				pSlash = pC;
			}
		}
		if(pSlash == NULL)
		{
			return false;
		}
		pSlash[1] = 0;

		if(wcslen(sPath) + wcslen(asDllName) >= MAX_PATH)
		{
			return false;
		}
		wcscat(sPath, asDllName);

		////////////////////////////
		// Only a file that is really there: never let the loader go looking for the name elsewhere
		DWORD lAttributes = GetFileAttributesW(sPath);
		if(lAttributes == INVALID_FILE_ATTRIBUTES || (lAttributes & FILE_ATTRIBUTE_DIRECTORY))
		{
			return false;
		}

		////////////////////////////
		// Load it. No "missing DLL" message boxes; dependencies of the DLL are looked for next to it.
		UINT lOldErrorMode = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX);
		HMODULE hDll = LoadLibraryExW(sPath, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
		SetErrorMode(lOldErrorMode);

		if(hDll == NULL)
		{
			hpl::Warning("  OpenAL: %s in the game folder could not be loaded (error %u), skipping it\n", asLogName, (unsigned int)GetLastError());
			return false;
		}

		////////////////////////////
		// Every function must be there, else the DLL is not used at all
		cOAL_DispatchTable table;
		const char* sMissing = NULL;

#define X(ret, name, params, args) \
		table.name = (ret (AL_APIENTRY *) params)GetProcAddress(hDll, #name); \
		if(table.name == NULL && sMissing == NULL) { sMissing = #name; }
		OAL_DISPATCH_FUNCS
#undef X

		if(sMissing)
		{
			hpl::Warning("  OpenAL: %s in the game folder lacks '%s', skipping it\n", asLogName, sMissing);
			FreeLibrary(hDll);
			return false;
		}

		// Kept loaded for the rest of the process (OpenAL is closed from atexit too)
		gDispatch = table;
		gbDispatchBuiltIn = false;
		gsDispatchName = asLogName;

		return true;
	}

	//-----------------------------------------------------------------------

	inline void EnsureDispatch()
	{
		if(gbDispatchReady == false)
		{
			OAL_Dispatch_Init();
		}
	}
}

//////////////////////////////////////////////////////////////////////////
// PUBLIC
//////////////////////////////////////////////////////////////////////////

void OAL_Dispatch_Init()
{
	if(gbDispatchReady)
	{
		return;
	}

	if(SetupFromGameFolderDll(L"soft_oal.dll", "soft_oal.dll"))
	{
		hpl::Log("  OpenAL: using soft_oal.dll from the game folder\n");
	}
	else if(SetupFromGameFolderDll(L"OpenAL32.dll", "OpenAL32.dll"))
	{
		hpl::Log("  OpenAL: using OpenAL32.dll from the game folder\n");
	}
	else
	{
		SetupBuiltIn();
		hpl::Log("  OpenAL: using the built-in OpenAL 1.1 (Generic Software / Generic Hardware)\n");
	}

	gbDispatchReady = true;
}

//-----------------------------------------------------------------------

const char* OAL_Dispatch_GetImplementationName()
{
	EnsureDispatch();
	return gsDispatchName;
}

//-----------------------------------------------------------------------

bool OAL_Dispatch_IsBuiltIn()
{
	EnsureDispatch();
	return gbDispatchBuiltIn;
}

//////////////////////////////////////////////////////////////////////////
// THE AL / ALC FUNCTIONS
//////////////////////////////////////////////////////////////////////////

extern "C"
{
#define X(ret, name, params, args) \
	ret AL_APIENTRY name params \
	{ \
		EnsureDispatch(); \
		return gDispatch.name args; \
	}
	OAL_DISPATCH_FUNCS
#undef X
}
