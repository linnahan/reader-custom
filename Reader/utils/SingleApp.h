#pragma once

#include "framework.h"
#include "common.h"
#include "Utils.h"
#include <string>

class SingleApp
{
private:
    struct EnumParam
    {
        const wchar_t* targetClassName;
        HWND* phWnd;
    };

public:
    SingleApp(const wchar_t* className);
    ~SingleApp();

    bool isRunning() const;
    void activate();
    static bool bringToForeground(HWND hWnd);
    static std::wstring cmdFile();

    // Elevated restore helper (Win10+: the low-level hook of the medium-IL
    // Reader cannot see keys while an elevated window such as the VDI client
    // owns the foreground). Returns -1 when this process is not the helper.
    static int runRestoreHelperIfRequested();
    static void ensureRestoreHelper(HWND hWnd);

private:
    std::wstring mutexName();

private:
    static BOOL CALLBACK enumWindowsProc(HWND hWnd, LPARAM lParam);

private:
    std::wstring m_className;
    HANDLE       m_hMutex;
    bool         m_isRunning;
};
