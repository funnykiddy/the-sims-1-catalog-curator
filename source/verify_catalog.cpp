/* SPDX-License-Identifier: MPL-2.0 */
#include "catalog.hpp"
#include "previews.hpp"
#include "far.hpp"
#include <cassert>
#include <filesystem>
#include <functional>

static void fails(const std::function<void()>& f) {
    bool rejected = false;
    try {
        f();
    } catch (const std::exception&) {
        rejected = true;
    }
    assert(rejected);
}
static sc::Bytes header() {
    sc::Bytes b(64, 0);
    memcpy(b.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    return b;
}
static scwrite::Resource object(uint16_t id, uint16_t strings) {
    auto r = scwrite::newResource("OBJD", id, 16, "Test object");
    r.data.resize(216);
    r.data[0] = 138;
    sccatalog::put(r.data, sccatalog::Strings, strings);
    sccatalog::put(r.data, sccatalog::Room, 0x8040);
    sccatalog::put(r.data, sccatalog::Price, 120);
    return r;
}
static sc::Bytes synthetic() {
    auto o = object(1, 2010), t = scwrite::newResource("CTSS", 2010, 16, "Catalog");
    t.data = {0xfd, 0xff, 4, 0};
    auto add = [&](uint8_t lang, const char* value, const char* comment) {
        t.data.push_back(lang);
        t.data.insert(t.data.end(), value, value + strlen(value));
        t.data.push_back(0);
        t.data.insert(t.data.end(), comment, comment + strlen(comment));
        t.data.push_back(0);
    };
    add(1, "Original name", "Name comment");
    add(1, "Original description", "Description comment");
    add(3, "Nom français", "Commentaire");
    add(3, "Description française", "Keep this comment");
    auto extra = scwrite::newResource("ZZZZ", 42, 0xf123, "Unknown resource");
    extra.data = {1, 4, 7, 3, 0xff, 0, 19};
    return scwrite::rebuild(header(), {o, t, extra});
}
static void compareUnedited(const sccatalog::Document& before,
                            const sccatalog::Document& after,
                            uint16_t edited) {
    for (const auto& r : before.resources)
        if (r.type() != "rsmp") {
            const scwrite::Resource* now = nullptr;
            for (const auto& n : after.resources)
                if (n.type() == r.type() && n.id() == r.id())
                    now = &n;
            assert(now);
            if (r.type() == "OBJD" && r.id() == edited) {
                assert(now->data.size() == r.data.size());
                for (size_t i = 0; i < r.data.size(); i++)
                    if (i != sccatalog::Price && i != sccatalog::Price + 1 &&
                        i != sccatalog::Room && i != sccatalog::Room + 1)
                        assert(now->data[i] == r.data[i]);
            } else if (!(r.type() == "CTSS" && r.id() == before.value(edited, sccatalog::Strings)))
                assert(now->data == r.data);
            for (size_t i = 0; i < r.header.size(); i++)
                if (i < 4 || i >= 8)
                    assert(now->header[i] == r.header[i]);
        }
}
static sc::Bytes exercise(const sc::Bytes& input) {
    sccatalog::Document doc(input);
    auto id = doc.objects[0].id;
    auto table = doc.strings(id);
    assert(table.indexes(1).size() >= 2);
    assert(doc.edit(id, {}) == input);
    sccatalog::Changes changes;
    changes.words[sccatalog::Price] = 54321;
    changes.words[sccatalog::Room] = uint16_t(doc.value(id, sccatalog::Room) ^ 1);
    std::string longDescription(8192, 'x');
    longDescription.replace(123, 10, "long text!");
    changes.text.push_back({1, "Catalog Curator test", longDescription});
    auto output = doc.edit(id, changes);
    sccatalog::Document edited(output);
    compareUnedited(doc, edited, id);
    auto next = edited.strings(id);
    assert(edited.value(id, sccatalog::Price) == 54321);
    assert(edited.value(id, sccatalog::Room) == (doc.value(id, sccatalog::Room) ^ 1));
    assert(table.records.size() == next.records.size());
    auto keys = table.indexes(1);
    for (size_t i = 0; i < table.records.size(); i++) {
        assert(table.records[i].language == next.records[i].language);
        assert(table.records[i].comment == next.records[i].comment);
        if (i != keys[0] && i != keys[1])
            assert(table.records[i].value == next.records[i].value);
    }
    assert(next.records[keys[0]].value == "Catalog Curator test" &&
           next.records[keys[1]].value == longDescription);
    fails([&] {
        sccatalog::Changes bad;
        bad.words[28] = 0;
        doc.edit(id, bad);
    });
    return output;
}
static void textFormats() {
    for (int format : {0, -1, -2, -3}) {
        sc::Bytes b;
        scwrite::le(b, uint16_t(format), 2);
        scwrite::le(b, 2, 2);
        for (const char* s : {"Name", "Description"}) {
            if (format == -3)
                b.push_back(1);
            if (format == 0)
                b.push_back(uint8_t(strlen(s)));
            b.insert(b.end(), s, s + strlen(s));
            if (format != 0)
                b.push_back(0);
            if (format <= -2) {
                b.push_back('c');
                b.push_back(0);
            }
        }
        b.push_back(0xaa);
        b.push_back(0x55);
        sccatalog::StringTable t(b);
        assert(t.bytes() == b);
        t.records[0].value = "Changed";
        auto out = t.bytes();
        sccatalog::StringTable check(out);
        assert(check.records[0].value == "Changed");
        assert(check.tail == sc::Bytes({0xaa, 0x55}));
        if (format == 0) {
            t.records[0].value = std::string(256, 'a');
            fails([&] { t.bytes(); });
        } else {
            t.records[0].value = std::string("a\0b", 3);
            fails([&] { t.bytes(); });
        }
        // Every cut inside a declared record must be rejected.
        for (size_t cut = 0; cut < b.size() - 2; cut++) {
            sc::Bytes shortData(b.begin(), b.begin() + cut);
            fails([&] { sccatalog::StringTable incomplete(shortData); });
        }
    }
    fails([] { sccatalog::StringTable invalid(sc::Bytes({0xfc, 0xff, 0, 0})); });
}
static void archives() {
    for (bool shortName : {true, false}) {
        sc::Bytes h = {'F', 'A', 'R', '!', 'b', 'y', 'A', 'Z'};
        scwrite::le(h, 1);
        scwrite::le(h, 100);
        auto offset = scfar::manifestOffset(h, 200);
        assert(offset == 100);
        sc::Bytes table;
        scwrite::le(table, 1);
        scwrite::le(table, 20);
        scwrite::le(table, 20);
        scwrite::le(table, 16);
        scwrite::le(table, 9, shortName ? 2 : 4);
        const char* name = "chair.iff";
        table.insert(table.end(), name, name + 9);
        auto entries = scfar::readManifest(table, 100 + table.size(), 100);
        assert(entries.size() == 1 && entries[0].name == name && entries[0].size == 20 &&
               entries[0].offset == 16 && entries[0].readable());
        auto mismatch = table;
        mismatch[8] = 12;
        auto unsupported = scfar::readManifest(mismatch, 100 + mismatch.size(), 100);
        assert(unsupported.size() == 1 && unsupported[0].size == 20 &&
               unsupported[0].storedSize == 12 && !unsupported[0].readable());
        auto invalid = table;
        invalid[12] = 99;
        fails([&] { scfar::readManifest(invalid, 100 + invalid.size(), 100); });
        for (size_t cut = 0; cut < table.size(); cut++) {
            sc::Bytes truncated(table.begin(), table.begin() + cut);
            fails([&] { scfar::readManifest(truncated, 200, 100); });
        }
    }
}
static void multipleObjects() {
    sccatalog::Document original(synthetic());
    auto resources = original.resources;
    resources.push_back(object(2, 2010));
    sccatalog::Document multi(scwrite::rebuild(original.original, resources));
    assert(multi.objects.size() == 2 && multi.sharedStrings(1));
    fails([&] { multi.thumbnail(); });
    fails([&] {
        sccatalog::Changes c;
        c.text.push_back({1, "name", "description"});
        multi.edit(1, c);
    });
    sccatalog::Changes changes;
    changes.words[sccatalog::Price] = 432;
    auto edited = multi.edit(2, changes);
    sccatalog::Document result(edited);
    assert(result.value(2, sccatalog::Price) == 432 && result.value(1, sccatalog::Price) == 120);
    auto shorter = object(4, 2010);
    shorter.data.resize(160);
    resources = {shorter, original.resources[1]};
    sccatalog::Document old(scwrite::rebuild(header(), resources));
    assert(!old.has(4, sccatalog::Magic));
    fails([&] {
        sccatalog::Changes c;
        c.words[sccatalog::Magic] = 1;
        old.edit(4, c);
    });
}
static void expansionChecks() {
    auto b = scwrite::newResource("BHAV", 4096, 16, "Compatibility check");
    b.data.resize(36);
    sccatalog::put(b.data, 0, 0x8002);
    sccatalog::put(b.data, 2, 2);
    for (int i = 0; i < 2; i++) {
        size_t p = 12 + i * 12;
        sccatalog::put(b.data, p, 2);
        sccatalog::put(b.data, p + 4, 20);
        sccatalog::put(b.data, p + 6, i ? 8 : 3);
        b.data[p + 9] = 8;
        b.data[p + 10] = 6;
        b.data[p + 11] = 7;
    }
    sccatalog::Document doc(synthetic());
    auto resources = doc.resources;
    resources.push_back(b);
    sccatalog::Document with(scwrite::rebuild(doc.original, resources));
    assert(with.expansionCheck() == 8);
    resources.back().data[12 + 12 + 10] = 0;
    sccatalog::Document changed(scwrite::rebuild(doc.original, resources));
    assert(changed.expansionCheck() == 3);
}
int main(int argc, char** argv) {
    textFormats();
    archives();
    multipleObjects();
    expansionChecks();
    exercise(synthetic());
    puts("PASS: all TS1 catalog string formats, long descriptions, language/comment/tail "
         "preservation, malformed-input rejection");
    puts("PASS: catalog edits preserve unknown resources, identifiers, sprite/script bytes and "
         "unedited OBJD words; no-op saves are identical");
    puts("PASS: shared-text and multiple-catalog protections, missing-field rejection, read-only "
         "FAR v1a/v1b manifests");
    if (argc >= 2)
        for (int i : {1, 2}) {
            auto path = std::filesystem::path(argv[1]) /
                        ("bb_aircraftpainting" + std::to_string(i) + ".iff");
            FILE* f = fopen(path.string().c_str(), "rb");
            auto bytes = sc::readFile(f);
            fclose(f);
            auto output = exercise(bytes);
            if (argc >= 3) {
                std::filesystem::create_directories(argv[2]);
                auto out = std::filesystem::path(argv[2]) /
                           ("edited-painting" + std::to_string(i) + ".iff");
                f = fopen(out.string().c_str(), "wb");
                sc::writeFile(f, output);
                fclose(f);
            }
            f = fopen(path.string().c_str(), "rb");
            assert(sc::readFile(f) == bytes);
            fclose(f);
            sccatalog::Document doc(bytes);
            auto thumb = doc.thumbnail();
            assert(thumb.catalogCount == 10);
            sc::Iff iff(bytes);
            assert(sc::objectParts(iff, doc.objects[0].id).size() == 2);
            fails([&] { sc::objectParts(iff, 999); });
            auto generated = scpreview::decode(sc::bitmap(sc::render(bytes)));
            assert(generated.w == 37 && generated.h == 37);
        }
    if (argc >= 2)
        puts("PASS: both supplied fixtures support catalog round trips and embedded thumbnails "
             "without modifying the input files");
    else
        puts("NOTE: supplied-file fixture checks skipped; pass a fixture directory to include "
             "them.");
}
