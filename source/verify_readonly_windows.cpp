/* SPDX-License-Identifier: MPL-2.0
 * Windows-only integration smoke test. Creates disposable temporary files;
 * never uses a game folder. No test executable is bundled in the release.
 */
#ifdef NDEBUG
#undef NDEBUG // Keep integration assertions active under release compilers.
#endif
#include "windows_readonly.hpp"
#include <cassert>
#include <cstdio>

int wmain() {
    wchar_t temp[MAX_PATH], unique[MAX_PATH];
    DWORD length = GetTempPathW(MAX_PATH, temp);
    assert(length && length < MAX_PATH);
    assert(GetTempFileNameW(temp, L"SCA", 0, unique));
    assert(DeleteFileW(unique));
    assert(CreateDirectoryW(unique, nullptr));
    std::wstring root = unique, path = root + L"\\test.iff", folder = root + L"\\folder.iff",
                 other = root + L"\\other.tmp";
    struct Cleanup {
        std::wstring root, path, folder, other;
        ~Cleanup() {
            for (const auto& p : {path, other}) {
                SetFileAttributesW(p.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(p.c_str());
            }
            RemoveDirectoryW(folder.c_str());
            RemoveDirectoryW(root.c_str());
        }
    } cleanup{root, path, folder, other};
    sc::Bytes bytes = {'I', 'F', 'F', ' ', 'a', 't', 't', 'r', 'i', 'b',
                       'u', 't', 'e', ' ', 't', 'e', 's', 't', 0,   0xff};
    scbackup::writeChecked(path, bytes);
    scbackup::writeChecked(other, bytes);
    assert(CreateDirectoryW(folder.c_str(), nullptr));
    DWORD original = FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_ARCHIVE | FILE_ATTRIBUTE_SYSTEM;
    assert(SetFileAttributesW(path.c_str(), original));
    FILETIME before{};
    {
        scfiles::Handle f(CreateFileW(path.c_str(),
                                      FILE_READ_ATTRIBUTES,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr,
                                      OPEN_EXISTING,
                                      0,
                                      nullptr));
        assert(f.value != INVALID_HANDLE_VALUE && GetFileTime(f.value, nullptr, nullptr, &before));
    }
    auto set = scattrwin::apply(path, true);
    assert(set.status == scattrs::Status::Changed);
    DWORD attrs = GetFileAttributesW(path.c_str());
    assert((attrs & FILE_ATTRIBUTE_READONLY) && ((attrs & ~FILE_ATTRIBUTE_READONLY) == original));
    assert(scbackup::read(path) == bytes);
    assert(scattrwin::apply(path, true).status == scattrs::Status::Unchanged);
    assert(scattrwin::apply(path, false).status == scattrs::Status::Changed);
    assert(GetFileAttributesW(path.c_str()) == original && scbackup::read(path) == bytes);
    // Clearing READONLY when there are no remaining flags must pass NORMAL,
    // because a zero FILE_BASIC_INFO attribute value means no attribute change.
    assert(SetFileAttributesW(path.c_str(), FILE_ATTRIBUTE_READONLY));
    assert(scattrwin::apply(path, false).status == scattrs::Status::Changed);
    assert(!(GetFileAttributesW(path.c_str()) & FILE_ATTRIBUTE_READONLY));
    assert(scattrwin::apply(folder, true).status == scattrs::Status::Failed);
    assert(scattrwin::apply(other, true).status == scattrs::Status::Failed);
    assert(scattrwin::apply(root + L"\\missing.iff", false).status == scattrs::Status::Failed);
    assert(scbackup::read(path) == bytes && scbackup::read(other) == bytes);
    FILETIME after{};
    {
        scfiles::Handle f(CreateFileW(path.c_str(),
                                      FILE_READ_ATTRIBUTES,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                      nullptr,
                                      OPEN_EXISTING,
                                      0,
                                      nullptr));
        assert(f.value != INVALID_HANDLE_VALUE && GetFileTime(f.value, nullptr, nullptr, &after));
    }
    assert(CompareFileTime(&before, &after) == 0);
    puts("PASS: real Windows set/clear operations preserve IFF bytes and unrelated attributes, "
         "handle already-set files, and reject folders/missing/non-IFF paths");
    return 0;
}
