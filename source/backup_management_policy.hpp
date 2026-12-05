/* SPDX-License-Identifier: MPL-2.0
 * Shared restore review/commit policy. No disk mutation occurs before commit.
 */
#pragma once
#include "iff_writer.hpp"
namespace scmanage {
struct Stamp {
    uint64_t volume = 0, index = 0, modified = 0, size = 0;
    uint32_t attributes = 0;
    bool operator==(const Stamp& v) const {
        return volume == v.volume && index == v.index && modified == v.modified && size == v.size &&
               attributes == v.attributes;
    }
};
struct Snapshot {
    bool exists = false;
    Stamp stamp;
    sc::Bytes bytes;
};
inline bool same(const Snapshot& a, const Snapshot& b) {
    return a.exists == b.exists && (!a.exists || (a.stamp == b.stamp && a.bytes == b.bytes));
}
struct Review {
    std::wstring target;
    sc::Bytes backup;
    Snapshot before;
};
template <class Backend> bool restore(const Review& review, Backend& backend) {
    // Revalidate the exact reviewed data and destination after the user has
    // confirmed. Never replace a different file or overwrite a newly arrived
    // destination, even if it appeared while the confirmation was open.
    scwrite::parse(review.backup);
    sc::require(backend.readBackup() == review.backup,
                "The backup changed since review. Refresh the backup list and try again.");
    auto current = backend.readTarget();
    sc::require(same(review.before, current),
                "The destination changed since review. Review the restore again.");
    if (current.exists && current.bytes == review.backup)
        return false;
    if (current.exists)
        backend.replace(current.bytes, review.backup, current.stamp.attributes);
    else
        backend.create(review.backup);
    return true;
}
} // namespace scmanage
