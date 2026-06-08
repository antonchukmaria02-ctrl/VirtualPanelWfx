#pragma once

#include <map>
#include <string>
#include <variant>
#include <vector>
#include <windows.h>

namespace Utils {

struct JsonValue {
    using Object = std::map<std::wstring, JsonValue>;
    using Array = std::vector<JsonValue>;
    using Storage = std::variant<std::nullptr_t, bool, double, std::wstring, Array, Object>;

    Storage value;

    JsonValue();
    explicit JsonValue(bool v);
    explicit JsonValue(double v);
    explicit JsonValue(std::wstring v);
    explicit JsonValue(Array v);
    explicit JsonValue(Object v);

    bool IsObject() const;
    bool IsArray() const;
    const Object& AsObject() const;
    const Array& AsArray() const;
    const std::wstring& AsString() const;
    bool AsBool(bool fallback = false) const;
    double AsNumber(double fallback = 0) const;
};

bool ParseJson(const std::wstring& text, JsonValue* out, std::wstring* error);
std::wstring WriteJson(const JsonValue& value, int indent = 0);

std::wstring Utf8ToWide(const std::string& text);
std::string WideToUtf8(const std::wstring& text);
std::wstring AnsiToWide(const char* text);
std::string WideToAnsi(const std::wstring& text);

bool ReadTextFileUtf8(const std::wstring& path, std::wstring* text);
bool WriteTextFileUtf8Atomic(const std::wstring& path, const std::wstring& text, std::wstring* error);
bool EnsureDirectory(const std::wstring& path);
bool FileExists(const std::wstring& path);
bool DirectoryExists(const std::wstring& path);
bool CopyFileOverwrite(const std::wstring& from, const std::wstring& to);

std::wstring CurrentIsoTime();
std::wstring NewId();
std::wstring TrimSlashes(std::wstring path);
std::vector<std::wstring> SplitPath(const std::wstring& path);
std::wstring JoinPath(const std::wstring& a, const std::wstring& b);
std::wstring SanitizeVirtualName(const std::wstring& name);
bool IsValidVirtualName(const std::wstring& name);
bool IEquals(const std::wstring& a, const std::wstring& b);

void FillFindData(WIN32_FIND_DATAW* data,
                  const std::wstring& name,
                  DWORD attributes,
                  unsigned long long size,
                  const FILETIME& lastWriteTime);

} // namespace Utils

