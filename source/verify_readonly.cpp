/* SPDX-License-Identifier: MPL-2.0 */
#include "readonly_policy.hpp"
#include <cassert>
#include <map>
#include <cstdio>
#include <stdexcept>

int main() {
    using namespace scattrs;
    assert(desired(normal, true) == readOnly);
    assert(desired(readOnly, false) == normal);
    assert(desired(readOnly | 0x26, false) == 0x26);
    assert(desired(0x4026, true) == 0x4027);
    for (uint32_t bits = 0; bits < 65536; bits++)
        for (bool on : {false, true}) {
            uint32_t changed = desired(bits, on);
            assert(isReadOnly(changed) == on);
            assert((changed & ~(readOnly | normal)) == (bits & ~(readOnly | normal)));
            assert(changed != 0);
            assert(!(changed & normal) || changed == normal);
        }
    struct File {
        uint32_t attributes;
        std::string bytes;
    };
    std::map<std::wstring, File> files = {
        {L"FolderA\\same.iff", {readOnly | 0x26, "original A bytes"}},
        {L"FolderA\\B\\same.iff", {normal, "original B bytes"}},
        {L"FolderA\\third.iff", {0x4020, "original C bytes"}}};
    auto original = files;
    std::vector<std::wstring> calls;
    auto apply = [&](const std::wstring& path, bool on) -> Outcome {
        calls.push_back(path);
        if (path == L"exception.iff")
            throw std::runtime_error("failure");
        auto it = files.find(path);
        if (it == files.end())
            return {Status::Failed, L"File unavailable"};
        if (isReadOnly(it->second.attributes) == on)
            return {Status::Unchanged, {}};
        it->second.attributes = desired(it->second.attributes, on);
        return {Status::Changed, {}};
    };
    std::vector<std::wstring> targets = {L"FolderA\\same.iff",
                                         L"FolderA\\B\\same.iff",
                                         L"FolderA\\third.iff",
                                         L"missing.iff",
                                         L"exception.iff"};
    Batch set(targets, true);
    targets.clear();
    set.step(apply, 2);
    assert(set.active() && set.processed() == 2 && set.changed == 1 && set.unchanged == 1);
    set.step(apply, 50);
    assert(!set.active() && set.total() == 5 && set.processed() == 5 && set.changed == 2 &&
           set.unchanged == 1 && set.failed == 2 && set.failures.size() == 2);
    assert(calls[0] != calls[1]);
    for (const auto& entry : files) {
        assert(isReadOnly(entry.second.attributes));
        assert(entry.second.bytes == original.at(entry.first).bytes);
        assert((entry.second.attributes & ~(readOnly | normal)) ==
               (original.at(entry.first).attributes & ~(readOnly | normal)));
    }
    calls.clear();
    Batch clear({L"FolderA\\same.iff", L"FolderA\\B\\same.iff", L"FolderA\\third.iff"}, false);
    clear.step(apply, 1);
    clear.cancel();
    clear.step(apply, 20);
    assert(clear.cancelled() && !clear.active() && clear.processed() == 1 && calls.size() == 1);
    assert(!isReadOnly(files.at(L"FolderA\\same.iff").attributes) &&
           isReadOnly(files.at(L"FolderA\\B\\same.iff").attributes));
    Batch reset({L"FolderA\\same.iff", L"FolderA\\B\\same.iff", L"FolderA\\third.iff"}, false);
    reset.step(apply, 100);
    assert(reset.changed == 2 && reset.unchanged == 1 && reset.failed == 0);
    Batch failures(std::vector<std::wstring>(500, L"missing.iff"), false);
    failures.step(apply, 500);
    assert(failures.failed == 500 && failures.processed() == 500 &&
           failures.failures.size() == 100);
    Batch empty({}, false);
    assert(!empty.active() && empty.total() == 0);
    empty.step(apply, 1);
    assert(empty.processed() == 0);
    puts("PASS: set/clear read-only preserves every unrelated attribute; NORMAL is used correctly "
         "when the last bit is cleared");
    puts("PASS: batches retain all full-path targets, count changed/unchanged/failed files and "
         "continue after a per-file error");
    puts("PASS: cancellation stops later files, already-completed changes stay applied, and "
         "failure details are bounded");
    puts("LIMIT: portable policy tests use a metadata backend; the real Windows adapter requires "
         "Windows integration testing");
}
