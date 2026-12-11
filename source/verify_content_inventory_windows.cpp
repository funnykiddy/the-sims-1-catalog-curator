/* SPDX-License-Identifier: MPL-2.0
 * Self-contained Windows inventory check using a disposable installation tree.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "content_inventory_ui.hpp"
#include <cassert>

namespace fs = std::filesystem;

static sc::Bytes object() {
    auto definition = scwrite::newResource("OBJD", 7, 0, "=Fixture");
    definition.data.resize(190);
    definition.data[0] = 138;
    definition.data[28] = 0x42;
    sc::Bytes bytes(64);
    memcpy(bytes.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    scwrite::append(bytes, definition);
    // Exercise an archived member spanning more than one I/O step.
    auto extra = scwrite::newResource("DATA", 1, 0, "Extra");
    extra.data.resize(266000);
    scwrite::append(bytes, extra);
    return bytes;
}
struct Member {
    std::string name;
    sc::Bytes bytes;
    bool malformed = false;
};
static sc::Bytes archive(const std::vector<Member>& members) {
    sc::Bytes bytes{'F', 'A', 'R', '!', 'b', 'y', 'A', 'Z', 1, 0, 0, 0, 0, 0, 0, 0};
    sc::Bytes manifest;
    auto put = [](sc::Bytes& data, uint32_t value) {
        for (int n = 0; n < 4; ++n)
            data.push_back(uint8_t(value >> (n * 8)));
    };
    put(manifest, uint32_t(members.size()));
    for (const auto& member : members) {
        put(manifest, uint32_t(member.bytes.size()) + member.malformed);
        put(manifest, uint32_t(member.bytes.size()));
        put(manifest, uint32_t(bytes.size()));
        put(manifest, uint32_t(member.name.size()));
        manifest.insert(manifest.end(), member.name.begin(), member.name.end());
        bytes.insert(bytes.end(), member.bytes.begin(), member.bytes.end());
    }
    for (int n = 0; n < 4; ++n)
        bytes[12 + n] = uint8_t(bytes.size() >> (n * 8));
    bytes.insert(bytes.end(), manifest.begin(), manifest.end());
    return bytes;
}
static void run(scinventory::Scan& scan) {
    size_t steps = 0;
    while (scan.active()) {
        scan.step();
        assert(++steps < 10000);
    }
    scan.finish();
}
static void writeFixture(const fs::path& path, const sc::Bytes& bytes) {
    try {
        scbackup::writeChecked(path.wstring(), bytes);
    } catch (const std::exception& error) {
        throw std::runtime_error("Cannot write test fixture " + path.u8string() + ": " +
                                 error.what());
    }
}
int wmain() try {
    wchar_t temp[MAX_PATH + 1]{}, name[MAX_PATH + 1]{};
    assert(GetTempPathW(MAX_PATH, temp) && GetTempFileNameW(temp, L"civ", 0, name));
    assert(DeleteFileW(name) && CreateDirectoryW(name, nullptr));
    struct Cleanup {
        fs::path root;
        ~Cleanup() {
            std::error_code ec;
            fs::remove_all(root, ec);
        }
    } cleanup{name};
    // CI's Temp environment can contain an 8.3 alias. The scan requires
    // the actual folder, as it would receive from the folder picker.
    wchar_t fullName[32768]{};
    auto length = GetLongPathNameW(name, fullName, DWORD(std::size(fullName)));
    assert(length && length < std::size(fullName));
    const fs::path root(std::wstring(fullName, length));
    scidwin::scope(root.wstring());
    const fs::path skins = root / "Skins";
    assert(fs::create_directory(skins));
    auto iff = object();
    sc::Bytes surface(64);
    memcpy(surface.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    auto farBytes = archive({{"packed.iff", iff},
                             {"tiles/pattern.flr", surface},
                             {"bad.iff", {'x'}, true},
                             {"Skins/Texture.bmp", {'b'}},
                             {"UI.bmp", {'c'}}});
    writeFixture(root / "loose.iff", iff);
    writeFixture(root / "objects.FAR", farBytes);
    writeFixture(root / "broken.far", {'x'});
    writeFixture(root / "Wall.WLL", surface);
    // Extended-length Windows paths require native separators between components.
    writeFixture(skins / "Loose.BMP", {'b'});
    writeFixture(skins / "Mesh.SKN", {'s'});
    writeFixture(root / "unrelated.bmp", {'c'});
    scinventory::Scan scan(root.wstring(), {});
    run(scan);
    if (scan.report.partial || scan.report.warnings != 2 || scan.report.archives != 1)
        fputs(scan.report.warningPreview.c_str(), stderr);
    assert(!scan.report.partial && scan.report.warnings == 2 && scan.report.archives == 1);
    assert((scan.report.counts == std::array<size_t, 4>{2, 1, 1, 3}));
    auto csv = scan.report.csv(), digest = scsha256::digest(iff);
    auto first = csv.find(digest);
    assert(first != csv.npos && csv.find(digest, first + 1) != csv.npos);
    assert(csv.find("\"'=Fixture\",\"0x00000042\",\"7\"") != csv.npos);
    assert(csv.find("\"objects.FAR\",\"packed.iff\"") != csv.npos);
    assert(csv.find("\"Skins\\Loose.BMP\",\"\",\"1\",\"" + scsha256::digest({'b'}) + "\"") !=
           csv.npos);
    assert(csv.find("\"Skins\\Mesh.SKN\",\"\",\"1\",\"" + scsha256::digest({'s'}) + "\"") !=
           csv.npos);
    assert(csv.find("bad.iff") != csv.npos && csv.find("unrelated.bmp") == csv.npos);
    auto destination = (root / "Report.csv").wstring();
    scReport::write(scReport::inspect(destination, true), csv, true);
    assert(scbackup::read(destination) == sc::Bytes(csv.begin(), csv.end()));
    assert(scbackup::read((root / "objects.FAR").wstring()) == farBytes);
    assert(scbackup::read((root / "loose.iff").wstring()) == iff);

    scinventory::Options opts;
    opts.archives = false;
    opts.recursive = false;
    scinventory::Scan shallow(root.wstring(), opts);
    run(shallow);
    assert((shallow.report.counts == std::array<size_t, 4>{1, 1, 0, 0}));
    assert(shallow.report.warnings == 0 && shallow.report.archives == 0);

    scinventory::Scan stopped(root.wstring(), {});
    while (!stopped.report.rows && stopped.active())
        stopped.step();
    stopped.finish("Stopped by test");
    assert(!stopped.active() && stopped.report.partial && stopped.report.rows > 0);
    puts("PASS: loose and FAR records, matching fingerprints, skipped entries, scope and partial "
         "CSV");
    return 0;
} catch (const std::exception& error) {
    fprintf(stderr, "FAIL: %s\n", error.what());
    return 1;
}
