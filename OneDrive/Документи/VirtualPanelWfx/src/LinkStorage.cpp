#include "LinkStorage.h"

#include "Logger.h"
#include "Utils.h"

#include <algorithm>

using Utils::JsonValue;

static const JsonValue* GetField(const JsonValue::Object& obj, const wchar_t* name) {
    auto it = obj.find(name);
    return it == obj.end() ? nullptr : &it->second;
}

static LinkEntry EntryFromJson(const JsonValue& value) {
    LinkEntry e;
    const auto& obj = value.AsObject();
    if (auto v = GetField(obj, L"id")) e.id = v->AsString();
    if (auto v = GetField(obj, L"displayName")) e.displayName = v->AsString();
    if (auto v = GetField(obj, L"targetPath")) e.targetPath = v->AsString();
    if (auto v = GetField(obj, L"category")) e.category = v->AsString();
    if (auto v = GetField(obj, L"type")) e.type = LinkEntry::TypeFromString(v->AsString());
    if (auto v = GetField(obj, L"size")) e.size = static_cast<unsigned long long>(v->AsNumber(0));
    if (auto v = GetField(obj, L"createdAt")) e.createdAt = v->AsString();
    if (auto v = GetField(obj, L"lastAccessAt")) e.lastAccessAt = v->AsString();
    if (auto v = GetField(obj, L"description")) e.description = v->AsString();
    if (auto v = GetField(obj, L"missing")) e.missing = v->AsBool(false);
    if (auto v = GetField(obj, L"readonly")) e.readonly = v->AsBool(false);
    if (auto v = GetField(obj, L"tags"); v && v->IsArray()) {
        for (const auto& tag : v->AsArray()) e.tags.push_back(tag.AsString());
    }
    if (e.id.empty()) e.id = Utils::NewId();
    e.displayName = Utils::SanitizeVirtualName(e.displayName);
    return e;
}

static JsonValue EntryToJson(const LinkEntry& e) {
    JsonValue::Array tags;
    for (const auto& tag : e.tags) tags.emplace_back(tag);

    JsonValue::Object obj;
    obj[L"id"] = JsonValue(e.id);
    obj[L"displayName"] = JsonValue(e.displayName);
    obj[L"targetPath"] = JsonValue(e.targetPath);
    obj[L"category"] = JsonValue(e.category);
    obj[L"type"] = JsonValue(e.TypeString());
    obj[L"size"] = JsonValue(static_cast<double>(e.size));
    obj[L"createdAt"] = JsonValue(e.createdAt);
    obj[L"lastAccessAt"] = JsonValue(e.lastAccessAt);
    obj[L"description"] = JsonValue(e.description);
    obj[L"tags"] = JsonValue(tags);
    obj[L"missing"] = JsonValue(e.missing);
    obj[L"readonly"] = JsonValue(e.readonly);
    return JsonValue(obj);
}

bool LinkStorage::EnsureFile(const std::wstring& path, Logger* logger) {
    path_ = path;
    if (Utils::FileExists(path_)) return true;

    entries_.clear();
    bool ok = Save(logger);
    if (ok && logger) logger->Info(L"Created empty links.json");
    return ok;
}

bool LinkStorage::Load(const std::wstring& path, Logger* logger) {
    path_ = path;
    if (!Utils::FileExists(path_)) return EnsureFile(path_, logger);

    std::wstring text;
    if (!Utils::ReadTextFileUtf8(path_, &text)) {
        if (logger) logger->Error(L"Cannot read links.json");
        return false;
    }

    JsonValue root;
    std::wstring error;
    if (!Utils::ParseJson(text, &root, &error) || !root.IsObject()) {
        if (logger) logger->Error(L"links.json parse error: " + error);
        CopyFileW(path_.c_str(), (path_ + L".broken").c_str(), FALSE);
        entries_.clear();
        return Save(logger);
    }

    entries_.clear();
    const auto& obj = root.AsObject();
    if (auto v = GetField(obj, L"entries"); v && v->IsArray()) {
        for (const auto& item : v->AsArray()) {
            if (item.IsObject()) entries_.push_back(EntryFromJson(item));
        }
    }
    if (logger) logger->Info(L"Loaded links.json");
    return true;
}

bool LinkStorage::Save(Logger* logger) const {
    JsonValue::Array entries;
    for (const auto& entry : entries_) entries.push_back(EntryToJson(entry));

    JsonValue::Object root;
    root[L"version"] = JsonValue(1.0);
    root[L"entries"] = JsonValue(entries);

    if (Utils::FileExists(path_)) {
        std::wstring dir = path_.substr(0, path_.find_last_of(L"\\/"));
        CopyFileW(path_.c_str(), Utils::JoinPath(dir, L"links.backup.json").c_str(), FALSE);
    }

    std::wstring error;
    bool ok = Utils::WriteTextFileUtf8Atomic(path_, Utils::WriteJson(JsonValue(root)) + L"\n", &error);
    if (!ok && logger) logger->Error(L"Cannot save links.json: " + error);
    return ok;
}

std::vector<LinkEntry>& LinkStorage::Entries() { return entries_; }
const std::vector<LinkEntry>& LinkStorage::Entries() const { return entries_; }

LinkEntry* LinkStorage::FindByVirtualPath(const std::wstring& category, const std::wstring& displayName) {
    for (auto& entry : entries_) {
        if (Utils::IEquals(entry.category, category) && Utils::IEquals(entry.displayName, displayName)) return &entry;
    }
    const std::wstring missingPrefix = L"[missing] ";
    if (displayName.rfind(missingPrefix, 0) == 0) {
        return FindByVirtualPath(category, displayName.substr(missingPrefix.size()));
    }
    return nullptr;
}

const LinkEntry* LinkStorage::FindByVirtualPath(const std::wstring& category, const std::wstring& displayName) const {
    for (const auto& entry : entries_) {
        if (Utils::IEquals(entry.category, category) && Utils::IEquals(entry.displayName, displayName)) return &entry;
    }
    const std::wstring missingPrefix = L"[missing] ";
    if (displayName.rfind(missingPrefix, 0) == 0) {
        return FindByVirtualPath(category, displayName.substr(missingPrefix.size()));
    }
    return nullptr;
}

bool LinkStorage::Add(const LinkEntry& entry) {
    if (HasDisplayName(entry.category, entry.displayName)) return false;
    entries_.push_back(entry);
    return true;
}

bool LinkStorage::Remove(const std::wstring& id) {
    auto oldSize = entries_.size();
    entries_.erase(std::remove_if(entries_.begin(), entries_.end(), [&](const LinkEntry& e) { return e.id == id; }), entries_.end());
    return entries_.size() != oldSize;
}

bool LinkStorage::HasDisplayName(const std::wstring& category, const std::wstring& displayName, const std::wstring& exceptId) const {
    return std::any_of(entries_.begin(), entries_.end(), [&](const LinkEntry& e) {
        return e.id != exceptId && Utils::IEquals(e.category, category) && Utils::IEquals(e.displayName, displayName);
    });
}
