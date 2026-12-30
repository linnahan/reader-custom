#include "SingleApp.h"
#include "Utils.h"
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

SingleApp::SingleApp(const wchar_t* className)
    : m_className(className)
    , m_isRunning(true)
{
    std::wstring name = mutexName();
    m_hMutex = OpenMutexW(MUTEX_ALL_ACCESS, TRUE, name.c_str());
    auto err = GetLastError();
    if (!m_hMutex && GetLastError() == ERROR_FILE_NOT_FOUND)
    {
        m_hMutex = CreateMutexW(NULL, TRUE, name.c_str());
        m_isRunning = false;
    }
}

SingleApp::~SingleApp()
{
    if (m_hMutex)
    {
        if (!m_isRunning)
        {
            ReleaseMutex(m_hMutex);
        }
        CloseHandle(m_hMutex);
        m_hMutex = nullptr;
    }
}

bool SingleApp::isRunning() const
{
    return m_isRunning;
}

std::wstring SingleApp::cmdFile()
{
    std::wstring result;
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv)
    {
        if (argc > 1)
        {
            wchar_t fullPath[MAX_PATH] = { 0 };
            GetFullPathNameW(argv[1], MAX_PATH, fullPath, NULL);
            result = fullPath;
        }
        LocalFree(argv);
    }
    return result;
}

void SingleApp::activate()
{
    HWND hWnd = NULL;
    EnumParam param = {m_className.c_str(), &hWnd};
    EnumWindows(enumWindowsProc, reinterpret_cast<LPARAM>(&param));

    if (hWnd)
    {
        // The newly launched process received the user's launch input, so on
        // newer Windows versions it is allowed to hand foreground rights to
        // the already running instance (and restore it itself if needed).
        AllowSetForegroundWindow(ASFW_ANY);
        DWORD_PTR msgResult = 0;
        SendMessageTimeoutW(hWnd, WM_RESTORE_WINDOW, 0, 0,
            SMTO_ABORTIFHUNG | SMTO_BLOCK, 2000, &msgResult);
        if (GetForegroundWindow() != hWnd || !IsWindowVisible(hWnd))
        {
            bringToForeground(hWnd);
        }

        std::wstring fileName = cmdFile();
        if (!fileName.empty())
        {
            COPYDATASTRUCT copyData = {0};
            copyData.dwData = 0;
            copyData.cbData = (DWORD)((fileName.size() + 1) * sizeof(wchar_t));
            copyData.lpData = (PVOID)fileName.c_str();
            SendMessageW(hWnd, WM_COPYDATA, 0, (LPARAM)&copyData);
        }
    }
}

std::wstring SingleApp::mutexName()
{
    std::wstring path = Utils::appPath();
    std::wstring hash = Utils::fnv1a32(path.data(), path.size() * sizeof(wchar_t));
    return L"Reader_" + hash;
}

bool SingleApp::bringToForeground(HWND hWnd)
{
    if (!hWnd || !IsWindow(hWnd))
        return false;

    const DWORD curTid = GetCurrentThreadId();
    const DWORD targetTid = GetWindowThreadProcessId(hWnd, NULL);
    const bool wasTopmost = (GetWindowLongPtrW(hWnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;

    typedef void (WINAPI *SwitchToThisWindowProc)(HWND, BOOL);
    SwitchToThisWindowProc switchToThisWindow = reinterpret_cast<SwitchToThisWindowProc>(
        reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"user32.dll"), "SwitchToThisWindow")));

    for (int attempt = 0; attempt < 3; ++attempt)
    {
        if (GetForegroundWindow() == hWnd && IsWindowVisible(hWnd))
        {
            SetFocus(hWnd);
            return true;
        }

        if (attempt > 0)
        {
            // A bare Alt press releases the Windows foreground lock for the
            // process that just received input, letting a background reader
            // actually take the foreground instead of only flashing in front.
            keybd_event(VK_MENU, 0, 0, 0);
            keybd_event(VK_MENU, 0, KEYEVENTF_KEYUP, 0);
        }

        if (!IsWindowVisible(hWnd))
            ShowWindow(hWnd, SW_SHOW);
        if (IsIconic(hWnd))
            ShowWindow(hWnd, SW_RESTORE);

        HWND hForeground = GetForegroundWindow();
        DWORD foregroundTid = hForeground ? GetWindowThreadProcessId(hForeground, NULL) : 0;
        DWORD tids[2] = { foregroundTid, targetTid };
        DWORD attached[2] = { 0, 0 };
        int attachedCount = 0;
        for (int i = 0; i < 2; ++i)
        {
            DWORD tid = tids[i];
            if (tid == 0 || tid == curTid)
                continue;
            bool already = false;
            for (int j = 0; j < attachedCount; ++j)
            {
                if (attached[j] == tid)
                    already = true;
            }
            if (!already && AttachThreadInput(curTid, tid, TRUE))
                attached[attachedCount++] = tid;
        }

        BringWindowToTop(hWnd);
        SetForegroundWindow(hWnd);
        if (GetForegroundWindow() != hWnd && switchToThisWindow)
            switchToThisWindow(hWnd, TRUE);
        if (GetForegroundWindow() != hWnd && attempt == 0 && !wasTopmost)
        {
            SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            SetWindowPos(hWnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
            SetForegroundWindow(hWnd);
        }
        if (GetForegroundWindow() == hWnd)
            SetFocus(hWnd);

        for (int i = attachedCount - 1; i >= 0; --i)
            AttachThreadInput(curTid, attached[i], FALSE);

        if (GetForegroundWindow() == hWnd)
        {
            if (wasTopmost)
                SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
            return true;
        }
        Sleep(30);
    }

    // Never leave the window stuck on top after a failed attempt.
    if (wasTopmost)
        SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    else
        SetWindowPos(hWnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    return GetForegroundWindow() == hWnd;
}

BOOL CALLBACK SingleApp::enumWindowsProc(HWND hWnd, LPARAM lParam)
{
    EnumParam* param = reinterpret_cast<EnumParam*>(lParam);
    TCHAR szClassName[MAX_LOADSTRING] = {0};

    GetClassName(hWnd, szClassName, MAX_LOADSTRING);
    if (wcscmp(szClassName, param->targetClassName) == 0)
    {
        *param->phWnd = hWnd;
        return FALSE;
    }
    return TRUE;
}

namespace
{
    // Helper process (elevated) only watches Ctrl+Alt and asks the main Reader
    // window to restore itself. It never shows a window or reads files.
    const UINT kHelperTriggerMsg = WM_APP + 0x51;

    HWND g_helperMainWnd = nullptr;
    DWORD g_helperThreadId = 0;
    bool g_helperCtrlDown = false;
    bool g_helperAltDown = false;
    bool g_helperTriggerLatched = false;

    LRESULT CALLBACK helperKeyboardProc(int nCode, WPARAM wParam, LPARAM lParam)
    {
        if (nCode == HC_ACTION && g_helperMainWnd
            && (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN
                || wParam == WM_KEYUP || wParam == WM_SYSKEYUP))
        {
            KBDLLHOOKSTRUCT* kb = reinterpret_cast<KBDLLHOOKSTRUCT*>(lParam);
            DWORD vk = kb ? kb->vkCode : 0;
            const bool isKeyDown = (wParam == WM_KEYDOWN || wParam == WM_SYSKEYDOWN);
            const bool isCtrl = (vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL);
            const bool isAlt = (vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU);
            if (isCtrl)
            {
                g_helperCtrlDown = isKeyDown;
            }
            if (isAlt)
            {
                g_helperAltDown = isKeyDown;
            }
            // A key-up can be missed when an elevated window or the lock screen
            // takes the foreground, leaving a modifier flag stuck. Re-check the
            // other modifier against the real keyboard state on every event so
            // a stale Alt flag can never make a plain Ctrl press restore the
            // window. The current event's own key state comes from wParam.
            if (!isCtrl)
            {
                g_helperCtrlDown = ((GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0)
                    || ((GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0)
                    || ((GetAsyncKeyState(VK_RCONTROL) & 0x8000) != 0);
            }
            if (!isAlt)
            {
                g_helperAltDown = ((GetAsyncKeyState(VK_MENU) & 0x8000) != 0)
                    || ((GetAsyncKeyState(VK_LMENU) & 0x8000) != 0)
                    || ((GetAsyncKeyState(VK_RMENU) & 0x8000) != 0);
            }
            if (!(g_helperCtrlDown && g_helperAltDown))
            {
                g_helperTriggerLatched = false;
            }
            // Only act while the main window is hidden; otherwise stay a
            // completely transparent observer so shortcuts keep working.
            if (!IsWindowVisible(g_helperMainWnd))
            {
                if (isKeyDown && g_helperCtrlDown && g_helperAltDown && !g_helperTriggerLatched)
                {
                    g_helperTriggerLatched = true;
                    PostThreadMessageW(g_helperThreadId, kHelperTriggerMsg, 0, 0);
                    return 1;
                }
            }
        }
        return CallNextHookEx(NULL, nCode, wParam, lParam);
    }

    int runRestoreHelper(HWND mainWnd, DWORD mainPid)
    {
        if (!mainWnd || !IsWindow(mainWnd))
        {
            return 1;
        }

        // Make sure this thread has a message queue before posting to it.
        MSG msg;
        PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);

        g_helperMainWnd = mainWnd;
        g_helperThreadId = GetCurrentThreadId();
        g_helperCtrlDown = false;
        g_helperAltDown = false;
        g_helperTriggerLatched = false;
        HHOOK hook = SetWindowsHookExW(WH_KEYBOARD_LL, helperKeyboardProc, GetModuleHandleW(nullptr), 0);
        if (!hook)
        {
            return 2;
        }

        HANDLE hProcess = OpenProcess(SYNCHRONIZE, FALSE, mainPid);
        HANDLE hDummy = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        HANDLE hWait = hProcess ? hProcess : hDummy;

        while (IsWindow(mainWnd))
        {
            DWORD wait = MsgWaitForMultipleObjects(1, &hWait, FALSE, 250, QS_ALLINPUT);
            if (hProcess && wait == WAIT_OBJECT_0)
            {
                break;
            }
            if (wait == WAIT_FAILED)
            {
                break;
            }
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                if (msg.message == kHelperTriggerMsg && msg.hwnd == nullptr)
                {
                    if (IsWindow(mainWnd) && !IsWindowVisible(mainWnd))
                    {
                        // Only ask the main window to restore; its own
                        // showWindow(true) brings it to the foreground. Do not
                        // block in this hook/message thread, otherwise Windows
                        // may silently drop the low-level keyboard hook.
                        PostMessageW(mainWnd, WM_RESTORE_WINDOW, 0, 0);
                    }
                }
            }
        }

        UnhookWindowsHookEx(hook);
        if (hProcess)
        {
            CloseHandle(hProcess);
        }
        if (hDummy)
        {
            CloseHandle(hDummy);
        }
        g_helperMainWnd = nullptr;
        return 0;
    }
}

int SingleApp::runRestoreHelperIfRequested()
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv)
    {
        return -1;
    }
    bool isHelper = (argc >= 4 && wcscmp(argv[1], L"--restore-helper") == 0);
    unsigned long long hwndValue = 0;
    unsigned long pidValue = 0;
    if (isHelper)
    {
        hwndValue = _wcstoui64(argv[2], nullptr, 10);
        pidValue = wcstoul(argv[3], nullptr, 10);
    }
    LocalFree(argv);
    if (!isHelper)
    {
        return -1;
    }
    if (hwndValue == 0 || pidValue == 0)
    {
        return 1;
    }
    return runRestoreHelper(reinterpret_cast<HWND>(static_cast<ULONG_PTR>(hwndValue)), static_cast<DWORD>(pidValue));
}

void SingleApp::ensureRestoreHelper(HWND hWnd)
{
    static bool s_attempted = false;
    if (s_attempted || !hWnd || !IsWindow(hWnd))
    {
        return;
    }
    s_attempted = true;

    // Only launch the elevated helper when Windows will elevate silently
    // (target machine: ConsentPromptBehaviorAdmin = 0). Otherwise a UAC
    // prompt would pop up at Reader startup; keep the existing in-process hook.
    bool silentElevation = false;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System", 0, KEY_READ, &hKey) == ERROR_SUCCESS)
    {
        DWORD enableLua = 1;
        DWORD consent = 5;
        DWORD size = sizeof(DWORD);
        DWORD type = 0;
        if (RegQueryValueExW(hKey, L"EnableLUA", nullptr, &type, reinterpret_cast<LPBYTE>(&enableLua), &size) != ERROR_SUCCESS || type != REG_DWORD)
        {
            enableLua = 1;
        }
        size = sizeof(DWORD);
        type = 0;
        if (RegQueryValueExW(hKey, L"ConsentPromptBehaviorAdmin", nullptr, &type, reinterpret_cast<LPBYTE>(&consent), &size) != ERROR_SUCCESS || type != REG_DWORD)
        {
            consent = 5;
        }
        RegCloseKey(hKey);
        silentElevation = (enableLua == 0) || (consent == 0);
    }
    if (!silentElevation)
    {
        return;
    }

    wchar_t exePath[MAX_PATH] = { 0 };
    if (GetModuleFileNameW(nullptr, exePath, MAX_PATH) == 0)
    {
        return;
    }
    wchar_t args[96] = { 0 };
    swprintf_s(args, L"--restore-helper %llu %lu",
        static_cast<unsigned long long>(reinterpret_cast<ULONG_PTR>(hWnd)),
        static_cast<unsigned long>(GetCurrentProcessId()));
    ShellExecuteW(nullptr, L"runas", exePath, args, nullptr, SW_HIDE);
}
