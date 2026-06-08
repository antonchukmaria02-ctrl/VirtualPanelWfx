#pragma once

#include <string>

class PathResolver {
public:
    bool Initialize(void* moduleHandle);

    const std::wstring& PluginDir() const;
    std::wstring DataDir() const;
    std::wstring LogsDir() const;
    std::wstring LinksPath() const;
    std::wstring ConfigPath() const;
    std::wstring LogPath() const;

    std::wstring ResolveTargetPath(const std::wstring& targetPath) const;
    std::wstring MakePortableIfInsidePlugin(const std::wstring& absolutePath) const;

private:
    std::wstring pluginDir_;
};

