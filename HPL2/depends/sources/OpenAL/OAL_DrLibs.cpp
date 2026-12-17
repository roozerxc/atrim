#define DR_WAV_NO_STDIO
#define DR_FLAC_NO_STDIO

#define DR_WAV_IMPLEMENTATION
#include "dr_libs/dr_wav.h"

// dr_flac uses _BitScanReverse(64) on MSVC. These only exist as intrinsics,
// so force them on, or Debug builds (/Oi off) fail to link.
#if defined(_MSC_VER)
#include <intrin.h>
#pragma intrinsic(_BitScanReverse)
#if defined(_M_X64)
#pragma intrinsic(_BitScanReverse64)
#endif
#endif

#define DR_FLAC_IMPLEMENTATION
#include "dr_libs/dr_flac.h"

// something for the future ...

/*
#define DR_MP3_IMPLEMENTATION
#include "dr_libs/dr_mp3.h"
*/
