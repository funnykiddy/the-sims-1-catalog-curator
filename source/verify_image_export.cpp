/* SPDX-License-Identifier: MPL-2.0 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "image_export.hpp"
#include <cassert>
#include <filesystem>
#include <functional>
using sc::Bytes;
namespace fs = std::filesystem;
static void fails(const std::function<void()>& f) {
    bool bad = false;
    try {
        f();
    } catch (const std::exception&) {
        bad = true;
    }
    assert(bad);
}
static Bytes read(const fs::path& path) {
    FILE* f = fopen(path.string().c_str(), "rb");
    auto bytes = sc::readFile(f);
    fclose(f);
    return bytes;
}
static void write(const fs::path& path, const Bytes& bytes) {
    FILE* f = fopen(path.string().c_str(), "wb");
    sc::writeFile(f, bytes);
    assert(fclose(f) == 0);
}
static void image(const fs::path& out, const std::string& name, const sc::Image& im) {
    write(out / (name + ".png"), scimageexport::encode(im, scimageexport::Format::Png));
    write(out / (name + ".bmp"), scimageexport::encode(im, scimageexport::Format::Bmp));
    Bytes expected;
    for (uint32_t value : {uint32_t(im.w), uint32_t(im.h)})
        for (int i = 0; i < 4; i++)
            expected.push_back(uint8_t(value >> (8 * i)));
    for (const auto& pixel : im.px)
        expected.insert(expected.end(), {pixel.r, pixel.g, pixel.b, pixel.a});
    write(out / (name + ".rgba"), expected);
}
int main(int argc, char** argv) {
    assert(argc == 2 || argc == 3);
    fs::path out(argv[argc - 1]);
    fs::create_directories(out);
    sc::Image empty;
    fails([&] { scimageexport::png(empty); });
    empty.w = empty.h = 1;
    fails([&] { scimageexport::png(empty); });
    empty.w = 4097;
    fails([&] { scimageexport::png(empty); });
    using scimageexport::Format;
    auto png = scimageexport::destination(L"C:\\Folder.name\\view", Format::Png);
    assert(png.path == L"C:\\Folder.name\\view.png" && png.format == Format::Png);
    auto bmp = scimageexport::destination(L"view", Format::Bmp);
    assert(bmp.path == L"view.bmp" && bmp.format == Format::Bmp);
    assert(scimageexport::destination(L"view.BMP", Format::Png).format == Format::Bmp);
    fails([&] { scimageexport::destination(L"object.iff", Format::Png); });
    fails([&] { scimageexport::destination(L"image.jpg", Format::Bmp); });
    fails([&] { scimageexport::destination(L"", Format::Png); });
    assert(scimageexport::suggestedName(L"C:\\folder\\table.iff", 2, 3, 1) ==
           L"table_state2_far_angle4");
    assert(scimageexport::suggestedName(L"invalid:*? .", 0, 0, 3) ==
           L"invalid____state0_near_angle1");
    for (auto dimensions : {std::pair<int, int>{1, 1}, {3, 2}, {257, 70}}) {
        sc::Image im(dimensions.first, dimensions.second);
        for (size_t i = 0; i < im.px.size(); i++)
            im.px[i] = {uint8_t(i * 37 + 255),
                        uint8_t(i * 17 + 32),
                        uint8_t(i * 97 + 64),
                        uint8_t((i % 4 == 0)   ? 0
                                : (i % 4 == 1) ? 1
                                : (i % 4 == 2) ? 128
                                               : 255)};
        image(out, "synthetic-" + std::to_string(im.w) + "x" + std::to_string(im.h), im);
    }
    puts("PASS: invalid image/destination rejection, selected extension handling and stable image "
         "filenames; synthetic alpha/colour/row-padding and multi-block PNG cases emitted for "
         "independent decoding");
    if (argc == 3) {
        size_t total = 0;
        for (const char* filename : {"jack.iff",
                                     "SmallWoodTable1.iff",
                                     "ShotGun1.iff",
                                     "hsbedtimebed.iff",
                                     "8DSsmldungeonstairs.iff",
                                     "bb_aircraftpainting1.iff",
                                     "bb_aircraftpainting2.iff"}) {
            fs::path path = fs::path(argv[1]) / filename;
            auto original = read(path);
            sc::Iff iff(original);
            auto states = sc::storedStates(iff);
            size_t count = 0;
            for (const auto& state : states) {
                auto parts = sc::objectParts(iff, -1, state.index);
                for (int zoom = 1; zoom <= 3; zoom++)
                    for (int rotation = 0; rotation < 4; rotation++) {
                        int directions[] = {4, 16, 64, 1};
                        sc::Image im;
                        try {
                            im = sc::renderDirection(iff, parts, directions[rotation], zoom);
                        } catch (const std::exception& e) {
                            assert(std::string(e.what()) ==
                                   "Object has no visible sprites in this direction");
                            continue;
                        }
                        auto name = fs::path(filename).stem().string() + "-s" +
                                    std::to_string(state.index) + "-z" + std::to_string(zoom) +
                                    "-r" + std::to_string(rotation + 1);
                        image(out, name, im);
                        count++;
                    }
            }
            assert(read(path) == original);
            total += count;
            printf("PASS: %s: %zu native state/zoom/angle exports; source IFF unchanged\n",
                   filename,
                   count);
        }
        printf("PASS: %zu supplied-object views exported as PNG and BMP with raw native RGBA "
               "references\n",
               total);
    }
}
