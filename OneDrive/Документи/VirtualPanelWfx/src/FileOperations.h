#pragma once

#include "LinkEntry.h"

#include <optional>
#include <string>
#include <windows.h>

struct FileMetadata {
    bool exists = false;
    bool isDirectory = false;
    unsigned long long size = 0;
    DWORD attributes = FILE_ATTRIBUTE_NORMAL;
    FILETIME lastWriteTime{};
};

class FileOperations {
public:
    static FileMetadata GetMetadata(const std::wstring& path);
    static bool Exists(const std::wstring& path);
    static bool OpenTarget(HWND owner, const std::wstring& path, std::wstring* error);
    static bool CopyFileTarget(const std::wstring& source, const std::wstring& destination, bool overwrite, std::wstring* error);
    static bool CopyDirectoryRecursive(const std::wstring& source, const std::wstring& destination, bool overwrite, std::wstring* error);
    static std::wstring FileNameFromPath(const std::wstring& path);
};

