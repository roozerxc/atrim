#include "resources/XmlPack.h"

#include "resources/FileSearcher.h"
#include "system/LowLevelSystem.h"
#include "system/Platform.h"
#include "system/String.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <vector>

namespace hpl
{

//////////////////////////////////////////////////////////////////////////
// DATA
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

struct cXmlPackFile
{
    cXmlPackFile() : mlDate(0), mlSize(0) {}

    //Only to see if the file changed
    long long mlDate;
    long long mlSize;

    tString msData;
};

typedef std::map<tWString, cXmlPackFile> tXmlPackFileMap;

//-----------------------------------------------------------------------

//File: header, then for each file: tXmlPackFileHeader, path (wchar_t, no terminator), data.
//It is only read by the install that wrote it, so the byte order does not matter.
static const unsigned int kPackMagic = 0x4B504C58; //"XLPK"
static const unsigned int kPackVersion = 1;
static const size_t kPackHeaderSize = 5 * sizeof(unsigned int); //Magic, version, size of wchar_t, files, checksum
static const size_t kPackFileHeaderSize = 2 * sizeof(long long) + 2 * sizeof(unsigned int); //Date, size, path length, data size

static const size_t kMaxPackedFileSize = 1024 * 1024;
static const size_t kMaxPackSize = 16 * 1024 * 1024;

//-----------------------------------------------------------------------

static tWString gsPackFolder;
static bool gbPackActive = false;
static bool gbPackRead = false;    //The pack file was read (or there is none)
static bool gbPackChanged = false;
static cFileSearcher *gpPackFileSearcher = NULL;
static tWString gsPackPath;
static tXmlPackFileMap gmapPackFiles;
static size_t glPackSize = 0; //Data of all files

//Files loaded since the start of the game
static tWStringSet gsetPackLoadedFiles;

static int glPackFilesUsed = 0;
static int glPackFilesFromDisk = 0;
static double gdPackReadTime = 0;
static int glPackFilesChecked = 0; //Loaded before, so the current date and size were checked
static double gdPackCheckTime = 0;

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// HELPERS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

//FNV-1a. Not cCRC: that one has a table shared by all threads, and a save can be written in the background.
static unsigned int GetChecksum(const char *apData, size_t alSize)
{
    unsigned int lHash = 2166136261u;
    for(size_t i = 0; i < alSize; ++i)
    {
        lHash = (lHash ^ (unsigned char)apData[i]) * 16777619u;
    }
    return lHash;
}

//-----------------------------------------------------------------------

static bool IsPackedType(const tWString& asPath)
{
    const tWString sExt = cString::ToLowerCaseW(cString::GetFileExtW(asPath));
    return sExt == _W("ent") || sExt == _W("mat") || sExt == _W("ps") || sExt == _W("snt");
}

//-----------------------------------------------------------------------

template<class T> static void AddValue(std::vector<char>& avBuffer, T aValue)
{
    const char *pValue = (const char *)&aValue;
    avBuffer.insert(avBuffer.end(), pValue, pValue + sizeof(T));
}

template<class T> static T GetValue(const std::vector<char>& avBuffer, size_t& alPos)
{
    T value;
    memcpy(&value, &avBuffer[alPos], sizeof(T));
    alPos += sizeof(T);
    return value;
}

//-----------------------------------------------------------------------

static bool ReadWholeFile(const tWString& asPath, std::vector<char>& avBuffer)
{
    FILE *pFile = cPlatform::OpenFile(asPath, _W("rb"));
    if(pFile == NULL)
    {
        return false;
    }

    bool bOk = false;
    fseek(pFile, 0, SEEK_END);
    const long lSize = ftell(pFile);
    fseek(pFile, 0, SEEK_SET);

    //The paths and file headers come on top of the data
    if(lSize > (long)kPackHeaderSize && lSize < (long)(kMaxPackSize * 2))
    {
        avBuffer.resize((size_t)lSize);
        bOk = fread(&avBuffer[0], 1, avBuffer.size(), pFile) == avBuffer.size();
    }
    fclose(pFile);
    return bOk;
}

//-----------------------------------------------------------------------

/**
 * Returns false if the pack is damaged or from another version.
 */
static bool ParsePack(const std::vector<char>& avBuffer)
{
    size_t lPos = 0;
    const unsigned int lMagic = GetValue<unsigned int>(avBuffer, lPos);
    const unsigned int lVersion = GetValue<unsigned int>(avBuffer, lPos);
    const unsigned int lCharSize = GetValue<unsigned int>(avBuffer, lPos);
    const unsigned int lFileCount = GetValue<unsigned int>(avBuffer, lPos);
    const unsigned int lChecksum = GetValue<unsigned int>(avBuffer, lPos);
    if(lMagic != kPackMagic || lVersion != kPackVersion || lCharSize != sizeof(wchar_t))
    {
        return false;
    }
    if(GetChecksum(&avBuffer[lPos], avBuffer.size() - lPos) != lChecksum)
    {
        return false;
    }

    for(unsigned int i = 0; i < lFileCount; ++i)
    {
        if(avBuffer.size() - lPos < kPackFileHeaderSize)
        {
            return false;
        }
        const long long lDate = GetValue<long long>(avBuffer, lPos);
        const long long lSize = GetValue<long long>(avBuffer, lPos);
        const size_t lPathLength = GetValue<unsigned int>(avBuffer, lPos);
        const size_t lDataSize = GetValue<unsigned int>(avBuffer, lPos);

        size_t lBytesLeft = avBuffer.size() - lPos;
        if(lPathLength == 0 || lPathLength > lBytesLeft / sizeof(wchar_t))
        {
            return false;
        }
        lBytesLeft -= lPathLength * sizeof(wchar_t);
        if(lDataSize == 0 || lDataSize > kMaxPackedFileSize || lDataSize > lBytesLeft)
        {
            return false;
        }

        tWString sPath(lPathLength, _W(' '));
        memcpy(&sPath[0], &avBuffer[lPos], lPathLength * sizeof(wchar_t));
        lPos += lPathLength * sizeof(wchar_t);

        //Leave out files that were edited or removed
        long long lCurrentDate = 0;
        long long lCurrentSize = 0;
        if(    gpPackFileSearcher->GetFileInfo(sPath, lCurrentDate, lCurrentSize) &&
                lCurrentDate == lDate && lCurrentSize == lSize)
        {
            cXmlPackFile& file = gmapPackFiles[sPath];
            glPackSize -= file.msData.size();
            file.mlDate = lDate;
            file.mlSize = lSize;
            file.msData.assign(&avBuffer[lPos], lDataSize);
            glPackSize += lDataSize;
        }
        lPos += lDataSize;
    }
    return true;
}

//-----------------------------------------------------------------------

static void ReadPack()
{
    if(gbPackRead)
    {
        return;
    }
    gbPackRead = true;

    const double dStartTime = cPlatform::GetApplicationTimeX();
    std::vector<char> vBuffer;
    if(ReadWholeFile(gsPackPath, vBuffer) && ParsePack(vBuffer) == false)
    {
        Log("XML pack '%s' is damaged or from another version, making a new one\n", cString::To8Char(cString::GetFileNameW(gsPackPath)).c_str());
        gmapPackFiles.clear();
        glPackSize = 0;
    }
    gdPackReadTime = cPlatform::GetApplicationTimeX() - dStartTime;
}

//-----------------------------------------------------------------------

static void SavePack()
{
    const double dStartTime = cPlatform::GetApplicationTimeX();

    std::vector<char> vBuffer;
    vBuffer.reserve(glPackSize + gmapPackFiles.size() * 256 + kPackHeaderSize);
    AddValue<unsigned int>(vBuffer, kPackMagic);
    AddValue<unsigned int>(vBuffer, kPackVersion);
    AddValue<unsigned int>(vBuffer, (unsigned int)sizeof(wchar_t));
    AddValue<unsigned int>(vBuffer, (unsigned int)gmapPackFiles.size());
    AddValue<unsigned int>(vBuffer, 0); //The checksum, set below

    for(tXmlPackFileMap::const_iterator it = gmapPackFiles.begin(); it != gmapPackFiles.end(); ++it)
    {
        const tWString& sPath = it->first;
        const cXmlPackFile& file = it->second;
        AddValue<long long>(vBuffer, file.mlDate);
        AddValue<long long>(vBuffer, file.mlSize);
        AddValue<unsigned int>(vBuffer, (unsigned int)sPath.size());
        AddValue<unsigned int>(vBuffer, (unsigned int)file.msData.size());
        const char *pPath = (const char *)sPath.c_str();
        vBuffer.insert(vBuffer.end(), pPath, pPath + sPath.size() * sizeof(wchar_t));
        vBuffer.insert(vBuffer.end(), file.msData.begin(), file.msData.end());
    }

    const unsigned int lChecksum = GetChecksum(&vBuffer[kPackHeaderSize], vBuffer.size() - kPackHeaderSize);
    memcpy(&vBuffer[kPackHeaderSize - sizeof(unsigned int)], &lChecksum, sizeof(unsigned int));

    if(cPlatform::FolderExists(gsPackFolder) == false)
    {
        cPlatform::CreateFolder(gsPackFolder);
    }

    bool bSaved = false;
    FILE *pFile = cPlatform::OpenFile(gsPackPath, _W("wb"));
    if(pFile)
    {
        bSaved = fwrite(&vBuffer[0], 1, vBuffer.size(), pFile) == vBuffer.size();
        bSaved = fclose(pFile) == 0 && bSaved;
        if(bSaved == false)
        {
            cPlatform::RemoveFile(gsPackPath);
        }
    }

    const tString sName = cString::To8Char(cString::GetFileNameW(gsPackPath));
    if(bSaved)
    {
        Log("Saved XML pack '%s' with %d files (%d KB) in %.0f ms\n", sName.c_str(), (int)gmapPackFiles.size(),
            (int)(vBuffer.size() / 1024), (cPlatform::GetApplicationTimeX() - dStartTime) * 1000.0);
    }
    else
    {
        Warning("Couldn't save XML pack '%s'\n", sName.c_str());
    }
}

//-----------------------------------------------------------------------

//////////////////////////////////////////////////////////////////////////
// PUBLIC METHODS
//////////////////////////////////////////////////////////////////////////

//-----------------------------------------------------------------------

void cXmlPack::SetFolder(const tWString& asFolder)
{
    gsPackFolder = asFolder == _W("") ? asFolder : cString::AddSlashAtEndW(asFolder);
}

//-----------------------------------------------------------------------

void cXmlPack::Begin(cFileSearcher *apFileSearcher, const tString& asMapFile)
{
    if(gbPackActive)
    {
        End();
    }
    if(gsPackFolder == _W("") || apFileSearcher == NULL)
    {
        return;
    }

    //The full path, as maps of different custom stories can have the same name
    const tWString sFullPath = cString::ToLowerCaseW(apFileSearcher->GetFilePath(asMapFile));
    if(sFullPath == _W(""))
    {
        return;
    }
    char sHash[16];
    sprintf(sHash, "_%08x", cString::GetHashW(sFullPath));
    const tWString sMapName = cString::SetFileExtW(cString::GetFileNameW(sFullPath), _W(""));

    gbPackActive = true;
    gbPackRead = false;
    gbPackChanged = false;
    gpPackFileSearcher = apFileSearcher;
    gsPackPath = gsPackFolder + sMapName + cString::To16Char(sHash) + _W(".xml_pack");
    glPackFilesUsed = 0;
    glPackFilesFromDisk = 0;
    gdPackReadTime = 0;
    glPackFilesChecked = 0;
    gdPackCheckTime = 0;
}

//-----------------------------------------------------------------------

void cXmlPack::End()
{
    if(gbPackActive == false)
    {
        return;
    }

    if(glPackFilesUsed > 0 || glPackFilesFromDisk > 0)
    {
        Log("XML pack: %d files from the pack (read in %.1f ms), %d from their own file, %d checked for changes in %.1f ms\n",
            glPackFilesUsed, gdPackReadTime * 1000.0, glPackFilesFromDisk, glPackFilesChecked, gdPackCheckTime * 1000.0);
    }
    if(gbPackChanged)
    {
        SavePack();
    }

    gbPackActive = false;
    gpPackFileSearcher = NULL;
    gmapPackFiles.clear();
    glPackSize = 0;
}

//-----------------------------------------------------------------------

bool cXmlPack::GetFile(const tWString& asPath, const char *&apData, size_t &alSize)
{
    if(gbPackActive == false || IsPackedType(asPath) == false)
    {
        return false;
    }
    ReadPack();

    tXmlPackFileMap::const_iterator it = gmapPackFiles.find(asPath);
    if(it == gmapPackFiles.end())
    {
        return false;
    }

    if(gsetPackLoadedFiles.find(asPath) != gsetPackLoadedFiles.end())
    {
        const double dStartTime = cPlatform::GetApplicationTimeX();
        cFileListInfo info;
        const bool bSame =    cPlatform::GetFileListInfo(asPath, info) &&
                            info.mlDate == it->second.mlDate && info.mlSize == it->second.mlSize;
        ++glPackFilesChecked;
        gdPackCheckTime += cPlatform::GetApplicationTimeX() - dStartTime;
        if(bSame == false)
        {
            return false;
        }
    }

    gsetPackLoadedFiles.insert(asPath);
    ++glPackFilesUsed;
    apData = it->second.msData.data();
    alSize = it->second.msData.size();
    return true;
}

//-----------------------------------------------------------------------

void cXmlPack::AddFile(const tWString& asPath, const char *apData, size_t alSize)
{
    if(gbPackActive == false || IsPackedType(asPath) == false)
    {
        return;
    }
    ReadPack();

    gsetPackLoadedFiles.insert(asPath);
    ++glPackFilesFromDisk;

    //Not from the folder listing: the file can have been edited after the start
    cFileListInfo info;
    if(alSize == 0 || alSize > kMaxPackedFileSize || cPlatform::GetFileListInfo(asPath, info) == false)
    {
        return;
    }

    size_t lOldSize = 0;
    tXmlPackFileMap::iterator it = gmapPackFiles.find(asPath);
    if(it != gmapPackFiles.end())
    {
        const cXmlPackFile& oldFile = it->second;
        if(    oldFile.mlDate == info.mlDate && oldFile.mlSize == info.mlSize &&
                oldFile.msData.size() == alSize && memcmp(oldFile.msData.data(), apData, alSize) == 0)
        {
            return;
        }
        lOldSize = oldFile.msData.size();
    }
    if(glPackSize - lOldSize + alSize > kMaxPackSize)
    {
        return;
    }

    cXmlPackFile& file = gmapPackFiles[asPath];
    file.mlDate = info.mlDate;
    file.mlSize = info.mlSize;
    file.msData.assign(apData, alSize);
    glPackSize = glPackSize - lOldSize + alSize;
    gbPackChanged = true;
}

//-----------------------------------------------------------------------
}
