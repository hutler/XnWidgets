#pragma once

#include <windows.h>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace win32test {
inline void require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

struct DemoProcess {
    HANDLE process = nullptr;
    DWORD pid = 0;
    ~DemoProcess() {
        if (process) {
            if (WaitForSingleObject(process, 100) == WAIT_TIMEOUT) TerminateProcess(process, 1);
            CloseHandle(process);
        }
    }
    void start(const wchar_t* exe, std::wstring& desktop) {
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.lpDesktop = desktop.data();
        PROCESS_INFORMATION pi{};
        require(CreateProcessW(exe, nullptr, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi),
                "start demo on isolated desktop");
        process = pi.hProcess;
        pid = pi.dwProcessId;
        CloseHandle(pi.hThread);
        WaitForInputIdle(process, 5000);
    }
    HWND window(const wchar_t* cls, const wchar_t* title = nullptr) const {
        for (int attempt = 0; attempt < 100; ++attempt) {
            HWND w = nullptr;
            while ((w = FindWindowExW(nullptr, w, cls, title))) {
                DWORD owner;
                GetWindowThreadProcessId(w, &owner);
                if (owner == pid && IsWindowVisible(w)) return w;
            }
            Sleep(15);
        }
        throw std::runtime_error("visible demo window");
    }
};

inline RECT bounds(HWND w) {
    RECT r{};
    require(w && GetWindowRect(w, &r), "read control bounds");
    return r;
}

template<class Check>
int onDesktop(Check check) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    auto name = L"XnTest-" + std::to_wstring(GetCurrentProcessId());
    HDESK original = GetThreadDesktop(GetCurrentThreadId());
    auto desktop = CreateDesktopW(name.c_str(), nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desktop) return 77;
    if (!SetThreadDesktop(desktop)) { CloseDesktop(desktop); return 77; }
    int status = 0;
    try { check(name); }
    catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); status = 1; }
    SetThreadDesktop(original);
    CloseDesktop(desktop);
    return status;
}
}
