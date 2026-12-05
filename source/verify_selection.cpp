/* SPDX-License-Identifier: MPL-2.0 */
#include "selection_policy.hpp"
#include <cassert>
#include <cstdio>
template <class F> static void fails(F f) {
    bool failed = false;
    try {
        f();
    } catch (const std::exception&) {
        failed = true;
    }
    assert(failed);
}
int main() {
    assert(scselection::active({}, 7) == -1);
    assert(scselection::active({8, 2, 91}, 2) == 2);
    assert(scselection::active({8, 2, 91}, 5) == 8);
    assert(scselection::active({91}, 8) == 91);
    scselection::validatePaths({L"C:\\A\\same.wll", L"C:\\B\\same.wll", L"C:\\floor.flr"});
    fails([] { scselection::validatePaths({}); });
    fails([] { scselection::validatePaths({L"C:\\one.iff", L"c:\\ONE.iff"}); });
    fails([] { scselection::validatePaths(std::vector<std::wstring>(4097, L"x")); });
    scselection::Snapshot snap{{1, 2, 3, 4, 5}, "file hash"};
    assert(scselection::same(snap, snap.identity, snap.hash));
    assert(!scselection::same(snap, snap.identity, "changed bytes"));
    for (int field = 0; field < 5; field++) {
        auto changed = snap.identity;
        if (field == 0)
            changed.volume++;
        if (field == 1)
            changed.index++;
        if (field == 2)
            changed.modified++;
        if (field == 3)
            changed.size++;
        if (field == 4)
            changed.attributes++;
        assert(!scselection::same(snap, changed, snap.hash));
    }
    scselection::Queue q(4);
    std::vector<int> frozen = {8, 2, 91, 4}, visited;
    while (q.active()) {
        visited.push_back(frozen[q.next()]);
        q.complete(q.next() == 1   ? scattrs::Status::Failed
                   : q.next() == 2 ? scattrs::Status::Unchanged
                                   : scattrs::Status::Changed);
    }
    assert(visited == frozen && q.changed == 2 && q.failed == 1 && q.unchanged == 1 &&
           q.processed() == 4);
    fails([&] { q.complete(scattrs::Status::Changed); });
    scselection::Queue stopped(4);
    stopped.complete(scattrs::Status::Changed);
    stopped.stop();
    assert(!stopped.active() && stopped.processed() == 1 && stopped.changed == 1);
    fails([&] { stopped.complete(scattrs::Status::Changed); });
    scselection::Queue before(2);
    before.stop();
    assert(!before.active() && before.changed == 0 && before.processed() == 0);
    puts("PASS: focused selected file drives inspection; frozen selection excludes other rows and "
         "repeated paths are refused");
    puts("PASS: selected-file snapshots reject changed bytes, identity, attributes, size and "
         "modification date");
    puts("PASS: independent outcomes continue after a failure; Stop preserves completed work and "
         "does not process remaining files");
}
