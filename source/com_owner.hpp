/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include <utility>

namespace scresource {
/** Owns exactly one acquired COM reference; construction/reset adopts it.
 * No AddRef is performed. Copying is forbidden; moving transfers ownership.
 * T::Release must not throw. The type itself has no Windows dependency, so its
 * ownership behavior can be tested with a counted fake interface.
 */
template <class T> class ComOwner {
    T* pointer_ = nullptr;

  public:
    ComOwner() noexcept = default;
    explicit ComOwner(T* pointer) noexcept : pointer_(pointer) {
    }
    ~ComOwner() noexcept {
        reset();
    }
    ComOwner(const ComOwner&) = delete;
    ComOwner& operator=(const ComOwner&) = delete;
    ComOwner(ComOwner&& other) noexcept : pointer_(other.release()) {
    }
    ComOwner& operator=(ComOwner&& other) noexcept {
        if (this != &other)
            reset(other.release());
        return *this;
    }
    T* get() const noexcept {
        return pointer_;
    }
    T* operator->() const noexcept {
        return pointer_;
    }
    explicit operator bool() const noexcept {
        return pointer_ != nullptr;
    }
    T* release() noexcept {
        return std::exchange(pointer_, nullptr);
    }
    // A non-null pointer must carry an acquired reference, even if its address
    // equals get(). Do not pass a borrowed get() without acquiring a new ref.
    void reset(T* pointer = nullptr) noexcept {
        T* previous = std::exchange(pointer_, pointer);
        if (previous)
            previous->Release();
    }
    /** Releases the old reference before an API writes a new owned reference.
     * The returned address is valid only while this owner remains alive and is
     * not moved/reset. Intended for synchronous COM out-parameter calls only.
     */
    T** put() noexcept {
        reset();
        return &pointer_;
    }
};
} // namespace scresource
