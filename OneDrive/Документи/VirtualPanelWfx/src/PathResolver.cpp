#include "PathResolver.h"

#include "Utils.h"

#include <windows.h>

bool PathResolver::Initialize(void* moduleHandle) {
    wchar_t path[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(static_cast<HMODULE>(moduleHandle), path, MAX_PATH);
    if (len == 0 || len == MAX_PATH) return false;
    std::wstring full(path);
    size_t pos = full.find_last_of(L"\\/");
    pluginDir_ = pos == std::wstring::npos ? L"." : full.substr(0, pos);
    return true;
}

const std::wstring& PathResolver::PluginDir() const { return pluginDir_; }
std::wstring PathResolver::DataDir() const { return Utils::JoinPath(pluginDir_, L"plugin_data"); }
std::wstring PathResolver::LogsDir() const { return Utils::JoinPath(DataDir(), L"logs"); }
std::wstring PathResolver::LinksPath() const { return Utils::JoinPath(DataDir(), L"links.json"); }
std::wstring PathResolver::ConfigPath() const { return Utils::JoinPath(DataDir(), L"config.json"); }
std::wstring PathResolver::LogPath() const { return Utils::JoinPath(LogsDir(), L"virtual_panel.log"); }

std::wstring PathResolver::ResolveTargetPath(const std::wstring& targetPath) const {
    if (targetPath.size() > 2 && targetPath[1] == L':') return targetPath;
    if (targetPath.rfind(L"\\\\", 0) == 0) return targetPath;
    return Utils::JoinPath(pluginDir_, targetPath);
}

std::wstring PathResolver::MakePortableIfInsidePlugin(const std::wstring& absolutePath) const {
    if (absolutePath.size() > pluginDir_.size() &&
        CompareStringOrdinal(absolutePath.c_str(), static_cast<int>(pluginDir_.size()),
                             pluginDir_.c_str(), static_cast<int>(pluginDir_.size()), TRUE) == CSTR_EQUAL &&
        (absolutePath[pluginDir_.size()] == L'\\' || absolutePath[pluginDir_.size()] == L'/')) {
        return L".\\" + absolutePath.substr(pluginDir_.size() + 1);
    }
    return absolutePath;
}

