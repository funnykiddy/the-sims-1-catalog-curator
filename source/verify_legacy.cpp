/* SPDX-License-Identifier: MPL-2.0
 * Legacy IFF compatibility: opaque XXXX entries and one terminal 0xA3 byte.
 * Inputs are read only. Optional output paths receive disposable test copies.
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
    Bytes b(64);
    memcpy(b.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    return b;
}
static Bytes packed(const std::vector<scwrite::Resource>& resources) {
    auto b = header();
    for (const auto& r : resources)
        scwrite::append(b, r);
    return b;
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
static std::vector<scwrite::Resource> regular(const Bytes& b) {
    auto result = scwrite::parse(b);
    result.erase(std::remove_if(result.begin(),
                                result.end(),
                                [](const scwrite::Resource& r) { return r.type() == "rsmp"; }),
                 result.end());
    return result;
}
static void synthetic() {
    auto x = scwrite::newResource("XXXX", 4096, 0x1234, "First unused entry"),
         y = scwrite::newResource("XXXX", 4096, 16, "Second unused entry");
    x.data = {1, 2, 3};
    y.data = {9, 8, 7, 6};
    auto b = packed({x, y});
    auto resources = scwrite::parse(b);
    assert(resources.size() == 2);
    auto rebuilt = scwrite::rebuild(b, resources);
    auto checked = regular(rebuilt);
    assert(checked.size() == 2);
    for (size_t i = 0; i < 2; i++) {
        auto original = regular(b);
        assert(original[i].header == checked[i].header && original[i].data == checked[i].data);
    }
    for (const char* type : {"OBJD", "CTSS", "SPR2", "DGRP", "BMP_", "BHAV", "ZZZZ", "rsmp"}) {
        auto a = scwrite::newResource(type, 42, 0, "");
        a.data = {1, 2};
        auto duplicate = packed({a, a});
        fails([&] { scwrite::parse(duplicate); });
        fails([&] { sc::Iff iff(duplicate); });
    }
    // Every possible one-byte suffix is rejected except the observed legacy
    // 0xA3 trailer. Preserve that trailer on both odd/even chunk boundaries,
    // including after an edit changes the payload length parity.
    for (int parity = 0; parity < 2; parity++) {
        auto a = scwrite::newResource("ZZZZ", 1, 0, "Opaque");
        a.data.resize(2 + parity);
        auto plain = packed({a});
        for (int byte = 0; byte < 256; byte++) {
            auto candidate = plain;
            candidate.push_back(uint8_t(byte));
            if (byte == 0xa3) {
                assert(sc::iffLayout(candidate).tail == Bytes({0xa3}));
                sc::Iff iff(candidate);
                auto rs = scwrite::parse(candidate);
                rs[0].data.push_back(7);
                auto output = scwrite::rebuild(candidate, rs);
                assert(sc::iffLayout(output).tail == Bytes({0xa3}));
                assert(scwrite::rebuild(output, scwrite::parse(output)) == output);
            } else {
                fails([&] { scwrite::parse(candidate); });
                fails([&] { sc::Iff iff(candidate); });
            }
        }
        auto legacy = plain;
        memcpy(legacy.data() + 9, "2.0", 3);
        legacy.push_back(0xa3);
        fails([&] { scwrite::parse(legacy); });
        for (int n = 2; n < 76; n++) {
            auto invalid = plain;
            invalid.resize(invalid.size() + n, 0xa3);
            fails([&] { scwrite::parse(invalid); });
        }
        for (size_t n = 1; n < 76; n++) {
            auto invalid = header();
            invalid.insert(invalid.end(), plain.begin() + 64, plain.begin() + 64 + n);
            fails([&] { scwrite::parse(invalid); });
        }
        auto invalid = plain;
        scwrite::putBE(invalid, 68, 75, 4);
        fails([&] { scwrite::parse(invalid); });
        invalid = plain;
        scwrite::putBE(invalid, 68, uint32_t(plain.size()), 4);
        fails([&] { scwrite::parse(invalid); });
    }
    puts("PASS: distinct XXXX occurrences survive in order; duplicate active IDs remain rejected "
         "in both readers");
    puts("PASS: one terminal 0xA3 is retained across payload parity changes; other byte "
         "suffixes/short headers/invalid lengths fail");
}
static void fixture(const std::filesystem::path& path, const std::filesystem::path& out) {
    const auto original = load(path);
    sccatalog::Document doc(original);
    assert(doc.objects.size() == 1);
    const auto id = doc.objects[0].id;
    assert(doc.edit(id, {}) == original);
    sc::Iff iff(original);
    const auto states = sc::storedStates(iff, id);
    size_t views = 0;
    auto preview = scpreview::image(doc, id);
    assert(preview.w > 0 && preview.h > 0);
    auto thumbnail = doc.thumbnail();
    assert(thumbnail.catalogCount == (path.stem() == "ShotGun1" ? 1 : 2));
    assert(scwrite::embedThumbnail(thumbnail.file).file == thumbnail.file);
    assert(sc::iffLayout(thumbnail.file).tail == sc::iffLayout(original).tail);
    auto before = regular(original), after = regular(thumbnail.file);
    assert(before.size() == after.size());
    for (size_t i = 0; i < before.size(); i++) {
        if (scwrite::catalog(before[i])) {
            auto decoded = scpreview::decode(after[i].data);
            assert(decoded.w == 37 && decoded.h == 37);
        } else
            assert(before[i].header == after[i].header && before[i].data == after[i].data);
    }
    sc::Iff written(thumbnail.file);
    if (!out.empty())
        std::filesystem::create_directories(out);
    for (const auto& state : states) {
        auto parts = sc::objectParts(iff, id, state.index),
             newParts = sc::objectParts(written, id, state.index);
        for (int z = 1; z <= 3; z++)
            for (int d : {1, 4, 16, 64}) {
                auto image = sc::renderDirection(iff, parts, d, z);
                auto bmp = sc::nativeBitmap(image);
                assert(image.w > 0 && image.h > 0);
                assert(bmp == sc::nativeBitmap(sc::renderDirection(written, newParts, d, z)));
                views++;
                if (!out.empty())
                    save(out / (path.stem().string() + "-s" + std::to_string(state.index) + "-z" +
                                std::to_string(z) + "-d" + std::to_string(d) + ".bmp"),
                         bmp);
            }
    }
    assert(views == (path.stem() == "jack" ? 84 : 12));
    const auto strings = doc.strings(id);
    const auto languages = strings.languages();
    assert(!languages.empty());
    uint8_t language = std::find(languages.begin(), languages.end(), uint8_t(1)) != languages.end()
                           ? 1
                           : languages[0];
    auto indexes = strings.indexes(language);
    assert(indexes.size() >= 2);
    for (const char* suffix : {"x", "xx"}) {
        sccatalog::Changes c;
        c.words[sccatalog::Price] = uint16_t(doc.value(id, sccatalog::Price) ^ 1);
        c.words[sccatalog::Room] = uint16_t(doc.value(id, sccatalog::Room) ^ 1);
        auto description = strings.records[indexes[1]].value + suffix;
        c.text.push_back({language, strings.records[indexes[0]].value, description});
        auto edited = doc.edit(id, c);
        sccatalog::Document result(edited);
        assert(result.value(id, sccatalog::Price) == c.words[sccatalog::Price]);
        assert(result.value(id, sccatalog::Room) == c.words[sccatalog::Room]);
        auto table = result.strings(id);
        assert(table.format == strings.format && table.tail == strings.tail &&
               table.records.size() == strings.records.size());
        for (size_t i = 0; i < table.records.size(); i++) {
            assert(table.records[i].language == strings.records[i].language &&
                   table.records[i].comment == strings.records[i].comment);
            assert(table.records[i].value ==
                   (i == indexes[1] ? description : strings.records[i].value));
        }
        auto updated = regular(edited);
        assert(updated.size() == before.size());
        for (size_t i = 0; i < before.size(); i++)
            if (before[i].type() != "OBJD" &&
                !(before[i].type() == "CTSS" &&
                  before[i].id() == doc.value(id, sccatalog::Strings)))
                assert(before[i].header == updated[i].header && before[i].data == updated[i].data);
        assert(sc::iffLayout(edited).tail == sc::iffLayout(original).tail);
        assert(result.edit(id, {}) == edited);
        assert(sc::nativeBitmap(scpreview::image(result, id)) == sc::nativeBitmap(preview));
        if (!out.empty())
            save(out / (path.stem().string() + "-edited-" + suffix + ".iff"), edited);
    }
    if (!out.empty())
        save(out / (path.stem().string() + "-thumbnail.iff"), thumbnail.file);
    assert(load(path) == original);
    printf("PASS: %s: %zu states / %zu stored views, thumbnail embedding and text/category round "
           "trips; original unchanged\n",
           path.filename().string().c_str(),
           states.size(),
           views);
}
int main(int argc, char** argv) {
    synthetic();
    if (argc < 2) {
        puts("NOTE: legacy fixture checks skipped; pass the folder containing the three IFFs.");
        return 0;
    }
    const auto out = argc >= 3 ? std::filesystem::path(argv[2]) : std::filesystem::path();
    for (const char* name : {"jack.iff", "SmallWoodTable1.iff", "ShotGun1.iff"})
        fixture(std::filesystem::path(argv[1]) / name, out);
}
