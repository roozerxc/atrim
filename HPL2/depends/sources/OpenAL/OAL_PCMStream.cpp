/**
	@file OAL_PCMStream.cpp
	Stream decoded from a WAV or FLAC file
*/

#include "OpenAL/OAL_PCMStream.h"
#include "OpenAL/OAL_Buffer.h"
#include "system/String.h"
#include "system/LowLevelSystem.h"

#include <stdlib.h>

//-----------------------------------------------------------------------------------

//Refills are scaled up to this many times the configured buffer size
#define OAL_PCM_STREAM_MAX_SCALE 8

//-----------------------------------------------------------------------------------

cOAL_PCMStream::cOAL_PCMStream(eOAL_PCMFileType aType) : mType(aType)
{
	mpReadBuffer = NULL;
	mlReadFrames = 0;
}

//-----------------------------------------------------------------------------------

cOAL_PCMStream::~cOAL_PCMStream()
{
	//Before the file is closed: the stream thread may be reading it
	StopAndWaitForDecode();
	Destroy();
}

//-----------------------------------------------------------------------------------

bool cOAL_PCMStream::CreateFromFile(const wstring &asFilename)
{
	if(mbStatus == false)
		return false;

	msFilename = asFilename;

	if(mDecoder.Open(asFilename, mType) == false)
	{
		mbStatus = false;
		return false;
	}

	mlChannels = mDecoder.GetChannels();
	mFormat = mDecoder.GetFormat();
	mlFrequency = mDecoder.GetFrequency();
	mlSamples = (long)mDecoder.GetTotalFrames();
	mfTotalTime = (double)mDecoder.GetTotalFrames() / (double)mlFrequency;

	////////////////////////////////
	// Refill size: the configured buffer size, times how much more data per second the file
	// has than 44.1 kHz 16 bit stereo (96 kHz or 5.1 would otherwise drain the buffers 2-3
	// times faster than the Ogg streams the size was set for). Whole frames only.
	const int lFrameSize = mDecoder.GetFrameSize();
	const double fBytesPerSec = (double)lFrameSize * (double)mlFrequency;
	int lScale = (int)(fBytesPerSec / (44100.0 * 4.0) + 0.999);
	if(lScale < 1) lScale = 1;
	if(lScale > OAL_PCM_STREAM_MAX_SCALE) lScale = OAL_PCM_STREAM_MAX_SCALE;

	mlReadFrames = (long)((mlBufferSize * lScale) / lFrameSize);
	if(mlReadFrames < 1)
		mlReadFrames = 1;

	mpReadBuffer = (short*)malloc((size_t)mlReadFrames * lFrameSize);
	if(mpReadBuffer == NULL)
	{
		mDecoder.Close();
		mbStatus = false;
		return false;
	}

	return true;
}

//-----------------------------------------------------------------------------------

void cOAL_PCMStream::Destroy()
{
	mDecoder.Close();

	if(mpReadBuffer)
	{
		free(mpReadBuffer);
		mpReadBuffer = NULL;
	}
}

//-----------------------------------------------------------------------------------

bool cOAL_PCMStream::Stream(cOAL_Buffer* apDestBuffer)
{
	if(mpReadBuffer == NULL)
	{
		mbEOF = true;
		return false;
	}

	double fStartTime = GetTime();

	//The decoders stop at the end of the file or at data they can't decode, and play what
	//came before it, so a damaged file ends early instead of looping on the error.
	long lFrames = mDecoder.ReadFrames(mpReadBuffer, mlReadFrames);

	if(lFrames > 0)
	{
		if(apDestBuffer->Feed(mpReadBuffer, (int)(lFrames * mDecoder.GetFrameSize()), fStartTime) == false)
			mbStatus = false;
	}
	else
		mbEOF = true;

	return lFrames > 0;
}

//-----------------------------------------------------------------------------------

void cOAL_PCMStream::Seek(float afWhere, bool abForceRebuffer)
{
	mbEOF = false;

	if(afWhere < 0)
		afWhere = 0;
	if(afWhere > 1)
		afWhere = 1;

	//Length unknown (some FLAC encoders): only the start can be found
	long long lFrame = 0;
	if(mDecoder.GetTotalFrames() > 0)
		lFrame = (long long)((double)afWhere * (double)mDecoder.GetTotalFrames());

	if(mDecoder.SeekToFrame(lFrame) == false)
	{
		//Can't seek in this file: start from the beginning rather than nowhere
		if(lFrame == 0 || mDecoder.SeekToFrame(0) == false)
			mbEOF = true;
	}

	if(abForceRebuffer)
		mbNeedsRebuffering = true;
}

//-----------------------------------------------------------------------------------

double cOAL_PCMStream::GetTime()
{
	if(mlFrequency <= 0)
		return 0;

	return (double)mDecoder.GetCurrentFrame() / (double)mlFrequency;
}

//-----------------------------------------------------------------------------------
