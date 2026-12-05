/* SPDX-License-Identifier: MPL-2.0
 * Prepare a fresh folder attribute batch independently of browser/grid state.
 * Discovery never changes files; only a complete, reviewed plan can be used.
 */
#pragma once
#include "folder_scan.hpp"

namespace scattrfolder {
enum class Phase { Scanning, Ready, Empty, Stopped, Incomplete };
class Plan {
    scscan::Scanner scan_;
    std::vector<scscan::fs::path> paths_;
    Phase phase_ = Phase::Scanning;

  public:
    Plan(const scscan::fs::path& folder,
         bool recursive,
         sccontent::Kind kind,
         size_t maxFiles = 100000,
         size_t maxDirectories = 100000)
        : scan_(folder, recursive, maxFiles, maxDirectories, kind) {
    }
    Phase phase() const {
        return phase_;
    }
    const scscan::Scanner& scan() const {
        return scan_;
    }
    void step(size_t budget = 128) {
        if (phase_ != Phase::Scanning)
            return;
        std::vector<scscan::File> added;
        scan_.step(added, budget);
        for (auto& file : added)
            paths_.push_back(std::move(file.full));
        if (!scan_.active())
            phase_ = scan_.limitReached ? Phase::Incomplete
                     : paths_.empty()   ? Phase::Empty
                                        : Phase::Ready;
    }
    void cancel() {
        scan_.cancel();
        paths_.clear();
        phase_ = Phase::Stopped;
    }
    const std::vector<scscan::fs::path>& paths() const {
        if (phase_ != Phase::Ready)
            throw std::runtime_error(
                "Finish the folder scan and review its scope before changing file attributes");
        return paths_;
    }
};
} // namespace scattrfolder
