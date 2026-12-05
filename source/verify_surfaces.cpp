/* SPDX-License-Identifier: MPL-2.0 */
#include "surfaces.hpp"
#include "image_export.hpp"
#include "sha256.hpp"
#include "file_organization.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
namespace fs = std::filesystem;
using sc::Bytes;
template <class F> static void fails(F f) {
    bool failed = false;
    try {
        f();
    } catch (const std::exception&) {
        failed = true;
    }
    assert(failed);
}
static Bytes read(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    assert(f);
    return Bytes((std::istreambuf_iterator<char>(f)), {});
}
static void write(const fs::path& p, const Bytes& b) {
    std::ofstream f(p, std::ios::binary);
    f.write((const char*)b.data(), std::streamsize(b.size()));
    assert(f.good());
}
static Bytes file(const std::vector<scwrite::Resource>& r) {
    Bytes b(64);
    memcpy(b.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 33);
    for (auto& c : r)
        scwrite::append(b, c);
    return b;
}
static scwrite::Resource strings(int16_t format = -3) {
    auto r = scwrite::newResource("STR#", 0, 16, "Surface catalog");
    Bytes seed;
    scwrite::le(seed, uint16_t(format), 2);
    scwrite::le(seed, 0, 2);
    sccatalog::StringTable t(seed);
    for (uint8_t l : {1, 3}) {
        if (format != -3 && l == 3)
            continue;
        t.records.push_back({l, l == 1 ? "Original wall" : "Mur original", "Name comment"});
        t.records.push_back({l, l == 1 ? " +00015 " : "21", "Price comment"});
        t.records.push_back(
            {l, l == 1 ? "Original description" : "Description francaise", "Description comment"});
        t.records.push_back({l, "Unknown extra value", "Extra comment"});
    }
    t.tail = {0xa1, 0xb2, 0};
    r.data = t.bytes();
    return r;
}
static scwrite::Resource palette(uint32_t version = 1) {
    auto p = scwrite::newResource("PALT", 0, 16, "Palette");
    scwrite::le(p.data, version);
    scwrite::le(p.data, 4);
    p.data.resize(16);
    p.data.insert(p.data.end(), {0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0, 255});
    return p;
}
static scwrite::Resource legacy(uint16_t id, uint32_t version = 504, bool big = false) {
    auto r = scwrite::newResource("SPR#", id, 16, "Wall pixels");
    auto put = [&](Bytes& b, uint32_t v, int n) {
        if (big)
            for (int i = n - 1; i >= 0; i--)
                b.push_back(uint8_t(v >> (8 * i)));
        else
            scwrite::le(b, v, n);
    };
    put(r.data, version, 4);
    put(r.data, 3, 4);
    put(r.data, 0, 4);
    std::vector<Bytes> frames;
    for (int i = 0; i < 3; i++) {
        Bytes b;
        put(b, 0, 4);
        put(b, 2, 2);
        put(b, 3, 2);
        b.insert(b.end(), {0, 0, 4, 8, 3, 3, 1, 2, 3, 0, 9, 1, 5, 0});
        frames.push_back(b);
    }
    if (version != 1001) {
        uint32_t p = 24;
        for (auto& b : frames) {
            put(r.data, p, 4);
            p += uint32_t(b.size());
        }
        for (auto& b : frames)
            r.data.insert(r.data.end(), b.begin(), b.end());
    } else
        for (auto& b : frames) {
            put(r.data, 1001, 4);
            put(r.data, uint32_t(b.size()), 4);
            r.data.insert(r.data.end(), b.begin(), b.end());
        }
    return r;
}
static scwrite::Resource modern(uint16_t id) {
    auto r = scwrite::newResource("SPR2", id, 16, "Floor pixels");
    scwrite::le(r.data, 1000);
    scwrite::le(r.data, 1);
    scwrite::le(r.data, 0);
    scwrite::le(r.data, 16);
    scwrite::le(r.data, 3, 2);
    scwrite::le(r.data, 2, 2);
    scwrite::le(r.data, 1);
    r.data.resize(32);
    scwrite::le(r.data, 8, 2);
    scwrite::le(r.data, 0xc003, 2);
    r.data.insert(r.data.end(), {1, 2, 3, 0});
    scwrite::le(r.data, 0x8001, 2);
    scwrite::le(r.data, 0xa000, 2);
    return r;
}
static Bytes wall(int16_t format = -3, uint32_t version = 504, bool big = false, uint32_t pal = 1) {
    auto extra = scwrite::newResource("ZZZZ", 77, 3, "Preserve opaque bytes");
    extra.data = {0, 1, 2, 255};
    auto opaque = scwrite::newResource("XXXX", 0, 0, "");
    opaque.data = {1, 2};
    return file({strings(format),
                 palette(pal),
                 legacy(1, version, big),
                 legacy(1793, version, big),
                 legacy(2049, version, big),
                 extra,
                 opaque,
                 opaque});
}
static void checkPixels(const sc::Image& i) {
    assert(i.w == 3 && i.h == 2);
    assert(i.px[0].r == 255 && i.px[1].g == 255 && i.px[2].b == 255);
    for (size_t n = 3; n < 6; n++)
        assert(i.px[n].a == 0);
}
static Bytes pixels(const sc::Image& im) {
    Bytes b;
    for (auto p : im.px)
        b.insert(b.end(), {p.r, p.g, p.b, p.a});
    return b;
}
struct FakeMove {
    scmanage::Snapshot current;
    Bytes destination;
    bool occupied = false, backed = false, moved = false, staleAfterBackup = false,
         lateDestination = false, wrongCopy = false, keepSource = false;
    scmanage::Snapshot source() {
        return current;
    }
    bool destinationMissing() {
        return !occupied;
    }
    void backup(const Bytes& b) {
        assert(b == current.bytes);
        backed = true;
        if (staleAfterBackup)
            current.stamp.modified++;
        if (lateDestination)
            occupied = true;
    }
    void move() {
        assert(backed && !occupied);
        moved = true;
        occupied = true;
        destination = current.bytes;
        if (wrongCopy)
            destination.push_back(7);
        if (!keepSource)
            current.exists = false;
    }
    Bytes destinationBytes() {
        return destination;
    }
    bool sourceMissing() {
        return !current.exists;
    }
};
int main(int argc, char** argv) {
    using sccontent::Kind;
    for (auto version : {504u, 1000u, 1001u})
        for (bool big : {false, true})
            for (uint32_t pal : {0u, 1u}) {
                auto b = wall(-3, version, big, pal);
                scsurface::Document d(b, Kind::Walls);
                assert(d.frames().size() == 9 && d.preferredFrame().index == 2 &&
                       d.preferredFrame().zoom == 3);
                for (auto f : d.frames())
                    checkPixels(d.image(f));
            }
    auto b = wall();
    scsurface::Document doc(b, Kind::Walls);
    assert(doc.languages() == std::vector<uint8_t>({1, 3}));
    assert(doc.catalog(1).cost == 15 && doc.catalog(3).cost == 21);
    assert(doc.edit({}) == b);
    for (int16_t format : {0, -1, -2, -3}) {
        auto bytes = wall(format);
        scsurface::Document d(bytes, Kind::Walls);
        auto c = d.catalog(1);
        auto same = d.edit({c});
        assert(same == bytes);
        c.name = "New wall";
        c.description = std::string(format == 0 ? 250 : 1024, 'x');
        auto edited = d.edit({c});
        scsurface::Document after(edited, Kind::Walls);
        assert(after.catalog(1).name == c.name && after.catalog(1).description == c.description);
        auto beforeTable = d.strings(), afterTable = after.strings();
        assert(beforeTable.format == afterTable.format && beforeTable.tail == afterTable.tail);
        for (size_t i = 0; i < beforeTable.records.size(); i++) {
            auto a = beforeTable.records[i], z = afterTable.records[i];
            assert(a.language == z.language && a.comment == z.comment);
            if (i != 0 && i != 2)
                assert(a.value == z.value);
        }
        for (size_t i = 0; i < d.resources.size(); i++)
            if (d.resources[i].type() != "STR#")
                assert(d.resources[i].data == after.resources[i].data);
        if (format == 0) {
            c.description = std::string(256, 'x');
            fails([&] { d.edit({c}); });
        }
    }
    auto changed = doc.catalog(3);
    changed.cost = 123;
    auto edited = doc.edit({changed});
    scsurface::Document after(edited, Kind::Walls);
    assert(after.catalog(1).cost == 15 && after.catalog(3).cost == 123);
    changed.language = 255;
    fails([&] { doc.edit({changed}); });
    changed = doc.catalog(1);
    fails([&] { doc.edit({changed, changed}); });
    changed.name = "embedded";
    changed.name.push_back(0);
    fails([&] { doc.edit({changed}); });
    assert(scsurface::price("2147483647") == 2147483647 && scsurface::price(" +0000 ") == 0);
    for (auto p : {"-1", "", "+", "1.5", "2147483648", "99999999999999999999", "12x"})
        fails([&] { scsurface::price(p); });
    auto floor = file({strings(), palette(0), modern(1), modern(257), modern(513)});
    scsurface::Document fd(floor, Kind::Floors);
    assert(fd.frames().size() == 3 && fd.preferredFrame().index == 0);
    for (auto f : fd.frames())
        checkPixels(fd.image(f));
    auto missing = file({palette(), legacy(2049)});
    scsurface::Document noCatalog(missing, Kind::Walls);
    checkPixels(noCatalog.image());
    fails([&] { noCatalog.languages(); });
    fails([&] { noCatalog.edit({doc.catalog(1)}); });
    auto object = scwrite::newResource("OBJD", 1, 0, "");
    fails([&] { scsurface::Document d(file({object}), Kind::Walls); });
    fails([&] { scsurface::Document d(b, Kind::Objects); });
    auto bad = legacy(2049);
    bad.data[12] = 0;
    fails([&] {
        scsurface::Document d(file({strings(), palette(), bad}), Kind::Walls);
        d.image();
    });
    bad = legacy(2049);
    auto p = scsurface::Legacy(bad.data).frames.front().begin;
    bad.data[p + 8 + 2 + 1] = 255;
    fails([&] {
        scsurface::Document d(file({strings(), palette(), bad}), Kind::Walls);
        d.image(d.frames().front());
    });
    for (auto n : {L"",
                   L".",
                   L"..",
                   L"CON",
                   L"con.txt",
                   L"NUL",
                   L"COM1",
                   L"LPT9.test",
                   L"path/name",
                   L"path\\name",
                   L"trailing.",
                   L"trailing ",
                   L"ads:name",
                   L"bad?"})
        assert(!sccontent::folderName(n));
    for (auto n : {L"Walls", L"New set", L"中文", L"COM10", L"floor.set"})
        assert(sccontent::folderName(n));
    assert(sccontent::matches("UPPER.WLL", Kind::Walls) &&
           sccontent::matches("a.FLR", Kind::Floors) &&
           !sccontent::matches("a.wll.bak", Kind::Walls));
    scorganize::Review review{L"C:\\a.wll", L"C:\\set\\a.wll", {true, {1, 2, 3, 4, 0}, b}};
    FakeMove ok;
    ok.current = review.before;
    scorganize::move(review, ok);
    assert(ok.backed && ok.moved && !ok.current.exists && ok.destination == b);
    for (int mode = 0; mode < 6; mode++) {
        FakeMove f;
        f.current = review.before;
        if (mode == 0)
            f.occupied = true;
        if (mode == 1)
            f.current.stamp.index++;
        if (mode == 2)
            f.staleAfterBackup = true;
        if (mode == 3)
            f.lateDestination = true;
        if (mode == 4)
            f.wrongCopy = true;
        if (mode == 5)
            f.keepSource = true;
        fails([&] { scorganize::move(review, f); });
        if (mode < 4)
            assert(!f.moved);
    }
    puts("PASS: wall SPR# 504/1000/1001, both byte orders, palette 0/1, floor SPR2 and known "
         "pixels");
    puts("PASS: localized surface edits preserve other translations, original price spelling, "
         "comments, extra strings, tails, opaque chunks and images; invalid/oversized inputs "
         "refused");
    puts("PASS: reviewed moves require an unchanged source and absent destination, back up before "
         "moving, and detect changed/colliding/partial outcomes; Windows folder names checked");
    if (argc == 3) {
        fs::path root = fs::u8path(argv[1]), out = fs::u8path(argv[2]);
        fs::create_directories(out);
        size_t files = 0, views = 0, badFiles = 0, samples = 0, editedSamples[2] = {0, 0};
        std::ofstream manifest(out / "samples.tsv");
        std::vector<fs::path> paths;
        for (auto& e : fs::directory_iterator(root))
            if (e.is_regular_file() &&
                (sccontent::matches(e.path().filename().u8string(), Kind::Walls) ||
                 sccontent::matches(e.path().filename().u8string(), Kind::Floors)))
                paths.push_back(e.path());
        std::sort(paths.begin(), paths.end());
        for (auto& path : paths) {
            auto original = read(path);
            auto hash = scsha256::digest(original);
            Kind kind = sccontent::matches(path.filename().u8string(), Kind::Walls) ? Kind::Walls
                                                                                    : Kind::Floors;
            std::unique_ptr<scsurface::Document> d;
            try {
                d = std::make_unique<scsurface::Document>(original, kind);
            } catch (const std::exception& e) {
                assert(path.filename() == "marbletilewhite.flr");
                assert(std::string(e.what()) == "Invalid IFF resource length");
                badFiles++;
                continue;
            }
            auto c = d->catalog(d->preferredLanguage());
            c.name += " [catalog test]";
            c.description += std::string(1024, 'x');
            c.cost += 1;
            auto output = d->edit({c});
            scsurface::Document saved(output, kind);
            assert(saved.catalog(c.language).name == c.name &&
                   saved.catalog(c.language).description == c.description &&
                   saved.catalog(c.language).cost == c.cost);
            auto old = d->strings(), next = saved.strings();
            for (size_t i = 0; i < old.records.size(); i++)
                if ((old.records[i].language ? old.records[i].language : 1) != c.language)
                    assert(old.records[i].value == next.records[i].value &&
                           old.records[i].comment == next.records[i].comment);
            for (auto f : d->frames()) {
                auto im = d->image(f), check = saved.image(f);
                auto rgba = pixels(im);
                assert(im.w == check.w && im.h == check.h && rgba == pixels(check));
                views++;
                if (samples < 24 && (files < 4 || (kind == Kind::Walls && f.zoom == 3))) {
                    auto stem = "sample-" + std::to_string(samples++);
                    write(out / (stem + ".png"),
                          scimageexport::encode(im, scimageexport::Format::Png));
                    write(out / (stem + ".bmp"),
                          scimageexport::encode(im, scimageexport::Format::Bmp));
                    write(out / (stem + ".rgba"), rgba);
                    manifest << stem << '\t' << im.w << '\t' << im.h << '\n';
                }
            }
            int k = kind == Kind::Walls ? 0 : 1;
            if (editedSamples[k] < 2) {
                auto suffix = std::string(k ? "floor-" : "wall-") +
                              std::to_string(editedSamples[k]++) + sccontent::extension(kind);
                write(out / ("edited-" + suffix), output);
                write(out / ("source-" + suffix), original);
            }
            assert(scsha256::digest(read(path)) == hash);
            files++;
        }
        assert(files == 1360 && badFiles == 1 && samples == 24);
        std::cout << "PASS: " << files << " real wall/floor catalogs edited in memory; " << views
                  << " stored views pixel-identical; one truncated source refused; all originals "
                     "unchanged\n";
    }
}
