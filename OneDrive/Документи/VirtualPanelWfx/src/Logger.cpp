#include "Logger.h"

#include "Utils.h"

#include <windows.h>

void Logger::Configure(const std::wstring& filePath, bool enabled) {
    std::lock_guard<std::mutex> lock(mutex_);
    filePath_ = filePath;
    enabled_ = enabled;
}

void Logger::Info(const std::wstring& message) {
    Write(L"INFO", message);
}

void Logger::Error(const std::wstring& message) {
    Write(L"ERROR", message);
}

void Logger::Write(const std::wstring& level, const std::wstring& message) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!enabled_ || filePath_.empty()) return;

    std::wstring line = Utils::CurrentIsoTime() + L" [" + level + L"] " + message + L"\r\n";
    HANDLE h = CreateFileW(filePath_.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    std::string bytes = Utils::WideToUtf8(line);
    DWORD written = 0;
    WriteFile(h, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
    CloseHandle(h);
}

