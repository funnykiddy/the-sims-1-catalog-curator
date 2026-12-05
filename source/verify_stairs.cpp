/* SPDX-License-Identifier: MPL-2.0
 * Multi-tile nonvisual pads/stubs and the supplied dungeon staircase.
 * Optional output files are disposable copies; fixture inputs are read only.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "previews.hpp"
#include <cassert>
#include <filesystem>
#include <functional>
using sc::Bytes;
static void fails(const std::function<void()>& f) {
    bool rejected = false;
    try {
        f();
    } catch (const std::exception&) {
        rejected = true;
    }
    assert(rejected);
}
static Bytes header() {
    Bytes h(64);
    memcpy(h.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    return h;
}
static scwrite::Resource object(int id, int graphic, int count, int sub) {
    auto o = scwrite::newResource("OBJD", uint16_t(id), 16, "Test");
    o.data.resize(216);
    o.data[0] = 138;
    sccatalog::put(o.data, 6, uint16_t(graphic));
    sccatalog::put(o.data, 8, uint16_t(count));
    sccatalog::put(o.data, 20, 1);
    sccatalog::put(o.data, 22, uint16_t(sub));
    return o;
}
static scwrite::Resource group(int id) {
    auto r = scwrite::newResource("DGRP", uint16_t(id), 16, "Stored state");
    scwrite::le(r.data, 20004, 2);
    scwrite::le(r.data, 12);
    for (int z = 1; z <= 3; z++)
        for (int d : {1, 4, 16, 64}) {
            scwrite::le(r.data, d);
            scwrite::le(r.data, z);
            scwrite::le(r.data, 1);
            scwrite::le(r.data, 1000);
            scwrite::le(r.data, 0);
            for (int i = 0; i < 6; i++)
                scwrite::le(r.data, 0);
        }
    return r;
}
static std::vector<scwrite::Resource> resources() {
    auto pal = scwrite::newResource("PALT", 7, 16, "");
    scwrite::le(pal.data, 1);
    scwrite::le(pal.data, 2);
    scwrite::le(pal.data, 0);
    scwrite::le(pal.data, 0);
    pal.data.insert(pal.data.end(), {0, 0, 0, 255, 0, 0});
    auto sprite = scwrite::newResource("SPR2", 1000, 16, "");
    for (int n : {1000, 1, 7, 16})
        scwrite::le(sprite.data, n);
    scwrite::le(sprite.data, 1, 2);
    scwrite::le(sprite.data, 1, 2);
    scwrite::le(sprite.data, 1);
    scwrite::le(sprite.data, 7, 2);
    for (int i = 0; i < 3; i++)
        scwrite::le(sprite.data, 0, 2);
    scwrite::le(sprite.data, 6, 2);
    scwrite::le(sprite.data, 0xc001, 2);
    sprite.data.insert(sprite.data.end(), {1, 0});
    scwrite::le(sprite.data, 0xa000, 2);
    return {object(1, 0, 0, -1),
            object(2, 100, 2, 0),
            object(3, 0, 0, 256),
            pal,
            sprite,
            group(100),
            group(101)};
}
static void synthetic() {
    const auto original = resources();
    auto bytes = scwrite::rebuild(header(), original);
    sc::Iff iff(bytes);
    auto parts = sc::objectParts(iff, 1);
    assert(parts.size() == 1 && parts[0].graphic == 100);
    auto states = sc::storedStates(iff, 1);
    assert(states.size() == 2 && states[1].index == 1);
    for (int state = 0; state < 2; state++)
        for (int z = 1; z <= 3; z++)
            for (int d : {1, 4, 16, 64}) {
                auto image = sc::renderDirection(iff, sc::objectParts(iff, 1, state), d, z);
                assert(image.w == 1 && image.h == 1 && image.px[0].r == 255 &&
                       image.px[0].a == 255);
            }
    auto changed = original;
    changed.erase(changed.begin() + 1);
    fails([&] { sc::objectParts(sc::Iff(scwrite::rebuild(header(), changed)), 1); });
    changed = original;
    changed.push_back(group(0));
    sc::Iff zero(scwrite::rebuild(header(), changed));
    assert(sc::objectParts(zero, 1).size() == 2);
    assert(sc::storedStates(zero, 1).size() == 1);
    assert(sc::renderDirection(zero, sc::objectParts(zero, 1), 1, 1).w == 17);
    // A declaration of real graphics or dynamic layers must still fail when
    // its required DGRP is missing; only the fully nonvisual case is skipped.
    for (int kind = 0; kind < 3; kind++) {
        changed = original;
        if (kind == 0)
            sccatalog::put(changed[2].data, 8, 1);
        if (kind == 1)
            sccatalog::put(changed[2].data, 6, 999);
        if (kind == 2)
            sccatalog::put(changed[2].data, 130, 1);
        auto bad = scwrite::rebuild(header(), changed);
        fails([&] { sc::render(bad, 1); });
    }
    changed = original;
    sccatalog::put(changed[1].data, 8, 0);
    sc::Iff legacy(scwrite::rebuild(header(), changed));
    assert(sc::objectParts(legacy, 1).size() == 1 && sc::storedStates(legacy, 1).size() == 1);
    changed = original;
    sccatalog::put(changed[0].data, 20, 0);
    sccatalog::put(changed[0].data, 22, 0);
    changed.erase(changed.begin() + 1, changed.begin() + 3);
    sc::Iff standalone(scwrite::rebuild(header(), changed));
    assert(sc::definitionParts(standalone, 1).size() == 1);
    fails([&] { sc::renderDirection(standalone, sc::objectParts(standalone, 1), 1, 1); });
    puts(
        "PASS: nonvisual multi-tile pads do not block visible sections or constrain stored states");
    puts("PASS: actual DGRP 0 is drawn; missing declared graphics/dynamic layers, all-invisible "
         "and standalone cases remain protected");
}
static Bytes load(const std::filesystem::path& p) {
    FILE* f = fopen(p.string().c_str(), "rb");
    auto b = sc::readFile(f);
    fclose(f);
    return b;
}
static void save(const std::filesystem::path& p, const Bytes& b) {
    FILE* f = fopen(p.string().c_str(), "wb");
    sc::writeFile(f, b);
    fclose(f);
}
int main(int argc, char** argv) {
    synthetic();
    if (argc < 2) {
        puts("NOTE: staircase fixture skipped; pass 8DSsmldungeonstairs.iff to include it.");
        return 0;
    }
    const std::filesystem::path path(argv[1]),
        out = argc >= 3 ? std::filesystem::path(argv[2]) : std::filesystem::path();
    if (!out.empty())
        std::filesystem::create_directories(out);
    const auto original = load(path);
    sccatalog::Document doc(original);
    assert(doc.objects.size() == 1 && doc.objects[0].id == 16808);
    assert(doc.edit(16808, {}) == original);
    sc::Iff iff(original);
    auto parts = sc::objectParts(iff, 16808);
    assert(parts.size() == 4);
    const auto states = sc::storedStates(iff, 16808);
    assert(states.size() == 4);
    for (int id : {404, 405, 406, 407})
        for (int frame = 0; frame < 12; frame++) {
            auto image = sc::decodeFrame(iff, id, frame);
            for (const auto& p : image.px)
                assert(p.a == 0);
        }
    bool embedded = true;
    auto preview = scpreview::image(doc, 16808, &embedded);
    assert(!embedded && preview.w == 312 && preview.h == 267);
    const auto saved = doc.thumbnail();
    assert(saved.catalogCount == 6);
    assert(scwrite::embedThumbnail(saved.file).file == saved.file);
    const auto after = scwrite::parse(saved.file);
    for (size_t i = 0; i < doc.resources.size(); i++)
        if (doc.resources[i].type() != "rsmp") {
            const auto& r = doc.resources[i];
            auto found = std::find_if(after.begin(), after.end(), [&](const scwrite::Resource& v) {
                return r.type() == v.type() && r.id() == v.id();
            });
            assert(found != after.end());
            if (scwrite::catalog(r)) {
                auto image = scpreview::decode(found->data);
                assert(image.w == 37 && image.h == 37);
            } else
                assert(found->header == r.header && found->data == r.data);
        }
    sc::Iff written(saved.file);
    for (int state = 0; state < 4; state++) {
        assert(states[state].index == state);
        auto actual = sc::objectParts(iff, 16808, state);
        assert(actual.size() == 4);
        // Reference: the four known visible OBJD sections, in source order.
        std::vector<sc::ObjectPart> reference = {{uint16_t(300 + state), 0, 3, 0, 0},
                                                 {uint16_t(400 + state), 0, 2, 404, 2},
                                                 {uint16_t(200 + state), 0, 4, 0, 0},
                                                 {uint16_t(500 + state), 0, 1, 406, 2}};
        for (int z = 1; z <= 3; z++)
            for (int d : {1, 4, 16, 64}) {
                auto image = sc::renderDirection(iff, actual, d, z);
                auto bmp = sc::nativeBitmap(image);
                assert(bmp == sc::nativeBitmap(sc::renderDirection(iff, reference, d, z)));
                assert(bmp == sc::nativeBitmap(sc::renderDirection(
                                  written, sc::objectParts(written, 16808, state), d, z)));
                const int widths[] = {78, 156, 312}, tall[] = {98, 195, 388},
                          shorter[] = {68, 134, 267};
                assert(image.w == widths[z - 1] &&
                       image.h == ((d == 1 || d == 64) ? tall[z - 1] : shorter[z - 1]));
                if (!out.empty())
                    save(out / ("stairs-s" + std::to_string(state) + "-z" + std::to_string(z) +
                                "-d" + std::to_string(d) + ".bmp"),
                         bmp);
            }
    }
    sccatalog::Changes changes;
    changes.words[sccatalog::Price] = uint16_t(doc.value(16808, sccatalog::Price) ^ 1);
    changes.words[sccatalog::Room] = uint16_t(doc.value(16808, sccatalog::Room) ^ 1);
    const auto edited = doc.edit(16808, changes);
    sccatalog::Document check(edited);
    assert(check.value(16808, sccatalog::Price) == changes.words[sccatalog::Price]);
    assert(check.value(16808, sccatalog::Room) == changes.words[sccatalog::Room]);
    assert(sc::nativeBitmap(scpreview::image(check, 16808)) == sc::nativeBitmap(preview));
    if (!out.empty()) {
        save(out / "stairs-with-thumbnails.iff", saved.file);
        save(out / "stairs-edited.iff", edited);
    }
    assert(load(path) == original);
    puts("PASS: four visible sections and five nonvisual pads/stubs; 48 transparent dynamic frames "
         "verified");
    puts("PASS: all 48 stored-state/rotation/zoom views match explicit four-section reference "
         "before and after thumbnail save");
    puts("PASS: six catalog BMPs embedded, other resources unchanged; category/price round trip; "
         "original IFF unchanged");
}
