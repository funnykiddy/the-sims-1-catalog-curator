/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include <algorithm>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace scbackup {
inline std::wstring legacySource(std::wstring name) {
    auto lower = name;
    for (auto& c : lower)
        if (c >= L'A' && c <= L'Z')
            c += 32;
    size_t p = lower.rfind(L".iff.simcat-");
    if (p == std::wstring::npos)
        return {};
    auto tail = lower.substr(p + 12);
    if (tail.size() < 23 || tail.substr(tail.size() - 4) != L".bak" || tail[8] != L'-' ||
        tail[15] != L'-')
        return {};
    for (size_t i = 0; i < 15; i++)
        if (i != 8 && (tail[i] < L'0' || tail[i] > L'9'))
            return {};
    auto dash = tail.find(L'-', 16);
    if (dash == std::wstring::npos || dash == 16 || dash + 1 >= tail.size() - 4)
        return {};
    for (size_t i = 16; i < tail.size() - 4; i++)
        if (i != dash && (tail[i] < L'0' || tail[i] > L'9'))
            return {};
    return name.substr(0, p + 4);
}
inline bool ownedName(const std::wstring& name) {
    if (name.size() != 43 || name.substr(0, 5) != L"SCB1-" || name[21] != L'-' ||
        name[30] != L'-' || name.substr(39) != L".bak")
        return false;
    for (size_t i = 5; i < 39; i++)
        if (i != 21 && i != 30 &&
            !((name[i] >= L'0' && name[i] <= L'9') || (name[i] >= L'a' && name[i] <= L'f')))
            return false;
    return true;
}
struct Entry {
    std::wstring path, object;
    uint64_t stamp = 0, bytes = 0;
};
inline std::vector<size_t> expired(const std::vector<Entry>& entries,
                                   uint64_t now,
                                   const std::wstring& protect = L"",
                                   bool enforceVaultBudget = true) {
    constexpr uint64_t lifetime = 30ULL * 24 * 60 * 60 * 10000000;
    constexpr uint64_t limit = 256ULL * 1024 * 1024;
    constexpr size_t recentVersions = 3;
    std::vector<size_t> order, remove;
    for (size_t i = 0; i < entries.size(); i++)
        order.push_back(i);
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        if (entries[a].stamp != entries[b].stamp)
            return entries[a].stamp > entries[b].stamp;
        return entries[a].path > entries[b].path;
    });
    std::map<std::wstring, size_t> baseline, latest, recent;
    for (size_t i : order) {
        baseline[entries[i].object] = i;
        latest.try_emplace(entries[i].object, i);
    }
    auto protectedCopy = [&](size_t i) {
        const auto& e = entries[i];
        return i == baseline.at(e.object) || i == latest.at(e.object) || e.path == protect;
    };
    // Preserve the baseline and the latest recovery point for each path,
    // including the copy needed to recover from a recent deletion.
    uint64_t used = 0;
    for (size_t i : order) {
        const auto& e = entries[i];
        if (protectedCopy(i)) {
            used += std::min(e.bytes, limit - used);
            if (i != baseline.at(e.object))
                recent[e.object]++;
        }
    }
    for (size_t i : order) {
        const auto& e = entries[i];
        if (protectedCopy(i))
            continue;
        bool old = e.stamp <= now && now - e.stamp > lifetime;
        bool overBudget = enforceVaultBudget && e.bytes > limit - used;
        auto& count = recent[e.object];
        if (old || count >= recentVersions || overBudget) {
            remove.push_back(i);
            continue;
        }
        count++;
        used += std::min(e.bytes, limit - used);
    }
    return remove;
}
} // namespace scbackup
