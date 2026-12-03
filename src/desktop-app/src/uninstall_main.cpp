#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <string>

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR arguments, int)
{
    wchar_t path[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, 32768);
    if (!length || length >= 32768) return 1;
    const std::wstring file(path, length);
    const std::wstring uninstaller = file.substr(0, file.find_last_of(L"\\/"))
        + L"\\uninstaller\\unins000.exe";
    const auto result = reinterpret_cast<INT_PTR>(ShellExecuteW(
        nullptr, L"open", uninstaller.c_str(), arguments, nullptr, SW_SHOWNORMAL));
    if (result > 32) return 0;
    MessageBoxW(nullptr, L"无法打开卸载程序。请从 Windows 已安装的应用中卸载，或重新运行安装包修复。",
                L"WhaleMaid", MB_OK | MB_ICONERROR);
    return 1;
}
