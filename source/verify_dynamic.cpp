/* SPDX-License-Identifier: MPL-2.0 */
#include "catalog.hpp"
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
static Bytes sprite(bool empty) {
    Bytes out;
    scwrite::le(out, 1000);
    scwrite::le(out, 1);
    scwrite::le(out, 7);
    scwrite::le(out, 16);
    scwrite::le(out, 1, 2);
    scwrite::le(out, 1, 2);
    scwrite::le(out, 1);
    scwrite::le(out, 7, 2);
    scwrite::le(out, 0, 2);
    scwrite::le(out, 0, 2);
    scwrite::le(out, 0, 2);
    if (empty)
        scwrite::le(out, 2, 2);
    else {
        scwrite::le(out, 6, 2);
        scwrite::le(out, 0xc001, 2);
        out.push_back(1);
        out.push_back(0);
    }
    scwrite::le(out, 0xa000, 2);
    return out;
}
static Bytes group(bool dynamic = true) {
    Bytes b;
    scwrite::le(b, 20004, 2);
    scwrite::le(b, 12);
    for (int z = 1; z <= 3; z++)
        for (int dir : {1, 4, 16, 64}) {
            scwrite::le(b, dir);
            scwrite::le(b, z);
            scwrite::le(b, dynamic ? 2 : 1);
            for (int i = 0; i < (dynamic ? 2 : 1); i++) {
                scwrite::le(b, i ? 6000 : 1000);
                scwrite::le(b, 0);
                for (int n = 0; n < 6; n++)
                    scwrite::le(b, 0);
            }
        }
    return b;
}
static Bytes sample() {
    Bytes h(64, 0);
    memcpy(h.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    auto obj = scwrite::newResource("OBJD", 1, 16, "Test");
    obj.data.resize(216);
    obj.data[0] = 138;
    sccatalog::put(obj.data, 6, 100);
    sccatalog::put(obj.data, 8, 2);
    sccatalog::put(obj.data, 128, 6000);
    sccatalog::put(obj.data, 130, 1);
    auto pal = scwrite::newResource("PALT", 7, 16, "");
    scwrite::le(pal.data, 1);
    scwrite::le(pal.data, 2);
    scwrite::le(pal.data, 0);
    scwrite::le(pal.data, 0);
    pal.data.insert(pal.data.end(), {0, 0, 0, 255, 0, 0});
    auto base = scwrite::newResource("SPR2", 1000, 16, "");
    base.data = sprite(false);
    auto empty = scwrite::newResource("SPR2", 6000, 16, "");
    empty.data = sprite(true);
    auto a = scwrite::newResource("DGRP", 100, 16, "made"),
         b = scwrite::newResource("DGRP", 101, 16, "alternative");
    a.data = group();
    b.data = group();
    return scwrite::rebuild(h, {obj, pal, base, empty, a, b});
}
static void synthetic() {
    auto original = sample();
    sc::Iff iff(original);
    auto states = sc::storedStates(iff);
    assert(states.size() == 2 && states[0].label == "made" && states[1].index == 1);
    auto parts = sc::objectParts(iff);
    for (int z = 1; z <= 3; z++)
        for (int d : {1, 4, 16, 64}) {
            auto im = sc::renderDirection(iff, parts, d, z);
            assert(im.w == 1 && im.h == 1 && im.px[0].r == 255 && im.px[0].a == 255);
        }
    fails([&] { sc::objectParts(iff, -1, -1); });
    fails([&] { sc::objectParts(iff, -1, 2); });
    fails([&] { sc::objectParts(iff, -1, 64); });
    auto resources = scwrite::parse(original);
    for (auto& r : resources)
        if (r.type() == "SPR2" && r.id() == 6000)
            r.data = sprite(false);
    auto visible = scwrite::rebuild(original, resources);
    fails([&] { sc::objectParts(sc::Iff(visible)); });
    fails([&] { scwrite::embedThumbnail(visible); });
    // A dynamic declaration without references must not block static geometry.
    for (auto& r : resources)
        if (r.type() == "DGRP" && r.id() == 100)
            r.data = group(false);
    sc::Iff unused(scwrite::rebuild(original, resources));
    assert(sc::objectParts(unused, -1, 0).size() == 1);
    fails([&] { sc::objectParts(unused, -1, 1); });
    // A malformed would-be-empty frame must be decoded and rejected, never
    // treated as an invisible layer just because it is small.
    resources = scwrite::parse(original);
    for (auto& r : resources)
        if (r.type() == "SPR2" && r.id() == 6000) {
            r.data.resize(32);
            r.data.push_back(0xff);
            r.data.push_back(0xff);
        }
    fails([&] { sc::objectParts(sc::Iff(scwrite::rebuild(original, resources))); });
    resources = scwrite::parse(original);
    for (auto& r : resources)
        if (r.type() == "SPR2" && r.id() == 6000)
            r.data.resize(32);
    fails([&] { sc::objectParts(sc::Iff(scwrite::rebuild(original, resources))); });

    auto indexed = scwrite::newResource("SPR2", 2000, 16, "Two frames");
    scwrite::le(indexed.data, 1001);
    scwrite::le(indexed.data, 7);
    scwrite::le(indexed.data, 2);
    for (bool transparent : {true, false}) {
        auto frame = sprite(transparent);
        scwrite::le(indexed.data, 1001);
        scwrite::le(indexed.data, uint32_t(frame.size() - 16));
        indexed.data.insert(indexed.data.end(), frame.begin() + 16, frame.end());
    }
    resources.push_back(indexed);
    sc::Iff sequential(scwrite::rebuild(original, resources));
    assert(sc::decodeFrame(sequential, 2000, 1).px.front().r == 255);
    assert(sc::decodeFrame(sequential, 2000, 0).px.front().a == 0);
    assert(sc::decodeFrame(sequential, 2000, 0, 0, true).px.empty());
    fails([&] { sc::decodeFrame(sequential, 2000, 1, 0); });
    assert(sc::decodeFrame(sequential, 2000, 1).px.front().r == 255);
    // Keep the next frame in the resource while shortening the first one.
    resources.back().data[16] = 8;
    sc::Iff shortFrame(scwrite::rebuild(original, resources));
    fails([&] { sc::decodeFrame(shortFrame, 2000, 0); });

    puts("PASS: transparent or unused dynamic layers are accepted across all rotations/zooms; "
         "visible dynamic layers and malformed sprites remain rejected");
    puts("PASS: stored states are enumerated from complete tile graphics; out-of-range states "
         "cannot be selected");
}
int main(int argc, char** argv) {
    synthetic();
    if (argc < 2) {
        puts("NOTE: bed-specific checks skipped; pass hsbedtimebed.iff to include them.");
        return 0;
    }
    FILE* f = fopen(argv[1], "rb");
    auto bytes = sc::readFile(f);
    fclose(f);
    sccatalog::Document doc(bytes);
    assert(doc.objects.size() == 1);
    auto primary = doc.objects[0].id;
    sc::Iff iff(bytes);
    assert(primary == 16816);
    for (int id : {6000, 6001, 6002})
        for (int frame = 0; frame < 12; frame++) {
            auto image = sc::decodeFrame(iff, id, frame);
            for (const auto& p : image.px)
                assert(p.a == 0);
        }
    auto states = sc::storedStates(iff, primary);
    assert(states.size() == 4);
    const char* names[] = {"top made", "top sleeping", "top unmade", "top ready"};
    std::vector<Bytes> near;
    if (argc >= 3)
        std::filesystem::create_directories(argv[2]);
    for (size_t state = 0; state < states.size(); state++) {
        assert(states[state].index == int(state) && states[state].label == names[state]);
        auto parts = sc::objectParts(iff, primary, int(state));
        assert(parts.size() == 3);
        for (int z = 1; z <= 3; z++)
            for (int direction : {1, 4, 16, 64}) {
                auto image = sc::renderDirection(iff, parts, direction, z);
                assert(image.w > 0 && image.h > 0);
                auto bmp = sc::nativeBitmap(image);
                // Independently compose the three known stored tile groups. Since
                // all dynamic frames are transparent, no visibility assignment can
                // change this reference image.
                std::vector<sc::ObjectPart> reference = {{uint16_t(2100 + state), 0, 1, 0, 0},
                                                         {uint16_t(2700 + state), 1, 1, 0, 0},
                                                         {uint16_t(2300 + state), 2, 1, 0, 0}};
                assert(bmp == sc::nativeBitmap(sc::renderDirection(iff, reference, direction, z)));
                if (z == 3 && direction == 4) {
                    assert(image.w == 231 && image.h == 262);
                    near.push_back(bmp);
                }
                if (argc >= 3) {
                    auto path = std::filesystem::path(argv[2]) /
                                ("bed-state" + std::to_string(state) + "-z" + std::to_string(z) +
                                 "-d" + std::to_string(direction) + ".bmp");
                    f = fopen(path.string().c_str(), "wb");
                    sc::writeFile(f, bmp);
                    fclose(f);
                }
            }
    }
    assert(near[0] != near[1] && near[0] != near[2] && near[2] == near[3]);
    auto saved = doc.thumbnail();
    assert(saved.catalogCount == 5);
    auto after = scwrite::parse(saved.file);
    for (const auto& resource : doc.resources)
        if (resource.type() != "rsmp" && !scwrite::catalog(resource)) {
            const scwrite::Resource* match = nullptr;
            for (const auto& r : after)
                if (r.type() == resource.type() && r.id() == resource.id())
                    match = &r;
            assert(match && match->header == resource.header && match->data == resource.data);
        }
    assert(scwrite::embedThumbnail(saved.file).file == saved.file);
    if (argc >= 3) {
        auto output = std::filesystem::path(argv[2]) / "bed-with-thumbnails.iff";
        f = fopen(output.string().c_str(), "wb");
        sc::writeFile(f, saved.file);
        fclose(f);
    }
    f = fopen(argv[1], "rb");
    assert(sc::readFile(f) == bytes);
    fclose(f);
    puts("PASS: bed's 36 dynamic frames contain zero visible pixels; all 48 "
         "stored-state/rotation/zoom views match the tile reference");
    puts("PASS: made, sleeping and unmade graphics differ as stored; ready/unmade share visible "
         "graphics in this object");
    puts("PASS: five catalog BMPs can be embedded; all scripts, definitions, sprites, strings and "
         "other resources remain byte-identical; input file unchanged");
}
