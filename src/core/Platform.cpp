// Platform.cpp - Paths and native dialogs

#include "core/Platform.h"

#include <filesystem>
#include <algorithm>
#include <cctype>

#ifdef _WIN32
#include <windows.h>
#include <commdlg.h>
#include <shobjidl.h>
#endif

namespace fs = std::filesystem;

namespace Fractal {
namespace Platform {

#ifdef _WIN32
static std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), n);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}

static std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}

// "Images|*.png;*.jpg|All|*.*"  ->  "Images\0*.png;*.jpg\0All\0*.*\0\0"
static std::wstring makeFilter(const std::string& filter) {
    std::wstring f = widen(filter.empty() ? std::string("All files|*.*") : filter);
    for (auto& c : f) if (c == L'|') c = L'\0';
    f.push_back(L'\0');
    f.push_back(L'\0');
    return f;
}
#endif

std::string executableDir() {
#ifdef _WIN32
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetModuleFileNameW(nullptr, buf, DWORD(std::size(buf)));
    if (n == 0) return ".";
    return fs::path(std::wstring(buf, n)).parent_path().u8string();
#else
    std::error_code ec;
    auto p = fs::read_symlink("/proc/self/exe", ec);
    return ec ? std::string(".") : p.parent_path().u8string();
#endif
}

std::string resolvePath(const std::string& path) {
    if (path.empty()) return path;
    fs::path p = fs::u8path(path);
    std::error_code ec;
    if (p.is_absolute() || fs::exists(p, ec)) return path;
    fs::path alt = fs::u8path(executableDir()) / p;
    if (fs::exists(alt, ec)) return alt.u8string();
    return path;
}

std::string openFileDialog(const std::string& title, const std::string& filter) {
#ifdef _WIN32
    wchar_t file[MAX_PATH * 4] = L"";
    std::wstring wfilter = makeFilter(filter);
    std::wstring wtitle = widen(title);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = wfilter.c_str();
    ofn.lpstrFile = file;
    ofn.nMaxFile = DWORD(std::size(file));
    ofn.lpstrTitle = wtitle.c_str();
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) return narrow(file);
#else
    (void)title; (void)filter;
#endif
    return {};
}

std::string saveFileDialog(const std::string& title, const std::string& filter, const std::string& defaultExt) {
#ifdef _WIN32
    wchar_t file[MAX_PATH * 4] = L"";
    std::wstring wfilter = makeFilter(filter);
    std::wstring wtitle = widen(title);
    std::wstring wext = widen(defaultExt);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = GetActiveWindow();
    ofn.lpstrFilter = wfilter.c_str();
    ofn.lpstrFile = file;
    ofn.nMaxFile = DWORD(std::size(file));
    ofn.lpstrTitle = wtitle.c_str();
    ofn.lpstrDefExt = wext.empty() ? nullptr : wext.c_str();
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetSaveFileNameW(&ofn)) return narrow(file);
#else
    (void)title; (void)filter; (void)defaultExt;
#endif
    return {};
}

std::string pickFolderDialog(const std::string& title) {
#ifdef _WIN32
    std::string result;
    HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    IFileOpenDialog* dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg)))) {
        DWORD opts = 0;
        dlg->GetOptions(&opts);
        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        std::wstring wtitle = widen(title);
        dlg->SetTitle(wtitle.c_str());
        if (SUCCEEDED(dlg->Show(GetActiveWindow()))) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dlg->GetResult(&item))) {
                PWSTR path = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
                    result = narrow(path);
                    CoTaskMemFree(path);
                }
                item->Release();
            }
        }
        dlg->Release();
    }
    if (SUCCEEDED(init)) CoUninitialize();
    return result;
#else
    (void)title;
    return {};
#endif
}

std::vector<std::string> listFiles(const std::string& folder, const std::vector<std::string>& exts) {
    std::vector<std::string> out;
    std::error_code ec;
    fs::path dir = fs::u8path(resolvePath(folder));
    if (folder.empty() || !fs::is_directory(dir, ec)) return out;
    for (auto it = fs::directory_iterator(dir, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec)) continue;
        std::string ext = it->path().extension().u8string();
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (exts.empty() || std::find(exts.begin(), exts.end(), ext) != exts.end()) {
            out.push_back(it->path().u8string());
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

} // namespace Platform
} // namespace Fractal
