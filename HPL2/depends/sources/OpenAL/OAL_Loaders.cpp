/**
	@file OAL_Loaders.cpp
	@author Luis Rodero
	@date 2006-10-02
	@version 0.1
	Implementation of Loading/Unloading functions
*/

#include "OpenAL/OAL_Loaders.h"
#include "OpenAL/OAL_Device.h"
#include "OpenAL/OAL_Sample.h"
#include "OpenAL/OAL_Stream.h"
#include "OpenAL/OAL_OggHelper.h"
#include "OpenAL/OAL_PCMDecoder.h"
#include "system/String.h"

extern cOAL_Device* gpDevice;

//------------------------------------------------------------------------

///////////////////////////////////////////////////////////
//
//
///////////////////////////////////////////////////////////

//------------------------------------------------------------------------

cOAL_Sample* OAL_Sample_Load(const wstring& asFilename)
{
	if(gpDevice==NULL) return NULL;

	return gpDevice->LoadSample(asFilename);
}

//------------------------------------------------------------------------

///////////////////////////////////////////////////////////
//
//
///////////////////////////////////////////////////////////

//------------------------------------------------------------------------

void OAL_Sample_Unload(cOAL_Sample* apSample)
{
	if (gpDevice == NULL) return;

	gpDevice->UnloadSample(apSample);
}

//------------------------------------------------------------------------

///////////////////////////////////////////////////////////
//
//
///////////////////////////////////////////////////////////

//------------------------------------------------------------------------

cOAL_Stream* OAL_Stream_Load(const wstring& asFilename)
{
	if(gpDevice==NULL) return NULL;
	
	return gpDevice->LoadStream(asFilename);
}

//------------------------------------------------------------------------

///////////////////////////////////////////////////////////
//
//
///////////////////////////////////////////////////////////

//------------------------------------------------------------------------

void OAL_Stream_Unload(cOAL_Stream* apStream)
{
	if (gpDevice == NULL) return;
	gpDevice->UnloadStream(apStream);
}

//------------------------------------------------------------------------

void OAL_Sample_SetLoop(cOAL_Sample* apSample, bool abLoop)
{
	if (gpDevice == NULL) return;
    
	if (apSample) 
		apSample->SetLoop(abLoop);
}

//------------------------------------------------------------------------

void OAL_Stream_SetLoop(cOAL_Stream* apStream, bool abLoop)
{
	if (gpDevice == NULL) return;
    
	if (apStream) 
		apStream->SetLoop(abLoop);
}

//------------------------------------------------------------------------

int	OAL_Sample_GetChannels(cOAL_Sample* apSample)
{
	if (gpDevice == NULL) return 0;

	if (apSample != NULL)
		return (apSample->GetChannels());

	return 0;
}

//------------------------------------------------------------------------

size_t	OAL_Sample_GetMemorySize(cOAL_Sample* apSample)
{
	if (gpDevice == NULL || apSample == NULL) return 0;

	//GetBytesPerSample is for one channel
	return (size_t)(apSample->GetTotalTime() * apSample->GetFrequency()) * apSample->GetChannels() * apSample->GetBytesPerSample();
}

//------------------------------------------------------------------------

int	OAL_Stream_GetChannels(cOAL_Stream* apStream)
{
	if (gpDevice == NULL) return 0;

	if (apStream != NULL)
		return (apStream->GetChannels());

	return 0;
}

//------------------------------------------------------------------------

//------------------------------------------------------------------------

bool OAL_File_GetInfo(const wstring& asFilename, int& alChannels, double& afTotalTime)
{
	alChannels = 0;
	afTotalTime = 0;

	//Same formats, picked the same way, as cOAL_Device::LoadSample / LoadStream
	wstring strExt = hpl::cString::ToLowerCaseW(hpl::cString::GetFileExtW(asFilename));
	if(strExt.compare(L"ogg") == 0)
		return OAL_Ogg_ReadFileInfo(asFilename, alChannels, afTotalTime);
	if(strExt.compare(L"wav") == 0)
		return cOAL_PCMDecoder::ReadFileInfo(asFilename, eOAL_PCMFileType_WAV, alChannels, afTotalTime);
	if(strExt.compare(L"flac") == 0)
		return cOAL_PCMDecoder::ReadFileInfo(asFilename, eOAL_PCMFileType_FLAC, alChannels, afTotalTime);

	return false;
}
