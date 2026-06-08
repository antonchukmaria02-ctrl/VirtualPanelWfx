#include "Utils.h"

#include <algorithm>
#include <chrono>
#include <cstdarg>
#include <iomanip>
#include <random>
#include <sstream>
#include <stdexcept>
#include <shlobj.h>
#include <shlwapi.h>

namespace Utils {

JsonValue::JsonValue() : value(nullptr) {}
JsonValue::JsonValue(bool v) : value(v) {}
JsonValue::JsonValue(double v) : value(v) {}
JsonValue::JsonValue(std::wstring v) : value(std::move(v)) {}
JsonValue::JsonValue(Array v) : value(std::move(v)) {}
JsonValue::JsonValue(Object v) : value(std::move(v)) {}

bool JsonValue::IsObject() const { return std::holds_alternative<Object>(value); }
bool JsonValue::IsArray() const { return std::holds_alternative<Array>(value); }
const JsonValue::Object& JsonValue::AsObject() const {
    static const Object empty;
    return IsObject() ? std::get<Object>(value) : empty;
}
const JsonValue::Array& JsonValue::AsArray() const {
    static const Array empty;
    return IsArray() ? std::get<Array>(value) : empty;
}
const std::wstring& JsonValue::AsString() const {
    static const std::wstring empty;
    return std::holds_alternative<std::wstring>(value) ? std::get<std::wstring>(value) : empty;
}
bool JsonValue::AsBool(bool fallback) const {
    return std::holds_alternative<bool>(value) ? std::get<bool>(value) : fallback;
}
double JsonValue::AsNumber(double fallback) const {
    return std::holds_alternative<double>(value) ? std::get<double>(value) : fallback;
}

class JsonParser {
public:
    explicit JsonParser(const std::wstring& text) : text_(text) {}

    bool Parse(JsonValue* out, std::wstring* error) {
        try {
            SkipWs();
            *out = ParseValue();
            SkipWs();
            if (pos_ != text_.size()) {
                throw std::runtime_error("Unexpected data after JSON value");
            }
            return true;
        } catch (const std::exception& ex) {
            if (error) {
                *error = Utf8ToWide(ex.what());
            }
            return false;
        }
    }

private:
    JsonValue ParseValue() {
        SkipWs();
        if (pos_ >= text_.size()) throw std::runtime_error("Unexpected end of JSON");
        wchar_t c = text_[pos_];
        if (c == L'{') return JsonValue(ParseObject());
        if (c == L'[') return JsonValue(ParseArray());
        if (c == L'"') return JsonValue(ParseString());
        if (c == L't') return ParseLiteral(L"true", JsonValue(true));
        if (c == L'f') return ParseLiteral(L"false", JsonValue(false));
        if (c == L'n') return ParseLiteral(L"null", JsonValue());
        if (c == L'-' || (c >= L'0' && c <= L'9')) return JsonValue(ParseNumber());
        throw std::runtime_error("Unsupported JSON token");
    }

    JsonValue::Object ParseObject() {
        JsonValue::Object object;
        Expect(L'{');
        SkipWs();
        if (Try(L'}')) return object;
        while (true) {
            SkipWs();
            std::wstring key = ParseString();
            SkipWs();
            Expect(L':');
            object[key] = ParseValue();
            SkipWs();
            if (Try(L'}')) break;
            Expect(L',');
        }
        return object;
    }

    JsonValue::Array ParseArray() {
        JsonValue::Array array;
        Expect(L'[');
        SkipWs();
        if (Try(L']')) return array;
        while (true) {
            array.push_back(ParseValue());
            SkipWs();
            if (Try(L']')) break;
            Expect(L',');
        }
        return array;
    }

    std::wstring ParseString() {
        Expect(L'"');
        std::wstring result;
        while (pos_ < text_.size()) {
            wchar_t c = text_[pos_++];
            if (c == L'"') return result;
            if (c == L'\\') {
                if (pos_ >= text_.size()) throw std::runtime_error("Bad JSON escape");
                wchar_t esc = text_[pos_++];
                switch (esc) {
                case L'"': result.push_back(L'"'); break;
                case L'\\': result.push_back(L'\\'); break;
                case L'/': result.push_back(L'/'); break;
                case L'b': result.push_back(L'\b'); break;
                case L'f': result.push_back(L'\f'); break;
                case L'n': result.push_back(L'\n'); break;
                case L'r': result.push_back(L'\r'); break;
                case L't': result.push_back(L'\t'); break;
                case L'u': result.push_back(ParseUnicodeEscape()); break;
                default: throw std::runtime_error("Unsupported JSON escape");
                }
            } else {
                result.push_back(c);
            }
        }
        throw std::runtime_error("Unterminated JSON string");
    }

    wchar_t ParseUnicodeEscape() {
        if (pos_ + 4 > text_.size()) throw std::runtime_error("Bad unicode escape");
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            wchar_t c = text_[pos_++];
            value <<= 4;
            if (c >= L'0' && c <= L'9') value += c - L'0';
            else if (c >= L'a' && c <= L'f') value += 10 + c - L'a';
            else if (c >= L'A' && c <= L'F') value += 10 + c - L'A';
            else throw std::runtime_error("Bad unicode escape");
        }
        return static_cast<wchar_t>(value);
    }

    double ParseNumber() {
        size_t start = pos_;
        if (text_[pos_] == L'-') ++pos_;
        while (pos_ < text_.size() && iswdigit(text_[pos_])) ++pos_;
        if (pos_ < text_.size() && text_[pos_] == L'.') {
            ++pos_;
            while (pos_ < text_.size() && iswdigit(text_[pos_])) ++pos_;
        }
        return std::stod(text_.substr(start, pos_ - start));
    }

    JsonValue ParseLiteral(const wchar_t* literal, JsonValue value) {
        size_t len = wcslen(literal);
        if (text_.compare(pos_, len, literal) != 0) throw std::runtime_error("Bad JSON literal");
        pos_ += len;
        return value;
    }

    void SkipWs() {
        while (pos_ < text_.size() && iswspace(text_[pos_])) ++pos_;
    }

    void Expect(wchar_t expected) {
        SkipWs();
        if (pos_ >= text_.size() || text_[pos_] != expected) throw std::runtime_error("Unexpected JSON character");
        ++pos_;
    }

    bool Try(wchar_t c) {
        SkipWs();
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    const std::wstring& text_;
    size_t pos_ = 0;
};

bool ParseJson(const std::wstring& text, JsonValue* out, std::wstring* error) {
    return JsonParser(text).Parse(out, error);
}

static std::wstring EscapeJson(const std::wstring& text) {
    std::wstringstream ss;
    ss << L'"';
    for (wchar_t c : text) {
        switch (c) {
        case L'"': ss << L"\\\""; break;
        case L'\\': ss << L"\\\\"; break;
        case L'\n': ss << L"\\n"; break;
        case L'\r': ss << L"\\r"; break;
        case L'\t': ss << L"\\t"; break;
        default: ss << c; break;
        }
    }
    ss << L'"';
    return ss.str();
}

std::wstring WriteJson(const JsonValue& value, int indent) {
    const std::wstring pad(indent, L' ');
    const std::wstring next(indent + 2, L' ');
    if (std::holds_alternative<std::nullptr_t>(value.value)) return L"null";
    if (std::holds_alternative<bool>(value.value)) return std::get<bool>(value.value) ? L"true" : L"false";
    if (std::holds_alternative<double>(value.value)) {
        std::wstringstream ss;
        ss << std::fixed << std::setprecision(0) << std::get<double>(value.value);
        return ss.str();
    }
    if (std::holds_alternative<std::wstring>(value.value)) return EscapeJson(std::get<std::wstring>(value.value));
    if (std::holds_alternative<JsonValue::Array>(value.value)) {
        const auto& arr = std::get<JsonValue::Array>(value.value);
        if (arr.empty()) return L"[]";
        std::wstring out = L"[\n";
        for (size_t i = 0; i < arr.size(); ++i) {
            out += next + WriteJson(arr[i], indent + 2);
            out += (i + 1 == arr.size()) ? L"\n" : L",\n";
        }
        return out + pad + L"]";
    }
    const auto& obj = std::get<JsonValue::Object>(value.value);
    if (obj.empty()) return L"{}";
    std::wstring out = L"{\n";
    size_t i = 0;
    for (const auto& [key, child] : obj) {
        out += next + EscapeJson(key) + L": " + WriteJson(child, indent + 2);
        out += (++i == obj.size()) ? L"\n" : L",\n";
    }
    return out + pad + L"}";
}

std::wstring Utf8ToWide(const std::string& text) {
    if (text.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
    std::wstring out(size, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size);
    return out;
}

std::string WideToUtf8(const std::wstring& text) {
    if (text.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
    std::string out(size, '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
    return out;
}

std::wstring AnsiToWide(const char* text) {
    if (!text || !*text) return L"";
    int size = MultiByteToWideChar(CP_ACP, 0, text, -1, nullptr, 0);
    std::wstring out(size ? size - 1 : 0, L'\0');
    if (size > 1) MultiByteToWideChar(CP_ACP, 0, text, -1, out.data(), size);
    return out;
}

std::string WideToAnsi(const std::wstring& text) {
    if (text.empty()) return "";
    int size = WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string out(size ? size - 1 : 0, '\0');
    if (size > 1) WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, out.data(), size, nullptr, nullptr);
    return out;
}

bool ReadTextFileUtf8(const std::wstring& path, std::wstring* text) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    GetFileSizeEx(h, &size);
    std::string bytes(static_cast<size_t>(size.QuadPart), '\0');
    DWORD read = 0;
    BOOL ok = bytes.empty() || ReadFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr);
    CloseHandle(h);
    if (!ok) return false;
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB && static_cast<unsigned char>(bytes[2]) == 0xBF) {
        bytes.erase(0, 3);
    }
    *text = Utf8ToWide(bytes);
    return true;
}

bool WriteTextFileUtf8Atomic(const std::wstring& path, const std::wstring& text, std::wstring* error) {
    std::wstring temp = path + L".tmp";
    std::string bytes = WideToUtf8(text);
    HANDLE h = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        if (error) *error = L"Cannot create temp file";
        return false;
    }
    DWORD written = 0;
    BOOL ok = bytes.empty() || WriteFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
    FlushFileBuffers(h);
    CloseHandle(h);
    if (!ok) {
        DeleteFileW(temp.c_str());
        if (error) *error = L"Cannot write temp file";
        return false;
    }
    if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(temp.c_str());
        if (error) *error = L"Cannot replace target file";
        return false;
    }
    return true;
}

bool EnsureDirectory(const std::wstring& path) {
    if (DirectoryExists(path)) return true;
    return SHCreateDirectoryExW(nullptr, path.c_str(), nullptr) == ERROR_SUCCESS || DirectoryExists(path);
}

bool FileExists(const std::wstring& path) {
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirectoryExists(const std::wstring& path) {
    DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}

bool CopyFileOverwrite(const std::wstring& from, const std::wstring& to) {
    return CopyFileW(from.c_str(), to.c_str(), FALSE) != FALSE;
}

std::wstring CurrentIsoTime() {
    SYSTEMTIME local{};
    GetLocalTime(&local);
    wchar_t buffer[64]{};
    swprintf_s(buffer, L"%04u-%02u-%02uT%02u:%02u:%02u",
               local.wYear, local.wMonth, local.wDay, local.wHour, local.wMinute, local.wSecond);
    return buffer;
}

std::wstring NewId() {
    static std::mt19937_64 rng{std::random_device{}()};
    std::uniform_int_distribution<unsigned long long> dist;
    std::wstringstream ss;
    ss << std::hex << std::setfill(L'0') << std::setw(16) << dist(rng) << std::setw(16) << dist(rng);
    return ss.str();
}

std::wstring TrimSlashes(std::wstring path) {
    std::replace(path.begin(), path.end(), L'/', L'\\');
    while (!path.empty() && path.front() == L'\\') path.erase(path.begin());
    while (!path.empty() && path.back() == L'\\') path.pop_back();
    return path;
}

std::vector<std::wstring> SplitPath(const std::wstring& path) {
    std::wstring clean = TrimSlashes(path);
    std::vector<std::wstring> parts;
    size_t start = 0;
    while (start <= clean.size()) {
        size_t pos = clean.find(L'\\', start);
        std::wstring part = clean.substr(start, pos == std::wstring::npos ? pos : pos - start);
        if (!part.empty()) parts.push_back(part);
        if (pos == std::wstring::npos) break;
        start = pos + 1;
    }
    return parts;
}

std::wstring JoinPath(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (b.empty()) return a;
    if (a.back() == L'\\' || a.back() == L'/') return a + b;
    return a + L"\\" + b;
}

std::wstring SanitizeVirtualName(const std::wstring& name) {
    std::wstring result = name;
    const std::wstring bad = L"<>:\"/\\|?*";
    for (wchar_t& c : result) {
        if (bad.find(c) != std::wstring::npos || c < 32) c = L'_';
    }
    while (!result.empty() && (result.back() == L'.' || result.back() == L' ')) result.pop_back();
    return result.empty() ? L"NewItem" : result;
}

bool IsValidVirtualName(const std::wstring& name) {
    return !name.empty() && name == SanitizeVirtualName(name) && name != L"." && name != L"..";
}

bool IEquals(const std::wstring& a, const std::wstring& b) {
    return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_EQUAL;
}

void FillFindData(WIN32_FIND_DATAW* data,
                  const std::wstring& name,
                  DWORD attributes,
                  unsigned long long size,
                  const FILETIME& lastWriteTime) {
    ZeroMemory(data, sizeof(WIN32_FIND_DATAW));
    wcsncpy_s(data->cFileName, name.c_str(), _TRUNCATE);
    data->dwFileAttributes = attributes;
    data->nFileSizeHigh = static_cast<DWORD>((size >> 32) & 0xFFFFFFFF);
    data->nFileSizeLow = static_cast<DWORD>(size & 0xFFFFFFFF);
    data->ftLastWriteTime = lastWriteTime;
}

} // namespace Utils
