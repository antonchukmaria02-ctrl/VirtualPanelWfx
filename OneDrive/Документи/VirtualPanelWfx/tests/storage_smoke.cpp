#include "Config.h"
#include "LinkStorage.h"
#include "Logger.h"

#include <iostream>

int wmain(int argc, wchar_t** argv) {
    if (argc < 3) {
        std::wcerr << L"usage: storage_smoke <config.json> <links.json>\n";
        return 2;
    }

    Config config;
    std::wcout << L"config=" << config.Load(argv[1]) << L" categories=" << config.categories.size() << L"\n";
    for (const auto& category : config.categories) {
        std::wcout << L"category=[" << category << L"]\n";
    }

    Logger logger;
    logger.Configure(L"C:\\Temp\\VirtualPanel-storage-smoke.log", true);
    LinkStorage storage;
    std::wcout << L"links=" << storage.Load(argv[2], &logger) << L" entries=" << storage.Entries().size() << L"\n";
    for (const auto& entry : storage.Entries()) {
        std::wcout << L"entry category=[" << entry.category << L"] name=[" << entry.displayName << L"] target=[" << entry.targetPath << L"]\n";
    }
    return 0;
}

