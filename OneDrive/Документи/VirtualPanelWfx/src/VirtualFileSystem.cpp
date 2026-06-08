#include "VirtualFileSystem.h"

#include "Utils.h"
#include "dialogs/AddLinkDialog.h"
#include "dialogs/SettingsDialog.h"

#include <algorithm>
#include <set>
#include <shellapi.h>

namespace {

std::vector<std::wstring> SplitTags(const std::wstring& text) {
    std::vector<std::wstring> tags;
    size_t start = 0;
    while (start <= text.size()) {
        size_t pos = text.find(L',', start);
        std::wstring tag = text.substr(start, pos == std::wstring::npos ? pos : pos - start);
        while (!tag.empty() && iswspace(tag.front())) tag.erase(tag.begin());
        while (!tag.empty() && iswspace(tag.back())) tag.pop_back();
        if (!tag.empty()) tags.push_back(tag);
        if (pos == std::wstring::npos) break;
        start = pos + 1;
    }
    return tags;
}

std::wstring JoinTags(const std::vector<std::wstring>& tags) {
    std::wstring text;
    for (size_t i = 0; i < tags.size(); ++i) {
        if (i) text += L", ";
        text += tags[i];
    }
    return text;
}

bool HasTag(const LinkEntry& entry, const std::wstring& tag) {
    return std::any_of(entry.tags.begin(), entry.tags.end(), [&](const auto& item) {
        return Utils::IEquals(item, tag);
    });
}

} // namespace

bool VirtualFileSystem::Initialize(HMODULE moduleHandle) {
    if (!paths_.Initialize(moduleHandle)) return false;
    Utils::EnsureDirectory(paths_.DataDir());
    Utils::EnsureDirectory(paths_.LogsDir());

    config_.Load(paths_.ConfigPath());
    logger_.Configure(paths_.LogPath(), config_.enableLogging);
    logger_.Info(L"VirtualPanel WFX started");

    if (!storage_.Load(paths_.LinksPath(), &logger_)) return false;
    config_.Save(paths_.ConfigPath());
    return true;
}

std::vector<ListedItem> VirtualFileSystem::List(const std::wstring& virtualPath) {
    VirtualPathInfo info = ParsePath(virtualPath);
    switch (info.kind) {
    case VirtualPathKind::Root: return ListRoot();
    case VirtualPathKind::Category: return ListCategory(info.category);
    case VirtualPathKind::SpecialAll:
    case VirtualPathKind::SpecialMissing:
    case VirtualPathKind::SpecialRecent: return ListEntries(EntriesForSpecial(info.kind));
    case VirtualPathKind::SpecialTags: return ListTags();
    case VirtualPathKind::TagFolder: return ListEntries(EntriesForTag(info.name));
    default: return {};
    }
}

int VirtualFileSystem::GetFile(const std::wstring& remoteName, const std::wstring& localName, int copyFlags) {
    logger_.Info(L"FsGetFile remote=" + remoteName + L" local=" + localName);
    VirtualPathInfo info = ParsePath(remoteName);
    if (info.kind != VirtualPathKind::Entry) {
        logger_.Error(L"FsGetFile failed: remote path is not an entry");
        return FS_FILE_NOTFOUND;
    }
    LinkEntry* entry = FindEntryForPath(info);
    if (!entry) {
        logger_.Error(L"FsGetFile failed: entry not found");
        return FS_FILE_NOTFOUND;
    }
    std::wstring target = paths_.ResolveTargetPath(entry->targetPath);
    FileMetadata meta = FileOperations::GetMetadata(target);
    if (!meta.exists) {
        logger_.Error(L"Copy failed, missing target: " + target);
        return FS_FILE_NOTFOUND;
    }
    if (meta.isDirectory) {
        if (!config_.copyDirectoriesRecursive) {
            logger_.Error(L"FsGetFile failed: directory copy is disabled");
            return FS_FILE_NOTSUPPORTED;
        }
        std::wstring error;
        bool ok = FileOperations::CopyDirectoryRecursive(target, localName, (copyFlags & FS_COPYFLAGS_OVERWRITE) != 0, &error);
        if (ok) logger_.Info(L"Copied real directory target: " + target);
        else logger_.Error(L"Directory copy failed: " + error);
        return ok ? FS_FILE_OK : FS_FILE_WRITEERROR;
    }
    std::wstring error;
    bool ok = FileOperations::CopyFileTarget(target, localName, (copyFlags & FS_COPYFLAGS_OVERWRITE) != 0, &error);
    if (ok) logger_.Info(L"Copied real file target: " + target);
    else logger_.Error(L"File copy failed: " + error);
    return ok ? FS_FILE_OK : FS_FILE_WRITEERROR;
}

int VirtualFileSystem::PutFile(const std::wstring& localName, const std::wstring& remoteName, int) {
    logger_.Info(L"FsPutFile local=" + localName + L" remote=" + remoteName);
    VirtualPathInfo info = ParsePath(remoteName);
    std::wstring category = info.category;
    std::wstring displayName = info.name;

    if (info.kind == VirtualPathKind::Category) {
        category = info.category;
        displayName = FileOperations::FileNameFromPath(localName);
    } else if (category.empty() || IsSpecialFolder(category) || Utils::IEquals(category, L"_Tags")) {
        logger_.Error(L"FsPutFile failed: target category is invalid or special");
        return FS_FILE_NOTSUPPORTED;
    }
    if (!config_.HasCategory(category)) {
        logger_.Error(L"FsPutFile failed: category not found: " + category);
        return FS_FILE_NOTFOUND;
    }

    std::wstring target = localName;
    FileMetadata meta = FileOperations::GetMetadata(target);
    if (!meta.exists) {
        logger_.Error(L"FsPutFile failed: local source not found: " + target);
        return FS_FILE_NOTFOUND;
    }

    LinkEntry entry;
    entry.id = Utils::NewId();
    entry.displayName = UniqueDisplayName(category, Utils::SanitizeVirtualName(displayName.empty() ? FileOperations::FileNameFromPath(localName) : displayName));
    entry.targetPath = paths_.MakePortableIfInsidePlugin(target);
    entry.category = category;
    entry.type = meta.isDirectory ? LinkType::Directory : LinkType::File;
    entry.size = meta.size;
    entry.createdAt = Utils::CurrentIsoTime();
    entry.missing = false;

    if (!storage_.Add(entry)) {
        logger_.Error(L"FsPutFile failed: duplicate display name: " + entry.displayName);
        return FS_FILE_EXISTS;
    }
    SaveAll(L"Added link: " + entry.category + L"\\" + entry.displayName);
    return FS_FILE_OK;
}

bool VirtualFileSystem::DeleteFileEntry(const std::wstring& remoteName, HWND owner) {
    VirtualPathInfo info = ParsePath(remoteName);
    if (info.kind != VirtualPathKind::Entry) {
        logger_.Info(L"DeleteFileEntry ignored non-entry: " + remoteName);
        return false;
    }
    LinkEntry* entry = FindEntryForPath(info);
    if (!entry) return false;
    if (entry->readonly) {
        MessageBoxW(owner, L"This entry has readonly=true. Deletion is blocked.", L"VirtualPanel", MB_ICONINFORMATION);
        return false;
    }
    std::wstring id = entry->id;
    std::wstring label = entry->displayName;
    bool ok = storage_.Remove(id) && SaveAll(L"Deleted virtual link: " + label);
    return ok;
}

bool VirtualFileSystem::RemoveDir(const std::wstring& remoteName, HWND owner) {
    VirtualPathInfo info = ParsePath(remoteName);
    if (info.kind != VirtualPathKind::Category) {
        logger_.Info(L"RemoveDir ignored non-category: " + remoteName);
        return false;
    }
    for (const auto& entry : storage_.Entries()) {
        if (Utils::IEquals(entry.category, info.category)) {
            MessageBoxW(owner, L"A category can be deleted only when it is empty.", L"VirtualPanel", MB_ICONINFORMATION);
            return false;
        }
    }
    if (!config_.RemoveCategory(info.category)) {
        logger_.Info(L"RemoveDir category not found: " + info.category);
        return false;
    }
    config_.Save(paths_.ConfigPath());
    logger_.Info(L"Removed category: " + info.category);
    return true;
}

bool VirtualFileSystem::MakeDir(const std::wstring& remoteName) {
    VirtualPathInfo info = ParsePath(remoteName);
    if (info.kind != VirtualPathKind::Category) return false;
    if (!config_.AddCategory(info.category)) return false;
    bool ok = config_.Save(paths_.ConfigPath());
    if (ok) logger_.Info(L"Created category: " + info.category);
    return ok;
}

bool VirtualFileSystem::RenameOrMove(const std::wstring& oldName, const std::wstring& newName, bool, bool overwrite) {
    logger_.Info(L"FsRenMovFile old=" + oldName + L" new=" + newName);
    VirtualPathInfo oldInfo = ParsePath(oldName);
    VirtualPathInfo newInfo = ParsePath(newName);
    if (oldInfo.kind == VirtualPathKind::Category && newInfo.kind == VirtualPathKind::Category) {
        if (!config_.RenameCategory(oldInfo.category, newInfo.category)) {
            logger_.Error(L"Category rename failed");
            return false;
        }
        for (auto& entry : storage_.Entries()) {
            if (Utils::IEquals(entry.category, oldInfo.category)) entry.category = newInfo.category;
        }
        config_.Save(paths_.ConfigPath());
        return SaveAll(L"Renamed category: " + oldInfo.category + L" -> " + newInfo.category);
    }

    if (oldInfo.kind != VirtualPathKind::Entry || newInfo.category.empty() || IsSpecialFolder(newInfo.category)) {
        logger_.Error(L"Entry rename failed: invalid path");
        return false;
    }
    LinkEntry* entry = FindEntryForPath(oldInfo);
    if (!entry) {
        logger_.Error(L"Entry rename failed: entry not found");
        return false;
    }
    if (!config_.HasCategory(newInfo.category)) {
        logger_.Error(L"Entry rename failed: category not found");
        return false;
    }
    std::wstring newDisplayName = Utils::SanitizeVirtualName(newInfo.name);
    if (!overwrite && storage_.HasDisplayName(newInfo.category, newDisplayName, entry->id)) {
        logger_.Error(L"Entry rename failed: duplicate display name");
        return false;
    }
    entry->category = newInfo.category;
    entry->displayName = newDisplayName;
    return SaveAll(L"Renamed virtual link: " + oldName + L" -> " + newName);
}

int VirtualFileSystem::Execute(HWND owner, const std::wstring& remoteName, const std::wstring& verb) {
    if (Utils::IEquals(verb, L"properties") && Utils::TrimSlashes(remoteName).empty()) {
        ShowSettingsInfo(owner, paths_.DataDir());
        return FS_EXEC_OK;
    }

    VirtualPathInfo info = ParsePath(remoteName);
    if (Utils::IEquals(verb, L"properties") && info.kind == VirtualPathKind::Entry) {
        LinkEntry* entry = FindEntryForPath(info);
        if (!entry) return FS_EXEC_ERROR;
        return EditLinkFromDialog(owner, *entry) ? FS_EXEC_OK : FS_EXEC_ERROR;
    }
    if (info.kind == VirtualPathKind::CommandAddLink) {
        if (!Utils::IEquals(verb, L"open")) {
            MessageBoxW(owner,
                        L"_AddLink is a command item.\n\nOpen it with Enter to add a new virtual link.",
                        L"VirtualPanel",
                        MB_ICONINFORMATION);
            return FS_EXEC_OK;
        }
        return AddLinkFromDialog(owner) ? FS_EXEC_OK : FS_EXEC_ERROR;
    }
    if (info.kind == VirtualPathKind::Category || info.kind == VirtualPathKind::Root ||
        info.kind == VirtualPathKind::SpecialAll || info.kind == VirtualPathKind::SpecialMissing ||
        info.kind == VirtualPathKind::SpecialRecent || info.kind == VirtualPathKind::SpecialTags ||
        info.kind == VirtualPathKind::TagFolder) {
        return FS_EXEC_SYMLINK;
    }
    if (info.kind != VirtualPathKind::Entry) return FS_EXEC_ERROR;

    LinkEntry* entry = FindEntryForPath(info);
    if (!entry) return FS_EXEC_ERROR;
    std::wstring target = paths_.ResolveTargetPath(entry->targetPath);
    std::wstring error;
    if (!FileOperations::OpenTarget(owner, target, &error)) {
        logger_.Error(L"Open failed: " + target + L" - " + error);
        MessageBoxW(owner, error.c_str(), L"VirtualPanel", MB_ICONERROR);
        return FS_EXEC_ERROR;
    }
    entry->lastAccessAt = Utils::CurrentIsoTime();
    SaveAll(L"Opened target: " + target);
    return FS_EXEC_OK;
}

void VirtualFileSystem::Status(const std::wstring& remoteDir, int startEnd, int operation) {
    logger_.Info(L"Status op=" + std::to_wstring(operation) + L" state=" + std::to_wstring(startEnd) + L" dir=" + remoteDir);
}

std::wstring VirtualFileSystem::RootName() const { return L"VirtualPanel"; }
const PathResolver& VirtualFileSystem::Paths() const { return paths_; }
Logger& VirtualFileSystem::Log() { return logger_; }

VirtualPathInfo VirtualFileSystem::ParsePath(const std::wstring& virtualPath) const {
    auto parts = Utils::SplitPath(virtualPath);
    if (!parts.empty() && (parts.back() == L"*.*" || parts.back() == L"*")) {
        parts.pop_back();
    }
    if (parts.empty()) return {VirtualPathKind::Root, L"", L""};
    if (parts.size() == 1) {
        if (Utils::IEquals(parts[0], L"_AddLink") || parts[0].rfind(L"_AddLink", 0) == 0) {
            return {VirtualPathKind::CommandAddLink, L"", parts[0]};
        }
        if (Utils::IEquals(parts[0], L"_All")) return {VirtualPathKind::SpecialAll, parts[0], L""};
        if (Utils::IEquals(parts[0], L"_Missing")) return {VirtualPathKind::SpecialMissing, parts[0], L""};
        if (Utils::IEquals(parts[0], L"_Recent")) return {VirtualPathKind::SpecialRecent, parts[0], L""};
        if (Utils::IEquals(parts[0], L"_Tags")) return {VirtualPathKind::SpecialTags, parts[0], L""};
        return {VirtualPathKind::Category, Utils::SanitizeVirtualName(parts[0]), L""};
    }
    if (Utils::IEquals(parts[0], L"_Tags")) {
        if (parts.size() == 2) return {VirtualPathKind::TagFolder, L"_Tags", parts[1]};
        return {VirtualPathKind::Entry, L"_Tags\\" + parts[1], parts.back()};
    }
    return {VirtualPathKind::Entry, parts[0], parts.back()};
}

std::vector<ListedItem> VirtualFileSystem::ListRoot() const {
    std::vector<ListedItem> items;
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    for (const auto& category : config_.categories) {
        items.push_back({category, true, 0, FILE_ATTRIBUTE_DIRECTORY, now});
    }
    items.push_back({L"_AddLink - add new virtual link", false, 0, FILE_ATTRIBUTE_NORMAL, now});
    items.push_back({L"_All", true, 0, FILE_ATTRIBUTE_DIRECTORY, now});
    items.push_back({L"_Missing", true, 0, FILE_ATTRIBUTE_DIRECTORY, now});
    items.push_back({L"_Recent", true, 0, FILE_ATTRIBUTE_DIRECTORY, now});
    items.push_back({L"_Tags", true, 0, FILE_ATTRIBUTE_DIRECTORY, now});
    return items;
}

std::vector<ListedItem> VirtualFileSystem::ListCategory(const std::wstring& category) {
    if (!config_.HasCategory(category)) return {};
    std::vector<LinkEntry*> entries;
    for (auto& entry : storage_.Entries()) {
        if (Utils::IEquals(entry.category, category)) entries.push_back(&entry);
    }
    return ListEntries(entries);
}

std::vector<ListedItem> VirtualFileSystem::ListTags() const {
    std::set<std::wstring> tags;
    for (const auto& entry : storage_.Entries()) {
        for (const auto& tag : entry.tags) {
            if (!tag.empty()) tags.insert(tag);
        }
    }
    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    std::vector<ListedItem> items;
    for (const auto& tag : tags) items.push_back({tag, true, 0, FILE_ATTRIBUTE_DIRECTORY, now});
    return items;
}

std::vector<ListedItem> VirtualFileSystem::ListTagFolder(const std::wstring& tag) {
    return ListEntries(EntriesForTag(tag));
}

std::vector<ListedItem> VirtualFileSystem::ListEntries(const std::vector<LinkEntry*>& entries) {
    std::vector<ListedItem> items;
    for (auto* entry : entries) items.push_back(ItemFromEntry(*entry));
    std::sort(items.begin(), items.end(), [](const ListedItem& a, const ListedItem& b) {
        if (a.isDirectory != b.isDirectory) return a.isDirectory > b.isDirectory;
        return CompareStringOrdinal(a.name.c_str(), -1, b.name.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    });
    return items;
}

ListedItem VirtualFileSystem::ItemFromEntry(LinkEntry& entry) {
    FileMetadata meta = FileOperations::GetMetadata(paths_.ResolveTargetPath(entry.targetPath));
    entry.missing = !meta.exists;
    entry.size = meta.exists ? meta.size : 0;

    FILETIME now{};
    GetSystemTimeAsFileTime(&now);
    std::wstring name = entry.displayName;
    if (entry.missing && config_.showMissingPrefix) name = config_.missingPrefix + L" " + name;

    DWORD attr = meta.exists ? meta.attributes : FILE_ATTRIBUTE_NORMAL;
    if (entry.IsDirectory()) attr |= FILE_ATTRIBUTE_DIRECTORY;
    if (entry.readonly) attr |= FILE_ATTRIBUTE_READONLY;
    return {name, (attr & FILE_ATTRIBUTE_DIRECTORY) != 0, entry.size, attr, meta.exists ? meta.lastWriteTime : now};
}

LinkEntry* VirtualFileSystem::FindEntryForPath(const VirtualPathInfo& info) {
    if (info.kind != VirtualPathKind::Entry) return nullptr;
    if (info.category.rfind(L"_Tags\\", 0) == 0) {
        std::wstring tag = info.category.substr(6);
        for (auto& entry : storage_.Entries()) {
            if (Utils::IEquals(entry.displayName, info.name) && HasTag(entry, tag)) return &entry;
        }
        return nullptr;
    }
    if (!IsSpecialFolder(info.category)) return storage_.FindByVirtualPath(info.category, info.name);

    std::wstring name = info.name;
    if (name.rfind(config_.missingPrefix + L" ", 0) == 0) {
        name = name.substr(config_.missingPrefix.size() + 1);
    }
    for (auto& entry : storage_.Entries()) {
        if (Utils::IEquals(entry.displayName, name)) return &entry;
    }
    return nullptr;
}

bool VirtualFileSystem::AddLinkFromDialog(HWND owner) {
    AddLinkDialogResult result;
    if (!ShowAddLinkDialog(owner, config_.categories, &result) || !result.accepted) return false;

    FileMetadata meta = FileOperations::GetMetadata(result.targetPath);
    if (!meta.exists) {
        MessageBoxW(owner, L"Target path does not exist.", L"VirtualPanel", MB_ICONERROR);
        return false;
    }
    if (!config_.HasCategory(result.category)) {
        MessageBoxW(owner, L"Selected category does not exist.", L"VirtualPanel", MB_ICONERROR);
        return false;
    }

    LinkEntry entry;
    entry.id = Utils::NewId();
    entry.displayName = UniqueDisplayName(result.category, Utils::SanitizeVirtualName(result.displayName));
    entry.targetPath = paths_.MakePortableIfInsidePlugin(result.targetPath);
    entry.category = result.category;
    entry.type = meta.isDirectory ? LinkType::Directory : LinkType::File;
    entry.size = meta.size;
    entry.createdAt = Utils::CurrentIsoTime();
    entry.description = result.description;
    entry.tags = SplitTags(result.tags);
    entry.missing = false;
    entry.readonly = false;
    if (!storage_.Add(entry)) return false;
    return SaveAll(L"Added link from dialog: " + entry.category + L"\\" + entry.displayName);
}

bool VirtualFileSystem::EditLinkFromDialog(HWND owner, LinkEntry& entry) {
    EditLinkDialogResult initial;
    initial.displayName = entry.displayName;
    initial.targetPath = entry.targetPath;
    initial.description = entry.description;
    initial.tags = JoinTags(entry.tags);
    initial.readonly = entry.readonly;

    EditLinkDialogResult result;
    if (!ShowEditLinkDialog(owner, initial, &result) || !result.accepted) return false;
    FileMetadata meta = FileOperations::GetMetadata(paths_.ResolveTargetPath(result.targetPath));
    if (!meta.exists) meta = FileOperations::GetMetadata(result.targetPath);
    if (!meta.exists) {
        MessageBoxW(owner, L"Target path does not exist.", L"VirtualPanel", MB_ICONERROR);
        return false;
    }
    std::wstring displayName = Utils::SanitizeVirtualName(result.displayName);
    if (storage_.HasDisplayName(entry.category, displayName, entry.id)) {
        MessageBoxW(owner, L"Display name already exists in this category.", L"VirtualPanel", MB_ICONERROR);
        return false;
    }
    entry.displayName = displayName;
    entry.targetPath = paths_.MakePortableIfInsidePlugin(result.targetPath);
    entry.description = result.description;
    entry.tags = SplitTags(result.tags);
    entry.readonly = result.readonly;
    entry.type = meta.isDirectory ? LinkType::Directory : LinkType::File;
    entry.size = meta.size;
    entry.missing = false;
    return SaveAll(L"Edited link: " + entry.category + L"\\" + entry.displayName);
}

bool VirtualFileSystem::SaveAll(const std::wstring& message) {
    bool ok = storage_.Save(&logger_);
    if (ok) logger_.Info(message);
    return ok;
}

bool VirtualFileSystem::IsSpecialFolder(const std::wstring& name) const {
    return Utils::IEquals(name, L"_All") || Utils::IEquals(name, L"_Missing") ||
           Utils::IEquals(name, L"_Recent") || Utils::IEquals(name, L"_Tags");
}

std::vector<LinkEntry*> VirtualFileSystem::EntriesForSpecial(VirtualPathKind kind) {
    std::vector<LinkEntry*> entries;
    for (auto& entry : storage_.Entries()) {
        if (kind == VirtualPathKind::SpecialAll) entries.push_back(&entry);
        else if (kind == VirtualPathKind::SpecialMissing && !FileOperations::Exists(paths_.ResolveTargetPath(entry.targetPath))) entries.push_back(&entry);
        else if (kind == VirtualPathKind::SpecialRecent && !entry.lastAccessAt.empty()) entries.push_back(&entry);
    }
    if (kind == VirtualPathKind::SpecialRecent) {
        std::sort(entries.begin(), entries.end(), [](const LinkEntry* a, const LinkEntry* b) {
            return a->lastAccessAt > b->lastAccessAt;
        });
        if (entries.size() > 20) entries.resize(20);
    }
    return entries;
}

std::vector<LinkEntry*> VirtualFileSystem::EntriesForTag(const std::wstring& tag) {
    std::vector<LinkEntry*> entries;
    for (auto& entry : storage_.Entries()) {
        if (HasTag(entry, tag)) entries.push_back(&entry);
    }
    return entries;
}

std::wstring VirtualFileSystem::UniqueDisplayName(const std::wstring& category, const std::wstring& desired) const {
    std::wstring base = desired.empty() ? L"NewLink" : desired;
    if (!storage_.HasDisplayName(category, base)) return base;
    for (int i = 2; i < 10000; ++i) {
        std::wstring candidate = base + L" (" + std::to_wstring(i) + L")";
        if (!storage_.HasDisplayName(category, candidate)) return candidate;
    }
    return base + L" " + Utils::NewId();
}
