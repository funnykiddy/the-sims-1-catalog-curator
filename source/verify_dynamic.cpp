/* SPDX-License-Identifier: MPL-2.0 */
#include "previews.hpp"
#include "dynamic_test_data.hpp"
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
using namespace dynamic_test;
static void previewChecks(const Bytes& visible) {
    sc::Iff iff(visible);
    sc::Layers layers;
    auto parts = sc::objectParts(iff, 1, 0, -1, &layers);
    assert(layers.size() == 1 && layers.at({0, 6000}));
    bool embedded = true, estimated = false;
    scpreview::image(sccatalog::Document(visible), 1, &embedded, &estimated);
    assert(!embedded && estimated);
    auto resources = scwrite::parse(visible);
    auto extra = scwrite::newResource("SPR2", 6001, 16, "Another layer");
    extra.data = sprite(false);
    resources.push_back(extra);
    for (auto& r : resources) {
        if (r.type() == "OBJD") {
            sccatalog::put(r.data, 130, 2);
            sccatalog::put(r.data, sccatalog::Strings, 2000);
        }
        if (r.type() == "DGRP" && r.id() == 100)
            r.data = group(2);
        if (r.type() == "SPR2" && r.id() == 1000)
            r.data = sprite(true);
    }
    // The base is empty. With competing layers the user needs to pick one.
    sc::Iff competing(scwrite::rebuild(visible, resources));
    parts = sc::objectParts(competing, 1, 0, -1, &layers);
    assert(layers.size() == 2 && !layers.at({0, 6000}) && !layers.at({0, 6001}));
    fails([&] { sc::firstView(competing, parts, &layers); });
    layers.at({0, 6001}) = true;
    for (int d : {1, 4, 16, 64})
        for (int z : {1, 2, 3})
            assert(sc::renderDirection(competing, parts, d, z, &layers).px.front().r == 255);
    sc::automaticLayers(layers);
    assert(!layers.at({0, 6001}));
    sc::objectParts(competing, 1, 1, -1, &layers);
    assert(layers.size() == 1 && layers.at({0, 6000}));
    sc::Layers shared{{{0, 12}, false}, {{1, 12}, false}, {{1, 13}, false}};
    sc::automaticLayers(shared);
    assert(shared.at({0, 12}) && !shared.at({1, 12}) && !shared.at({1, 13}));

    auto other = scwrite::newResource("BMP_", 2001, 16, "Catalog");
    auto match = scwrite::newResource("BMP_", 2000, 16, "Catalog");
    other.data = sc::bitmap(sc::Image(1, 1), 32, false);
    match.data = sc::bitmap(sc::Image(1, 1), 37, false);
    resources.push_back(other);
    resources.push_back(match);
    auto file = scwrite::rebuild(visible, resources);
    sccatalog::Document doc(file);
    assert(scpreview::image(doc, 1, &embedded, &estimated).w == 37);
    assert(embedded && !estimated && doc.original == file);
    fails([&] { doc.thumbnail(); });
    auto second = scwrite::newResource("OBJD", 2, 16, "Second");
    second.data = doc.definition(1);
    sccatalog::put(second.data, sccatalog::Strings, 2001);
    resources.push_back(second);
    sccatalog::Document multi(scwrite::rebuild(visible, resources));
    assert(scpreview::image(multi, 2).w == 32);
    assert(scpreview::image(multi, 1).w == 37);
    sccatalog::put(resources.back().data, sccatalog::Strings, 2002);
    sccatalog::Document missing(scwrite::rebuild(visible, resources));
    assert(!scpreview::catalogImage(missing, 2));
    resources.pop_back();
    resources.back().data.clear();
    sccatalog::Document broken(scwrite::rebuild(visible, resources));
    assert(!scpreview::catalogImage(broken, 1));
    puts("PASS: per-tile layer choices, manual visibility and matching catalog images");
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
    previewChecks(visible);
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

    sc::Layers layers;
    fails([&] {
        sc::objectParts(sc::Iff(scwrite::rebuild(original, resources)), 1, 0, -1, &layers);
    });
    // 0x0 placeholders occur alongside real pillows. The optional preview
    // path must never turn arbitrary damaged frames into invisible layers.
    auto marker = sprite(true);
    marker.resize(16);
    for (auto n : {0, 0, 7, 0, 0xa3a3, 0, 0, 0, 0xa000})
        scwrite::le(marker, n, 2);
    auto placeholders = scwrite::parse(original);
    for (auto& r : placeholders)
        if (r.type() == "SPR2" && r.id() == 6000)
            r.data = marker;
    auto withMarker = scwrite::rebuild(original, placeholders);
    sc::Iff markerIff(withMarker);
    auto marked = sc::objectParts(markerIff, 1, 0, -1, &layers);
    assert(layers.empty() && sc::firstView(markerIff, marked, &layers).w == 1);
    fails([&] { scwrite::embedThumbnail(withMarker); });
    for (size_t bad : {16u, 18u, 32u, 33u}) {
        auto damaged = placeholders;
        for (auto& r : damaged)
            if (r.type() == "SPR2" && r.id() == 6000)
                r.data[bad] ^= 1;
        fails([&] {
            sc::objectParts(sc::Iff(scwrite::rebuild(original, damaged)), 1, 0, -1, &layers);
        });
    }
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
         "thumbnail writes still reject visible dynamic layers and malformed sprites");
    puts("PASS: stored states are enumerated from complete tile graphics; out-of-range states "
         "cannot be selected");
}
static void magicBed(const char* path) {
    FILE* f = fopen(path, "rb");
    auto bytes = sc::readFile(f);
    fclose(f);
    sccatalog::Document doc(bytes);
    assert(doc.objects.size() == 1);
    auto id = doc.objects.front().id;
    assert(doc.value(id, sccatalog::Strings) == 2000);
    sc::Iff iff(bytes);
    bool embedded = false;
    auto preview = scpreview::image(doc, id, &embedded);
    assert(embedded);
    auto match = iff.get("BMP_", 2000), other = iff.get("BMP_", 2001);
    assert(match && other);
    assert(sc::nativeBitmap(preview) == sc::nativeBitmap(scpreview::decode(*match)));
    assert(sc::nativeBitmap(preview) != sc::nativeBitmap(scpreview::decode(*other)));
    auto states = sc::storedStates(iff, id);
    assert(states.size() == 4);
    for (const auto& state : states) {
        sc::Layers layers;
        auto parts = sc::objectParts(iff, id, state.index, -1, &layers);
        assert(parts.size() == 6 && layers.size() == 2);
        for (const auto& layer : layers)
            assert(layer.second);
        auto hidden = layers;
        for (auto& layer : hidden)
            layer.second = false;
        bool changed = false;
        for (int d : {1, 4, 16, 64})
            for (int z : {1, 2, 3}) {
                auto full = sc::renderDirection(iff, parts, d, z, &layers);
                auto base = sc::renderDirection(iff, parts, d, z, &hidden);
                assert(full.w > 0 && full.h > 0);
                changed |= sc::nativeBitmap(full) != sc::nativeBitmap(base);
            }
        assert(changed);
    }
    fails([&] { doc.thumbnail(); });
    f = fopen(path, "rb");
    assert(sc::readFile(f) == bytes);
    fclose(f);
    puts("PASS: canopy bed catalog match, 48 views, independent layer visibility and protected "
         "source");
}
int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--magic-bed") {
        magicBed(argv[2]);
        return 0;
    }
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
