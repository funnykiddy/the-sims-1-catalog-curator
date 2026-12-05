/* SPDX-License-Identifier: MPL-2.0
 * Attribute-only batch accounting, shared by the UI and portable tests.
 */
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include <utility>

namespace scattrs {
inline constexpr uint32_t readOnly = 0x1, normal = 0x80;
inline uint32_t desired(uint32_t original, bool enabled) {
    uint32_t result = original & ~(readOnly | normal);
    if (enabled)
        result |= readOnly;
    // NORMAL is valid only by itself. Zero means "do not change" when used
    // with FILE_BASIC_INFO, so it cannot represent clearing the final bit.
    return result ? result : normal;
}
inline bool isReadOnly(uint32_t attributes) {
    return (attributes & readOnly) != 0;
}
enum class Status { Changed, Unchanged, Failed };
struct Outcome {
    Status status = Status::Failed;
    std::wstring message;
};
struct Failure {
    std::wstring path, message;
};
class Batch {
    std::vector<std::wstring> paths_;
    bool enabled_, cancelled_ = false;
    size_t next_ = 0;

  public:
    size_t changed = 0, unchanged = 0, failed = 0;
    std::vector<Failure> failures;
    Batch(std::vector<std::wstring> paths, bool enabled)
        : paths_(std::move(paths)), enabled_(enabled) {
    }
    size_t total() const {
        return paths_.size();
    }
    size_t processed() const {
        return next_;
    }
    bool enabled() const {
        return enabled_;
    }
    bool cancelled() const {
        return cancelled_;
    }
    bool active() const {
        return !cancelled_ && next_ < paths_.size();
    }
    const std::wstring& nextPath() const {
        return paths_.at(next_);
    }
    void cancel() {
        cancelled_ = true;
    }
    template <class Apply> void step(Apply apply, size_t budget = 1) {
        for (size_t i = 0; i < budget && active(); i++) {
            const auto& path = paths_[next_];
            Outcome result;
            try {
                result = apply(path, enabled_);
            } catch (...) {
                result = {Status::Failed,
                          L"The attribute change could not be completed or verified."};
            }
            next_++;
            if (result.status == Status::Changed)
                changed++;
            else if (result.status == Status::Unchanged)
                unchanged++;
            else {
                failed++;
                if (failures.size() < 100)
                    failures.push_back({path, std::move(result.message)});
            }
        }
    }
};
} // namespace scattrs
