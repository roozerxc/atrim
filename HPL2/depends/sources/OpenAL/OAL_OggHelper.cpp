#include "OpenAL/OAL_OggHelper.h"
#include "system/Platform.h"
#include <string.h>
#include <vorbis/codec.h>
#include <vorbis/vorbisfile.h>

///////////////////////////////////////////////////////////
//	Workaround for linking dynamically in win32
///////////////////////////////////////////////////////////
int _fseek64_wrap(FILE *f,ogg_int64_t off,int whence)
{
    if(f==NULL)return(-1);
    return fseek(f, (long) off,whence);
}


ov_callbacks gCallbacks =
{
    (size_t (*)(void *, size_t, size_t, void *))  fread,
    (int (*)(void *, ogg_int64_t, int))           _fseek64_wrap,
    (int (*)(void *))                             fclose,
    (long (*)(void *))                            ftell
};

///////////////////////////////////////////////////////////
//	Channels and length without decoding (silent sound)
///////////////////////////////////////////////////////////

bool OAL_Ogg_ReadFileInfo(const wstring& asFilename, int& alChannels, double& afTotalTime)
{
    alChannels = 0;
    afTotalTime = 0;

    FILE *pFile = hpl::cPlatform::OpenFile(asFilename, L"rb");
    if(pFile == NULL)
        return false;

    OggVorbis_File ovFile;
    memset(&ovFile, 0, sizeof(ovFile));
    if(ov_open_callbacks(pFile, &ovFile, NULL, 0, gCallbacks) < 0)
    {
        fclose(pFile);
        return false;
    }

    //ov_clear closes the file
    vorbis_info *pInfo = ov_info(&ovFile, -1);
    bool bOk = pInfo != NULL && pInfo->channels >= 1 && pInfo->rate > 0;
    if(bOk)
    {
        alChannels = pInfo->channels;
        double fTime = ov_time_total(&ovFile, -1);
        afTotalTime = fTime > 0 ? fTime : 0;
    }
    ov_clear(&ovFile);

    return bOk;
}
