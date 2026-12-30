#ifndef HPL_PLATFORM_H
#define HPL_PLATFORM_H

#include "system/SystemTypes.h"

#include <cstdarg>
#include <map>

namespace hpl
{

class iTimer;
class iThread;
class iThreadClass;
class iMutex;

//-----------------------------------------

struct VideoComp
{
    bool operator() (const cVideoMode& aVM1, const cVideoMode& aVM2) const;
};

//-----------------------------------------

//Last write time and size of a file, from a folder listing. The date is only for comparing.
struct cFileListInfo
{
    long long mlDate;
    long long mlSize;
};
typedef std::map<tWString, cFileListInfo> tFileListInfoMap;

class cPlatform
{
public:

    //////////////////////////////////////////////////////
    ////////// FILE HANDLING /////////////////////////////
    //////////////////////////////////////////////////////

    static unsigned long GetFileSize(const tWString& asFileName);
    static bool CopyFileToBuffer(const tWString& asFileName, void *apBuffer, unsigned long alSize);

    static bool FileExists(const tWString& asFileName);
    static void RemoveFile(const tWString& asFileName);
    //Replaces asNewName if it exists.
    static bool RenameFile(const tWString& asOldName, const tWString& asNewName);
    static bool CloneFile(const tWString& asSrcFileName, const tWString& asDestFileName,    bool abFailIfExists);
    static bool CreateFolder(const tWString& asPath);
    static bool RemoveFolder(const tWString& asPath, bool abDeleteAllFiles, bool abDeleteAllSubFolders);
    static bool FolderExists(const tWString& asPath);
    static tWString GetFullFilePath(const tWString& asFilePath);
    static FILE *OpenFile(const tWString& asFileName, const tWString asMode);

    static cDate FileModifiedDate(const tWString& asFilePath);
    static cDate FileCreationDate(const tWString& asFilePath);

    static void SetFileModifiedDate(const tWString& asFilePath, cDate aDate);
    static void SetFileModifiedDate(const tWString& asFilePath, unsigned long long aUTime);

    /**
    * Returns a list of files in a dir
    * \param &alstStrings list where the files are saved
    * \param asDir Directory
    * \param asMask Mask to be used, for example "*.*" to search for all kinds of files.
    * \param abAddHidden If hidden files should be added
    * \param apInfos Date and size of each file, by name. The listing has these already, so they cost no extra disk access.
    */
    static void FindFilesInDir(tWStringList &alstStrings, const tWString& asDir, const tWString& asMask, bool abAddHidden = false,
                               tFileListInfoMap *apInfos = NULL);
    /**
    * Gets the current date and size of one file, the same way as FindFilesInDir. Does not open the file.
    * \return false if there is no such file
    */
    static bool GetFileListInfo(const tWString& asPath, cFileListInfo& aInfo);

    /**
    * Returns a list of folders in a dir
    * \param &alstStrings list where the folders are saved
    * \param asDir Directory
    * \param abAddHidden If hidden folders should be added
    * \param abAddUpFolder If the ".." folder should be added
    */
    static void FindFoldersInDir(tWStringList &alstStrings, const tWString& asDir, bool abAddHidden, bool abAddUpFolder = false);


    static tString GetDataDir();
    static tWString GetWorkingDir();

    /**
     * Sets the folder that paths named by game content (script #includes, and the resource folders in
     * resources.cfg and language files) must stay inside. Until this is called nothing is limited, so
     * tools that open files from any folder keep working.
     */
    static void SetContentRootDir(const tWString& asDir);

    /**
     * True if asRelPath, a path named by game content, stays inside the content root when added to
     * asBaseDir (a folder the engine chose, relative to the content root or full, or empty for the
     * content root itself). A path that starts with a slash or backslash or holds a ':' (network
     * share, device, other drive, URL) is refused, and so is one whose '..' parts climb out of the
     * root. Always true while no content root is set.
     */
    static bool IsContentPathAllowed(const tWString& asBaseDir, const tWString& asRelPath);

    /**
     * Converts a narrow file path to wide characters the way the narrow file functions (fopen) read
     * it, so a check of the wide path matches the file that is opened. False if it can not be converted.
     */
    static bool NarrowFilePathToWide(const tString& asPath, tWString& asOutPath);

    /**
     * Fills the buffer with random bytes from the system's cryptographic random generator.
     * False if there is none, then the buffer must not be used.
     */
    static bool GetSecureRandomBytes(unsigned char *apData, size_t alSize);

    /**
     * Memory the game has reserved now and at most so far, and the largest block that could still be
     * allocated, in MB. False if the system can not tell.
     */
    static bool GetMemoryUse(int &alUsedMB, int &alPeakMB, int &alLargestFreeMB);

    /**
     * Logs the memory in use and how much it changed since the last call.
     * \param asStep What was just done, for example "sound".
     */
    static void LogMemoryUse(const char *asStep);

    /**
     * Memory installed in the machine in MB, 0 if the system can not tell. A 32 bit game can get a lower
     * number than there is when it is more than 2 GB.
     */
    static int GetPhysicalMemory();


    //////////////////////////////////////////////////////
    ////////// APPLICATION ///////////////////////////////
    //////////////////////////////////////////////////////

    static double GetApplicationTimeX();
    //Microseconds, starts over at 0 after about 71 minutes. Only whole numbers are used, so it is also exact
    //while a library has lowered the precision of the floating point unit (Newton does during its update).
    static unsigned int GetMicroSeconds();
    static unsigned long GetApplicationTime();
    static void Sleep (unsigned int alMilliSecs);

    //////////////////////////////////////////////////////
    ////////// DIALOG ////////////////////////////////////
    //////////////////////////////////////////////////////

    static void CreateMessageBox( eMsgBoxType eType, const wchar_t* asCaption, const wchar_t* fmt, ...);
    static void CreateMessageBox( const wchar_t* asCaption, const wchar_t* fmt, ...);
    static void CreateMessageBox( const wchar_t* asCaption, const wchar_t *fmt, va_list ap);
    static void CreateMessageBox( eMsgBoxType eType, const wchar_t* asCaption, const wchar_t *fmt, va_list ap);

    /**
     * An error box for when the program exits right after it. On Windows the game window is hidden
     * while the box is up and stays hidden afterwards, instead of coming back for a moment.
     */
    static void CreateFatalMessageBox( const wchar_t* asCaption, const wchar_t* fmt, ...);

    //////////////////////////////////////////////////////
    ////////// SYSTEM DATA //////////////////////////////
    //////////////////////////////////////////////////////

    static ePlatform GetPlatform();
    /**
     * True when the Windows build is running under Wine (or Proton)
     */
    static bool IsRunningOnWine();
    static const tString &GetPlatformName()
    {
        return msName;
    }

    static iTimer *CreateTimer();

    static cDate GetDate();

    /**
     * Returns a free file name like "<dir>/Screenshot_20261127_035346.<ext>" using the
     * current local date and time. If that name is taken (several shots in one second)
     * a counter is added: "Screenshot_20261127_035346_2.<ext>". Creates asDir if missing.
     * asExt is given without the dot. Shared by the game and the editors.
     */
    static tWString GetScreenshotFileName(const tWString& asDir, const tWString& asExt);

    static void CopyTextToClipboard(const tWString &asText);
    static tWString LoadTextFromClipboard();

    static float GetMousePointerSpeed(); //can return 1.0 on all but Windows platforms

    static unsigned long GetSystemAvailableDrives();

    static void GetAvailableVideoModes(tVideoModeVec& avDestVidModes, int alMinBpp = -1, int alMinRefreshRate = -1);

    //////////////////////////////////////////////////////
    ////////// THREADING /////////////////////////////////
    //////////////////////////////////////////////////////

    static iThread *CreateThread(iThreadClass* apThreadClass);

    static iMutex *CreateMutEx(); // If you name this method CreateMutex strange stuff will happen :S

private:
    static void CreateMessageBoxBase(eMsgBoxType eType, const wchar_t* asCaption, const wchar_t* fmt, va_list ap);

    /**
     * Full, normalized form of a path ('.' and '..' resolved, no trailing separator), only for comparing
     * paths: lower case with backslashes on Windows. Reads nothing from the disk. False if it fails.
     */
    static bool GetNormalizedFullPath(const tWString& asPath, tWString& asOutPath);

    static tString msName;
    static bool mbMessageBoxBeforeExit;
    static bool mbContentRootSet;
    static tWString msContentRootDir;
};

};
#endif // HPL_PLATFORM_H
