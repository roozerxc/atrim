#ifndef HPL_PLATFORM_WIN32_H
#define HPL_PLATFORM_WIN32_H

namespace hpl
{

class cPlatformWin32
{
public:
    static bool DWMCompositorActive();
    void LockApplicationThread();

    /**
     * Makes the process DPI aware: window and screen sizes are then real pixels, and Windows does not
     * stretch the game on a display with scaling (125%, 150%...). Only works before SDL creates its
     * window. Does nothing on Windows versions without DPI scaling.
     */
    static void EnableDpiAwareness();

    /**
     * Desktop rectangle of the monitor that fullscreen uses (the primary one for now).
     * False if it can not be found.
     */
    static bool GetFullscreenMonitorRect(int &alX, int &alY, int &alWidth, int &alHeight);
};

};

#endif // HPL_PLATFORM_WIN32_H