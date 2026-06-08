#include "FileOperations.h"

#include "Utils.h"

#include <shellapi.h>
#include <algorithm>

FileMetadata FileOperations::GetMetadata(const std::wstring& path) {
    FileMetadata meta;
    WIN32_FILE_ATTRIBUTE_DATA data{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) {
        return meta;
    }
    meta.exists = true;
    meta.attributes = data.dwFileAttributes;
    meta.isDirectory = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    meta.lastWriteTime = data.ftLastWriteTime;
    meta.size = (static_cast<unsigned long long>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    if (meta.isDirectory) meta.size = 0;
    return meta;
}

bool FileOperations::Exists(const std::wstring& path) {
    return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool FileOperations::OpenTarget(HWND owner, const std::wstring& path, std::wstring* error) {
    if (!Exists(path)) {
        if (error) *error = L"Target file or folder was not found.";
        return false;
    }

    std::wstring lower = path;
    std::transform(lower.begin(), lower.end(), lower.begin(), towlower);
    if (lower.size() >= 3 && lower.substr(lower.size() - 3) == L".md") {
        std::wstring params = L"\"" + path + L"\"";
        HINSTANCE note = ShellExecuteW(owner, L"open", L"notepad.exe", params.c_str(), nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<intptr_t>(note) > 32) return true;
    }

    HINSTANCE result = ShellExecuteW(owner, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<intptr_t>(result) <= 32) {
        if (error) *error = L"Cannot open targetPath with ShellExecuteW.";
        return false;
    }
    return true;
}

bool FileOperations::CopyFileTarget(const std::wstring& source, const std::wstring& destination, bool overwrite, std::wstring* error) {
    std::wstring dest = destination;
    if (Utils::DirectoryExists(dest)) dest = Utils::JoinPath(dest, FileNameFromPath(source));
    if (!CopyFileW(source.c_str(), dest.c_str(), overwrite ? FALSE : TRUE)) {
        if (error) *error = L"Cannot copy the real target file.";
        return false;
    }
    return true;
}

bool FileOperations::CopyDirectoryRecursive(const std::wstring& source, const std::wstring& destination, bool overwrite, std::wstring* error) {
    std::wstring dest = Utils::DirectoryExists(destination) ? Utils::JoinPath(destination, FileNameFromPath(source)) : destination;
    if (!Utils::EnsureDirectory(dest)) {
        if (error) *error = L"Cannot create destination directory.";
        return false;
    }

    std::wstring mask = Utils::JoinPath(source, L"*");
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(mask.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return true;
    do {
        std::wstring name(fd.cFileName);
        if (name == L"." || name == L"..") continue;
        std::wstring from = Utils::JoinPath(source, name);
        std::wstring to = Utils::JoinPath(dest, name);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!CopyDirectoryRecursive(from, to, overwrite, error)) {
                FindClose(h);
                return false;
            }
        } else if (!CopyFileTarget(from, to, overwrite, error)) {
            FindClose(h);
            return false;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return true;
}

std::wstring FileOperations::FileNameFromPath(const std::wstring& path) {
    size_t pos = path.find_last_of(L"\\/");
    return pos == std::wstring::npos ? path : path.substr(pos + 1);
}
