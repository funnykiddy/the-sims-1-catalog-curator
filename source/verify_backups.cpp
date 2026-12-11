/* SPDX-License-Identifier: MPL-2.0 */
#include "backup_policy.hpp"
#include <cassert>
#include <cstdio>
#include <set>
int main() {
    using namespace scbackup;
    const uint64_t day = 24ULL * 60 * 60 * 10000000, now = 100 * day, mb = 1024 * 1024;
    std::vector<Entry> entries = {{L"original", L"a", now - 80 * day, mb},
                                  {L"expired-intermediate", L"a", now - 31 * day, mb},
                                  {L"excess-intermediate", L"a", now - 4 * day, mb},
                                  {L"third-latest", L"a", now - 3 * day, mb},
                                  {L"second-latest", L"a", now - 2 * day, mb},
                                  {L"latest", L"a", now - day, mb},
                                  {L"sole", L"b", now - 31 * day, mb}};
    auto remove = expired(entries, now);
    std::set<size_t> indexes(remove.begin(), remove.end());
    assert((indexes == std::set<size_t>{1, 2}));
    entries = {{L"new", L"a", now, 200 * mb},
               {L"large", L"b", now - day, 100 * mb},
               {L"older-small", L"b", now - 2 * day, mb},
               {L"middle", L"b", now - day - 1, mb},
               {L"small", L"c", now - 3 * day, 40 * mb}};
    remove = expired(entries, now);
    indexes = {remove.begin(), remove.end()};
    assert((indexes == std::set<size_t>{3}));
    assert(expired(entries, now, L"", false).empty());
    entries = {{L"baseline", L"a", now - 80 * day, mb},
               {L"protected", L"a", now - 31 * day, 256 * mb},
               {L"middle", L"a", now - day, mb},
               {L"newer", L"a", now, mb},
               {L"other", L"b", now - 80 * day, mb}};
    remove = expired(entries, now, L"protected");
    indexes = {remove.begin(), remove.end()};
    assert((indexes == std::set<size_t>{2}));
    assert(expired({}, now).empty());
    entries = {{L"SCB1-1", L"a", now, mb}, {L"SCB1-2", L"a", now, mb}};
    remove = expired(entries, now);
    assert(remove.empty());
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
    puts("PASS: preserve the baseline, latest and active backups under age and budget pressure");
    puts("PASS: limit intermediate backups by age, version count and the shared vault budget");
    puts("PASS: migration and cleanup accept only the application's exact backup filename formats");
}
