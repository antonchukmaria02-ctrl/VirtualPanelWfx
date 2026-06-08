#include "plugin.h"

#include "Utils.h"

#include <mutex>

namespace {

VirtualFileSystem g_vfs;
std::once_flag g_initFlag;
HMODULE g_module = nullptr;

void EnsureInitialized() {
    std::call_once(g_initFlag, [] {
        if (!g_module) {
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(&EnsureInitialized),
                               &g_module);
        }
        g_vfs.Initialize(g_module);
    });
}

void FillFindDataFromItem(WIN32_FIND_DATAW* findData, const ListedItem& item) {
    Utils::FillFindData(findData, item.name, item.attributes, item.size, item.lastWriteTime);
}

void WideFindDataToAnsi(const WIN32_FIND_DATAW& source, WIN32_FIND_DATAA* target) {
    ZeroMemory(target, sizeof(WIN32_FIND_DATAA));
    target->dwFileAttributes = source.dwFileAttributes;
    target->ftCreationTime = source.ftCreationTime;
    target->ftLastAccessTime = source.ftLastAccessTime;
    target->ftLastWriteTime = source.ftLastWriteTime;
    target->nFileSizeHigh = source.nFileSizeHigh;
    target->nFileSizeLow = source.nFileSizeLow;
    std::string name = Utils::WideToAnsi(source.cFileName);
    strncpy_s(target->cFileName, name.c_str(), _TRUNCATE);
}

} // namespace

extern "C" BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_module = hModule;
        DisableThreadLibraryCalls(hModule);
    }
    return TRUE;
}

VirtualFileSystem& GetVfs() {
    EnsureInitialized();
    return g_vfs;
}

extern "C" __declspec(dllexport) int __stdcall FsInitW(int, tProgressProcW, tLogProcW, tRequestProcW) {
    EnsureInitialized();
    return 0;
}

extern "C" __declspec(dllexport) int __stdcall FsInit(int, tProgressProc, tLogProc, tRequestProc) {
    EnsureInitialized();
    return 0;
}

extern "C" __declspec(dllexport) HANDLE __stdcall FsFindFirstW(wchar_t* path, WIN32_FIND_DATAW* findData) {
    EnsureInitialized();
    auto* handle = new FindHandle();
    handle->items = g_vfs.List(path ? path : L"");
    if (handle->items.empty()) {
        delete handle;
        SetLastError(ERROR_NO_MORE_FILES);
        return INVALID_HANDLE_VALUE;
    }
    FillFindDataFromItem(findData, handle->items[0]);
    handle->index = 1;
    return reinterpret_cast<HANDLE>(handle);
}

extern "C" __declspec(dllexport) BOOL __stdcall FsFindNextW(HANDLE hdl, WIN32_FIND_DATAW* findData) {
    auto* handle = reinterpret_cast<FindHandle*>(hdl);
    if (!handle || handle->index >= handle->items.size()) return FALSE;
    FillFindDataFromItem(findData, handle->items[handle->index++]);
    return TRUE;
}

extern "C" __declspec(dllexport) HANDLE __stdcall FsFindFirst(char* path, WIN32_FIND_DATAA* findData) {
    WIN32_FIND_DATAW wide{};
    HANDLE h = FsFindFirstW(const_cast<wchar_t*>(Utils::AnsiToWide(path).c_str()), &wide);
    if (h != INVALID_HANDLE_VALUE) WideFindDataToAnsi(wide, findData);
    return h;
}

extern "C" __declspec(dllexport) BOOL __stdcall FsFindNext(HANDLE hdl, WIN32_FIND_DATAA* findData) {
    WIN32_FIND_DATAW wide{};
    BOOL ok = FsFindNextW(hdl, &wide);
    if (ok) WideFindDataToAnsi(wide, findData);
    return ok;
}

extern "C" __declspec(dllexport) int __stdcall FsFindClose(HANDLE hdl) {
    auto* handle = reinterpret_cast<FindHandle*>(hdl);
    delete handle;
    return 0;
}

extern "C" __declspec(dllexport) int __stdcall FsGetFileW(wchar_t* remoteName, wchar_t* localName, int copyFlags, RemoteInfoStruct*) {
    return GetVfs().GetFile(remoteName ? remoteName : L"", localName ? localName : L"", copyFlags);
}

extern "C" __declspec(dllexport) int __stdcall FsGetFile(char* remoteName, char* localName, int copyFlags, RemoteInfoStruct* ri) {
    std::wstring remote = Utils::AnsiToWide(remoteName);
    std::wstring local = Utils::AnsiToWide(localName);
    return FsGetFileW(remote.data(), local.data(), copyFlags, ri);
}

extern "C" __declspec(dllexport) int __stdcall FsPutFileW(wchar_t* localName, wchar_t* remoteName, int copyFlags) {
    return GetVfs().PutFile(localName ? localName : L"", remoteName ? remoteName : L"", copyFlags);
}

extern "C" __declspec(dllexport) int __stdcall FsPutFile(char* localName, char* remoteName, int copyFlags) {
    std::wstring local = Utils::AnsiToWide(localName);
    std::wstring remote = Utils::AnsiToWide(remoteName);
    return FsPutFileW(local.data(), remote.data(), copyFlags);
}

extern "C" __declspec(dllexport) BOOL __stdcall FsDeleteFileW(wchar_t* remoteName) {
    const std::wstring path = remoteName ? remoteName : L"";
    GetVfs().Log().Info(L"FsDeleteFileW remoteName=" + path);
    if (GetVfs().DeleteFileEntry(path)) return TRUE;
    return GetVfs().RemoveDir(path) ? TRUE : FALSE;
}

extern "C" __declspec(dllexport) BOOL __stdcall FsDeleteFile(char* remoteName) {
    std::wstring remote = Utils::AnsiToWide(remoteName);
    return FsDeleteFileW(remote.data());
}

extern "C" __declspec(dllexport) BOOL __stdcall FsRemoveDirW(wchar_t* remoteName) {
    const std::wstring path = remoteName ? remoteName : L"";
    GetVfs().Log().Info(L"FsRemoveDirW remoteName=" + path);
    return GetVfs().RemoveDir(path) ? TRUE : FALSE;
}

extern "C" __declspec(dllexport) BOOL __stdcall FsRemoveDir(char* remoteName) {
    std::wstring remote = Utils::AnsiToWide(remoteName);
    return FsRemoveDirW(remote.data());
}

extern "C" __declspec(dllexport) BOOL __stdcall FsMkDirW(wchar_t* path) {
    return GetVfs().MakeDir(path ? path : L"") ? TRUE : FALSE;
}

extern "C" __declspec(dllexport) BOOL __stdcall FsMkDir(char* path) {
    std::wstring wide = Utils::AnsiToWide(path);
    return FsMkDirW(wide.data());
}

extern "C" __declspec(dllexport) BOOL __stdcall FsRenMovFileW(wchar_t* oldName, wchar_t* newName, BOOL move, BOOL overwrite, RemoteInfoStruct*) {
    return GetVfs().RenameOrMove(oldName ? oldName : L"", newName ? newName : L"", move != FALSE, overwrite != FALSE) ? TRUE : FALSE;
}

extern "C" __declspec(dllexport) BOOL __stdcall FsRenMovFile(char* oldName, char* newName, BOOL move, BOOL overwrite, RemoteInfoStruct* ri) {
    std::wstring oldWide = Utils::AnsiToWide(oldName);
    std::wstring newWide = Utils::AnsiToWide(newName);
    return FsRenMovFileW(oldWide.data(), newWide.data(), move, overwrite, ri);
}

extern "C" __declspec(dllexport) int __stdcall FsExecuteFileW(HWND mainWin, wchar_t* remoteName, wchar_t* verb) {
    std::wstring before = remoteName ? remoteName : L"";
    std::wstring verbText = verb ? verb : L"";
    int result = GetVfs().Execute(mainWin, before, verbText.empty() ? L"open" : verbText);
    if (result == FS_EXEC_SYMLINK && remoteName) {
        std::wstring target = Utils::TrimSlashes(before);
        if (!target.empty() && target.back() != L'\\') target += L"\\";
        wcsncpy_s(remoteName, MAX_PATH, target.c_str(), _TRUNCATE);
    }
    return result;
}

extern "C" __declspec(dllexport) int __stdcall FsExecuteFile(HWND mainWin, char* remoteName, char* verb) {
    std::wstring remote = Utils::AnsiToWide(remoteName);
    std::wstring verbWide = Utils::AnsiToWide(verb);
    return FsExecuteFileW(mainWin, remote.data(), verbWide.data());
}

extern "C" __declspec(dllexport) void __stdcall FsStatusInfoW(wchar_t* remoteDir, int infoStartEnd, int infoOperation) {
    GetVfs().Status(remoteDir ? remoteDir : L"", infoStartEnd, infoOperation);
}

extern "C" __declspec(dllexport) void __stdcall FsStatusInfo(char* remoteDir, int infoStartEnd, int infoOperation) {
    std::wstring remote = Utils::AnsiToWide(remoteDir);
    FsStatusInfoW(remote.data(), infoStartEnd, infoOperation);
}

extern "C" __declspec(dllexport) void __stdcall FsSetDefaultParams(FsDefaultParamStruct*) {
    EnsureInitialized();
}

extern "C" __declspec(dllexport) void __stdcall FsGetDefRootName(char* defRootName, int maxLen) {
    std::string root = Utils::WideToAnsi(GetVfs().RootName());
    strncpy_s(defRootName, maxLen, root.c_str(), _TRUNCATE);
}
