#pragma once

#include <string>
#include <vector>
#include <windows.h>

struct AddLinkDialogResult {
    bool accepted = false;
    std::wstring targetPath;
    std::wstring category;
    std::wstring displayName;
    std::wstring description;
    std::wstring tags;
};

bool ShowAddLinkDialog(HWND owner, const std::vector<std::wstring>& categories, AddLinkDialogResult* result);

struct EditLinkDialogResult {
    bool accepted = false;
    std::wstring displayName;
    std::wstring targetPath;
    std::wstring description;
    std::wstring tags;
    bool readonly = false;
};

bool ShowEditLinkDialog(HWND owner, const EditLinkDialogResult& initial, EditLinkDialogResult* result);
