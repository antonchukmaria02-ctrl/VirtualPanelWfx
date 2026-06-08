#include "AddLinkDialog.h"

#include "FileOperations.h"

#include <commdlg.h>
#include <shlobj.h>

namespace {

constexpr int IDC_TARGET = 1001;
constexpr int IDC_DISPLAY = 1002;
constexpr int IDC_CATEGORY = 1003;
constexpr int IDC_DESCRIPTION = 1004;
constexpr int IDC_TAGS = 1005;
constexpr int IDC_READONLY = 1006;
constexpr int IDC_BROWSE_FILE = 1007;
constexpr int IDC_BROWSE_DIR = 1008;
constexpr int IDC_OK = IDOK;
constexpr int IDC_CANCEL = IDCANCEL;

struct DialogState {
    bool editMode = false;
    bool accepted = false;
    std::vector<std::wstring> categories;
    AddLinkDialogResult* addResult = nullptr;
    EditLinkDialogResult* editResult = nullptr;
    EditLinkDialogResult initialEdit;
};

std::wstring GetText(HWND dlg, int id) {
    HWND h = GetDlgItem(dlg, id);
    int len = GetWindowTextLengthW(h);
    std::wstring text(static_cast<size_t>(len), L'\0');
    if (len > 0) GetWindowTextW(h, text.data(), len + 1);
    return text;
}

void SetText(HWND dlg, int id, const std::wstring& text) {
    SetWindowTextW(GetDlgItem(dlg, id), text.c_str());
}

void BrowseFile(HWND dlg) {
    wchar_t buffer[MAX_PATH]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = dlg;
    ofn.lpstrFile = buffer;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"All files\0*.*\0";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (GetOpenFileNameW(&ofn)) {
        SetText(dlg, IDC_TARGET, buffer);
        if (GetText(dlg, IDC_DISPLAY).empty()) SetText(dlg, IDC_DISPLAY, FileOperations::FileNameFromPath(buffer));
    }
}

void BrowseFolder(HWND dlg) {
    BROWSEINFOW bi{};
    bi.hwndOwner = dlg;
    bi.lpszTitle = L"Select target folder";
    bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
    if (!pidl) return;
    wchar_t path[MAX_PATH]{};
    if (SHGetPathFromIDListW(pidl, path)) {
        SetText(dlg, IDC_TARGET, path);
        if (GetText(dlg, IDC_DISPLAY).empty()) SetText(dlg, IDC_DISPLAY, FileOperations::FileNameFromPath(path));
    }
    CoTaskMemFree(pidl);
}

void AddLabel(HWND dlg, const wchar_t* text, int x, int y, int w, int h) {
    CreateWindowExW(0, L"STATIC", text, WS_CHILD | WS_VISIBLE, x, y, w, h, dlg, nullptr, nullptr, nullptr);
}

HWND AddEdit(HWND dlg, int id, int x, int y, int w, int h) {
    return CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                           x, y, w, h, dlg, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), nullptr, nullptr);
}

LRESULT CALLBACK DialogProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* state = reinterpret_cast<DialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        state = reinterpret_cast<DialogState*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));

        AddLabel(hwnd, L"Target path:", 12, 16, 90, 20);
        AddEdit(hwnd, IDC_TARGET, 110, 14, 360, 24);
        CreateWindowExW(0, L"BUTTON", L"File...", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 480, 14, 70, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BROWSE_FILE)), nullptr, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Folder...", WS_CHILD | WS_VISIBLE | WS_TABSTOP, 555, 14, 80, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_BROWSE_DIR)), nullptr, nullptr);

        AddLabel(hwnd, L"Display name:", 12, 52, 90, 20);
        AddEdit(hwnd, IDC_DISPLAY, 110, 50, 360, 24);

        AddLabel(hwnd, L"Category:", 12, 88, 90, 20);
        HWND combo = CreateWindowExW(0, L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST,
                                     110, 86, 180, 140, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CATEGORY)), nullptr, nullptr);
        for (const auto& category : state->categories) SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(category.c_str()));
        SendMessageW(combo, CB_SETCURSEL, 0, 0);
        if (state->editMode) EnableWindow(combo, FALSE);

        AddLabel(hwnd, L"Description:", 12, 124, 90, 20);
        AddEdit(hwnd, IDC_DESCRIPTION, 110, 122, 525, 24);

        AddLabel(hwnd, L"Tags:", 12, 160, 90, 20);
        AddEdit(hwnd, IDC_TAGS, 110, 158, 360, 24);
        AddLabel(hwnd, L"comma separated", 480, 162, 130, 20);

        CreateWindowExW(0, L"BUTTON", L"Readonly", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                        110, 194, 100, 24, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_READONLY)), nullptr, nullptr);

        CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                        470, 230, 75, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_OK)), nullptr, nullptr);
        CreateWindowExW(0, L"BUTTON", L"Cancel", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                        560, 230, 75, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(IDC_CANCEL)), nullptr, nullptr);

        if (state->editMode) {
            SetText(hwnd, IDC_TARGET, state->initialEdit.targetPath);
            SetText(hwnd, IDC_DISPLAY, state->initialEdit.displayName);
            SetText(hwnd, IDC_DESCRIPTION, state->initialEdit.description);
            SetText(hwnd, IDC_TAGS, state->initialEdit.tags);
            SendMessageW(GetDlgItem(hwnd, IDC_READONLY), BM_SETCHECK, state->initialEdit.readonly ? BST_CHECKED : BST_UNCHECKED, 0);
        }
        return 0;
    }
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_BROWSE_FILE: BrowseFile(hwnd); return 0;
        case IDC_BROWSE_DIR: BrowseFolder(hwnd); return 0;
        case IDC_OK: {
            std::wstring target = GetText(hwnd, IDC_TARGET);
            std::wstring display = GetText(hwnd, IDC_DISPLAY);
            if (target.empty() || display.empty()) {
                MessageBoxW(hwnd, L"Target path and display name are required.", L"VirtualPanel", MB_ICONWARNING);
                return 0;
            }
            if (state->editMode) {
                state->editResult->accepted = true;
                state->editResult->targetPath = target;
                state->editResult->displayName = display;
                state->editResult->description = GetText(hwnd, IDC_DESCRIPTION);
                state->editResult->tags = GetText(hwnd, IDC_TAGS);
                state->editResult->readonly = SendMessageW(GetDlgItem(hwnd, IDC_READONLY), BM_GETCHECK, 0, 0) == BST_CHECKED;
            } else {
                state->addResult->accepted = true;
                state->addResult->targetPath = target;
                state->addResult->displayName = display;
                state->addResult->description = GetText(hwnd, IDC_DESCRIPTION);
                state->addResult->tags = GetText(hwnd, IDC_TAGS);
                int idx = static_cast<int>(SendMessageW(GetDlgItem(hwnd, IDC_CATEGORY), CB_GETCURSEL, 0, 0));
                wchar_t category[128]{};
                SendMessageW(GetDlgItem(hwnd, IDC_CATEGORY), CB_GETLBTEXT, idx, reinterpret_cast<LPARAM>(category));
                state->addResult->category = category;
            }
            state->accepted = true;
            DestroyWindow(hwnd);
            return 0;
        }
        case IDC_CANCEL:
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

bool RunDialog(HWND owner, const wchar_t* title, DialogState* state) {
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = DialogProc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"VirtualPanelLinkDialog";
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
        RegisterClassW(&wc);
        registered = true;
    }

    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"VirtualPanelLinkDialog", title,
                                WS_CAPTION | WS_SYSMENU | WS_POPUP,
                                CW_USEDEFAULT, CW_USEDEFAULT, 660, 310,
                                owner, nullptr, GetModuleHandleW(nullptr), state);
    if (!hwnd) return false;
    if (owner) EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    MSG msg{};
    while (IsWindow(hwnd) && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    if (owner) EnableWindow(owner, TRUE);
    if (owner) SetActiveWindow(owner);
    return state->accepted;
}

} // namespace

bool ShowAddLinkDialog(HWND owner, const std::vector<std::wstring>& categories, AddLinkDialogResult* result) {
    if (!result) return false;
    *result = AddLinkDialogResult{};
    DialogState state;
    state.categories = categories;
    state.addResult = result;
    return RunDialog(owner, L"VirtualPanel - Add link", &state);
}

bool ShowEditLinkDialog(HWND owner, const EditLinkDialogResult& initial, EditLinkDialogResult* result) {
    if (!result) return false;
    *result = initial;
    result->accepted = false;
    DialogState state;
    state.editMode = true;
    state.editResult = result;
    state.initialEdit = initial;
    return RunDialog(owner, L"VirtualPanel - Edit link", &state);
}
