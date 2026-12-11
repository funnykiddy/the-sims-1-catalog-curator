/* SPDX-License-Identifier: MPL-2.0 */
#include "id_repair.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
namespace fs = std::filesystem;
using sc::Bytes;
static constexpr uint32_t oldID = 0xF7D51E00, newID = 0x08AF579A;
static void fails(const std::function<void()>& fn) {
    bool failed = false;
    try {
        fn();
    } catch (const std::exception&) {
        failed = true;
    }
    assert(failed);
}
static void put(Bytes& b, size_t p, uint32_t value, int n = 2) {
    assert(p + n <= b.size());
    for (int i = 0; i < n; i++)
        b[p + i] = uint8_t(value >> (8 * i));
}
static scwrite::Resource definition(uint16_t resource, uint32_t guid, unsigned type = 4) {
    auto r = scwrite::newResource("OBJD", resource, 0, "Test definition");
    r.data.resize(216);
    put(r.data, 0, 138, 4);
    put(r.data, 18, type);
    put(r.data, 28, guid, 4);
    return r;
}
static scwrite::Resource script(uint16_t opcode, uint32_t guid, uint8_t flags = 4) {
    auto r = scwrite::newResource("BHAV", 4096, 0, "Self reference");
    r.data.resize(24);
    put(r.data, 0, 0x8002);
    put(r.data, 2, 1);
    put(r.data, 12, opcode);
    r.data[14] = 0xfe;
    r.data[15] = 0xfd;
    put(r.data, 16, guid, 4);
    r.data[20] = flags;
    return r;
}
static Bytes file(std::vector<scwrite::Resource> resources) {
    Bytes out(64);
    memcpy(out.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    for (const auto& r : resources)
        scwrite::append(out, r);
    return out;
}
static scidrepair::ReferenceIndex index(const std::vector<Bytes>& files,
                                        const std::set<uint32_t>& ids = {oldID}) {
    scidrepair::ReferenceIndex result;
    for (size_t i = 0; i < files.size(); i++)
        scidrepair::indexFile(result, "C:\\" + std::to_string(i) + ".iff", files[i], ids);
    result.complete = true;
    return result;
}
static scids::Inventory inventory(const std::vector<Bytes>& files) {
    scids::Inventory result;
    result.scope = "C:\\";
    for (size_t i = 0; i < files.size(); i++)
        result.add("C:\\" + std::to_string(i) + ".iff", std::to_string(i) + ".iff", files[i]);
    result.discovered = files.size();
    result.finished = true;
    result.regroup();
    return result;
}
static Bytes read(const fs::path& path) {
    FILE* f = fopen(path.string().c_str(), "rb");
    assert(f);
    auto b = sc::readFile(f);
    fclose(f);
    return b;
}
static void write(const fs::path& path, const Bytes& bytes) {
    FILE* f = fopen(path.string().c_str(), "wbx");
    assert(f);
    sc::writeFile(f, bytes);
    assert(fclose(f) == 0);
}
int main(int argc, char** argv) {
    auto a = file({definition(1, oldID)}), b = file({definition(2, oldID)});
    auto scan = inventory({a, b});
    auto refs = index({a, b});
    auto assessment = scidrepair::assess(scan, 0, a, refs);
    assert(assessment.allowed && assessment.offsets.size() == 1 && assessment.localReferences == 0);
    scidrepair::Plan plan(scan);
    plan.change(0, newID, assessment);
    assert(plan.reviewed() == 1);
    auto jobs = scidrepair::jobs(plan);
    assert(jobs.size() == 1 && jobs[0].file == 0 && !jobs[0].recycle);
    auto result = scidrepair::patch(a, scan, 0, jobs[0].changes, refs);
    size_t count = 0;
    for (size_t i = 0; i < a.size(); i++)
        if (a[i] != result[i]) {
            assert(i >= 168 && i < 172);
            count++;
        }
    assert(count == 4 && scidrepair::u32(result, 168) == newID);
    auto originalPlan = plan.changes;
    fails([&] { plan.change(1, 0x01020304, scidrepair::assess(scan, 1, b, refs)); });
    assert(plan.changes.size() == originalPlan.size() && plan.changes.at(0).next == newID);
    fails([&] { plan.change(0, oldID, assessment); });
    fails([&] { plan.change(0, 0, assessment); });
    auto stale = a;
    stale.back() ^= 1;
    fails([&] { scidrepair::patch(stale, scan, 0, jobs[0].changes, refs); });
    auto incomplete = refs;
    incomplete.complete = false;
    assert(!scidrepair::assess(scan, 0, a, incomplete).allowed);
    for (auto opcode : {0x20, 0x2a, 0x1f}) {
        auto aa = file({definition(1, oldID), script(uint16_t(opcode), oldID)}),
             bb = file({definition(2, oldID), script(uint16_t(opcode), oldID)});
        auto localScan = inventory({aa, bb});
        auto localRefs = index({aa, bb});
        auto allowed = scidrepair::assess(localScan, 0, aa, localRefs);
        assert(allowed.allowed && allowed.localReferences == 1 && allowed.offsets.size() == 2);
        scidrepair::Plan localPlan(localScan);
        localPlan.change(0, newID, allowed);
        auto patched =
            scidrepair::patch(aa, localScan, 0, scidrepair::jobs(localPlan)[0].changes, localRefs);
        auto resources = scwrite::parse(patched);
        assert(scidrepair::u32(resources[0].data, 28) == newID &&
               scidrepair::u32(resources[1].data, 16) == newID);
        assert(scidrepair::u32(scwrite::parse(bb)[1].data, 16) == oldID);
    }
    auto external = file({definition(3, 0x11112222, 7), script(0x20, oldID)});
    auto withExternal = inventory({a, b, external});
    auto externalRefs = index({a, b, external});
    auto denied = scidrepair::assess(withExternal, 0, a, externalRefs);
    assert(!denied.allowed && denied.reason.find("Another file references") != std::string::npos);
    auto unknown = scwrite::newResource("BCON", 100, 0, "Uncertain ID");
    scwrite::le(unknown.data, oldID);
    auto aa = file({definition(1, oldID), unknown});
    auto uncertainScan = inventory({aa, b});
    auto uncertainRefs = index({aa, b});
    assert(!scidrepair::assess(uncertainScan, 0, aa, uncertainRefs).allowed);
    auto graphics = scwrite::newResource("SPR2", 100, 0, "Pixel pattern");
    scwrite::le(graphics.data, oldID);
    auto graphicFile = file({definition(1, oldID), graphics});
    auto graphicScan = inventory({graphicFile, b});
    assert(scidrepair::assess(graphicScan, 0, graphicFile, index({graphicFile, b})).allowed);
    auto malformedScript = script(0x20, oldID);
    put(malformedScript.data, 0, 0x8003);
    auto unsupported = file({definition(1, oldID), malformedScript});
    auto unsupportedScan = inventory({unsupported, b});
    assert(!scidrepair::assess(unsupportedScan, 0, unsupported, index({unsupported, b})).allowed);
    auto house = scwrite::newResource("OBJT", 0, 0, "");
    house.data.resize(12);
    put(house.data, 4, 2, 4);
    scwrite::le(house.data, oldID);
    house.data.resize(28);
    house.data.push_back(0);
    house.data.push_back(0);
    auto houseBytes = file({house});
    auto houseScan = inventory({a, b, houseBytes});
    auto houseRefs = index({a, b, houseBytes});
    auto withHouse = scidrepair::assess(houseScan, 0, a, houseRefs);
    assert(withHouse.allowed && withHouse.houseReferences == 1 &&
           withHouse.reason.find("Saved-house") != std::string::npos);
    assert(scidrepair::savedLot(houseBytes) && !scidrepair::savedLot(a));
    auto person = file({definition(1, oldID, 2)});
    auto personScan = inventory({person, b});
    assert(!scidrepair::assess(personScan, 0, person, index({person, b})).allowed);
    auto repeated = file({definition(1, oldID), definition(2, oldID)});
    auto repeatedScan = inventory({repeated});
    auto repeatedRefs = index({repeated});
    auto repeatedAssessment = scidrepair::assess(repeatedScan, 0, repeated, repeatedRefs);
    assert(repeatedAssessment.allowed);
    auto scriptedRepeat = file({definition(1, oldID), definition(2, oldID), script(0x20, oldID)});
    auto repeatScriptScan = inventory({scriptedRepeat});
    assert(
        !scidrepair::assess(repeatScriptScan, 0, scriptedRepeat, index({scriptedRepeat})).allowed);
    scidrepair::Plan removePlan(scan);
    removePlan.remove(1, 0);
    auto removalJobs = scidrepair::jobs(removePlan);
    assert(removalJobs.size() == 1 && removalJobs[0].recycle && removalJobs[0].keeper == 0 &&
           removePlan.removals.at(1).keeper == 0);
    fails([&] { removePlan.remove(0, 1); });
    assert(removePlan.removals.size() == 1);
    removePlan.clearGroup(oldID, true);
    assert(removePlan.removals.empty() && removePlan.leave.count(oldID));
    removePlan.clear();
    assert(removePlan.leave.empty());
    auto more = file({definition(1, oldID), definition(3, 0x12345678)}),
         other = file({definition(2, oldID), definition(4, 0x12345678)});
    auto multiple = inventory({more, other});
    auto multipleRefs = index({more, other}, {oldID, 0x12345678});
    scidrepair::Plan combined(multiple);
    combined.change(0, newID, scidrepair::assess(multiple, 0, more, multipleRefs), true);
    combined.change(1, 0x10203040, scidrepair::assess(multiple, 1, more, multipleRefs), false);
    auto filtered = scidrepair::jobs(combined);
    assert(filtered.size() == 1 && filtered[0].changes.size() == 1);
    const auto second = scidrepair::assess(multiple, 1, more, multipleRefs);
    fails([&] { combined.change(1, newID, second, false); });
    assert(combined.usesReplacement(newID) && combined.usesReplacement(0x10203040));
    combined.change(1, 0x10203041, second, false);
    assert(!combined.usesReplacement(0x10203040) && combined.usesReplacement(0x10203041));
    combined.clearGroup(0x12345678);
    assert(!combined.usesReplacement(0x10203041) && combined.usesReplacement(newID));
    combined.change(1, 0x10203040, second, false);
    assert(scidrepair::describe(combined, true).find("[DRAFT]") == std::string::npos);
    combined.reviewAll();
    auto together = scidrepair::jobs(combined);
    assert(together.size() == 1 && together[0].changes.size() == 2);
    auto both = scidrepair::patch(more, multiple, 0, together[0].changes, multipleRefs);
    assert(scids::parse(both).definitions[1].guid == 0x10203040);
    scidrepair::Plan protectedPlan(multiple);
    protectedPlan.clearGroup(0x12345678, true);
    fails([&] { protectedPlan.remove(2, 0); });
    assert(protectedPlan.removals.empty());
    auto busy = refs;
    busy.used.insert(0x11223344);
    std::vector<uint32_t> candidates = {0, 0xffffffff, oldID, newID, 0x11223344, 0x44332211};
    size_t attempt = 0;
    assert(scidrepair::allocate(busy, plan, [&] { return candidates.at(attempt++); }) ==
           0x44332211);
    fails([&] { scidrepair::allocate(refs, plan, [] { return oldID; }); });
    auto late = refs;
    late.used.insert(newID);
    fails([&] { scidrepair::patch(a, scan, 0, jobs[0].changes, late); });
    auto overlap = jobs[0].changes;
    overlap[0].assessment.offsets.push_back(170);
    fails([&] { scidrepair::patch(a, scan, 0, overlap, refs); });
    auto text = scidrepair::describe(combined);
    assert(text.find("[REVIEWED]") != std::string::npos &&
           text.find("F7D51E00 -> 08AF579A") != std::string::npos &&
           text.find("Saved houses are not migrated") != std::string::npos);
    puts("PASS: reviewed GUID-only changes, recognised local script references, foreign-owner self "
         "references and saved-house warnings");
    puts("PASS: external/uncertain references, unsupported scripts, characters, ambiguous local "
         "owners, stale sources, unused-ID allocation and overlapping-field refusal");
    puts("PASS: keeper invariants, whole-file removal choices, intentional-group protection, "
         "draft/review distinction and one combined job per IFF");
    if (argc == 3) {
        auto folder = fs::u8path(argv[1]), out = fs::u8path(argv[2]);
        fs::create_directories(out);
        auto cart = read(folder / "bb_floma_cart4.iff"),
             window = read(folder / "bb_vinci_window2.iff");
        auto cartHash = scsha256::digest(cart), windowHash = scsha256::digest(window);
        auto actual = inventory({cart, window});
        auto actualRefs = index({cart, window});
        size_t row = SIZE_MAX;
        for (size_t i = 0; i < actual.rows.size(); i++)
            if (actual.rows[i].file == 0 && actual.rows[i].definition.guid == oldID)
                row = i;
        assert(row != SIZE_MAX && actual.potential() == 1);
        auto assess = scidrepair::assess(actual, row, cart, actualRefs);
        assert(assess.allowed && assess.localReferences == 0);
        scidrepair::Plan repair(actual);
        repair.change(row, newID, assess);
        auto final =
            scidrepair::patch(cart, actual, 0, scidrepair::jobs(repair)[0].changes, actualRefs);
        auto fixed = inventory({final, window});
        assert(fixed.rows.size() == 10 && fixed.potential() == 0);
        auto first = scwrite::parse(cart), second = scwrite::parse(final);
        assert(first.size() == second.size());
        for (size_t i = 0; i < first.size(); i++) {
            assert(first[i].header == second[i].header);
            if (first[i].type() != "OBJD" || first[i].id() != 16823)
                assert(first[i].data == second[i].data);
        }
        sc::Iff oldIff(cart), newIff(final);
        size_t views = 0;
        for (int direction : {1, 4, 16, 64})
            for (int zoom : {1, 2, 3}) {
                auto before = sc::renderDirection(
                         oldIff, sc::objectParts(oldIff, 16820), direction, zoom),
                     after = sc::renderDirection(
                         newIff, sc::objectParts(newIff, 16820), direction, zoom);
                assert(before.w == after.w && before.h == after.h &&
                       before.px.size() == after.px.size());
                for (size_t i = 0; i < before.px.size(); i++) {
                    auto p = before.px[i], q = after.px[i];
                    assert(p.r == q.r && p.g == q.g && p.b == q.b && p.a == q.a);
                }
                views++;
            }
        assert(views == 12);
        write(out / "cart-repaired.iff", final);
        assert(scsha256::digest(read(folder / "bb_floma_cart4.iff")) == cartHash &&
               scsha256::digest(read(folder / "bb_vinci_window2.iff")) == windowHash);
        printf("PASS: supplied cart/window repair removes their collision; all %zu cart views "
               "identical; both source IFFs unchanged\n",
               views);
    }
}
