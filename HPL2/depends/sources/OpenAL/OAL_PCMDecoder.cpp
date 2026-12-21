/**
	@file OAL_PCMDecoder.cpp
	Decodes WAV and FLAC files to 16 bit PCM for OpenAL, with dr_wav and dr_flac.
*/

#include "OpenAL/OAL_PCMDecoder.h"
#include "system/Platform.h"
#include "system/String.h"
#include "system/LowLevelSystem.h"

#include <stdlib.h>
#include <string.h>

//Same options as OAL_DrLibs.cpp, where the code is compiled
#define DR_WAV_NO_STDIO
#define DR_FLAC_NO_STDIO
#include "dr_libs/dr_wav.h"
#include "dr_libs/dr_flac.h"

//-----------------------------------------------------------------------------------

#define OAL_PCM_MAX_CHANNELS		8
#define OAL_PCM_MAX_FREQUENCY		384000
#define OAL_PCM_DOWNMIX_FRAMES		1024

//-----------------------------------------------------------------------------------

///////////////////////////////////////////////////////////
// FILE* callbacks for the decoders
///////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------------

static size_t OAL_PCM_Read(void* apUserData, void* apBufferOut, size_t alBytesToRead)
{
	return fread(apBufferOut, 1, alBytesToRead, (FILE*)apUserData);
}

static bool OAL_PCM_Seek(void* apUserData, int alOffset, int alWhence)
{
	return fseek((FILE*)apUserData, alOffset, alWhence) == 0;
}

static bool OAL_PCM_Tell(void* apUserData, long long* apCursor)
{
	long lPos = ftell((FILE*)apUserData);
	if(lPos < 0)
		return false;

	*apCursor = lPos;
	return true;
}

//-----------------------------------------------------------------------------------

static drwav_bool32 OAL_WAV_Seek(void* apUserData, int alOffset, drwav_seek_origin aOrigin)
{
	int lWhence = (aOrigin == DRWAV_SEEK_SET) ? SEEK_SET : (aOrigin == DRWAV_SEEK_CUR) ? SEEK_CUR : SEEK_END;
	return OAL_PCM_Seek(apUserData, alOffset, lWhence) ? DRWAV_TRUE : DRWAV_FALSE;
}

static drwav_bool32 OAL_WAV_Tell(void* apUserData, drwav_int64* apCursor)
{
	long long lPos = 0;
	if(OAL_PCM_Tell(apUserData, &lPos) == false)
		return DRWAV_FALSE;

	*apCursor = (drwav_int64)lPos;
	return DRWAV_TRUE;
}

static drflac_bool32 OAL_FLAC_Seek(void* apUserData, int alOffset, drflac_seek_origin aOrigin)
{
	int lWhence = (aOrigin == DRFLAC_SEEK_SET) ? SEEK_SET : (aOrigin == DRFLAC_SEEK_CUR) ? SEEK_CUR : SEEK_END;
	return OAL_PCM_Seek(apUserData, alOffset, lWhence) ? DRFLAC_TRUE : DRFLAC_FALSE;
}

static drflac_bool32 OAL_FLAC_Tell(void* apUserData, drflac_int64* apCursor)
{
	long long lPos = 0;
	if(OAL_PCM_Tell(apUserData, &lPos) == false)
		return DRFLAC_FALSE;

	*apCursor = (drflac_int64)lPos;
	return DRFLAC_TRUE;
}

//-----------------------------------------------------------------------------------

///////////////////////////////////////////////////////////
// Downmix
///////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------------

enum eOAL_Speaker
{
	eOAL_Speaker_FrontLeft,
	eOAL_Speaker_FrontRight,
	eOAL_Speaker_FrontCenter,
	eOAL_Speaker_LFE,
	eOAL_Speaker_BackLeft,
	eOAL_Speaker_BackRight,
	eOAL_Speaker_BackCenter,
	eOAL_Speaker_SideLeft,
	eOAL_Speaker_SideRight
};

//Default channel order of WAV and FLAC files with 3 to 8 channels (the order of the WAV
//channel mask bits, which FLAC uses too)
static const eOAL_Speaker gvSpeakers3[] = { eOAL_Speaker_FrontLeft, eOAL_Speaker_FrontRight, eOAL_Speaker_FrontCenter };
static const eOAL_Speaker gvSpeakers4[] = { eOAL_Speaker_FrontLeft, eOAL_Speaker_FrontRight, eOAL_Speaker_BackLeft, eOAL_Speaker_BackRight };
static const eOAL_Speaker gvSpeakers5[] = { eOAL_Speaker_FrontLeft, eOAL_Speaker_FrontRight, eOAL_Speaker_FrontCenter,
											eOAL_Speaker_BackLeft, eOAL_Speaker_BackRight };
static const eOAL_Speaker gvSpeakers6[] = { eOAL_Speaker_FrontLeft, eOAL_Speaker_FrontRight, eOAL_Speaker_FrontCenter,
											eOAL_Speaker_LFE, eOAL_Speaker_BackLeft, eOAL_Speaker_BackRight };
static const eOAL_Speaker gvSpeakers7[] = { eOAL_Speaker_FrontLeft, eOAL_Speaker_FrontRight, eOAL_Speaker_FrontCenter,
											eOAL_Speaker_LFE, eOAL_Speaker_BackCenter, eOAL_Speaker_SideLeft, eOAL_Speaker_SideRight };
static const eOAL_Speaker gvSpeakers8[] = { eOAL_Speaker_FrontLeft, eOAL_Speaker_FrontRight, eOAL_Speaker_FrontCenter,
											eOAL_Speaker_LFE, eOAL_Speaker_BackLeft, eOAL_Speaker_BackRight,
											eOAL_Speaker_SideLeft, eOAL_Speaker_SideRight };

static const eOAL_Speaker* GetSpeakers(int alChannels)
{
	switch(alChannels)
	{
	case 3: return gvSpeakers3;
	case 4: return gvSpeakers4;
	case 5: return gvSpeakers5;
	case 6: return gvSpeakers6;
	case 7: return gvSpeakers7;
	case 8: return gvSpeakers8;
	}
	return NULL;
}

//-----------------------------------------------------------------------------------

///////////////////////////////////////////////////////////
// cOAL_PCMDecoder
///////////////////////////////////////////////////////////

//-----------------------------------------------------------------------------------

cOAL_PCMDecoder::cOAL_PCMDecoder()
{
	mpFile = NULL;
	mpWav = NULL;
	mpFlac = NULL;
	mpDownmixBuffer = NULL;

	mlFileChannels = 0;
	mlOutChannels = 0;
	mlFrequency = 0;
	mlTotalFrames = 0;
	mFormat = 0;

	for(int i=0; i<8; ++i)
	{
		mvDownmixLeft[i] = 0;
		mvDownmixRight[i] = 0;
	}
}

cOAL_PCMDecoder::~cOAL_PCMDecoder()
{
	Close();
}

//-----------------------------------------------------------------------------------

bool cOAL_PCMDecoder::ReadFileInfo(const wstring& asFilename, eOAL_PCMFileType aType, int& alChannels, double& afTotalTime)
{
	alChannels = 0;
	afTotalTime = 0;

	FILE* pFile = hpl::cPlatform::OpenFile(asFilename, L"rb");
	if(pFile == NULL)
		return false;

	unsigned int lChannels = 0;
	unsigned int lFrequency = 0;
	long long lFrames = 0;
	bool bOk = false;

	if(aType == eOAL_PCMFileType_WAV)
	{
		drwav* pWav = (drwav*)malloc(sizeof(drwav));
		if(pWav && drwav_init(pWav, OAL_PCM_Read, OAL_WAV_Seek, OAL_WAV_Tell, pFile, NULL))
		{
			lChannels = pWav->channels;
			lFrequency = pWav->sampleRate;
			lFrames = (long long)pWav->totalPCMFrameCount;
			drwav_uninit(pWav);
			bOk = true;
		}
		free(pWav);
	}
	else
	{
		drflac* pFlac = drflac_open(OAL_PCM_Read, OAL_FLAC_Seek, OAL_FLAC_Tell, pFile, NULL);
		if(pFlac)
		{
			lChannels = pFlac->channels;
			lFrequency = pFlac->sampleRate;
			lFrames = (long long)pFlac->totalPCMFrameCount;
			drflac_close(pFlac);
			bOk = true;
		}
	}
	fclose(pFile);

	if(bOk == false || lChannels < 1 || lChannels > OAL_PCM_MAX_CHANNELS || lFrequency < 1 || lFrequency > OAL_PCM_MAX_FREQUENCY)
		return false;

	alChannels = (int)lChannels;
	if(lFrames > 0)
		afTotalTime = (double)lFrames / (double)lFrequency;

	return true;
}

//-----------------------------------------------------------------------------------

bool cOAL_PCMDecoder::Open(const wstring& asFilename, eOAL_PCMFileType aType)
{
	Close();

	string sFile = hpl::cString::To8Char(asFilename);

	mpFile = hpl::cPlatform::OpenFile(asFilename, L"rb");
	if(mpFile == NULL)
		return false;

	unsigned int lFileChannels = 0;
	unsigned int lFrequency = 0;

	if(aType == eOAL_PCMFileType_WAV)
	{
		drwav* pWav = (drwav*)malloc(sizeof(drwav));
		if(pWav == NULL || drwav_init(pWav, OAL_PCM_Read, OAL_WAV_Seek, OAL_WAV_Tell, mpFile, NULL) == DRWAV_FALSE)
		{
			hpl::Error("'%s' is not a WAV file dr_wav can read\n", sFile.c_str());
			free(pWav);
			Close();
			return false;
		}
		mpWav = pWav;

		lFileChannels = pWav->channels;
		lFrequency = pWav->sampleRate;
		mlTotalFrames = (long long)pWav->totalPCMFrameCount;
	}
	else
	{
		drflac* pFlac = drflac_open(OAL_PCM_Read, OAL_FLAC_Seek, OAL_FLAC_Tell, mpFile, NULL);
		if(pFlac == NULL)
		{
			hpl::Error("'%s' is not a FLAC file dr_flac can read\n", sFile.c_str());
			Close();
			return false;
		}
		mpFlac = pFlac;

		lFileChannels = pFlac->channels;
		lFrequency = pFlac->sampleRate;
		mlTotalFrames = (long long)pFlac->totalPCMFrameCount;
	}

	if(lFileChannels < 1 || lFileChannels > OAL_PCM_MAX_CHANNELS)
	{
		hpl::Error("'%s' has %u channels, sounds can have 1 to %d\n", sFile.c_str(), lFileChannels, OAL_PCM_MAX_CHANNELS);
		Close();
		return false;
	}
	if(lFrequency < 1 || lFrequency > OAL_PCM_MAX_FREQUENCY)
	{
		hpl::Error("'%s' has an unusable sample rate (%u Hz)\n", sFile.c_str(), lFrequency);
		Close();
		return false;
	}
	if(mlTotalFrames < 0)
		mlTotalFrames = 0;

	mlFileChannels = (int)lFileChannels;
	mlFrequency = (int)lFrequency;
	mlOutChannels = mlFileChannels;
	mFormat = GetFormatForChannels(mlFileChannels);

	////////////////////////////////
	// No OpenAL format for these channels: mix down to stereo
	if(mFormat == 0)
	{
		const eOAL_Speaker* pSpeakers = GetSpeakers(mlFileChannels);
		mFormat = GetFormatForChannels(2);
		if(pSpeakers == NULL || mFormat == 0)
		{
			hpl::Error("'%s' has %d channels and the sound device can't play them\n", sFile.c_str(), mlFileChannels);
			Close();
			return false;
		}

		const float fSide = 0.7071f;
		float fSumLeft = 0;
		float fSumRight = 0;
		for(int i=0; i<mlFileChannels; ++i)
		{
			float fLeft = 0, fRight = 0;
			switch(pSpeakers[i])
			{
			case eOAL_Speaker_FrontLeft:	fLeft = 1;							break;
			case eOAL_Speaker_FrontRight:	fRight = 1;							break;
			case eOAL_Speaker_FrontCenter:	fLeft = fSide; fRight = fSide;		break;
			case eOAL_Speaker_LFE:											break;
			case eOAL_Speaker_BackLeft:		fLeft = fSide;						break;
			case eOAL_Speaker_BackRight:	fRight = fSide;						break;
			case eOAL_Speaker_BackCenter:	fLeft = 0.5f; fRight = 0.5f;		break;
			case eOAL_Speaker_SideLeft:		fLeft = fSide;						break;
			case eOAL_Speaker_SideRight:	fRight = fSide;						break;
			}
			mvDownmixLeft[i] = fLeft;
			mvDownmixRight[i] = fRight;
			fSumLeft += fLeft;
			fSumRight += fRight;
		}

		//Scaled so a full scale signal on every channel can't clip
		for(int i=0; i<mlFileChannels; ++i)
		{
			if(fSumLeft > 0) mvDownmixLeft[i] /= fSumLeft;
			if(fSumRight > 0) mvDownmixRight[i] /= fSumRight;
		}

		mpDownmixBuffer = (short*)malloc(OAL_PCM_DOWNMIX_FRAMES * mlFileChannels * sizeof(short));
		if(mpDownmixBuffer == NULL)
		{
			Close();
			return false;
		}
		mlOutChannels = 2;

		hpl::Warning("'%s' has %d channels and the sound device has no format for them, mixing down to stereo\n",
					sFile.c_str(), mlFileChannels);
	}

	return true;
}

//-----------------------------------------------------------------------------------

void cOAL_PCMDecoder::Close()
{
	if(mpWav)
	{
		drwav_uninit((drwav*)mpWav);
		free(mpWav);
		mpWav = NULL;
	}
	if(mpFlac)
	{
		drflac_close((drflac*)mpFlac);
		mpFlac = NULL;
	}
	if(mpFile)
	{
		fclose(mpFile);
		mpFile = NULL;
	}
	if(mpDownmixBuffer)
	{
		free(mpDownmixBuffer);
		mpDownmixBuffer = NULL;
	}

	mlFileChannels = 0;
	mlOutChannels = 0;
	mlFrequency = 0;
	mlTotalFrames = 0;
	mFormat = 0;
}

//-----------------------------------------------------------------------------------

long long cOAL_PCMDecoder::GetCurrentFrame()
{
	if(mpWav)
	{
		drwav_uint64 lCursor = 0;
		if(drwav_get_cursor_in_pcm_frames((drwav*)mpWav, &lCursor) != DRWAV_SUCCESS)
			return 0;
		return (long long)lCursor;
	}
	if(mpFlac)
		return (long long)((drflac*)mpFlac)->currentPCMFrame;

	return 0;
}

//-----------------------------------------------------------------------------------

long cOAL_PCMDecoder::ReadFileFrames(short* apDest, long alFrames)
{
	long lTotal = 0;
	while(lTotal < alFrames)
	{
		drwav_uint64 lWanted = (drwav_uint64)(alFrames - lTotal);
		drwav_uint64 lRead = 0;
		short* pDest = apDest + lTotal * mlFileChannels;

		if(mpWav)
			lRead = drwav_read_pcm_frames_s16((drwav*)mpWav, lWanted, pDest);
		else if(mpFlac)
			lRead = drflac_read_pcm_frames_s16((drflac*)mpFlac, lWanted, pDest);

		//End of the file, or a decode error: the decoders return what they could read
		if(lRead == 0)
			break;

		lTotal += (long)lRead;
	}
	return lTotal;
}

//-----------------------------------------------------------------------------------

long cOAL_PCMDecoder::ReadFrames(short* apDest, long alFrames)
{
	if(IsOpen() == false || alFrames <= 0)
		return 0;

	//Stop at the length in the header. Some FLAC encoders pad the last block to the full
	//block size, which would add up to a block of silence or noise at the end (and before
	//every loop).
	if(mlTotalFrames > 0)
	{
		long long lLeft = mlTotalFrames - GetCurrentFrame();
		if(lLeft <= 0)
			return 0;
		if(lLeft < alFrames)
			alFrames = (long)lLeft;
	}

	if(mpDownmixBuffer == NULL)
		return ReadFileFrames(apDest, alFrames);

	long lTotal = 0;
	while(lTotal < alFrames)
	{
		long lWanted = alFrames - lTotal;
		if(lWanted > OAL_PCM_DOWNMIX_FRAMES)
			lWanted = OAL_PCM_DOWNMIX_FRAMES;

		long lRead = ReadFileFrames(mpDownmixBuffer, lWanted);
		if(lRead <= 0)
			break;

		Downmix(mpDownmixBuffer, apDest + lTotal * 2, lRead);
		lTotal += lRead;

		if(lRead < lWanted)
			break;
	}
	return lTotal;
}

//-----------------------------------------------------------------------------------

void cOAL_PCMDecoder::Downmix(const short* apSrc, short* apDest, long alFrames)
{
	for(long i=0; i<alFrames; ++i)
	{
		const short* pFrame = apSrc + i * mlFileChannels;
		float fLeft = 0, fRight = 0;
		for(int c=0; c<mlFileChannels; ++c)
		{
			fLeft += pFrame[c] * mvDownmixLeft[c];
			fRight += pFrame[c] * mvDownmixRight[c];
		}

		if(fLeft > 32767.0f) fLeft = 32767.0f;
		if(fLeft < -32768.0f) fLeft = -32768.0f;
		if(fRight > 32767.0f) fRight = 32767.0f;
		if(fRight < -32768.0f) fRight = -32768.0f;

		apDest[i*2] = (short)fLeft;
		apDest[i*2+1] = (short)fRight;
	}
}

//-----------------------------------------------------------------------------------

bool cOAL_PCMDecoder::SeekToFrame(long long alFrame)
{
	if(alFrame < 0)
		alFrame = 0;
	if(mlTotalFrames > 0 && alFrame > mlTotalFrames)
		alFrame = mlTotalFrames;

	if(mpWav)
		return drwav_seek_to_pcm_frame((drwav*)mpWav, (drwav_uint64)alFrame) == DRWAV_TRUE;
	if(mpFlac)
		return drflac_seek_to_pcm_frame((drflac*)mpFlac, (drflac_uint64)alFrame) == DRFLAC_TRUE;

	return false;
}

//-----------------------------------------------------------------------------------

ALenum cOAL_PCMDecoder::GetFormatForChannels(int alChannels)
{
	if(alChannels == 1) return AL_FORMAT_MONO16;
	if(alChannels == 2) return AL_FORMAT_STEREO16;

	//Quad, 5.1, 6.1 and 7.1 need AL_EXT_MCFORMATS (OpenAL Soft and most hardware drivers)
	const char* sName = NULL;
	switch(alChannels)
	{
	case 4: sName = "AL_FORMAT_QUAD16";		break;
	case 6: sName = "AL_FORMAT_51CHN16";	break;
	case 7: sName = "AL_FORMAT_61CHN16";	break;
	case 8: sName = "AL_FORMAT_71CHN16";	break;
	default: return 0;
	}

	if(alIsExtensionPresent("AL_EXT_MCFORMATS") != AL_TRUE)
		return 0;

	ALenum format = alGetEnumValue(sName);
	if(format == 0 || format == -1)
		return 0;

	return format;
}

//-----------------------------------------------------------------------------------
