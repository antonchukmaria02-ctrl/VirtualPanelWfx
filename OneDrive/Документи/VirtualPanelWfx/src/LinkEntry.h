#pragma once

#include <string>
#include <vector>
#include <windows.h>

enum class LinkType {
    File,
    Directory
};

struct LinkEntry {
    std::wstring id;
    std::wstring displayName;
    std::wstring targetPath;
    std::wstring category;
    LinkType type = LinkType::File;
    unsigned long long size = 0;
    std::wstring createdAt;
    std::wstring lastAccessAt;
    std::wstring description;
    std::vector<std::wstring> tags;
    bool missing = false;
    bool readonly = false;

    bool IsDirectory() const;
    std::wstring TypeString() const;
    static LinkType TypeFromString(const std::wstring& value);
};

