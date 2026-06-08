#pragma once

#include "Config.h"
#include "FileOperations.h"
#include "LinkStorage.h"
#include "Logger.h"
#include "PathResolver.h"
#include "fsplugin.h"

#include <memory>
#include <string>
#include <vector>
#include <windows.h>

enum class VirtualPathKind {
    Root,
    Category,
    SpecialAll,
    SpecialMissing,
    SpecialRecent,
    SpecialTags,
    TagFolder,
    CommandAddLink,
    Entry,
    Invalid
};

struct VirtualPathInfo {
    VirtualPathKind kind = VirtualPathKind::Invalid;
    std::wstring category;
    std::wstring name;
};

struct ListedItem {
    std::wstring name;
    bool isDirectory = false;
    unsigned long long size = 0;
    DWORD attributes = FILE_ATTRIBUTE_NORMAL;
    FILETIME lastWriteTime{};
};

class VirtualFileSystem {
public:
    bool Initialize(HMODULE moduleHandle);

    std::vector<ListedItem> List(const std::wstring& virtualPath);
    int GetFile(const std::wstring& remoteName, const std::wstring& localName, int copyFlags);
    int PutFile(const std::wstring& localName, const std::wstring& remoteName, int copyFlags);
    bool DeleteFileEntry(const std::wstring& remoteName, HWND owner = nullptr);
    bool RemoveDir(const std::wstring& remoteName, HWND owner = nullptr);
    bool MakeDir(const std::wstring& remoteName);
    bool RenameOrMove(const std::wstring& oldName, const std::wstring& newName, bool move, bool overwrite);
    int Execute(HWND owner, const std::wstring& remoteName, const std::wstring& verb);
    void Status(const std::wstring& remoteDir, int startEnd, int operation);
    std::wstring RootName() const;

    const PathResolver& Paths() const;
    Logger& Log();

private:
    VirtualPathInfo ParsePath(const std::wstring& virtualPath) const;
    std::vector<ListedItem> ListRoot() const;
    std::vector<ListedItem> ListCategory(const std::wstring& category);
    std::vector<ListedItem> ListTags() const;
    std::vector<ListedItem> ListTagFolder(const std::wstring& tag);
    std::vector<ListedItem> ListEntries(const std::vector<LinkEntry*>& entries);
    ListedItem ItemFromEntry(LinkEntry& entry);
    LinkEntry* FindEntryForPath(const VirtualPathInfo& info);
    bool AddLinkFromDialog(HWND owner);
    bool EditLinkFromDialog(HWND owner, LinkEntry& entry);
    bool SaveAll(const std::wstring& message);
    bool IsSpecialFolder(const std::wstring& name) const;
    std::vector<LinkEntry*> EntriesForSpecial(VirtualPathKind kind);
    std::vector<LinkEntry*> EntriesForTag(const std::wstring& tag);
    std::wstring UniqueDisplayName(const std::wstring& category, const std::wstring& desired) const;

    PathResolver paths_;
    Config config_;
    LinkStorage storage_;
    Logger logger_;
};
