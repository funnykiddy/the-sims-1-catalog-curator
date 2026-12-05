/* SPDX-License-Identifier: MPL-2.0
 * Missing active definitions and multi-storey portal graphics. Input files
 * are read only; optional outputs are disposable regression artifacts.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "graphics_only.hpp"
#include "image_export.hpp"
#include "sha256.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <functional>
namespace fs = std::filesystem;
using sc::Bytes;
static void fails(const std::function<void()>& fn) {
    bool bad = false;
    try {
        fn();
    } catch (const std::exception&) {
        bad = true;
    }
    assert(bad);
}
static Bytes load(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    assert(f);
    return Bytes((std::istreambuf_iterator<char>(f)), {});
}
static void save(const fs::path& p, const Bytes& b) {
    std::ofstream f(p, std::ios::binary);
    f.write((const char*)b.data(), std::streamsize(b.size()));
    assert(f.good());
}
static Bytes header() {
    Bytes b(64);
    memcpy(b.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    return b;
}
static scwrite::Resource
definition(int id, int graphic, int count, int sub, int level, int type = 8, int table = 0x81) {
    auto r = scwrite::newResource("OBJD", uint16_t(id), 16, "Test portal");
    r.data.resize(216);
    r.data[0] = 138;
    for (auto p : std::vector<std::pair<size_t, int>>{
             {6, graphic}, {8, count}, {14, table}, {18, type}, {20, 1}, {22, sub}, {112, level}})
        sccatalog::put(r.data, p.first, uint16_t(p.second));
    return r;
}
static scwrite::Resource group(int id) {
    auto r = scwrite::newResource("DGRP", uint16_t(id), 16, "Stored group");
    scwrite::le(r.data, 20004, 2);
    scwrite::le(r.data, 12);
    for (int z = 1; z <= 3; z++)
        for (int d : {1, 4, 16, 64}) {
            for (int v : {d, z, 0})
                scwrite::le(r.data, v);
        }
    return r;
}
static void synthetic() {
    auto r = std::vector<scwrite::Resource>{definition(1, 100, 2, -1, 0),
                                            definition(2, 100, 2, 1, 0),
                                            definition(3, 200, 1, 1, 1),
                                            definition(4, 0, 6, 0, 0, 8, 0xffff),
                                            definition(5, 0, 6, 0, 1, 8, 0xffff),
                                            group(100),
                                            group(101),
                                            group(200)};
    auto bytes = scwrite::rebuild(header(), r);
    sc::Iff iff(bytes);
    assert(sc::objectLevels(iff, 1) == std::vector<uint16_t>({0, 1}));
    auto lower = sc::definitionParts(iff, 1, 1);
    assert(lower.size() == 1 && lower[0].graphic == 101 && lower[0].level == 0);
    auto upper = sc::definitionParts(iff, 1, 0, 1);
    assert(upper.size() == 1 && upper[0].graphic == 200 && upper[0].level == 1);
    assert(sc::storedStates(iff, 1).size() == 2 && sc::storedStates(iff, 1, 1).size() == 1);
    fails([&] { sc::definitionParts(iff, 1, 1, 1); });
    fails([&] { sc::definitionParts(iff, 1, 0, 2); });
    for (int kind = 0; kind < 4; kind++) {
        auto changed = r;
        if (kind == 0)
            sccatalog::put(changed[3].data, 18, 4);
        if (kind == 1)
            sccatalog::put(changed[3].data, 14, 0x81);
        if (kind == 2)
            sccatalog::put(changed[3].data, 130, 1);
        if (kind == 3)
            sccatalog::put(changed[3].data, 6, 999);
        sc::Iff missing(scwrite::rebuild(header(), changed));
        fails([&] { sc::renderDirection(missing, sc::objectParts(missing, 1), 4, 3); });
    }
    auto actualZero = r;
    actualZero.push_back(group(0));
    sc::Iff zero(scwrite::rebuild(header(), actualZero));
    assert(sc::definitionParts(zero, 1).size() == 2);
    assert(!scgraphics::eligible(bytes));
    fails([&] { scgraphics::Document d(bytes); });
    auto raw = scwrite::rebuild(header(), {group(1100)});
    assert(scgraphics::eligible(raw));
    scgraphics::Document rawDoc(raw);
    assert(rawDoc.states.size() == 1 && rawDoc.states[0].index == 1100);
    fails([&] { sccatalog::Document d(raw); });
    fails([&] { scwrite::embedThumbnail(raw); });
    auto inactive = scwrite::newResource("XXXX", 17, 4, "Inactive definition");
    inactive.data = r[0].data;
    auto withInactive = scwrite::rebuild(header(), {group(1100), inactive});
    assert(scgraphics::eligible(withInactive) &&
           scgraphics::Document(withInactive).states.size() == 1);
    fails([&] { sccatalog::Document d(withInactive); });
    auto unsupported = scwrite::newResource("OBJD", 18, 16, "Unsupported active definition");
    unsupported.data = {0xff};
    auto protectedFile = scwrite::rebuild(header(), {group(1100), unsupported});
    assert(!scgraphics::eligible(protectedFile));
    fails([&] { scgraphics::Document d(protectedFile); });
    puts("PASS: noninteractive portal pads with copied graphic counts are skipped; real DGRP 0, "
         "other types, declared real graphics and dynamic layers remain checked");
    puts("PASS: storeys have separate state ranges and parts; no synthetic vertical placement or "
         "overlapping floors");
    puts("PASS: graphics-only viewing requires no active OBJD, preserves inactive resources and "
         "cannot use catalog editing/thumbnail-writing APIs");
}
static Bytes rgba(const sc::Image& im) {
    Bytes b;
    b.reserve(im.px.size() * 4);
    for (auto p : im.px)
        b.insert(b.end(), {p.r, p.g, p.b, p.a});
    return b;
}
int main(int argc, char** argv) {
    synthetic();
    if (argc != 3)
        return 0;
    fs::path source = fs::u8path(argv[1]), out = fs::u8path(argv[2]);
    fs::create_directories(out);
    auto santa = load(source / "tso_christmas_santa.iff"),
         elevator = load(source / "ssw_elevator_aqTSO-Hotel.iff");
    auto santaHash = scsha256::digest(santa), elevatorHash = scsha256::digest(elevator);
    assert(santaHash == "9f91cc39a510bc094310369e5792247e24b78a56c3befd69863b8a604caf01a0" &&
           elevatorHash == "635acc3aecb1d3fa79a09986621c91ab499fd92478af6c8a0cf033c80c2ec19f");
    scgraphics::Document graphics(santa);
    assert(graphics.states.size() == 1 && graphics.states[0].index == 1100);
    assert(scgraphics::eligible(santa));
    fails([&] { sccatalog::Document d(santa); });
    fails([&] { scwrite::embedThumbnail(santa); });
    auto strings = graphics.strings();
    assert(!strings.records.empty());
    bool embedded = true;
    auto thumbnail = graphics.thumbnail(&embedded);
    assert(!embedded && thumbnail.w == 50 && thumbnail.h == 92);
    sccatalog::Document catalog(elevator);
    assert(catalog.objects.size() == 1 && catalog.objects[0].id == 16807);
    sc::Iff iff(elevator);
    assert(sc::objectLevels(iff, 16807) == std::vector<uint16_t>({0, 1}));
    assert(!scgraphics::eligible(elevator));
    auto saved = catalog.thumbnail();
    assert(saved.catalogCount == 1);
    sc::Iff written(saved.file);
    assert(sc::objectLevels(written, 16807) == std::vector<uint16_t>({0, 1}));
    auto before = scwrite::parse(elevator), after = scwrite::parse(saved.file);
    for (size_t i = 0; i < before.size(); i++)
        if (before[i].type() != "rsmp" && !scwrite::catalog(before[i])) {
            auto r = std::find_if(after.begin(), after.end(), [&](const auto& r) {
                return r.type() == before[i].type() && r.id() == before[i].id();
            });
            assert(r != after.end() && r->header == before[i].header && r->data == before[i].data);
        }
    save(out / "elevator-thumbnail.iff", saved.file);
    std::ofstream manifest(out / "images.tsv");
    size_t total = 0;
    auto emit = [&](const std::string& name, const sc::Image& im) {
        save(out / (name + ".png"), scimageexport::encode(im, scimageexport::Format::Png));
        save(out / (name + ".bmp"), scimageexport::encode(im, scimageexport::Format::Bmp));
        save(out / (name + ".rgba"), rgba(im));
        manifest << name << '\t' << im.w << '\t' << im.h << '\n';
        total++;
    };
    for (int level : {0, 1}) {
        auto states = sc::storedStates(iff, 16807, level);
        assert(states.size() == 6);
        for (auto state : states) {
            auto parts = sc::objectParts(iff, 16807, state.index, level);
            assert(parts.size() == 1 && parts[0].level == level &&
                   parts[0].graphic == 100 + state.index && parts[0].x == 0 && parts[0].y == 1);
            std::vector<sc::ObjectPart> reference = {{uint16_t(100 + state.index),
                                                      0,
                                                      1,
                                                      level ? uint16_t(200) : uint16_t(0),
                                                      0,
                                                      6,
                                                      uint16_t(level)}};
            for (int z : {1, 2, 3})
                for (int d : {1, 4, 16, 64}) {
                    auto im = sc::renderDirection(iff, parts, d, z),
                         expected = sc::renderDirection(iff, reference, d, z);
                    assert(rgba(im) == rgba(expected) && im.w == expected.w && im.h == expected.h);
                    assert(
                        rgba(im) ==
                        rgba(sc::renderDirection(
                            written, sc::objectParts(written, 16807, state.index, level), d, z)));
                    emit("elevator-l" + std::to_string(level) + "-s" + std::to_string(state.index) +
                             "-z" + std::to_string(z) + "-d" + std::to_string(d),
                         im);
                }
        }
    }
    for (int z : {1, 2, 3})
        for (int d : {1, 4, 16, 64}) {
            auto im =
                sc::renderDirection(graphics.iff, scgraphics::parts(graphics.iff, 1100), d, z);
            emit("santa-z" + std::to_string(z) + "-d" + std::to_string(d), im);
        }
    assert(total == 156);
    assert(scsha256::digest(load(source / "tso_christmas_santa.iff")) == santaHash &&
           scsha256::digest(load(source / "ssw_elevator_aqTSO-Hotel.iff")) == elevatorHash);
    printf("PASS: %zu fixture views, two elevator storeys / six states, Santa graphics-only "
           "preview and safe elevator thumbnail save; originals unchanged\n",
           total);
}
