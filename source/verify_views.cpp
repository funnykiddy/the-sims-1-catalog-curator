/* SPDX-License-Identifier: MPL-2.0 */
#include "renderer.hpp"
#include "scale_guides.hpp"
#include <cassert>
#include <filesystem>
using sc::Bytes;
static void le(Bytes& b, uint32_t n, int count = 4) {
    for (int i = 0; i < count; i++)
        b.push_back(uint8_t(n >> (i * 8)));
}
static void be(Bytes& b, uint32_t n, int count = 4) {
    for (int i = count - 1; i >= 0; i--)
        b.push_back(uint8_t(n >> (i * 8)));
}
static void chunk(Bytes& b, const char* tag, int id, const Bytes& data) {
    b.insert(b.end(), tag, tag + 4);
    be(b, uint32_t(data.size() + 76));
    be(b, id, 2);
    be(b, 0, 2);
    b.resize(b.size() + 64);
    b.insert(b.end(), data.begin(), data.end());
}
static Bytes file() {
    Bytes iff(64);
    memcpy(iff.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    Bytes palette;
    le(palette, 1);
    le(palette, 25);
    le(palette, 0);
    le(palette, 0);
    palette.resize(16 + 25 * 3);
    for (int part = 0; part < 2; part++)
        for (int z = 1; z <= 3; z++)
            for (int d = 0; d < 4; d++) {
                int id = 1 + part * 12 + (z - 1) * 4 + d;
                palette[16 + 3 * id] = part ? 0 : z * 50;
                palette[17 + 3 * id] = d * 40;
                palette[18 + 3 * id] = part ? z * 50 : 0;
            }
    chunk(iff, "PALT", 1, palette);
    Bytes sprites;
    le(sprites, 1000);
    le(sprites, 24);
    le(sprites, 1);
    const size_t start = 12 + 24 * 4;
    for (int i = 0; i < 24; i++)
        le(sprites, uint32_t(start + i * 24));
    for (int i = 0; i < 24; i++) {
        le(sprites, 1, 2);
        le(sprites, 1, 2);
        le(sprites, 1);
        le(sprites, 1, 2);
        le(sprites, 0, 2);
        le(sprites, 0, 2);
        le(sprites, 0, 2);
        le(sprites, 6, 2);
        le(sprites, 0xc001, 2);
        sprites.push_back(i + 1);
        sprites.push_back(0);
        le(sprites, 0xa000, 2);
    }
    chunk(iff, "SPR2", 1000, sprites);
    for (int part = 0; part < 2; part++) {
        Bytes group;
        le(group, 20004, 2);
        le(group, 12);
        int d = 0;
        for (int z = 1; z <= 3; z++)
            for (int dir : {1, 4, 16, 64}) {
                le(group, dir);
                le(group, z);
                le(group, 1);
                le(group, 1000);
                le(group, part * 12 + (z - 1) * 4 + (d++ % 4));
                for (int k = 0; k < 6; k++)
                    le(group, 0);
            }
        chunk(iff, "DGRP", 100 + part, group);
    }
    return iff;
}
static void
expectError(const sc::Iff& iff, const std::vector<sc::ObjectPart>& parts, int d, int z) {
    bool failed = false;
    try {
        sc::renderDirection(iff, parts, d, z);
    } catch (const std::exception&) {
        failed = true;
    }
    assert(failed);
}
int main(int argc, char** argv) {
    {
        std::vector<sc::ObjectPart> parts{{1, 0, 0, 0, 0}, {1, -1, 0, 0, 0}};
        sc::Image sample(16, 24);
        sample.px.front() = {255, 0, 0, 255};
        auto original = sc::nativeBitmap(sample);
        for (int rotation = 0; rotation < 4; ++rotation) {
            auto tiles = scguides::bounds(parts, 1 << (2 * rotation));
            assert(tiles.x == 2 - rotation % 2 && tiles.y == 1 + rotation % 2);
            for (int zoom = 1; zoom <= 3; ++zoom) {
                auto room = scguides::scene(sample, tiles, zoom, {true, true, true});
                assert(room.w == 7 * (16 << (zoom - 1)) + 16);
                assert(room.h >= (232 >> (3 - zoom)));
                assert(std::count_if(room.px.begin(), room.px.end(), [](auto c) {
                           return c.r == 255 && c.g == 0 && c.a == 255;
                       }) == 1);
                assert(sc::nativeBitmap(sample) == original);
            }
        }
    }
    assert(argc == 1 || argc == 3);
    if (argc == 3)
        std::filesystem::create_directories(argv[2]);
    sc::Iff synthetic(file());
    std::vector<sc::ObjectPart> parts = {{100, 0, 0, 0, 0}, {101, 1, 0, 0, 0}};
    for (int z = 1; z <= 3; z++)
        for (int d : {1, 4, 16, 64}) {
            auto im = sc::renderDirection(synthetic, parts, d, z);
            int tx = 16 << (z - 1), ty = tx / 2;
            assert(im.w == tx + 1 && im.h == ty + 1);
            int ax, ay, bx, by, di;
            if (d == 1) {
                ax = 0;
                ay = 0;
                bx = tx;
                by = ty;
                di = 0;
            } else if (d == 4) {
                ax = tx;
                ay = 0;
                bx = 0;
                by = ty;
                di = 1;
            } else if (d == 16) {
                ax = tx;
                ay = ty;
                bx = 0;
                by = 0;
                di = 2;
            } else {
                ax = 0;
                ay = ty;
                bx = tx;
                by = 0;
                di = 3;
            }
            auto a = im.px[ay * im.w + ax], b = im.px[by * im.w + bx];
            assert(a.a == 255 && a.r == z * 50 && a.g == di * 40 && a.b == 0);
            assert(b.a == 255 && b.r == 0 && b.g == di * 40 && b.b == z * 50);
        }
    expectError(synthetic, parts, 4, 0);
    expectError(synthetic, parts, 4, 4);
    expectError(synthetic, parts, 2, 3);
    puts("PASS: all 12 rotation/zoom combinations use their distinct stored sprites and correct "
         "multi-tile positions");
    if (argc == 3)
        for (int i : {1, 2}) {
            auto path = std::filesystem::path(argv[1]) /
                        ("bb_aircraftpainting" + std::to_string(i) + ".iff");
            FILE* f = fopen(path.string().c_str(), "rb");
            auto bytes = sc::readFile(f);
            fclose(f);
            sc::Iff iff(bytes);
            auto object = sc::objectParts(iff);
            int previous = 0;
            for (int z = 1; z <= 3; z++) {
                auto im = sc::renderDirection(iff, object, 4, z);
                assert(im.h > previous);
                previous = im.h;
                auto bmp = sc::nativeBitmap(im);
                assert(sc::word(bmp, 28) == 24);
                auto out = std::filesystem::path(argv[2]) /
                           ("painting" + std::to_string(i) + "-zoom" + std::to_string(z) + ".bmp");
                f = fopen(out.string().c_str(), "wb");
                sc::writeFile(f, bmp);
                fclose(f);
                int visible = 0, blank = 0;
                for (int d : {1, 4, 16, 64})
                    try {
                        sc::renderDirection(iff, object, d, z);
                        visible++;
                    } catch (const std::exception& e) {
                        assert(std::string(e.what()) ==
                               "Object has no visible sprites in this direction");
                        blank++;
                    }
                assert(visible > 0 && visible + blank == 4);
                printf("Object %d zoom %d: %dx%d, %d visible rotations / %d blank rotations\n",
                       i,
                       z,
                       im.w,
                       im.h,
                       visible,
                       blank);
            }
            auto near = sc::renderDirection(iff, object, 4, 3);
            assert(sc::bitmap(near) == sc::bitmap(sc::render(bytes)));
            f = fopen(path.string().c_str(), "rb");
            assert(sc::readFile(f) == bytes);
            fclose(f);
        }
    if (argc == 3)
        puts("PASS: fixture zooms have distinct native sizes; empty wall-object angles remain "
             "empty; viewing does not modify IFF bytes");
}
