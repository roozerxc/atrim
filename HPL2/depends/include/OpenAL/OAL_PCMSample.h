/**
	@file OAL_PCMSample.h
	Sample loaded whole from a WAV or FLAC file (see OAL_PCMDecoder.h)
*/

#ifndef _OAL_PCMSAMPLE_H
#define _OAL_PCMSAMPLE_H

#include "OAL_Sample.h"
#include "OAL_PCMDecoder.h"

//-----------------------------------------------------------------------------------

class cOAL_PCMSample : public cOAL_Sample
{
public:
	cOAL_PCMSample(eOAL_PCMFileType aType) : mType(aType) {}

	bool CreateFromFile(const wstring& asFilename);

protected:
	eOAL_PCMFileType mType;
};

//-----------------------------------------------------------------------------------

#endif // _OAL_PCMSAMPLE_H
