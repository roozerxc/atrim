#include "system/Platform.h"
#include "system/LowLevelSystem.h"
#include "system/String.h"

#include "graphics/GraphicsTypes.h"
#include "math/MathTypes.h"

//---------------------------------------------------------------

namespace hpl
{

//---------------------------------------------------------------

/////////////////////////////////////////////////////////////////
// Predicate for sorting video mode lists

bool VideoComp::operator() (const cVideoMode& aVM1, const cVideoMode& aVM2) const
{
    if(aVM1.mvScreenSize.x != aVM2.mvScreenSize.x)
    {
        return aVM1.mvScreenSize.x < aVM2.mvScreenSize.x;
    }
    if(aVM1.mvScreenSize.y != aVM2.mvScreenSize.y)
    {
        return aVM1.mvScreenSize.y < aVM2.mvScreenSize.y;
    }
    return false;
}

//-----------------------------------------------------------------------

//-----------------------------------------------------------------------

void cPlatform::CreateMessageBox( eMsgBoxType eType, const wchar_t* asCaption, const wchar_t* fmt, ...)
{
    va_list ap;

    if (fmt == NULL)
    {
        return;
    }
    va_start(ap, fmt);
    CreateMessageBoxBase(eType, asCaption, fmt, ap);
    va_end(ap);
}

void cPlatform::CreateMessageBox( const wchar_t* asCaption, const wchar_t *fmt, ...)
{
    va_list ap;
    if (fmt == NULL)
    {
        return;
    }
    va_start(ap, fmt);
    CreateMessageBoxBase( eMsgBoxType_Default, asCaption, fmt, ap );
    va_end(ap);
}

void cPlatform::CreateMessageBox( const wchar_t* asCaption, const wchar_t *fmt, va_list ap)
{
    CreateMessageBoxBase(eMsgBoxType_Default, asCaption, fmt, ap);
}

void cPlatform::CreateMessageBox( eMsgBoxType eType, const wchar_t* asCaption, const wchar_t *fmt, va_list ap)
{
    CreateMessageBoxBase(eType, asCaption, fmt, ap);
}

bool cPlatform::mbMessageBoxBeforeExit = false;

void cPlatform::CreateFatalMessageBox( const wchar_t* asCaption, const wchar_t *fmt, ...)
{
    va_list ap;
    if (fmt == NULL)
    {
        return;
    }
    mbMessageBoxBeforeExit = true;
    va_start(ap, fmt);
    CreateMessageBoxBase(eMsgBoxType_Error, asCaption, fmt, ap);
    va_end(ap);
}

//---------------------------------------------------------------

bool cPlatform::mbContentRootSet = false;
tWString cPlatform::msContentRootDir;

void cPlatform::SetContentRootDir(const tWString& asDir)
{
    mbContentRootSet = true;
    msContentRootDir = _W("");

    //If the root can not be resolved, msContentRootDir stays empty and every content path is refused
    if(asDir.empty() || GetNormalizedFullPath(asDir, msContentRootDir) == false)
    {
        msContentRootDir = _W("");
        Error("Could not resolve the game folder '%ls', paths named by game content will be refused!\n", asDir.c_str());
    }
}

//---------------------------------------------------------------

bool cPlatform::IsContentPathAllowed(const tWString& asBaseDir, const tWString& asRelPath)
{
    if(mbContentRootSet == false)
    {
        return true;
    }
    if(msContentRootDir.empty())
    {
        return false;
    }

    ////////////////////////////
    // Only plain relative names: a leading slash or backslash is a network share (//host, \\host),
    // a device (\\.\, \\?\) or the root of a drive, and a ':' is another drive (E:\, E:x), a URL
    // (http://) or an NTFS alternate data stream.
    if(asRelPath.empty() == false && (asRelPath[0] == _W('/') || asRelPath[0] == _W('\\')))
    {
        return false;
    }
    if(asRelPath.find(_W(':')) != tWString::npos)
    {
        return false;
    }
    //Folders are listed through a 256 character buffer (FindFilesInDir), which would cut a longer
    //path short after it was checked. No real include or resource folder name is this long.
    if(asRelPath.size() > 150)
    {
        return false;
    }

    ////////////////////////////
    // Resolve the '..' parts and check that the result is the root or inside it
    tWString sPath = asBaseDir.empty() ? asRelPath : cString::AddSlashAtEndW(asBaseDir) + asRelPath;
    bool bFullPath = sPath.empty() == false &&
                     (sPath[0] == _W('/') || sPath[0] == _W('\\') || (sPath.size() > 1 && sPath[1] == _W(':')));
    if(bFullPath == false)
    {
        sPath = cString::AddSlashAtEndW(msContentRootDir) + sPath;
    }

    tWString sFullPath;
    if(GetNormalizedFullPath(sPath, sFullPath) == false)
    {
        return false;
    }

    if(sFullPath.size() < msContentRootDir.size() ||
       sFullPath.compare(0, msContentRootDir.size(), msContentRootDir) != 0)
    {
        return false;
    }
    if(sFullPath.size() == msContentRootDir.size())
    {
        return true;
    }

    //The root ends with a separator only when it is the top of a drive ("c:\" or "/")
    wchar_t lLastRootChar = msContentRootDir[msContentRootDir.size() - 1];
    if(lLastRootChar == _W('/') || lLastRootChar == _W('\\'))
    {
        return true;
    }
    wchar_t lNextChar = sFullPath[msContentRootDir.size()];
    return lNextChar == _W('/') || lNextChar == _W('\\');
}

//---------------------------------------------------------------

tWString cPlatform::GetScreenshotFileName(const tWString& asDir, const tWString& asExt)
{
    if(asDir.empty() == false && FolderExists(asDir) == false)
    {
        CreateFolder(asDir);
    }

    //cDate::month is tm_mon, which is 0-11
    cDate date = GetDate();

    tWString sBaseName = asDir.empty() ? _W("") : cString::AddSlashAtEndW(asDir);
    sBaseName += _W("Screenshot_");
    sBaseName += cString::ToStringW(date.year, 4);
    sBaseName += cString::ToStringW(date.month + 1, 2);
    sBaseName += cString::ToStringW(date.month_day, 2);
    sBaseName += _W("_");
    sBaseName += cString::ToStringW(date.hours, 2);
    sBaseName += cString::ToStringW(date.minutes, 2);
    sBaseName += cString::ToStringW(date.seconds, 2);

    tWString sExt = _W(".") + asExt;

    tWString sFileName = sBaseName + sExt;
    for(int lCount = 2; FileExists(sFileName); ++lCount)
    {
        sFileName = sBaseName + _W("_") + cString::ToStringW(lCount) + sExt;
    }

    return sFileName;
}

//---------------------------------------------------------------

void cPlatform::LogMemoryUse(const char *asStep)
{
    static int lLastMB = 0;

    int lUsedMB, lPeakMB, lLargestFreeMB;
    if(GetMemoryUse(lUsedMB, lPeakMB, lLargestFreeMB) == false)
    {
        return;
    }

    Log("Memory after %s: %d MB (%+d MB)\n", asStep, lUsedMB, lUsedMB - lLastMB);
    lLastMB = lUsedMB;
}

//---------------------------------------------------------------

}