#pragma once

#include "VirtualFileSystem.h"
#include "fsplugin.h"

#include <memory>
#include <vector>
#include <windows.h>

struct FindHandle {
    std::vector<ListedItem> items;
    size_t index = 0;
};

VirtualFileSystem& GetVfs();

