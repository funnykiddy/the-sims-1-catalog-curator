/* SPDX-License-Identifier: MPL-2.0 */
#include "object_ids.hpp"
#include "folder_scan.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <functional>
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
static void put(sc::Bytes& bytes, size_t p, uint32_t v, size_t n = 2) {
    assert(p + n <= bytes.size());
    for (size_t i = 0; i < n; i++)
        bytes[p + i] = uint8_t(v >> (8 * i));
}
static scwrite::Resource
obj(uint16_t id, uint32_t guid, uint16_t master = 0, int16_t sub = 0, uint32_t version = 138) {
    auto r = scwrite::newResource("OBJD", id, 0, "A resource");
    r.data.resize(216);
    put(r.data, 0, version, 4);
    put(r.data, 20, master);
    put(r.data, 22, uint16_t(sub));
    put(r.data, 28, guid, 4);
    put(r.data, 82, 5000);
    return r;
}
static sc::Bytes file(const std::vector<scwrite::Resource>& resources) {
    sc::Bytes b(64);
    memcpy(b.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    for (auto& r : resources)
        scwrite::append(b, r);
    return b;
}
static void write(const fs::path& path, const std::string& text) {
    std::ofstream f(path, std::ios::binary);
    f.write(text.data(), text.size());
    assert(f.good());
}
static sc::Bytes read(const fs::path& path) {
    FILE* f = fopen(path.string().c_str(), "rb");
    assert(f);
    auto bytes = sc::readFile(f);
    fclose(f);
    return bytes;
}
int main(int argc, char** argv) {
    assert(scsha256::digest({}) ==
           "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    sc::Bytes abc{'a', 'b', 'c'};
    assert(scsha256::digest(abc) ==
           "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    sc::Bytes million(1000000, 'a');
    assert(scsha256::digest(million) ==
           "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    sc::Bytes pattern(8193);
    for (size_t i = 0; i < pattern.size(); i++)
        pattern[i] = uint8_t(i * 113);
    for (size_t step : {1, 13, 55, 64, 65, 1024}) {
        scsha256::Hash h;
        for (size_t p = 0; p < pattern.size(); p += step)
            h.update(pattern.data() + p, std::min(step, pattern.size() - p));
        assert(h.hex() == scsha256::digest(pattern) && h.hex() == h.hex());
    }
    auto text = scwrite::newResource("CTSS", 5000, 0, "Catalog");
    sccatalog::StringTable table({0xff, 0xff, 0, 0});
    table.records = {{1, "=HYPERLINK(\"https://invalid.example\")\r\nCafé 中文", ""},
                     {1, "Description", ""}};
    text.data = table.bytes();
    auto original = file({obj(2, 0x12345678, 42, 0),
                          obj(1, 0xf1234567, 42, -1),
                          obj(3, 0xffffffff, 42, 1),
                          obj(4, 0),
                          obj(5, 0x76543210, 99, 0),
                          text});
    auto before = original;
    auto parsed = scids::parse(original);
    assert(parsed.definitions.size() == 5 && parsed.warnings.empty());
    assert(parsed.definitions[0].guid == 0x12345678 && parsed.definitions[0].primary == 1 &&
           parsed.definitions[1].primary == 1 && parsed.definitions[2].primary == 1);
    assert(parsed.definitions[4].primary == -1);
    assert(parsed.definitions[0].catalogName &&
           parsed.definitions[0].name == table.records[0].value);
    for (uint32_t version : {136, 138, 139, 140, 141, 142}) {
        auto r = obj(1, 0x01020304, 0, 0, version);
        size_t size = version == 136                       ? 160
                      : version == 138                     ? 190
                      : version == 139                     ? 192
                      : (version == 140 || version == 141) ? 194
                                                           : 210;
        r.data.resize(size);
        auto v = scids::parse(file({r}));
        assert(v.definitions.size() == 1 && v.definitions[0].guid == 0x01020304);
        r.data.pop_back();
        auto truncated = scids::parse(file({r}));
        assert(truncated.definitions.empty() && truncated.warnings.size() == 1);
    }
    auto unsupported = scids::parse(file({obj(1, 123, 0, 0, 999), obj(2, 456)}));
    assert(unsupported.definitions.size() == 1 && unsupported.warnings.size() == 1);
    auto shortDef = obj(3, 123);
    shortDef.data.resize(3);
    assert(scids::parse(file({shortDef})).warnings.size() == 1);
    auto ambiguous = scids::parse(file({obj(1, 1, 42, -1), obj(2, 2, 42, -1), obj(3, 3, 42, 0)}));
    assert(ambiguous.definitions[2].primary == -1);
    fails([&] { scids::parse(file({obj(1, 111), obj(1, 222)})); });
    auto tail = original;
    tail.push_back(0xa3);
    assert(scids::parse(tail).definitions.size() == 5);
    tail.push_back(0xa3);
    fails([&] { scids::parse(tail); });
    scids::Inventory inv;
    inv.scope = u8"C:\\中文\\Objects";
    inv.started = "2026-12-04 12:00:00 (local)";
    inv.add(u8"C:\\中文\\Objects\\A.iff", "A.iff", original);
    inv.add(u8"C:\\中文\\Objects\\FolderB\\A.iff", "FolderB\\A.iff", original);
    inv.discovered = 2;
    inv.finished = true;
    inv.regroup();
    assert(inv.groups.size() == 5 && inv.copies() == 4 && inv.potential() == 0);
    assert(inv.groups.front().guid == 0 && inv.groups.front().finding == scids::Finding::Zero);
    assert(scids::matched(inv, inv.groups.back(), "F1234567") ||
           scids::matched(inv, inv.groups.back(), "4294967295"));
    assert(scids::matched(inv, inv.groups[1], "folderb") &&
           !scids::matched(inv, inv.groups[1], "No such path"));
    auto variant = original;
    variant.back() ^= 1;
    inv.add("C:\\Different.iff", "Different.iff", variant);
    inv.discovered++;
    inv.regroup();
    assert(inv.potential() == 4 && inv.copies() == 0);
    for (const auto& g : inv.groups) {
        assert(g.identicalAt.at(0) == 2 && g.identicalAt.at(1) == 2 && !g.identicalAt.count(2));
    }
    assert(original == before);
    scids::Inventory within;
    within.add("same.iff", "same.iff", file({obj(1, 77), obj(2, 77)}));
    within.regroup();
    assert(within.potential() == 1 && within.groups[0].finding == scids::Finding::WithinFile);
    within.add("copy.iff", "copy.iff", file({obj(1, 77), obj(2, 77)}));
    within.regroup();
    assert(within.groups[0].finding == scids::Finding::Potential);
    scids::Inventory limited;
    limited.definitionLimit = 1;
    fails([&] { limited.add("x", "x", original); });
    assert(limited.files.empty() && limited.rows.empty());
    limited.finished = true;
    limited.limited = true;
    assert(limited.status().find("partial") != std::string::npos);
    limited.cancelled = true;
    assert(limited.status().find("Stopped") != std::string::npos);
    scids::Inventory broken;
    broken.finished = true;
    broken.failed = 1;
    assert(broken.status().find("omissions") != std::string::npos);
    for (int i = 0; i < 2100; i++)
        broken.issue("path", "failure");
    assert(broken.issues.size() == 2000);
    for (const auto& value : {"=cmd()", "  +cmd()", "-cmd()", "@cmd()", "\tcmd", "\rcmd"})
        assert(scids::csvCell(value).substr(0, 2) == "\"'");
    assert(scids::csvCell("a,\"b\"\n") == "\"a,\"\"b\"\"\n\"");
    assert(scids::hex(0xffffffff) == "FFFFFFFF" && scids::hex(0x01020304) == "01020304");
    assert(scids::matched(inv, inv.groups.back(), "0xFFFFFFFF") &&
           !scids::matched(inv, inv.groups.back(), "0"));
    if (argc >= 2) {
        auto output = fs::u8path(argv[argc - 1]);
        fs::create_directories(output);
        inv.failed = 1;
        inv.discovered++;
        inv.issue("C:\\bad.iff", "Invalid IFF resource length");
        write(output / "synthetic.csv", scids::csv(inv));
        write(output / "synthetic.txt", scids::plain(inv));
        std::string hashes;
        for (size_t n = 0; n <= 130; n++) {
            sc::Bytes b(n);
            for (size_t i = 0; i < n; i++)
                b[i] = uint8_t(i * 31);
            hashes += std::to_string(n) + " " + scsha256::digest(b) + "\n";
        }
        hashes += "8193 " + scsha256::digest(pattern) + "\n";
        write(output / "hashes.txt", hashes);
        if (argc == 3) {
            scids::Inventory fixtures;
            fixtures.scope = argv[1];
            fixtures.started = "Fixture regression";
            scscan::Scanner scanner(fs::u8path(argv[1]), false);
            std::vector<scscan::File> files;
            while (scanner.active())
                scanner.step(files);
            for (const auto& f : files) {
                auto bytes = read(f.full);
                auto hash = scsha256::digest(bytes);
                fixtures.add(f.full.u8string(), f.relative.u8string(), bytes);
                assert(scsha256::digest(read(f.full)) == hash);
            }
            fixtures.discovered = files.size();
            fixtures.finished = true;
            fixtures.regroup();
            write(output / "fixtures.csv", scids::csv(fixtures));
            assert(fixtures.files.size() >= 7);
        }
    }
    puts("PASS: SHA-256 empty, abc, million-a and incremental block-boundary vectors");
    puts("PASS: all supported OBJD versions; bounded GUID parsing; multi-tile families, orphan "
         "parts, zero and unsigned IDs");
    puts("PASS: identical copies, different-content matches, repeated IDs in one IFF; "
         "unknown/truncated definitions and atomic limits");
    puts("PASS: searchable inventory, Unicode/multiline CSV, spreadsheet-formula protection and "
         "explicit partial/omitted scan status");
}
