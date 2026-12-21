/**
	@file OAL_PCMDecoder.h
	Decodes WAV and FLAC files to 16 bit PCM for OpenAL, with dr_wav and dr_flac.
	Used by cOAL_PCMSample (whole file into one buffer) and cOAL_PCMStream (refills).
*/

#ifndef _OAL_PCMDECODER_H
#define _OAL_PCMDECODER_H

#include "OAL_Types.h"
#include <stdio.h>

//-----------------------------------------------------------------------------------

enum eOAL_PCMFileType
{
	eOAL_PCMFileType_WAV,
	eOAL_PCMFileType_FLAC
};

//-----------------------------------------------------------------------------------

class cOAL_PCMDecoder
{
public:
	cOAL_PCMDecoder();
	~cOAL_PCMDecoder();

	//Opens the file and reads its header. Fails on files the device can't play (no channels,
	//more than 8, bad sample rate). Files with 3 to 8 channels are mixed down to stereo when
	//the device has no OpenAL format for them.
	bool Open(const wstring& asFilename, eOAL_PCMFileType aType);
	void Close();

	inline bool IsOpen() { return mpWav != NULL || mpFlac != NULL; }

	//Channels and format of the decoded data (after any downmix)
	inline int GetChannels() { return mlOutChannels; }
	inline ALenum GetFormat() { return mFormat; }
	inline int GetFileChannels() { return mlFileChannels; }
	inline int GetFrequency() { return mlFrequency; }
	inline int GetFrameSize() { return mlOutChannels * 2; }

	//0 when the file doesn't say (FLAC written by some streaming encoders)
	inline long long GetTotalFrames() { return mlTotalFrames; }
	long long GetCurrentFrame();

	//Decodes up to alFrames frames of 16 bit native endian PCM. Returns the frames written,
	//0 at the end of the file or on a decode error.
	long ReadFrames(short* apDest, long alFrames);
	bool SeekToFrame(long long alFrame);

	//The OpenAL format for 16 bit data with this many channels, or 0 if the device has none
	static ALenum GetFormatForChannels(int alChannels);

	//Channels and length of a file, from its header only (no OpenAL device needed). The length
	//is 0 when the file doesn't say.
	static bool ReadFileInfo(const wstring& asFilename, eOAL_PCMFileType aType, int& alChannels, double& afTotalTime);

private:
	long ReadFileFrames(short* apDest, long alFrames);
	void Downmix(const short* apSrc, short* apDest, long alFrames);

	FILE* mpFile;
	//drwav* and drflac* (anonymous structs in the dr_libs headers, so not declared here)
	void* mpWav;
	void* mpFlac;

	int mlFileChannels;
	int mlOutChannels;
	int mlFrequency;
	long long mlTotalFrames;
	ALenum mFormat;

	//Downmix: weights of each file channel in the left and right output, and a scratch buffer
	//for the file's frames
	float mvDownmixLeft[8];
	float mvDownmixRight[8];
	short* mpDownmixBuffer;
};

//-----------------------------------------------------------------------------------

#endif // _OAL_PCMDECODER_H
