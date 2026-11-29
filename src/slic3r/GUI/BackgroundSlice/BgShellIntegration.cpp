#include "BgShellIntegration.hpp"

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>   // SHChangeNotify
#include <string>

namespace {

bool set_key_default(HKEY hive, const std::wstring& subkey, const std::wstring& value)
{
    HKEY  hkey = nullptr;
    DWORD disp = 0;
    if (::RegCreateKeyExW(hive, subkey.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &hkey, &disp) != ERROR_SUCCESS)
        return false;
    const LONG rc = ::RegSetValueExW(hkey, L"", 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                                     static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    ::RegCloseKey(hkey);
    return rc == ERROR_SUCCESS;
}

void set_key_named(HKEY hive, const std::wstring& subkey, const std::wstring& name, const std::wstring& value)
{
    HKEY  hkey = nullptr;
    DWORD disp = 0;
    if (::RegCreateKeyExW(hive, subkey.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &hkey, &disp) != ERROR_SUCCESS)
        return;
    ::RegSetValueExW(hkey, name.c_str(), 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                     static_cast<DWORD>((value.size() + 1) * sizeof(wchar_t)));
    ::RegCloseKey(hkey);
}

std::wstring verb_key(const std::wstring& ext)
{
    return L"Software\\Classes\\SystemFileAssociations\\." + ext + L"\\shell\\OrcaBackgroundSlice";
}

// The exe may be launched via a subst drive (e.g. O:) during development, which
// would bake a per-session path into the registry command. Canonicalize to the
// real volume path so the context-menu verb keeps working without the subst.
std::wstring real_exe_path()
{
    wchar_t launch[MAX_PATH] = {};
    ::GetModuleFileNameW(nullptr, launch, MAX_PATH);

    HANDLE h = ::CreateFileW(launch, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE)
        return launch;

    wchar_t   resolved[MAX_PATH] = {};
    const DWORD n = ::GetFinalPathNameByHandleW(h, resolved, MAX_PATH,
                                                FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    ::CloseHandle(h);
    if (n == 0 || n >= MAX_PATH)
        return launch;

    std::wstring s(resolved, n);
    if (s.rfind(L"\\\\?\\", 0) == 0)   // strip the \\?\ prefix GetFinalPathName adds
        s.erase(0, 4);
    return s;
}

void register_for_ext(const std::wstring& ext, const std::wstring& exe)
{
    const std::wstring base = verb_key(ext);
    set_key_default(HKEY_CURRENT_USER, base, L"Slice in background with CrashSlicer");
    set_key_named(HKEY_CURRENT_USER, base, L"Icon", L"\"" + exe + L"\",0");
    set_key_default(HKEY_CURRENT_USER, base + L"\\command", L"\"" + exe + L"\" --background-slice \"%1\"");
}

} // namespace

namespace Slic3r { namespace GUI {

void register_background_slice_menu()
{
    const std::wstring exe_str = real_exe_path();
    register_for_ext(L"stl", exe_str);
    register_for_ext(L"3mf", exe_str);
    // Tell the shell to refresh so the new verb appears without an Explorer restart.
    ::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

void unregister_background_slice_menu()
{
    ::RegDeleteTreeW(HKEY_CURRENT_USER, verb_key(L"stl").c_str());
    ::RegDeleteTreeW(HKEY_CURRENT_USER, verb_key(L"3mf").c_str());
    ::SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}

}} // namespace Slic3r::GUI

#else // _WIN32

namespace Slic3r { namespace GUI {
void register_background_slice_menu() {}
void unregister_background_slice_menu() {}
}} // namespace Slic3r::GUI

#endif // _WIN32
