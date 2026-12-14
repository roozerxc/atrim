/**
	@file OAL_PCMStream.h
	Stream decoded from a WAV or FLAC file (see OAL_PCMDecoder.h)
*/

#ifndef _OAL_PCMSTREAM_H
#define _OAL_PCMSTREAM_H

#include "OAL_Stream.h"
#include "OAL_PCMDecoder.h"

//-----------------------------------------------------------------------------------

class cOAL_PCMStream : public cOAL_Stream
{
public:
	cOAL_PCMStream(eOAL_PCMFileType aType);
	~cOAL_PCMStream();

	void Seek(float afWhere, bool abForceRebuffer);

protected:
	bool CreateFromFile(const wstring &asFilename);
	void Destroy();

	bool Stream(cOAL_Buffer* apDestBuffer);
	double GetTime();

	eOAL_PCMFileType mType;
	cOAL_PCMDecoder mDecoder;

	//Refill buffer, mlReadFrames frames. Larger than the configured stream buffer size for
	//files with more data per second than 44.1 kHz stereo, so each OpenAL buffer still holds
	//about as much time.
	short* mpReadBuffer;
	long mlReadFrames;
};

//-----------------------------------------------------------------------------------

#endif // _OAL_PCMSTREAM_H
