#include "LinkEntry.h"

bool LinkEntry::IsDirectory() const {
    return type == LinkType::Directory;
}

std::wstring LinkEntry::TypeString() const {
    return type == LinkType::Directory ? L"directory" : L"file";
}

LinkType LinkEntry::TypeFromString(const std::wstring& value) {
    return value == L"directory" ? LinkType::Directory : LinkType::File;
}

