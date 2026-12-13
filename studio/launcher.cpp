// Windows portable launcher. Resolve both executables relative to this file.
#include <windows.h>
#include <string>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    wchar_t file[32768];
    DWORD length = GetModuleFileNameW(nullptr, file, 32768);
    if (!length || length >= 32768) return 1;
    std::wstring root(file, length);
    root.resize(root.find_last_of(L"\\") + 1);
    auto python = root + L"python\\pythonw.exe";
    auto command = L"\"" + python + L"\" -E -s \"" + root + L"studio.py\"";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(python.c_str(), command.data(), nullptr, nullptr, FALSE,
                        0, nullptr, root.c_str(), &startup, &process)) {
        MessageBoxW(nullptr, L"Extract the complete Studio archive first.", L"N++ Studio", MB_ICONERROR);
        return 1;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return 0;
}
