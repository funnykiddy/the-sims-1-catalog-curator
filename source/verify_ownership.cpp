/* SPDX-License-Identifier: MPL-2.0 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "com_owner.hpp"
#include <cassert>
#include <cstdio>
#include <type_traits>
#include <utility>
struct FakeCom {
    int releases = 0;
    void Release() noexcept {
        ++releases;
    }
};
using Owner = scresource::ComOwner<FakeCom>;
static_assert(!std::is_copy_constructible_v<Owner> && !std::is_copy_assignable_v<Owner>);
static_assert(std::is_nothrow_move_constructible_v<Owner> &&
              std::is_nothrow_move_assignable_v<Owner>);
int main() {
    FakeCom first, second, third;
    {
        Owner empty;
        assert(!empty && empty.get() == nullptr);
        Owner a(&first);
        assert(a && a.get() == &first && a->releases == 0);
        Owner b(std::move(a));
        assert(!a && b.get() == &first && first.releases == 0);
        Owner c(&second);
        c = std::move(b);
        assert(!b && c.get() == &first && second.releases == 1 && first.releases == 0);
        Owner& alias = c;
        c = std::move(alias);
        assert(c.get() == &first && first.releases == 0);
        auto raw = c.release();
        assert(!c && first.releases == 0);
        raw->Release();
        *c.put() = &third;
        assert(c.get() == &third && third.releases == 0);
        assert(c.put() != nullptr && !c && third.releases == 1);
        // An API that fails without returning a reference leaves the owner empty.
        c.reset();
        assert(!c && third.releases == 1);
    }
    assert(first.releases == 1 && second.releases == 1 && third.releases == 1);
    FakeCom scoped;
    {
        Owner a(&scoped);
    }
    assert(scoped.releases == 1);
    // COM can return two acquired references with the same pointer value.
    // Moving one onto the other must release the replaced reference as well.
    FakeCom shared;
    {
        Owner a(&shared), b(&shared);
        a = std::move(b);
        assert(!b && a.get() == &shared && shared.releases == 1);
    }
    assert(shared.releases == 2);
    puts("PASS: exclusive COM ownership forbids copying; moves, reset, detach, self-move and "
         "failed out-parameters release each acquired reference exactly once");
}
