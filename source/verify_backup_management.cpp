/* SPDX-License-Identifier: MPL-2.0 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "backup_management_policy.hpp"
#include <cassert>
#include <functional>
using sc::Bytes;
static Bytes iff(uint8_t value) {
    Bytes h(64);
    memcpy(h.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    auto r = scwrite::newResource("TEST", 1, 16, "Stored bytes");
    r.data = {value};
    return scwrite::rebuild(h, {r});
}
static void fails(const std::function<void()>& f) {
    bool bad = false;
    try {
        f();
    } catch (const std::exception&) {
        bad = true;
    }
    assert(bad);
}
struct Backend {
    Bytes backup, current, undo;
    scmanage::Snapshot target;
    std::vector<std::string> calls;
    bool failRead = false, failUndo = false, failCommit = false, arriveDuringCreate = false;
    unsigned writes = 0;
    Bytes readBackup() {
        calls.push_back("backup");
        if (failRead)
            throw std::runtime_error("read failed");
        return backup;
    }
    scmanage::Snapshot readTarget() {
        calls.push_back("target");
        return target;
    }
    void replace(const Bytes& expected, const Bytes& updated, uint32_t attributes) {
        calls.push_back("undo");
        assert(expected == target.bytes && attributes == target.stamp.attributes);
        if (failUndo)
            throw std::runtime_error("undo failed");
        undo = expected;
        calls.push_back("replace");
        if (failCommit)
            throw std::runtime_error("commit failed");
        current = updated;
        writes++;
    }
    void create(const Bytes& bytes) {
        calls.push_back("create");
        if (arriveDuringCreate || failCommit)
            throw std::runtime_error("exclusive creation failed");
        current = bytes;
        writes++;
    }
};
int main() {
    const auto old = iff(1), now = iff(2);
    scmanage::Review review{L"C:\\Game\\chair.iff", old, {true, {1, 2, 3, now.size(), 0x23}, now}};
    Backend b;
    b.backup = old;
    b.target = review.before;
    b.current = now;
    assert(scmanage::restore(review, b));
    assert(b.current == old && b.undo == now && b.writes == 1);
    assert((b.calls == std::vector<std::string>{"backup", "target", "undo", "replace"}));
    for (int failure = 0; failure < 4; failure++) {
        b = {};
        b.backup = old;
        b.target = review.before;
        b.current = now;
        b.failRead = failure == 0;
        b.failUndo = failure == 1;
        b.failCommit = failure == 2;
        if (failure == 3)
            b.backup = iff(3);
        fails([&] { scmanage::restore(review, b); });
        assert(b.current == now && b.writes == 0);
        if (failure == 2)
            assert(b.undo == now);
    }
    for (int field = 0; field < 8; field++) {
        b = {};
        b.backup = old;
        b.target = review.before;
        b.current = now;
        if (field == 0)
            b.target.exists = false;
        if (field == 1)
            b.target.stamp.volume++;
        if (field == 2)
            b.target.stamp.index++;
        if (field == 3)
            b.target.stamp.modified++;
        if (field == 4)
            b.target.stamp.size++;
        if (field == 5)
            b.target.stamp.attributes ^= 1;
        if (field == 6)
            b.target.bytes = iff(3);
        if (field == 7)
            b.target.bytes.clear();
        fails([&] { scmanage::restore(review, b); });
        assert(b.current == now && b.undo.empty() && b.writes == 0);
    }
    auto identical = review;
    identical.before.bytes = old;
    identical.before.stamp.size = old.size();
    b = {};
    b.backup = old;
    b.target = identical.before;
    b.current = old;
    assert(!scmanage::restore(identical, b));
    assert(b.undo.empty() && b.writes == 0 &&
           (b.calls == std::vector<std::string>{"backup", "target"}));
    auto missing = review;
    missing.before = {};
    b = {};
    b.backup = old;
    assert(scmanage::restore(missing, b));
    assert(b.current == old && b.undo.empty() && b.writes == 1 &&
           (b.calls == std::vector<std::string>{"backup", "target", "create"}));
    b = {};
    b.backup = old;
    b.target = review.before;
    b.current = now;
    fails([&] { scmanage::restore(missing, b); });
    assert(b.current == now && b.writes == 0);
    b = {};
    b.backup = old;
    b.arriveDuringCreate = true;
    fails([&] { scmanage::restore(missing, b); });
    assert(b.writes == 0);
    auto invalid = review;
    invalid.backup = {1, 2, 3};
    b = {};
    b.backup = invalid.backup;
    b.target = review.before;
    b.current = now;
    fails([&] { scmanage::restore(invalid, b); });
    assert(b.calls.empty() && b.writes == 0);
    puts("PASS: restore revalidates reviewed backup and complete destination identity/bytes before "
         "writes; changes during review are rejected");
    puts("PASS: current contents are handed to undo storage before replacement; "
         "backup/read/undo/commit failures leave target intact in the model");
    puts("PASS: identical destinations are no-ops; missing targets use exclusive creation; late "
         "arrivals and malformed backups do not overwrite");
    puts("LIMIT: portable backend tests restore orchestration; actual Windows restore/delete and "
         "popup behavior require Windows integration tests");
}
