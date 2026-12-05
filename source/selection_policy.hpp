/* SPDX-License-Identifier: MPL-2.0
 * Frozen visible selection, independent per-file outcomes and stop semantics.
 */
#pragma once
#include "backup_management_policy.hpp"
#include "sha256.hpp"
#include "readonly_policy.hpp"
namespace scselection {
inline int active(const std::vector<int>& selected, int focused) {
    if (selected.empty())
        return -1;
    return std::find(selected.begin(), selected.end(), focused) != selected.end()
               ? focused
               : selected.front();
}
struct Snapshot {
    scmanage::Stamp identity;
    std::string hash;
};
inline bool same(const Snapshot& expected, const scmanage::Stamp& actual, const std::string& hash) {
    return expected.identity == actual && expected.hash == hash;
}
inline void validatePaths(const std::vector<std::wstring>& paths) {
    sc::require(!paths.empty() && paths.size() <= 4096,
                "Select between 1 and 4096 files for a selected-files batch");
    size_t total = 0;
    std::set<std::wstring> seen;
    for (auto p : paths) {
        sc::require(!p.empty() && p.find(L'\0') == std::wstring::npos, "Invalid selected path");
        for (auto& c : p)
            if (c >= L'A' && c <= L'Z')
                c += 32;
        sc::require(seen.insert(p).second, "A selected path was repeated");
        total += p.size();
    }
    sc::require(total <= 2 * 1024 * 1024,
                "Selected paths exceed the review size limit; choose fewer files");
}
class Queue {
    size_t total_ = 0, next_ = 0;
    bool stopped_ = false;

  public:
    size_t changed = 0, unchanged = 0, failed = 0;
    explicit Queue(size_t n = 0) : total_(n) {
    }
    bool active() const {
        return !stopped_ && next_ < total_;
    }
    size_t next() const {
        return next_;
    }
    size_t total() const {
        return total_;
    }
    size_t processed() const {
        return next_;
    }
    bool stopped() const {
        return stopped_;
    }
    void stop() {
        stopped_ = true;
    }
    void complete(scattrs::Status result) {
        sc::require(active(), "The selected-files batch is stopped or complete");
        next_++;
        if (result == scattrs::Status::Changed)
            changed++;
        else if (result == scattrs::Status::Unchanged)
            unchanged++;
        else
            failed++;
    }
};
} // namespace scselection
