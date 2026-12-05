/* SPDX-License-Identifier: MPL-2.0 */
#include "backup_policy.hpp"
#include <cassert>
#include <cstdio>
int main() {
    using namespace scbackup;
    const uint64_t day = 24ULL * 60 * 60 * 10000000, now = 100 * day, mb = 1024 * 1024;
    std::vector<Entry> entries = {{L"old", L"a", now - 3 * day, mb},
                                  {L"latest", L"a", now - day, mb},
                                  {L"expired", L"b", now - 31 * day, mb},
                                  {L"valid", L"c", now - 10 * day, mb}};
    auto remove = expired(entries, now);
    std::set<size_t> indexes(remove.begin(), remove.end());
    assert((indexes == std::set<size_t>{0, 2}));
    entries = {{L"new", L"a", now, 200 * mb},
               {L"large", L"b", now - day, 100 * mb},
               {L"older-small", L"b", now - 2 * day, mb},
               {L"small", L"c", now - 3 * day, 40 * mb}};
    remove = expired(entries, now);
    indexes = {remove.begin(), remove.end()};
    assert((indexes == std::set<size_t>{1, 2}));
    entries = {{L"protected", L"a", now - 31 * day, 256 * mb},
               {L"newer", L"a", now, mb},
               {L"other", L"b", now, mb}};
    remove = expired(entries, now, L"protected");
    indexes = {remove.begin(), remove.end()};
    assert((indexes == std::set<size_t>{1, 2}));
    assert(expired({}, now).empty());
    entries = {{L"SCB1-1", L"a", now, mb}, {L"SCB1-2", L"a", now, mb}};
    remove = expired(entries, now);
    assert((remove == std::vector<size_t>{0}));
    assert(legacySource(L"chair.iff.simcat-20261203-181800-1234-1.bak") == L"chair.iff");
    assert(legacySource(L"CHAIR.IFF.SIMCAT-20261203-181800-4-1.BAK") == L"CHAIR.IFF");
    for (auto& n : {L"chair.iff.bak",
                    L"chair.iff.simcat-20261203-181800-12-X.bak",
                    L"chair.iff.simcat-20261203-181800--1.bak",
                    L"chair.iff.simcat-20261203-181800-12-1.bak.exe",
                    L"notaniff.simcat-20261203-181800-12-1.bak"})
        assert(legacySource(n).empty());
    assert(ownedName(L"SCB1-01dca53201234567-00001234-00000001.bak"));
    for (auto& n : {L"other.bak",
                    L"SCB1-01dca5320123456g-00001234-00000001.bak",
                    L"SCB1-01dca53201234567-00001234-00000001.bak.exe"})
        assert(!ownedName(n));
    puts("PASS: retain one latest backup per object, expire at 30 days and cap storage at 256 MB");
    puts("PASS: a backup protecting the current save cannot be pruned; an older version cannot "
         "replace a skipped newer backup");
    puts("PASS: migration and cleanup accept only the application's exact backup filename formats");
}
