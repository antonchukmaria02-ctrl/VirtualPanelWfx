#pragma once

#include "LinkEntry.h"

#include <string>
#include <vector>

class Logger;

class LinkStorage {
public:
    bool Load(const std::wstring& path, Logger* logger);
    bool Save(Logger* logger) const;
    bool EnsureFile(const std::wstring& path, Logger* logger);

    std::vector<LinkEntry>& Entries();
    const std::vector<LinkEntry>& Entries() const;

    LinkEntry* FindByVirtualPath(const std::wstring& category, const std::wstring& displayName);
    const LinkEntry* FindByVirtualPath(const std::wstring& category, const std::wstring& displayName) const;
    bool Add(const LinkEntry& entry);
    bool Remove(const std::wstring& id);
    bool HasDisplayName(const std::wstring& category, const std::wstring& displayName, const std::wstring& exceptId = L"") const;

private:
    std::wstring path_;
    std::vector<LinkEntry> entries_;
};

