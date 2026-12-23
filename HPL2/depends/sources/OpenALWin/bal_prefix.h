/*
 * OpenALWin: Creative's OpenAL 1.1 Windows implementation ("Generic Software" / "Generic Hardware"),
 * built as a static library and linked into the game, so OpenAL does not have to be installed.
 *
 * This header is force-included (/FI) into every file of the OpenALWin project. It gives every
 * public and global C symbol of the implementation a bal_ prefix ("built-in AL"), so the
 * library never clashes with the real alXxx/alcXxx names. The game reaches it only through
 * the dispatch layer in HPL2 (OAL_Dispatch.cpp), which can use an OpenAL DLL from the game
 * folder instead (soft_oal.dll or OpenAL32.dll).
 *
 * The name strings in the implementation's alGetProcAddress/alcGetProcAddress tables are not
 * touched by this, so looking a function up by its real name still returns the bal_ function.
 */

#ifndef BAL_PREFIX_H
#define BAL_PREFIX_H

/* AL 1.1 */
#define alEnable                        bal_alEnable
#define alDisable                       bal_alDisable
#define alIsEnabled                     bal_alIsEnabled
#define alDopplerFactor                 bal_alDopplerFactor
#define alDopplerVelocity               bal_alDopplerVelocity
#define alSpeedOfSound                  bal_alSpeedOfSound
#define alDistanceModel                 bal_alDistanceModel
#define alGetString                     bal_alGetString
#define alGetBooleanv                   bal_alGetBooleanv
#define alGetIntegerv                   bal_alGetIntegerv
#define alGetFloatv                     bal_alGetFloatv
#define alGetDoublev                    bal_alGetDoublev
#define alGetBoolean                    bal_alGetBoolean
#define alGetInteger                    bal_alGetInteger
#define alGetFloat                      bal_alGetFloat
#define alGetDouble                     bal_alGetDouble
#define alGetError                      bal_alGetError
#define alIsExtensionPresent            bal_alIsExtensionPresent
#define alGetProcAddress                bal_alGetProcAddress
#define alGetEnumValue                  bal_alGetEnumValue
#define alListenerf                     bal_alListenerf
#define alListener3f                    bal_alListener3f
#define alListenerfv                    bal_alListenerfv
#define alListeneri                     bal_alListeneri
#define alListener3i                    bal_alListener3i
#define alListeneriv                    bal_alListeneriv
#define alGetListenerf                  bal_alGetListenerf
#define alGetListener3f                 bal_alGetListener3f
#define alGetListenerfv                 bal_alGetListenerfv
#define alGetListeneri                  bal_alGetListeneri
#define alGetListener3i                 bal_alGetListener3i
#define alGetListeneriv                 bal_alGetListeneriv
#define alGenSources                    bal_alGenSources
#define alDeleteSources                 bal_alDeleteSources
#define alIsSource                      bal_alIsSource
#define alSourcef                       bal_alSourcef
#define alSource3f                      bal_alSource3f
#define alSourcefv                      bal_alSourcefv
#define alSourcei                       bal_alSourcei
#define alSource3i                      bal_alSource3i
#define alSourceiv                      bal_alSourceiv
#define alGetSourcef                    bal_alGetSourcef
#define alGetSource3f                   bal_alGetSource3f
#define alGetSourcefv                   bal_alGetSourcefv
#define alGetSourcei                    bal_alGetSourcei
#define alGetSource3i                   bal_alGetSource3i
#define alGetSourceiv                   bal_alGetSourceiv
#define alSourcePlayv                   bal_alSourcePlayv
#define alSourceStopv                   bal_alSourceStopv
#define alSourceRewindv                 bal_alSourceRewindv
#define alSourcePausev                  bal_alSourcePausev
#define alSourcePlay                    bal_alSourcePlay
#define alSourceStop                    bal_alSourceStop
#define alSourceRewind                  bal_alSourceRewind
#define alSourcePause                   bal_alSourcePause
#define alSourceQueueBuffers            bal_alSourceQueueBuffers
#define alSourceUnqueueBuffers          bal_alSourceUnqueueBuffers
#define alGenBuffers                    bal_alGenBuffers
#define alDeleteBuffers                 bal_alDeleteBuffers
#define alIsBuffer                      bal_alIsBuffer
#define alBufferData                    bal_alBufferData
#define alBufferf                       bal_alBufferf
#define alBuffer3f                      bal_alBuffer3f
#define alBufferfv                      bal_alBufferfv
#define alBufferi                       bal_alBufferi
#define alBuffer3i                      bal_alBuffer3i
#define alBufferiv                      bal_alBufferiv
#define alGetBufferf                    bal_alGetBufferf
#define alGetBuffer3f                   bal_alGetBuffer3f
#define alGetBufferfv                   bal_alGetBufferfv
#define alGetBufferi                    bal_alGetBufferi
#define alGetBuffer3i                   bal_alGetBuffer3i
#define alGetBufferiv                   bal_alGetBufferiv

/* ALC 1.1 */
#define alcCreateContext                bal_alcCreateContext
#define alcMakeContextCurrent           bal_alcMakeContextCurrent
#define alcProcessContext               bal_alcProcessContext
#define alcSuspendContext               bal_alcSuspendContext
#define alcDestroyContext               bal_alcDestroyContext
#define alcGetCurrentContext            bal_alcGetCurrentContext
#define alcGetContextsDevice            bal_alcGetContextsDevice
#define alcOpenDevice                   bal_alcOpenDevice
#define alcCloseDevice                  bal_alcCloseDevice
#define alcGetError                     bal_alcGetError
#define alcIsExtensionPresent           bal_alcIsExtensionPresent
#define alcGetProcAddress               bal_alcGetProcAddress
#define alcGetEnumValue                 bal_alcGetEnumValue
#define alcGetString                    bal_alcGetString
#define alcGetIntegerv                  bal_alcGetIntegerv
#define alcCaptureOpenDevice            bal_alcCaptureOpenDevice
#define alcCaptureCloseDevice           bal_alcCaptureCloseDevice
#define alcCaptureStart                 bal_alcCaptureStart
#define alcCaptureStop                  bal_alcCaptureStop
#define alcCaptureSamples               bal_alcCaptureSamples

/* EAX 2.0 entry points */
#define EAXGet                          bal_EAXGet
#define EAXSet                          bal_EAXSet

/* Internal functions and globals with C linkage (generic names that could clash with other libraries) */
#define ApplyOffset                     bal_ApplyOffset
#define CaptureThreadProc               bal_CaptureThreadProc
#define CheckEAXSupport                 bal_CheckEAXSupport
#define CheckSourceType                 bal_CheckSourceType
#define DirectSound3DProc               bal_DirectSound3DProc
#define EAXFix                          bal_EAXFix
#define ExitContext                     bal_ExitContext
#define FillBuffer                      bal_FillBuffer
#define FloatInRange                    bal_FloatInRange
#define GetByteOffset                   bal_GetByteOffset
#define GetEAXGuid                      bal_GetEAXGuid
#define GetMaxNum3DMonoBuffers          bal_GetMaxNum3DMonoBuffers
#define GetMaxNumStereoBuffers          bal_GetMaxNumStereoBuffers
#define GetSourceOffset                 bal_GetSourceOffset
#define InitContext                     bal_InitContext
#define InitSourceParams                bal_InitSourceParams
#define InitializeManualAttenuation     bal_InitializeManualAttenuation
#define IsContext                       bal_IsContext
#define LinearGainToMB                  bal_LinearGainToMB
#define LongInRange                     bal_LongInRange
#define ProcessContext                  bal_ProcessContext
#define ReleaseALBuffers                bal_ReleaseALBuffers
#define ResetLocalFXParams              bal_ResetLocalFXParams
#define SetALCError                     bal_SetALCError
#define SetDistanceModel                bal_SetDistanceModel
#define SetNonEAXSourceLevels           bal_SetNonEAXSourceLevels
#define SetSourceLevel                  bal_SetSourceLevel
#define SuspendContext                  bal_SuspendContext
#define SetMixContext                   bal_SetMixContext
#define ThreadProc                      bal_ThreadProc
#define ULongInRange                    bal_ULongInRange
#define UpdateContext                   bal_UpdateContext
#define UpdateListener                  bal_UpdateListener
#define UpdateSource                    bal_UpdateSource
#define alSetError                      bal_alSetError
#define aluCalculateSourceParameters    bal_aluCalculateSourceParameters
#define aluCrossproduct                 bal_aluCrossproduct
#define aluDotproduct                   bal_aluDotproduct
#define aluF2L                          bal_aluF2L
#define aluF2S                          bal_aluF2S
#define aluMatrixVector                 bal_aluMatrixVector
#define aluMixData                      bal_aluMixData
#define aluNormalize                    bal_aluNormalize
#define eax2BufferGet                   bal_eax2BufferGet
#define eax2BufferSet                   bal_eax2BufferSet
#define eax2ListenerGet                 bal_eax2ListenerGet
#define eax2ListenerSet                 bal_eax2ListenerSet
#define alThunkInit                     bal_alThunkInit
#define alThunkExit                     bal_alThunkExit
#define alThunkAddEntry                 bal_alThunkAddEntry
#define alThunkRemoveEntry              bal_alThunkRemoveEntry
#define alThunkLookupEntry              bal_alThunkLookupEntry
#define g_mutex                         bal_g_mutex
#define g_pContextList                  bal_g_pContextList
#define g_ulContextCount                bal_g_ulContextCount
#define g_pCaptureDevice                bal_g_pCaptureDevice
#define bEAX2Initialized                bal_bEAX2Initialized
#define DSPROPSETID_EAX20_BufferProperties      bal_DSPROPSETID_EAX20_BufferProperties
#define DSPROPSETID_EAX20_ListenerProperties    bal_DSPROPSETID_EAX20_ListenerProperties

#endif /* BAL_PREFIX_H */
