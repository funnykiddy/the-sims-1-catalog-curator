/* SPDX-License-Identifier: MPL-2.0
 * Reviewed moves: exact source, absent destination, backup before mutation.
 */
#pragma once
#include "backup_management_policy.hpp"
namespace scorganize {
struct Review {
    std::wstring source, destination;
    scmanage::Snapshot before;
};
template <class Backend> void move(const Review& review, Backend& backend) {
    sc::require(review.before.exists, "Select an existing content file");
    sc::require(scmanage::same(review.before, backend.source()),
                "The source file changed. Refresh and review the move again.");
    sc::require(backend.destinationMissing(),
                "The destination already exists. Moving never overwrites another file.");
    backend.backup(review.before.bytes);
    sc::require(scmanage::same(review.before, backend.source()) && backend.destinationMissing(),
                "The source or destination changed before the move; no move was requested.");
    backend.move();
    sc::require(backend.destinationBytes() == review.before.bytes,
                "The destination could not be verified. Review both folders before retrying; a "
                "recovery backup is available.");
    sc::require(backend.sourceMissing(),
                "A destination copy exists, but the source remains. Review both folders before "
                "retrying; the move was not completed.");
}
} // namespace scorganize
