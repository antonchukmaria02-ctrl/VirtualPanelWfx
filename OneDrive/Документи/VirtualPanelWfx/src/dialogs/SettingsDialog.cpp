#include "SettingsDialog.h"

void ShowSettingsInfo(HWND owner, const std::wstring& pluginDataPath) {
    std::wstring text =
        L"VirtualPanel WFX works in portable mode.\n\n"
        L"Data directory:\n" + pluginDataPath +
        L"\n\nconfig.json - categories and settings\nlinks.json - virtual links\nlogs\\virtual_panel.log - log file";
    MessageBoxW(owner, text.c_str(), L"VirtualPanel settings", MB_ICONINFORMATION);
}
