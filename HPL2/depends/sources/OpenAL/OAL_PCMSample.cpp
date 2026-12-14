/**
	@file OAL_PCMSample.cpp
	Sample loaded whole from a WAV or FLAC file
*/

#include "OpenAL/OAL_PCMSample.h"
#include "OpenAL/OAL_Buffer.h"

#include <stdlib.h>
#include <string.h>

#include "system/MemoryManager.h"
#include "system/String.h"
#include "system/LowLevelSystem.h"

//-----------------------------------------------------------------------------------

//Largest decoded sample, as for Ogg samples: 10 minutes of 48 kHz 16 bit stereo. Longer
//sounds should be streamed (music, or AutoStreamKB in the config).
static const long long kMaxSampleBytes = 10LL * 60 * 48000 * 2 * 2;

//Read size when the file doesn't give its length
static const long kChunkFrames = 16384;

//-----------------------------------------------------------------------------------

bool cOAL_PCMSample::CreateFromFile(const wstring &asFilename)
{
	if(mbStatus == false)
		return false;

	Reset();

	msFilename = asFilename;
	string sFile = hpl::cString::To8Char(asFilename);

	cOAL_PCMDecoder decoder;
	if(decoder.Open(asFilename, mType) == false)
	{
		mbStatus = false;
		return false;
	}

	mlChannels = decoder.GetChannels();
	mFormat = decoder.GetFormat();
	mlFrequency = decoder.GetFrequency();

	const long long lFrameSize = decoder.GetFrameSize();
	const long long lMaxFrames = kMaxSampleBytes / lFrameSize;

	long long lTotalFrames = decoder.GetTotalFrames();
	if(lTotalFrames > lMaxFrames)
	{
		hpl::Error("'%s' is too long to load whole (%.0f s), stream it instead\n", sFile.c_str(),
					(double)lTotalFrames / (double)mlFrequency);
		mbStatus = false;
		return false;
	}

	////////////////////////////////
	// Decode the whole file. Grows the buffer when the length isn't known.
	long long lCapacity = lTotalFrames > 0 ? lTotalFrames : kChunkFrames;
	short* pPCM = (short*)hplMalloc((size_t)(lCapacity * lFrameSize));
	if(pPCM == NULL)
	{
		mbStatus = false;
		return false;
	}

	long long lFrames = 0;
	for(;;)
	{
		if(lFrames == lCapacity)
		{
			//Known length: done. Unknown: make room for more.
			if(lTotalFrames > 0)
				break;
			if(lCapacity >= lMaxFrames)
			{
				hpl::Error("'%s' is too long to load whole, stream it instead\n", sFile.c_str());
				hplFree(pPCM);
				mbStatus = false;
				return false;
			}

			long long lNewCapacity = lCapacity * 2;
			if(lNewCapacity > lMaxFrames)
				lNewCapacity = lMaxFrames;

			short* pNew = (short*)hplMalloc((size_t)(lNewCapacity * lFrameSize));
			if(pNew == NULL)
			{
				hplFree(pPCM);
				mbStatus = false;
				return false;
			}
			memcpy(pNew, pPCM, (size_t)(lFrames * lFrameSize));
			hplFree(pPCM);
			pPCM = pNew;
			lCapacity = lNewCapacity;
		}

		long long lWanted = lCapacity - lFrames;
		if(lWanted > kChunkFrames * 16)
			lWanted = kChunkFrames * 16;

		long lRead = decoder.ReadFrames(pPCM + lFrames * decoder.GetChannels(), (long)lWanted);
		if(lRead <= 0)
			break;

		lFrames += lRead;
	}

	if(lTotalFrames > 0 && lFrames < lTotalFrames)
	{
		//Truncated or damaged: play what could be decoded
		hpl::Warning("'%s' ended after %d of %d frames\n", sFile.c_str(), (int)lFrames, (int)lTotalFrames);
	}

	decoder.Close();

	if(lFrames == 0)
	{
		hplFree(pPCM);
		mbStatus = false;
		return false;
	}

	mlSamples = (long)lFrames;
	mfTotalTime = (double)lFrames / (double)mlFrequency;

	mbStatus = mvBuffers[0]->Feed((ALvoid*)pPCM, (int)(lFrames * lFrameSize));
	hplFree(pPCM);

	return mbStatus;
}

//-----------------------------------------------------------------------------------
