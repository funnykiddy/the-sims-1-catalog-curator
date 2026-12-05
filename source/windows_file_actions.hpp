/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#include "iff_writer.hpp"
#include "backup_store.hpp"
#include "readonly_policy.hpp"
#include "content_types.hpp"
#include "com_owner.hpp"

namespace scfiles {
inline std::wstring extended(const std::wstring& p) {
    return p.compare(0, 4, L"\\\\?\\") == 0 ? p : L"\\\\?\\" + p;
}
inline std::wstring normalize(const std::wstring& p) {
    sc::require(p.size() >= 3 && p.size() < 30000 && p.find(L'\0') == std::wstring::npos,
                "Invalid file path");
    std::vector<wchar_t> out(32768);
    DWORD n = GetFullPathNameW(p.c_str(), DWORD(out.size()), out.data(), nullptr);
    sc::require(n > 0 && n < out.size(), "Cannot resolve the selected file path");
    std::wstring result(out.data(), n);
    sc::require(result.size() > 3 && result[1] == ':' && result[2] == '\\' &&
                    result.find(L':', 2) == std::wstring::npos,
                "File actions require a content file on a local drive");
    sc::require(sccontent::supported(result), "Select a standalone .iff, .wll or .flr file");
    return result;
}
inline std::wstring basename(const std::wstring& path) {
    auto p = path.find_last_of(L"\\/");
    return p == std::wstring::npos ? path : path.substr(p + 1);
}
inline bool missing(const std::wstring& path) {
    DWORD a = GetFileAttributesW(extended(path).c_str());
    if (a != INVALID_FILE_ATTRIBUTES)
        return false;
    DWORD e = GetLastError();
    return e == ERROR_FILE_NOT_FOUND || e == ERROR_PATH_NOT_FOUND;
}
inline std::wstring errorCode(const wchar_t* message, DWORD value) {
    wchar_t n[40];
    swprintf(n, 40, L" (Windows code %lu)", value);
    return std::wstring(message) + n;
}
class Failure : public std::exception {
  public:
    std::wstring message;
    explicit Failure(std::wstring m) : message(std::move(m)) {
    }
    const char* what() const noexcept override {
        return "Windows file operation failed";
    }
};
struct Handle {
    HANDLE value = INVALID_HANDLE_VALUE;
    Handle() = default;
    explicit Handle(HANDLE h) : value(h) {
    }
    ~Handle() {
        if (value != INVALID_HANDLE_VALUE && value)
            CloseHandle(value);
    }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
    Handle(Handle&&) = delete;
    Handle& operator=(Handle&&) = delete;
};
class LockedIff {
    std::wstring filename;
    Handle file;
    BY_HANDLE_FILE_INFORMATION original{};

  public:
    explicit LockedIff(const std::wstring& path)
        : filename(normalize(path)), file(CreateFileW(extended(filename).c_str(),
                                                      GENERIC_READ,
                                                      FILE_SHARE_READ | FILE_SHARE_DELETE,
                                                      nullptr,
                                                      OPEN_EXISTING,
                                                      FILE_FLAG_OPEN_REPARSE_POINT,
                                                      nullptr)) {
        if (file.value == INVALID_HANDLE_VALUE)
            throw Failure(errorCode(L"Cannot open the selected content file", GetLastError()));
        sc::require(GetFileInformationByHandle(file.value, &original) != 0,
                    "Cannot inspect the selected file");
        sc::require(!(original.dwFileAttributes &
                      (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)),
                    "The selected path must be a regular content file");
    }
    const std::wstring& path() const {
        return filename;
    }
    void ensureSame() const {
        Handle h(CreateFileW(extended(filename).c_str(),
                             FILE_READ_ATTRIBUTES,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr,
                             OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT,
                             nullptr));
        BY_HANDLE_FILE_INFORMATION now{};
        sc::require(h.value != INVALID_HANDLE_VALUE && GetFileInformationByHandle(h.value, &now),
                    "The selected file is no longer available");
        sc::require(
            !(now.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) &&
                now.dwVolumeSerialNumber == original.dwVolumeSerialNumber &&
                now.nFileIndexHigh == original.nFileIndexHigh &&
                now.nFileIndexLow == original.nFileIndexLow &&
                now.nFileSizeHigh == original.nFileSizeHigh &&
                now.nFileSizeLow == original.nFileSizeLow &&
                CompareFileTime(&now.ftLastWriteTime, &original.ftLastWriteTime) == 0,
            "The file changed while the action was pending; select it again");
    }
    sc::Bytes bytes() {
        sc::require(original.nFileSizeHigh == 0 && original.nFileSizeLow <= 268435456,
                    "The selected content file is too large");
        LARGE_INTEGER zero{};
        sc::require(SetFilePointerEx(file.value, zero, nullptr, FILE_BEGIN) != 0,
                    "Cannot read the selected file");
        sc::Bytes data(original.nFileSizeLow);
        DWORD n = 0;
        sc::require(ReadFile(file.value, data.data(), DWORD(data.size()), &n, nullptr) &&
                        n == data.size(),
                    "Cannot read all bytes of the selected content file");
        return data;
    }
    DWORD attributes() const {
        return original.dwFileAttributes;
    }
    const BY_HANDLE_FILE_INFORMATION& information() const {
        return original;
    }
    bool readonly() const {
        return (original.dwFileAttributes & FILE_ATTRIBUTE_READONLY) != 0;
    }
};
struct Saved {
    std::wstring backup;
    unsigned catalogCount;
    bool changed = true;
};
/** Commits an explicitly requested content edit against an unchanged snapshot.
 * Requires a live locked source and exact expected bytes. A changed file is
 * backed up and its replacement is flushed/verified before Windows commits it.
 * Errors after commit can report failed final attributes; the external backup
 * remains the recovery source. Caller owns the lock for this synchronous call.
 */
inline Saved replaceBytes(LockedIff& source,
                          const sc::Bytes& expected,
                          const sc::Bytes& updated,
                          bool desiredReadOnly,
                          bool confirmedReadOnlyRestore = false,
                          const std::wstring& backupVault = {},
                          std::wstring* createdBackup = nullptr) {
    sc::require(updated.size() <= 268435456, "Updated content file is too large");
    scwrite::parse(updated);
    sc::require(source.bytes() == expected,
                "The file changed since it was opened. Close the editor, refresh and try again.");
    source.ensureSame();
    DWORD oldAttributes = source.attributes(),
          finalAttributes = scattrs::desired(oldAttributes, desiredReadOnly);
    if (expected == updated) {
        if (finalAttributes != oldAttributes &&
            !SetFileAttributesW(extended(source.path()).c_str(), finalAttributes))
            throw Failure(errorCode(L"Cannot change the file's read-only setting", GetLastError()));
        return {L"", 0, finalAttributes != oldAttributes};
    }
    sc::require(!source.readonly() || !desiredReadOnly || confirmedReadOnlyRestore,
                "This file is read-only. Uncheck Read only to save catalog changes.");
    auto vault = backupVault.empty() ? scbackup::root() : backupVault;
    sc::require(scbackup::directory(vault), "The backup folder is unavailable or linked");
    scbackup::Lock lock(vault);
    std::wstring backup = scbackup::store(vault, source.path(), expected);
    if (createdBackup)
        *createdBackup = backup;
    SYSTEMTIME t;
    GetLocalTime(&t);
    static unsigned serial = 0;
    wchar_t suffix[100];
    swprintf(suffix,
             100,
             L".simcat-%04u%02u%02u-%02u%02u%02u-%lu-%u",
             t.wYear,
             t.wMonth,
             t.wDay,
             t.wHour,
             t.wMinute,
             t.wSecond,
             GetCurrentProcessId(),
             ++serial);
    std::wstring temp = source.path() + suffix + L".tmp";
    bool created = false, attributesChanged = false;
    try {
        {
            Handle target(CreateFileW(extended(temp).c_str(),
                                      GENERIC_WRITE,
                                      0,
                                      nullptr,
                                      CREATE_NEW,
                                      FILE_ATTRIBUTE_NORMAL,
                                      nullptr));
            if (target.value == INVALID_HANDLE_VALUE)
                throw Failure(errorCode(L"Cannot create a temporary file beside the original",
                                        GetLastError()));
            created = true;
            DWORD n = 0;
            sc::require(
                WriteFile(target.value, updated.data(), DWORD(updated.size()), &n, nullptr) &&
                    n == updated.size() && FlushFileBuffers(target.value),
                "Cannot finish the temporary file; the original has not been replaced");
        }
        sc::require(scbackup::read(temp) == updated,
                    "Temporary file byte verification failed; original not replaced");
        source.ensureSame();
        if (source.readonly()) {
            if (!SetFileAttributesW(extended(source.path()).c_str(),
                                    scattrs::desired(oldAttributes, false)))
                throw Failure(errorCode(L"Cannot make the file writable", GetLastError()));
            attributesChanged = true;
        }
        if (!ReplaceFileW(extended(source.path()).c_str(),
                          extended(temp).c_str(),
                          nullptr,
                          0,
                          nullptr,
                          nullptr)) {
            DWORD code = GetLastError();
            bool restored = false;
            if (missing(source.path()) && !missing(backup))
                restored =
                    CopyFileW(extended(backup).c_str(), extended(source.path()).c_str(), TRUE) != 0;
            std::wstring message = errorCode(L"The updated file could not be committed", code);
            if (restored)
                message += L"\n\nThe original was restored from its backup.";
            message += L"\n\nBackup: " + backup;
            if (missing(source.path()))
                message += L"\n\nTemporary replacement: " + temp;
            throw Failure(message);
        }
        created = false;
    } catch (...) {
        if (attributesChanged && !missing(source.path()))
            SetFileAttributesW(extended(source.path()).c_str(), oldAttributes);
        if (created && !missing(source.path()))
            DeleteFileW(extended(temp).c_str());
        throw;
    }
    if (!SetFileAttributesW(extended(source.path()).c_str(), finalAttributes))
        throw Failure(errorCode(L"The file was saved and backed up, but Windows could not set its "
                                L"final file attributes",
                                GetLastError()));
    try {
        scbackup::cleanup(vault, backup);
    } catch (const std::exception&) {
    }
    return {backup, 0, true};
}
inline Saved saveThumbnail(LockedIff& source) {
    sc::require(
        !source.readonly(),
        "The file is read-only. Uncheck Read only in the editor before saving a thumbnail.");
    auto original = source.bytes();
    auto result = scwrite::embedThumbnail(original);
    auto saved = replaceBytes(source, original, result.file, false);
    saved.catalogCount = result.catalogCount;
    return saved;
}
template <class T> using ComPtr = scresource::ComOwner<T>;
/** Thread-bound apartment scope. Each successful initialization is balanced
 * exactly once, on the same thread. Moving/copying an apartment is forbidden.
 */
struct ComSession {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ComSession() = default;
    ~ComSession() noexcept {
        if (SUCCEEDED(hr))
            CoUninitialize();
    }
    ComSession(const ComSession&) = delete;
    ComSession& operator=(const ComSession&) = delete;
    ComSession(ComSession&&) = delete;
    ComSession& operator=(ComSession&&) = delete;
};
// Refuse a permanent-delete notification even if the Shell cannot recycle.
class RecycleGuard final : public IFileOperationProgressSink {
    LONG references = 1;
    LockedIff& source;

  public:
    bool refused = false;
    HRESULT result = E_PENDING;
    explicit RecycleGuard(LockedIff& file) : source(file) {
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (!out)
            return E_POINTER;
        *out = nullptr;
        if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IFileOperationProgressSink)) {
            *out = static_cast<IFileOperationProgressSink*>(this);
            AddRef();
            return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return InterlockedIncrement(&references);
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG n = InterlockedDecrement(&references);
        if (!n)
            delete this;
        return n;
    }
    HRESULT STDMETHODCALLTYPE StartOperations() override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE FinishOperations(HRESULT) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreDeleteItem(DWORD flags, IShellItem* item) override {
        if (!(flags & TSF_DELETE_RECYCLE_IF_POSSIBLE)) {
            refused = true;
            return E_ABORT;
        }
        PWSTR path = nullptr;
        HRESULT hr = item->GetDisplayName(SIGDN_FILESYSPATH, &path);
        bool matches = SUCCEEDED(hr) && path && !_wcsicmp(path, source.path().c_str());
        CoTaskMemFree(path);
        if (!matches) {
            refused = true;
            return E_ABORT;
        }
        try {
            source.ensureSame();
        } catch (const std::exception&) {
            refused = true;
            return E_ABORT;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PostDeleteItem(DWORD, IShellItem*, HRESULT hr, IShellItem*) override {
        result = hr;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreRenameItem(DWORD, IShellItem*, LPCWSTR) override {
        return E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE
    PostRenameItem(DWORD, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override {
        return E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE
    PostMoveItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR) override {
        return E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE
    PostCopyItem(DWORD, IShellItem*, IShellItem*, LPCWSTR, HRESULT, IShellItem*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PreNewItem(DWORD, IShellItem*, LPCWSTR) override {
        return E_ABORT;
    }
    HRESULT STDMETHODCALLTYPE
    PostNewItem(DWORD, IShellItem*, LPCWSTR, LPCWSTR, DWORD, HRESULT, IShellItem*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE UpdateProgress(UINT, UINT) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ResetTimer() override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE PauseTimer() override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE ResumeTimer() override {
        return S_OK;
    }
};
inline bool recycle(LockedIff& source, HWND owner) {
    source.ensureSame();
    ComSession com;
    sc::require(SUCCEEDED(com.hr) || com.hr == RPC_E_CHANGED_MODE,
                "Windows file services could not be initialized");
    ComPtr<IFileOperation> operation;
    HRESULT hr = CoCreateInstance(CLSID_FileOperation,
                                  nullptr,
                                  CLSCTX_INPROC_SERVER,
                                  IID_IFileOperation,
                                  reinterpret_cast<void**>(operation.put()));
    if (FAILED(hr))
        throw Failure(errorCode(L"The Recycle Bin operation could not be created", DWORD(hr)));
    operation->SetOwnerWindow(owner);
    // Never fall back to DeleteFile or permanent deletion. Recycle-on-delete
    // is required, errors abort, and only this one file is scheduled.
    DWORD flags = FOFX_RECYCLEONDELETE | FOFX_ADDUNDORECORD | FOF_ALLOWUNDO |
                  FOF_NO_CONNECTED_ELEMENTS | FOF_NOCONFIRMATION | FOF_WANTNUKEWARNING |
                  FOF_NOERRORUI | FOFX_EARLYFAILURE;
    hr = operation->SetOperationFlags(flags);
    ComPtr<IShellItem> item;
    ComPtr<RecycleGuard> guard;
    guard.reset(new RecycleGuard(source));
    if (SUCCEEDED(hr))
        hr = SHCreateItemFromParsingName(
            source.path().c_str(), nullptr, IID_IShellItem, reinterpret_cast<void**>(item.put()));
    if (SUCCEEDED(hr))
        hr = operation->DeleteItem(item.get(), guard.get());
    if (SUCCEEDED(hr))
        hr = operation->PerformOperations();
    BOOL aborted = TRUE;
    HRESULT state = operation->GetAnyOperationsAborted(&aborted);
    if (guard->refused)
        throw Failure(L"Windows could not confirm a Recycle Bin operation for this exact file. No "
                      L"permanent-delete fallback was requested.");
    if (FAILED(hr) || FAILED(state) || aborted || FAILED(guard->result)) {
        throw Failure(errorCode(L"The file was not moved to the Recycle Bin",
                                DWORD(FAILED(hr) ? hr : ERROR_CANCELLED)));
    }
    sc::require(missing(source.path()), "Windows did not remove the selected file from its folder");
    return true;
}
} // namespace scfiles
