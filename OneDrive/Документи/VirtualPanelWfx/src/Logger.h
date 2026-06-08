#pragma once

#include <mutex>
#include <string>

class Logger {
public:
    void Configure(const std::wstring& filePath, bool enabled);
    void Info(const std::wstring& message);
    void Error(const std::wstring& message);

private:
    void Write(const std::wstring& level, const std::wstring& message);

    std::wstring filePath_;
    bool enabled_ = true;
    std::mutex mutex_;
};

