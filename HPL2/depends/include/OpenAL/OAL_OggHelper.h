#include "OAL_Types.h"
#include <vorbis/codec.h>
#include <vorbis/vorbisfile.h>

int	_fseek64_wrap(FILE *f,ogg_int64_t off,int whence);

//Channels and length of an Ogg Vorbis file, from its headers only (no OpenAL device needed)
bool OAL_Ogg_ReadFileInfo(const wstring& asFilename, int& alChannels, double& afTotalTime);
