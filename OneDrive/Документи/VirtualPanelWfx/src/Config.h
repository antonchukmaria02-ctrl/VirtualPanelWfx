#pragma once

#include <string>
#include <vector>

class Config {
public:
    int version = 1;
    std::vector<std::wstring> categories;
    bool showMissingPrefix = true;
    std::wstring missingPrefix = L"[missing]";
    bool enableLogging = true;
    bool copyDirectoriesRecursive = false;
    bool safeDeleteOnly = true;

    Config();
    bool Load(const std::wstring& path);
    bool Save(const std::wstring& path) const;
    bool HasCategory(const std::wstring& category) const;
    bool AddCategory(const std::wstring& category);
    bool RemoveCategory(const std::wstring& category);
    bool RenameCategory(const std::wstring& oldName, const std::wstring& newName);
};

