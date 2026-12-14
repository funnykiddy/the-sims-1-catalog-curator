/* SPDX-License-Identifier: MPL-2.0 */
#include "surfaces.hpp"
#include "wall_angles.hpp"
#include "floor_views.hpp"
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
static void wallWord(Bytes& bytes, uint32_t value, int length, bool big) {
    if (big)
        for (int i = length - 1; i >= 0; i--)
            bytes.push_back(uint8_t(value >> (8 * i)));
    else
        scwrite::le(bytes, value, length);
}
static scwrite::Resource
legacyFrames(uint16_t id, const std::vector<Bytes>& frames, uint32_t version, bool big) {
    auto r = scwrite::newResource("SPR#", id, 16, "Wall pixels");
    wallWord(r.data, version, 4, big);
    wallWord(r.data, uint32_t(frames.size()), 4, big);
    wallWord(r.data, 0, 4, big);
    if (version != 1001) {
        auto p = uint32_t(12 + 4 * frames.size());
        for (auto& b : frames) {
            wallWord(r.data, p, 4, big);
            p += uint32_t(b.size());
        }
        for (auto& b : frames)
            r.data.insert(r.data.end(), b.begin(), b.end());
    } else
        for (auto& b : frames) {
            wallWord(r.data, 1001, 4, big);
            wallWord(r.data, uint32_t(b.size()), 4, big);
            r.data.insert(r.data.end(), b.begin(), b.end());
        }
    return r;
}
static scwrite::Resource legacy(uint16_t id, uint32_t version = 504, bool big = false) {
    Bytes b(4);
    wallWord(b, 2, 2, big);
    wallWord(b, 3, 2, big);
    b.insert(b.end(), {0, 0, 4, 8, 3, 3, 1, 2, 3, 0, 9, 1, 5, 0});
    return legacyFrames(id, {b, b, b}, version, big);
}
static scwrite::Resource patternedWallSprite(int zoom, uint32_t version, bool big) {
    int width = 16 << (zoom - 1), height = 232 >> (3 - zoom);
    std::vector<Bytes> frames;
    for (int side = 0; side < 2; side++) {
        int canvas = height + width / 2 + 2;
        Bytes frame(4, 0x12);
        wallWord(frame, canvas, 2, big);
        wallWord(frame, width, 2, big);
        frame.insert(frame.end(), {0, 16});
        for (int y = 0; y < canvas; y++) {
            int start = width, end = 0;
            for (int x = 0; x < width; x++) {
                int top = 2 + (side ? x + 1 : width - 1 - x) / 2;
                if (y >= top && y < top + height) {
                    start = std::min(start, x);
                    end = x + 1;
                }
            }
            if (start == width)
                frame.insert(frame.end(), {9, 1});
            else {
                frame.insert(frame.end(), {4, uint8_t(start ? 8 : 6)});
                if (start)
                    frame.insert(frame.end(), {1, uint8_t(start)});
                frame.insert(frame.end(), {2, uint8_t(end - start), 128, 0});
            }
        }
        frame.insert(frame.end(), {5, 0, 0x89, 0xab});
        frames.push_back(frame);
    }
    Bytes flat(4);
    wallWord(flat, height, 2, big);
    wallWord(flat, 2 * width, 2, big);
    for (int y = 0; y < height; y++) {
        flat.insert(flat.end(), {4, uint8_t(2 * width + 4), 3, uint8_t(2 * width)});
        for (int x = 0; x < 2 * width; x++)
            flat.push_back((x / 3 + y / 7) % 2 ? 220 : 36);
    }
    flat.insert(flat.end(), {5, 0, 0x98});
    return legacyFrames(
        scsurface::wallSpriteId(zoom), {frames[0], frames[1], flat, flat}, version, big);
}
// Full-width literal rows with triangular padding, including a real index-zero
// pixel in the middle. Build independent test art instead of shipping a wall.
static Bytes paddedAngle(int zoom, int side, bool coloredMargin = false) {
    const int w = 16 << (zoom - 1), h = (272 >> (3 - zoom)) - (side ? 0 : 1);
    const int start = side ? (8 >> (3 - zoom)) : std::array<int, 3>{3, 4, 8}[zoom - 1];
    Bytes b(4);
    wallWord(b, h, 2, false);
    wallWord(b, w, 2, false);
    b.insert(b.end(), {0, 0});
    for (int y = 0; y < start; ++y)
        b.insert(b.end(), {9, 1});
    for (int y = start; y < h; ++y) {
        b.insert(b.end(), {4, uint8_t(w + 4), 3, uint8_t(w)});
        for (int x = 0; x < w; ++x) {
            // Fill an interior band. Leave index zero at both outer edges.
            uint8_t color = (y >= w && y < 3 * w && y != h / 2) ? 128 : 0;
            if (coloredMargin && y == start && x == 0)
                color = 128;
            b.push_back(color);
        }
    }
    b.insert(b.end(), {5, 0, 0x89, 0xab});
    return b;
}
static void verifyLiteral505() {
    using scsurface::Kind;
    auto gray = palette();
    gray.data.resize(16);
    gray.data[4] = 0;
    gray.data[5] = 1;
    for (unsigned i = 0; i < 256; ++i)
        gray.data.insert(gray.data.end(), 3, uint8_t(i));
    std::vector<scwrite::Resource> parts{strings(), gray};
    for (int z = 1; z <= 3; ++z) {
        auto standard = patternedWallSprite(z, 505, false);
        scsurface::Legacy sprite(standard.data);
        auto f = sprite.frames[2];
        Bytes flat(standard.data.begin() + f.begin, standard.data.begin() + f.end);
        parts.push_back(legacyFrames(scsurface::wallSpriteId(z),
                                     {paddedAngle(z, 0), paddedAngle(z, 1), flat, flat},
                                     505,
                                     false));
    }
    const scsurface::Document original(file(parts), Kind::Walls);
    assert(original.frames().size() == 12);
    scwall::Draft draft(original);
    draft.regenerate();
    assert(draft.count() == 6);
    scsurface::Document regenerated(draft.build(), Kind::Walls);
    for (int z = 1; z <= 3; ++z) {
        auto& before = scwall::spriteBytes(original, z);
        auto& after = scwall::spriteBytes(regenerated, z);
        auto sprite = scsurface::Legacy(after);
        assert(sprite.version == 505 && before.size() == after.size());
        assert(std::equal(before.begin() + sprite.frames[2].begin,
                          before.end(),
                          after.begin() + sprite.frames[2].begin));
        for (unsigned side : {0u, 1u}) {
            scsurface::Frame f{scsurface::wallSpriteId(z), side, z, true};
            auto a = original.image(f), b = regenerated.image(f);
            assert(a.px[(a.h / 2) * a.w].a == 255 && a.px[(a.h / 2) * a.w].r == 0);
            assert(!a.px[(a.h - 1) * a.w + (side ? 0 : a.w - 1)].a);
            assert(a.px[(a.h - 1) * a.w + (side ? a.w - 1 : 0)].a == 255);
            for (size_t i = 0; i < a.px.size(); ++i)
                assert(a.px[i].a == b.px[i].a);
            auto target = scwall::readAngle(regenerated, f);
            assert(!target.literal.rows.empty());
            auto stored = original.image(f);
            scwall::Draft noop(original);
            noop.import(f, stored);
            assert(noop.build() == original.original);
        }
    }
    // A nonzero corner is artwork, not permission to clip a rectangle.
    auto unusual = legacyFrames(2049, {paddedAngle(3, 0, true)}, 505, false);
    scsurface::Document other(file({strings(), gray, unusual}), Kind::Walls);
    auto target = scwall::readAngle(other, {2049, 0, 3, true});
    assert(target.literal.rows.empty() && target.image.px[8 * 64].a == 255);
    fails([&] { scwall::wallColumns(target.image, 232, -0.5f); });
}
static void verifyWallAngles(uint32_t version, bool big) {
    using scsurface::Kind;
    auto gray = palette();
    gray.data.resize(16);
    gray.data[4] = 0;
    gray.data[5] = 1;
    for (unsigned i = 0; i <= 255; i++)
        gray.data.insert(gray.data.end(), 3, uint8_t(i));
    auto other = scwrite::newResource("XXXX", 1, 0, "Opaque content");
    other.data = {7, 3, 1};
    auto resources = std::vector<scwrite::Resource>{strings(),
                                                    gray,
                                                    patternedWallSprite(1, version, big),
                                                    patternedWallSprite(2, version, big),
                                                    patternedWallSprite(3, version, big),
                                                    other};
    const auto input = file(resources);
    const scsurface::Document original(input, Kind::Walls);
    const scsurface::Frame left{2049, 0, 3, true};
    const auto stored = original.image(left);
    scwall::Draft draft(original);
    draft.import(left, stored);
    assert(!draft.count() && draft.build() == input);

    sc::Image png(stored.w, stored.h);
    // Opaque background is masked out. Non-gray RGB must use the existing palette.
    std::fill(png.px.begin(), png.px.end(), sc::Pixel{126, 186, 150, 255});
    draft.import(left, png);
    assert(draft.count() == 1);
    auto preview = draft.preview(left);
    assert(preview);
    auto opaque = std::find_if(preview->px.begin(), preview->px.end(), [](auto p) { return p.a; });
    assert(opaque != preview->px.end() && scwall::equal(*opaque, {154, 154, 154, 255}));
    fails([&] { draft.import(left, sc::Image(1, 1)); });
    fails([&] { draft.import(left, sc::Image(stored.w, stored.h)); });
    fails([&] { draft.import({2049, 2, 3, true}, png); });
    assert(draft.count() == 1);

    scsurface::Document imported(draft.build(), Kind::Walls);
    const auto& oldSprite = *scwall::resource(original, "SPR#", 2049);
    const auto& newSprite = *scwall::resource(imported, "SPR#", 2049);
    scsurface::Legacy oldInfo(oldSprite), newInfo(newSprite);
    assert(newInfo.version == version && newInfo.big == big && newInfo.palette == oldInfo.palette);
    for (size_t i = 1; i < oldInfo.frames.size(); i++) {
        auto a = oldInfo.frames[i], b = newInfo.frames[i];
        assert(Bytes(oldSprite.begin() + a.begin, oldSprite.begin() + a.end) ==
               Bytes(newSprite.begin() + b.begin, newSprite.begin() + b.end));
    }
    auto location = newInfo.frames.front();
    assert(newSprite[location.begin + 9] == 16 && newSprite[location.end - 2] == 0x89 &&
           newSprite[location.end - 1] == 0xab);
    for (const auto& chunk : resources)
        if (chunk.type() != "SPR#" || chunk.id() != 2049)
            assert(chunk.data == *scwall::resource(imported, chunk.type().c_str(), chunk.id()));

    scwall::Draft scaled(original);
    const scsurface::Frame right{2049, 1, 3, true};
    scaled.import(right, png);
    // Transparent padding and unrelated background RGB must not darken the wall.
    for (size_t i = 0; i < png.px.size(); ++i)
        if (!stored.px[i].a)
            png.px[i] = {0, 0, 0, 0};
    scaled.importScaled(left.index, png);
    assert(scaled.count() == 4 && scaled.preview(right));
    scsurface::Document scaledWall(scaled.build(), Kind::Walls);
    for (int zoom = 1; zoom <= 3; zoom++) {
        scsurface::Frame frame{scsurface::wallSpriteId(zoom), 0, zoom, true};
        auto before = original.image(frame), after = scaledWall.image(frame);
        assert(scaled.preview(frame));
        for (size_t i = 0; i < before.px.size(); i++) {
            assert(before.px[i].a == after.px[i].a);
            if (after.px[i].a)
                assert(scwall::equal(after.px[i], {154, 154, 154, 255}));
        }
    }
    auto scaledBytes = scaledWall.original;
    fails([&] { scaled.importScaled(left.index, sc::Image(1, 1)); });
    assert(scaled.build() == scaledBytes);

    draft.regenerate();
    assert(draft.count() == 6);
    scsurface::Document regenerated(draft.build(), Kind::Walls);
    for (const auto& chunk : resources)
        if (chunk.type() != "SPR#")
            assert(chunk.data == *scwall::resource(regenerated, chunk.type().c_str(), chunk.id()));
    for (const auto& frame : original.frames()) {
        auto before = original.image(frame), after = regenerated.image(frame);
        assert(before.w == after.w && before.h == after.h);
        for (size_t i = 0; i < before.px.size(); i++) {
            assert(before.px[i].a == after.px[i].a);
            if (frame.index >= 2)
                assert(scwall::equal(before.px[i], after.px[i]));
        }
    }
    assert(original.original == input);

    if (version == 504) {
        resources[3] = legacy(1793);
        const scsurface::Document unusual(file(resources), Kind::Walls);
        scwall::Draft partial(unusual);
        partial.import(left, png);
        fails([&] { partial.regenerate(); });
        assert(partial.count() == 1 && partial.preview(left));
        fails([&] { partial.importScaled(left.index, png); });
        assert(partial.count() == 1 && partial.preview(left));
    }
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
static scwrite::Resource floorSprite(int zoom, uint32_t version) {
    auto r = scwrite::newResource("SPR2", scfloor::spriteId(zoom), 16, "Floor pixels");
    scwrite::le(r.data, version);
    scwrite::le(r.data, version == 1000 ? 2 : 0);
    scwrite::le(r.data, version == 1000 ? 0 : 2);
    if (version == 1000)
        r.data.resize(20);
    for (int index = 0; index < 2; index++) {
        int w = 2 << zoom, h = 1 << zoom;
        Bytes frame;
        scwrite::le(frame, w, 2);
        scwrite::le(frame, h, 2);
        scwrite::le(frame, 7);
        scwrite::le(frame, 0, 2);
        scwrite::le(frame, 0, 2);
        scwrite::le(frame, 7, 2);
        scwrite::le(frame, 11, 2);
        for (int y = 0; y < h; y++) {
            int inset = 2 * std::min(y, h - 1 - y);
            int length = w - 2 * inset;
            scwrite::le(frame, 6 + 3 * length, 2);
            scwrite::le(frame, 0x6000 | inset, 2);
            scwrite::le(frame, 0x4000 | length, 2);
            for (int x = 0; x < length; x++) {
                auto color = uint8_t(zoom == 3 && index == 0 ? 1 : 3);
                frame.insert(frame.end(), {uint8_t(x + y), color, uint8_t(x == 0 ? 15 : 31)});
            }
        }
        scwrite::le(frame, 0xa000, 2);
        frame.push_back(0x9d);
        if (version == 1000) {
            auto offset = uint32_t(r.data.size());
            for (int byte = 0; byte < 4; byte++)
                r.data[12 + 4 * index + byte] = uint8_t(offset >> (8 * byte));
        } else {
            scwrite::le(r.data, 1001);
            scwrite::le(r.data, uint32_t(frame.size()));
        }
        r.data.insert(r.data.end(), frame.begin(), frame.end());
    }
    return r;
}
static void verifyFloorScaling(uint32_t version) {
    using scsurface::Kind;
    auto input = file({strings(),
                       palette(0),
                       floorSprite(1, version),
                       floorSprite(2, version),
                       floorSprite(3, version)});
    const scsurface::Document original(input, Kind::Floors);
    auto frames = original.frames();
    assert(scfloor::supports(frames, 0) && !scfloor::supports(frames, 2));
    scfloor::Draft draft(original);
    draft.regenerate(0);
    assert(draft.count() == 2);
    draft.regenerate(1);
    assert(draft.count() == 2);
    fails([&] { draft.regenerate(2); });
    assert(draft.count() == 2);
    scsurface::Document updated(draft.build(), Kind::Floors);
    sc::Iff iff(original.original);
    for (const auto& frame : frames) {
        auto old = original.image(frame), edited = updated.image(frame);
        assert(old.depth == edited.depth);
        assert(old.w == edited.w && old.h == edited.h);
        for (size_t i = 0; i < old.px.size(); ++i) {
            assert(old.px[i].a == edited.px[i].a);
            if (frame.index == 0 && frame.zoom < 3 && old.px[i].a)
                assert(edited.px[i].r == 255 && edited.px[i].b == 0);
            else
                assert(scfilter::equal(old.px[i], edited.px[i]));
        }
    }
    for (size_t i = 0; i < original.resources.size(); ++i) {
        const auto& a = original.resources[i];
        const auto& b = updated.resources[i];
        assert(a.data.size() == b.data.size());
        if (a.type() != "SPR2" || a.id() == scfloor::spriteId(3)) {
            assert(a.data == b.data);
            continue;
        }
        sc::SpriteColorMap map;
        sc::decodeFrame(iff, a.id(), 0, sc::imagePixelBudget, false, &map);
        std::set<size_t> colors(map.offsets.begin(), map.offsets.end());
        for (size_t pos = 0; pos < a.data.size(); ++pos)
            if (!colors.count(pos))
                assert(a.data[pos] == b.data[pos]);
    }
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
    sc::Image stripes(16, 8), coarse(4, 2);
    for (size_t i = 0; i < stripes.px.size(); ++i)
        stripes.px[i] = {uint8_t(i % 2 ? 255 : 0), 0, 0, 255};
    std::fill(coarse.px.begin(), coarse.px.end(), sc::Pixel{0, 0, 0, 255});
    auto filtered = scfilter::scale(stripes, coarse);
    for (int x : {1, 2})
        assert(filtered.px[x].r >= 126 && filtered.px[x].r <= 129);
    verifyFloorScaling(1000);
    verifyFloorScaling(1001);
    puts("PASS: bicubic downsampling averages fine detail; SPR2 floor zooms reuse Near colors and "
         "preserve other frames, alpha, depth and placement");
    verifyLiteral505();
    verifyWallAngles(505, false);
    verifyWallAngles(505, true);
    puts("PASS: SPR# 505 literal margins, opaque index zero, all zooms and preserved sprite "
         "version");
    verifyWallAngles(504, false);
    verifyWallAngles(1000, true);
    verifyWallAngles(1001, false);
    puts("PASS: six regenerated wall frames, single-view and scaled imports, palette and "
         "transparency, untouched sprite payloads, preserved packet markers and atomic draft "
         "failure");
    using sccontent::Kind;
    for (auto version : {504u, 505u, 1000u, 1001u})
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
    fails([&] {
        scsurface::Document d(wall(-3, 506), Kind::Walls);
        d.image();
    });
    auto bad = legacy(2049, 505);
    bad.data[12] = 0;
    fails([&] {
        scsurface::Document d(file({strings(), palette(), bad}), Kind::Walls);
        d.image();
    });
    bad = legacy(2049);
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
    puts("PASS: wall SPR# 504/505/1000/1001, both byte orders, palette 0/1, floor SPR2 and known "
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
