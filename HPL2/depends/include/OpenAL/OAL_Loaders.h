/**
	@file OAL_Loaders.h
	@author Luis Rodero
	@date 2006-10-02
	@version 0.1
	Set of functions to load and unload samples and streams in OpenAL
*/

#ifndef _OAL_LOADERS_H
#define _OAL_LOADERS_H

#include "OAL_Types.h"

cOAL_Sample*	OAL_Sample_Load		( const wstring &asFilename );
void			OAL_Sample_Unload	( cOAL_Sample* apSample );

cOAL_Stream*	OAL_Stream_Load		( const wstring &asFilename );
void			OAL_Stream_Unload	( cOAL_Stream* apStream );

void OAL_Sample_SetLoop ( cOAL_Sample* apSample, bool abLoop );
void OAL_Stream_SetLoop ( cOAL_Stream* apStream, bool abLoop );

int OAL_Sample_GetChannels (cOAL_Sample* apSample);
int OAL_Stream_GetChannels (cOAL_Stream* apStream);

//Bytes the decoded sample takes in memory
size_t OAL_Sample_GetMemorySize (cOAL_Sample* apSample);

//Channels and length (seconds, 0 if unknown) of a sound file, read from its header without
//loading it. Works without an OpenAL device, for the silent sound used when there is none.
bool OAL_File_GetInfo ( const wstring& asFilename, int& alChannels, double& afTotalTime );

#endif	// _OAL_PLAYBACK_H
