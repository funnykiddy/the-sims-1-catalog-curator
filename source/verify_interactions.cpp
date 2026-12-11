/* SPDX-License-Identifier: MPL-2.0 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "interactions.hpp"
#include <cassert>
#include <filesystem>
#include <functional>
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
static void le(Bytes& out, uint32_t n, unsigned width) {
    for (unsigned i = 0; i < width / 8; i++)
        out.push_back(uint8_t(n >> (8 * i)));
}
static Bytes rawTable(int version = 8, bool compressed = false) {
    Bytes b;
    le(b, 1, 16);
    le(b, version, 16);
    if (version == 9)
        b.push_back(compressed ? 1 : 0);
    std::vector<std::pair<uint32_t, unsigned>> fields = {
        {4106, 16}, {4103, 16}, {16, 32}, {0xa5000021, 32}, {0, 32}};
    if (version > 6)
        fields.push_back({3, 32});
    fields.insert(fields.end(), {{scinteract::floatBits(0.02f), 32}, {50, 32}, {0xffffffff, 32}});
    for (int i = 0; i < 16; i++) {
        if (version > 6)
            fields.push_back({i == 15 ? 5u : 0u, 16});
        fields.push_back({i == 15 ? 25u : 0u, 16});
        if (version > 6)
            fields.push_back({i == 15 ? 7u : 0u, 16});
    }
    if (!compressed) {
        for (const auto& f : fields)
            le(b, f.first, f.second);
    } else {
        // Independent fixture encoder: explicit signed range selection and
        // vector of bits, without using the production BitOutput/encodeField.
        std::vector<bool> bits;
        auto append = [&](uint32_t n, unsigned width) {
            for (unsigned k = width; k; k--)
                bits.push_back((n >> (k - 1)) & 1);
        };
        for (auto f : fields) {
            if (!f.first) {
                bits.push_back(false);
                continue;
            }
            bits.push_back(true);
            int64_t signedValue =
                f.second == 16
                    ? (f.first < 32768 ? int64_t(f.first) : int64_t(f.first) - 65536)
                    : (f.first < 0x80000000 ? int64_t(f.first) : int64_t(f.first) - 0x100000000LL);
            const unsigned a[] = {5, 8, 13, 16}, c[] = {6, 11, 21, 32};
            const auto* widths = f.second == 16 ? a : c;
            unsigned code = 0;
            while (code < 3 && (signedValue < -(int64_t(1) << (widths[code] - 1)) ||
                                signedValue >= (int64_t(1) << (widths[code] - 1))))
                code++;
            append(code, 2);
            append(f.first, widths[code]);
        }
        while (bits.size() % 8)
            bits.push_back(true);
        for (size_t i = 0; i < bits.size(); i += 8) {
            uint8_t n = 0;
            for (int j = 0; j < 8; j++)
                n = uint8_t((n << 1) | bits[i + j]);
            b.push_back(n);
        }
    }
    b.insert(b.end(), {0xa7, 0x19, 0x55});
    return b;
}
static Bytes header() {
    Bytes h(64);
    memcpy(h.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    return h;
}
static scwrite::Resource object(int id, int table, int family = 0, int sub = 0) {
    auto r = scwrite::newResource("OBJD", uint16_t(id), 16, "Object");
    r.data.resize(216);
    r.data[0] = 138;
    sccatalog::put(r.data, 14, uint16_t(table));
    sccatalog::put(r.data, 20, uint16_t(family));
    sccatalog::put(r.data, 22, uint16_t(sub));
    return r;
}
static Bytes sample() {
    auto table = scwrite::newResource("TTAB", 129, 16, "Menu");
    table.data = rawTable(9, true);
    auto names = scwrite::newResource("TTAs", 129, 16, "Menu names");
    names.data = {0xfd, 0xff, 4, 0};
    auto add = [&](int lang, const char* name, const char* comment) {
        names.data.push_back(uint8_t(lang));
        names.data.insert(names.data.end(), name, name + strlen(name));
        names.data.push_back(0);
        names.data.insert(names.data.end(), comment, comment + strlen(comment));
        names.data.push_back(0);
    };
    add(1, "View", "English comment");
    add(1, "Unused", "Keep");
    add(3, "Regarder", "French comment");
    add(3, "Inutilise", "Keep");
    names.data.insert(names.data.end(), {0xa3, 0x17});
    auto opaque = scwrite::newResource("ZZZZ", 17, 0x1234, "Opaque");
    opaque.data = {4, 6, 8, 3};
    return scwrite::rebuild(header(), {object(1, 129), table, names, opaque});
}
static void codec() {
    for (unsigned width : {16u, 32u})
        for (uint32_t v : {0u,     1u,     15u,    16u,         31u,         32u,        63u,
                           64u,    127u,   128u,   1023u,       1024u,       4095u,      4096u,
                           32767u, 32768u, 65535u, 0x7fffffffu, 0x80000000u, 0xffffffffu}) {
            if (width == 16)
                v &= 65535;
            scinteract::BitOutput out;
            scinteract::encodeField(out, v, width);
            size_t p = 0;
            auto read = [&](unsigned n) {
                uint32_t result = 0;
                for (unsigned i = 0; i < n; i++)
                    result = (result << 1) | scinteract::bit(out.data, p++);
                return result;
            };
            uint32_t actual = 0;
            if (read(1)) {
                const unsigned a[] = {5, 8, 13, 16}, b[] = {6, 11, 21, 32};
                unsigned n = (width == 16 ? a : b)[read(2)];
                actual = read(n);
                if (n < 32 && (actual & (1u << (n - 1))))
                    actual |= ~((1u << n) - 1);
            }
            if (width == 16)
                actual &= 65535;
            assert(actual == v);
        }
    for (int version = 4; version <= 9; version++)
        for (bool compressed : {false, true}) {
            if (version != 9 && compressed)
                continue;
            auto b = rawTable(version, compressed);
            scinteract::Table table(b);
            assert(table.edited({}) == b && table.entries.size() == 1 && table.version == version &&
                   table.encoded == compressed);
            auto& entry = table.entries[0];
            assert(table.value(entry.action) == 4106 && table.value(entry.joining) == 0xffffffff &&
                   entry.motives.size() == 16);
            std::map<size_t, uint32_t> edits = {
                {entry.flags, table.value(entry.flags) ^ scinteract::noAdult},
                {entry.autonomy, 100},
                {entry.motives[15].delta, 200}};
            if (entry.motives[15].minimum)
                edits[*entry.motives[15].minimum] = uint16_t(-20);
            if (entry.motives[15].personality)
                edits[*entry.motives[15].personality] = 12;
            auto changed = table.edited(edits);
            scinteract::Table check(changed);
            assert(check.version == version && check.encoded == compressed);
            for (size_t i = 0; i < table.fields.size(); i++)
                assert(check.fields[i].value == table.value(i, edits));
            assert(std::equal(b.end() - 3, b.end(), changed.end() - 3));
            assert(check.edited({}) == changed);
            fails([&] { table.edited({{entry.action, 123}}); });
            fails([&] { table.edited({{entry.flags, 0}}); });
            fails([&] { table.edited({{entry.motives[0].delta, 4}}); });
            if (entry.motives[15].personality)
                fails([&] { table.edited({{*entry.motives[15].personality, 65535}}); });
            fails([&] { table.edited({{entry.attenuationValue, 0x7f800000}}); });
            size_t end = (table.endBit() + 7) / 8;
            for (size_t n = 0; n < end; n++) {
                Bytes shortData(b.begin(), b.begin() + n);
                fails([&] { scinteract::Table incomplete(shortData); });
            }
        }
    auto b = rawTable(9, true);
    b[4] = 2;
    fails([&] { scinteract::Table invalid(b); });
    b = rawTable();
    b[2] = 10;
    fails([&] { scinteract::Table invalid(b); });
    b = rawTable();
    b[0] = 0xff;
    b[1] = 0xff;
    fails([&] { scinteract::Table invalid(b); });
    scinteract::Table empty(Bytes{0, 0});
    assert(empty.entries.empty() && empty.edited({}) == Bytes({0, 0}));
    // One encoded entry with one motive and zero-filled scalar fields.
    // The compressed payload is 20 bits, with its final four bits missing.
    Bytes tail{1, 0, 9, 0, 1, 0x20, 0x20};
    fails([&] { scinteract::Table strict(tail); });
    scinteract::Table preview(tail, scinteract::ReadMode::Preview);
    assert(preview.hasMissingTail() && preview.endBit() == tail.size() * 8 + 4 &&
           preview.entries.size() == 1 && preview.entries.front().motives.size() == 1);
    fails([&] { preview.edited({}); });
    tail.pop_back();
    fails([&] { scinteract::Table tooShort(tail, scinteract::ReadMode::Preview); });
    puts("PASS: a four-bit encoded tail can be previewed, with writes and deeper truncation "
         "refused");
    puts("PASS: TTAB versions 4-9, compressed integer boundaries, unchanged raw fields/trailing "
         "bytes, no-op identity and malformed/budget/unknown-field protection");
}
static void documents() {
    auto b = sample();
    scinteract::Document doc(b, 1);
    assert(!doc.shared && doc.tableId == 129 && doc.names && doc.nameRecord(0, 1) == 0 &&
           doc.nameRecord(0, 3) == 2);
    scinteract::Changes c;
    c.names[0] = "Look here";
    auto& entry = doc.table.entries[0];
    c.fields[entry.flags] = doc.table.value(entry.flags) ^ scinteract::noChild;
    auto out = doc.edited(c);
    scinteract::Document check(out, 1);
    assert(check.names->records[0].value == "Look here");
    for (size_t i = 0; i < doc.names->records.size(); i++) {
        assert(check.names->records[i].comment == doc.names->records[i].comment &&
               check.names->records[i].language == doc.names->records[i].language);
        if (i != 0)
            assert(check.names->records[i].value == doc.names->records[i].value);
    }
    assert(check.names->tail == doc.names->tail);
    assert(doc.edited({}) == b);
    fails([&] {
        scinteract::Changes bad;
        bad.names[1] = "unrelated";
        doc.edited(bad);
    });
    auto resources = doc.catalog.resources;
    resources.push_back(object(2, 129));
    scinteract::Document shared(scwrite::rebuild(b, resources), 1);
    assert(shared.shared);
    fails([&] { shared.edited(c); });
    resources = doc.catalog.resources;
    sccatalog::put(resources[0].data, 20, 1);
    sccatalog::put(resources[0].data, 22, 65535);
    resources.push_back(object(2, 129, 1, 0));
    scinteract::Document family(scwrite::rebuild(b, resources), 1);
    assert(!family.shared);
    family.edited(c);
    resources = doc.catalog.resources;
    sccatalog::put(resources[0].data, 14, 65535);
    fails([&] { scinteract::Document missing(scwrite::rebuild(b, resources), 1); });
    resources = doc.catalog.resources;
    resources.erase(resources.begin() + 2);
    scinteract::Document unnamed(scwrite::rebuild(b, resources), 1);
    assert(!unnamed.names);
    scinteract::Changes flags;
    flags.fields[unnamed.table.entries[0].flags] =
        unnamed.table.value(unnamed.table.entries[0].flags) ^ scinteract::noAdult;
    unnamed.edited(flags);
    puts("PASS: selected OBJD table mapping, multilingual name/comment/tail preservation, missing "
         "names, shared-object protection and physical-family support");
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
    codec();
    documents();
    if (argc < 2) {
        puts("NOTE: supplied IFF fixture checks skipped; pass their folder.");
        return 0;
    }
    std::filesystem::path root(argv[1]),
        out = argc >= 3 ? std::filesystem::path(argv[2]) : std::filesystem::path();
    if (!out.empty())
        std::filesystem::create_directories(out);
    for (const char* name : {"jack.iff",
                             "hsbedtimebed.iff",
                             "8DSsmldungeonstairs.iff",
                             "ShotGun1.iff",
                             "bb_aircraftpainting1.iff",
                             "bb_aircraftpainting2.iff"}) {
        auto original = load(root / name);
        sccatalog::Document catalog(original);
        auto primary = catalog.objects[0].id;
        scinteract::Document doc(original, primary);
        assert(!doc.shared && doc.names && !doc.table.entries.empty() &&
               doc.edited({}) == original);
        auto& entry = doc.table.entries[0];
        scinteract::Changes changes;
        changes.fields[entry.flags] = doc.table.value(entry.flags) ^ scinteract::noAdult;
        changes.fields[entry.autonomy] = 51;
        auto index = doc.nameRecord(0, 1);
        assert(index);
        changes.names[*index] = "Interaction test";
        if (entry.motives.size() > 15) {
            const auto& m = entry.motives[15];
            changes.fields[m.delta] = 37;
            if (m.minimum)
                changes.fields[*m.minimum] = 3;
            if (m.personality)
                changes.fields[*m.personality] = 7;
        }
        auto changed = doc.edited(changes);
        scinteract::Document check(changed, primary);
        assert(check.table.version == doc.table.version &&
               check.table.encoded == doc.table.encoded);
        assert(check.names->records[*index].value == "Interaction test");
        for (size_t i = 0; i < doc.table.fields.size(); i++)
            assert(check.table.fields[i].value == doc.table.value(i, changes.fields));
        auto before = doc.catalog.resources, after = check.catalog.resources;
        size_t j = 0;
        for (size_t i = 0; i < before.size(); i++)
            if (before[i].type() != "rsmp") {
                while (after[j].type() == "rsmp")
                    j++;
                if (i != doc.tableResource && (!doc.nameResource || i != *doc.nameResource))
                    assert(before[i].header == after[j].header && before[i].data == after[j].data);
                j++;
            }
        for (size_t i = 0; i < doc.names->records.size(); i++) {
            assert(check.names->records[i].comment == doc.names->records[i].comment &&
                   check.names->records[i].language == doc.names->records[i].language);
            if (i != *index)
                assert(check.names->records[i].value == doc.names->records[i].value);
        }
        sccatalog::Changes category;
        category.words[sccatalog::Price] = uint16_t(catalog.value(primary, sccatalog::Price) ^ 1);
        auto merged = check.catalog.edit(primary, category);
        scinteract::Document combined(merged, primary);
        assert(combined.table.original == check.table.original &&
               combined.catalog.value(primary, sccatalog::Price) ==
                   category.words[sccatalog::Price]);
        assert(load(root / name) == original);
        if (!out.empty()) {
            save(out / (std::string(name) + ".interactions.iff"), changed);
            save(out / (std::string(name) + ".combined.iff"), merged);
        }
        printf("PASS: %s: primary %u uses local TTAB %u v%u; %zu entries edited and reopened, "
               "other resources preserved; catalog edits combine; input unchanged\n",
               name,
               primary,
               doc.tableId,
               doc.table.version,
               doc.table.entries.size());
    }
    auto wood = load(root / "SmallWoodTable1.iff");
    sccatalog::Document catalog(wood);
    fails([&] { scinteract::Document missing(wood, catalog.objects[0].id); });
    puts("PASS: object without local interaction table is explained and not modified");
}
