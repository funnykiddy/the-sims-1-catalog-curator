/* SPDX-License-Identifier: MPL-2.0 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "presets.hpp"
#include "dynamic_test_data.hpp"
#include "help_content.hpp"
#include <cassert>
#include <filesystem>
#include <functional>
namespace fs = std::filesystem;
using sc::Bytes;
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
    auto b = sc::readFile(f);
    fclose(f);
    return b;
}
static void write(const fs::path& path, const Bytes& bytes) {
    FILE* f = fopen(path.string().c_str(), "wb");
    sc::writeFile(f, bytes);
    assert(fclose(f) == 0);
}
static void flagRoundTrip() {
    using namespace scpresets;
    constexpr size_t offsets[] = {78, 80, 188, 138, 190, 194, 198, 206, 208};
    Settings current{};
    current.fill(0xa580);
    sccatalog::Document blank(dynamic_test::sample());
    sccatalog::Changes seed;
    for (size_t off : offsets)
        seed.words[off] = 0xa580;
    sccatalog::Document doc(blank.edit(1, seed));
    Preset p;
    p.groups = allGroups;
    p.values = {137, 32, 24, 7, 129, 130, 132, 136, 143};
    auto values = apply(current, p, allGroups);
    sccatalog::Changes changes;
    auto expected = doc.definition(1);
    for (size_t i = 0; i < fields.size(); ++i) {
        assert(fields[i] == offsets[i]);
        changes.words[fields[i]] = values[i];
        expected[offsets[i]] = uint8_t(p.values[i]);
    }
    sccatalog::Document reopened(doc.edit(1, changes));
    assert(reopened.definition(1) == expected);
    for (uint16_t build = 0; build < 8; ++build) {
        p.values[3] = build;
        auto result = apply(current, p, 4);
        assert(result[3] == (0xa500 | build));
        assert(capture(result)[3] == build);
    }
    p.id = 7;
    p.values[2] = 128;
    assert(apply(current, p, 2)[2] == 0xa510);
    assert(p.values[2] == 128);
    assert(apply(current, p, 1)[2] == 0xa580);
    assert(apply(current, p, 2, 3)[2] == 0xa580);
    puts("PASS: SimCategorizer-compatible low bytes, Build, Away Lots and legacy preset Other");
}
int main(int argc, char** argv) {
    flagRoundTrip();
    using namespace scpresets;
    auto recipes = starters();
    assert(recipes.size() == 23 && recipes[0].starter && recipes[0].values[1] == 32);
    Settings current = {0xa502, 0x8001, 0x8050, 5, 0x8308, 0x8204, 0x8702, 0x8101, 0x8108};
    auto original = current;
    auto paint = recipes[0];
    fails([&] { apply(current, paint, 0); });
    assert(current == original);
    auto rooms = apply(current, paint, 1);
    assert(rooms[0] == 0xa540);
    for (size_t i = 1; i < current.size(); i++)
        assert(rooms[i] == current[i]);
    auto buy = apply(current, paint, 2);
    assert(buy[0] == current[0] && buy[1] == 0x8020 && buy[2] == 0x8001);
    for (size_t i = 3; i < current.size(); i++)
        assert(buy[i] == current[i]);
    constexpr uint16_t expected[] = {31, 31, 31, 31, 31, 31, 127, 31};
    for (unsigned i = 0; i < 8; ++i) {
        uint16_t function = uint16_t(0x8000 | (1u << i));
        assert(subMask(function) == expected[i]);
        for (unsigned value = 0; value < 256; ++value) {
            Settings source = {0, function, uint16_t(value | 0x8000)};
            assert(capture(source)[2] == (value & expected[i]));
            assert(apply(source, recipes.back(), 2)[2] == 0x8000);
        }
    }
    for (size_t field = 4; field < fields.size(); ++field) {
        Settings source{};
        source[field] = 0x80ff;
        assert(capture(source)[field] == 0x8f);
        assert(apply(source, recipes.back(), 1u << groupFor(field))[field] == 0x8000);
    }
    for (unsigned f = 1; f <= 255; ++f) {
        Settings hidden = {0, uint16_t(f), 0x8080};
        assert(capture(hidden)[2] == 0);
        assert(apply(hidden, paint, 2)[2] == 0x8001);
        assert(apply(hidden, recipes.back(), 2)[2] == 0x8000);
        assert(subMask(uint16_t(f)) == ((f & 127) == 64 ? 127 : 31));
    }
    auto plants = std::find_if(
        recipes.begin(), recipes.end(), [](const Preset& p) { return p.name == "Plants"; });
    assert(plants != recipes.end() && plants->values[1] == 32 && plants->values[2] == 8);
    Settings other = {0, 32, 0x80e0};
    auto planted = apply(other, *plants, 2);
    assert(planted[2] == 0x8008 && capture(planted)[2] == 8);
    assert(capture(other)[2] == 0);
    assert(apply(planted, paint, 2)[2] == 0x8001);
    auto custom = paint;
    custom.starter = false;
    custom.id = 1;
    custom.name = u8"My chairs 椅子";
    custom.groups = 255;
    custom.values[0] = 8;
    auto edited = apply(current, custom, 1);
    assert(edited[0] == 0xa508);
    edited[0] ^= 4;
    assert(edited[0] == 0xa50c && edited[1] == current[1]);
    auto clear = apply(current, recipes.back(), 255);
    assert(clear[0] == 0xa500 && clear[1] == 0x8000 && clear[2] == 0x8000 && clear[3] == 0);
    assert(clear[4] == 0x8300 && clear[8] == 0x8100);
    assert(apply(current, paint, 2, 1) == current);
    fails([&] { apply(current, paint, 4); });
    custom.values[3] = 8;
    fails([&] { apply(current, custom, 4); });
    custom.values[3] = 0;
    auto bytes = serialize({custom});
    auto parsed = deserialize(bytes);
    assert(parsed.size() == 1 && parsed[0].name == custom.name &&
           parsed[0].values == custom.values && parsed[0].groups == custom.groups);
    assert(serialize(parsed) == bytes && deserialize(serialize({})).empty());
    for (size_t n = 0; n < bytes.size(); n++) {
        Bytes shorter(bytes.begin(), bytes.begin() + n);
        fails([&] { deserialize(shorter); });
    }
    auto bad = bytes;
    bad[0] ^= 1;
    fails([&] { deserialize(bad); });
    bad = bytes;
    bad.push_back(0);
    fails([&] { deserialize(bad); });
    fails([&] { serialize({custom, custom}); });
    for (const std::string& name : std::vector<std::string>{"",
                                                            " leading",
                                                            "trailing ",
                                                            "line\nbreak",
                                                            std::string("bad\0name", 8),
                                                            std::string("\xc0\xaf", 2),
                                                            std::string("\xed\xa0\x80", 3),
                                                            std::string("\xf4\x90\x80\x80", 4)})
        assert(!validName(name));
    assert(validName(u8"Lamp 💡"));
    std::vector<Preset> limit;
    for (unsigned i = 1; i <= 256; i++) {
        auto p = custom;
        p.id = i;
        limit.push_back(p);
    }
    assert(deserialize(serialize(limit)).size() == 256);
    custom.id = 257;
    limit.push_back(custom);
    fails([&] { serialize(limit); });
    std::set<std::string> keys;
    for (const auto& topic : sccuratorhelp::topics) {
        assert(keys.insert(topic.key).second && strlen(topic.title) && strlen(topic.text));
    }
    assert(sccuratorhelp::matches("PRESETS").size() > 0 &&
           sccuratorhelp::matches("no-such-feature-123").empty());
    auto about = sccuratorhelp::about();
    assert(about.find(L"funnykiddy") != std::wstring::npos &&
           about.find(L"AI-assisted") != std::wstring::npos &&
           about.find(CURATOR_VERSION_W) != std::wstring::npos &&
           about.find(CURATOR_UPDATED_W) != std::wstring::npos &&
           about.find(L"rebuild") == std::wstring::npos);
    puts("PASS: optional explicit preset scopes, before/after customization, unselected group and "
         "high-byte "
         "preservation, coupled buy-mode fields, absent fields and recognized-category clearing");
    puts("PASS: custom preset Unicode/bounds/serialization, corrupt/truncated/duplicate rejection; "
         "Help search/topics and About identity/credit/date");
    if (argc == 3) {
        fs::path directory(argv[1]), out(argv[2]);
        fs::create_directories(out);
        for (const char* name : {"jack.iff",
                                 "SmallWoodTable1.iff",
                                 "ShotGun1.iff",
                                 "hsbedtimebed.iff",
                                 "8DSsmldungeonstairs.iff",
                                 "bb_aircraftpainting1.iff",
                                 "bb_aircraftpainting2.iff"}) {
            auto input = read(directory / name);
            sccatalog::Document start(input);
            auto primary = start.objects[0].id;
            sccatalog::Changes manual;
            manual.words[sccatalog::Price] = start.value(primary, sccatalog::Price) ^ 1;
            manual.words[sccatalog::Room] = start.value(primary, sccatalog::Room) ^ 1;
            auto before = start.edit(primary, manual);
            sccatalog::Document doc(before);
            Settings settings{};
            unsigned present = 0;
            for (size_t i = 0; i < fields.size(); i++) {
                settings[i] = doc.value(primary, fields[i]);
                if (doc.has(primary, fields[i]))
                    present |= 1u << i;
            }
            auto preset = apply(settings, paint, 2, present);
            sccatalog::Changes changes;
            for (size_t i = 0; i < fields.size(); i++)
                if (present & (1u << i))
                    changes.words[fields[i]] = preset[i];
            auto applied = doc.edit(primary, changes);
            sccatalog::Document check(applied);
            assert(check.value(primary, sccatalog::Price) == manual.words[sccatalog::Price] &&
                   check.value(primary, sccatalog::Room) == manual.words[sccatalog::Room]);
            sccatalog::Changes afterward;
            afterward.words[sccatalog::Room] = check.value(primary, sccatalog::Room) ^ 4;
            auto after = check.edit(primary, afterward);
            sccatalog::Document final(after);
            assert(final.value(primary, sccatalog::Function) ==
                       check.value(primary, sccatalog::Function) &&
                   final.value(primary, sccatalog::Subcategory) ==
                       check.value(primary, sccatalog::Subcategory));
            write(out / (std::string(name) + ".before.iff"), before);
            write(out / (std::string(name) + ".preset.iff"), applied);
            write(out / (std::string(name) + ".after.iff"), after);
            assert(read(directory / name) == input);
            printf("PASS: %s: preset preserves prior manual price/room edits; later manual "
                   "customization remains possible; source unchanged\n",
                   name);
        }
    }
}
