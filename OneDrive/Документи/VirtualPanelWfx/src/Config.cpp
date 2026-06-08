#include "Config.h"

#include "Utils.h"

#include <algorithm>
#include <windows.h>

using Utils::JsonValue;

Config::Config() {
    categories = {L"Favorites", L"Documents", L"Projects", L"Tools", L"Temporary"};
}

bool Config::Load(const std::wstring& path) {
    if (!Utils::FileExists(path)) {
        return Save(path);
    }
    std::wstring text;
    if (!Utils::ReadTextFileUtf8(path, &text)) return false;

    JsonValue root;
    std::wstring error;
    if (!Utils::ParseJson(text, &root, &error) || !root.IsObject()) {
        CopyFileW(path.c_str(), (path + L".broken").c_str(), FALSE);
        return Save(path);
    }

    const auto& obj = root.AsObject();
    auto get = [&](const wchar_t* key) -> const JsonValue* {
        auto it = obj.find(key);
        return it == obj.end() ? nullptr : &it->second;
    };

    if (auto v = get(L"version")) version = static_cast<int>(v->AsNumber(1));
    if (auto v = get(L"categories"); v && v->IsArray()) {
        categories.clear();
        for (const auto& item : v->AsArray()) {
            std::wstring name = Utils::SanitizeVirtualName(item.AsString());
            if (!name.empty() && !HasCategory(name)) categories.push_back(name);
        }
    }
    if (categories.empty()) categories = {L"Favorites", L"Documents", L"Projects", L"Tools", L"Temporary"};
    if (auto v = get(L"showMissingPrefix")) showMissingPrefix = v->AsBool(true);
    if (auto v = get(L"missingPrefix")) missingPrefix = v->AsString().empty() ? L"[missing]" : v->AsString();
    if (auto v = get(L"enableLogging")) enableLogging = v->AsBool(true);
    if (auto v = get(L"copyDirectoriesRecursive")) copyDirectoriesRecursive = v->AsBool(false);
    if (auto v = get(L"safeDeleteOnly")) safeDeleteOnly = v->AsBool(true);
    return true;
}

bool Config::Save(const std::wstring& path) const {
    JsonValue::Array cats;
    for (const auto& category : categories) cats.emplace_back(category);

    JsonValue::Object root;
    root[L"version"] = JsonValue(static_cast<double>(version));
    root[L"categories"] = JsonValue(cats);
    root[L"showMissingPrefix"] = JsonValue(showMissingPrefix);
    root[L"missingPrefix"] = JsonValue(missingPrefix);
    root[L"enableLogging"] = JsonValue(enableLogging);
    root[L"copyDirectoriesRecursive"] = JsonValue(copyDirectoriesRecursive);
    root[L"safeDeleteOnly"] = JsonValue(safeDeleteOnly);

    std::wstring error;
    return Utils::WriteTextFileUtf8Atomic(path, Utils::WriteJson(JsonValue(root)) + L"\n", &error);
}

bool Config::HasCategory(const std::wstring& category) const {
    return std::any_of(categories.begin(), categories.end(), [&](const auto& c) { return Utils::IEquals(c, category); });
}

bool Config::AddCategory(const std::wstring& category) {
    std::wstring clean = Utils::SanitizeVirtualName(category);
    if (!Utils::IsValidVirtualName(clean) || HasCategory(clean)) return false;
    categories.push_back(clean);
    return true;
}

bool Config::RemoveCategory(const std::wstring& category) {
    auto oldSize = categories.size();
    categories.erase(std::remove_if(categories.begin(), categories.end(), [&](const auto& c) { return Utils::IEquals(c, category); }), categories.end());
    return categories.size() != oldSize;
}

bool Config::RenameCategory(const std::wstring& oldName, const std::wstring& newName) {
    if (!Utils::IsValidVirtualName(newName) || HasCategory(newName)) return false;
    for (auto& category : categories) {
        if (Utils::IEquals(category, oldName)) {
            category = newName;
            return true;
        }
    }
    return false;
}
