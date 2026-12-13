/* SPDX-License-Identifier: MPL-2.0
 * Self-contained Windows inventory check using a disposable installation tree.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "main_window.hpp"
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
static void browserChecks(const fs::path& root, const sc::Bytes& iff) {
    auto out = root / "Extracted";
    assert(fs::create_directory(out));
    auto multi = iff;
    auto second = scwrite::newResource("OBJD", 8, 0, "Other");
    second.data.resize(190);
    second.data[0] = 138;
    second.data[82] = 9;
    scwrite::append(multi, second);
    auto strings = scwrite::newResource("CTSS", 9, 0, "Catalog");
    sccatalog::StringTable table({0xff, 0xff, 0, 0});
    table.records = {{1, "Orange flowers", ""}, {1, "Autumn bouquet", ""}};
    strings.data = table.bytes();
    scwrite::append(multi, strings);
    auto pack = root / "garden.far";
    auto original = archive({{"one/plant.iff", iff},
                             {"broken.iff", {'x'}},
                             {"two/plant.iff", multi},
                             {"../away.iff", iff},
                             {"NUL.iff", iff},
                             {"file:stream.iff", iff},
                             {"two/plant.iff", iff},
                             {"blue.wll", iff},
                             {"green.flr", iff}});
    writeFixture(pack, original);
    app::FarReader reader(pack.wstring());
    auto always = [](size_t, const auto&) { return true; };
    auto kind = sccontent::Kind::Objects;
    auto summary = scextract::run(reader, {0, 1, 2, 3, 4, 5}, kind, out.wstring(), true, always);
    assert(summary.saved == 3 && summary.renamed == 1 && summary.failed == 3);
    assert(scbackup::read((out / "plant.iff").wstring()) == iff);
    assert(scbackup::read((out / "plant (2).iff").wstring()) == multi);
    assert(!fs::exists(root / "away.iff") && fs::exists(out / "away.iff"));
    assert(
        scextract::run(reader, {7}, sccontent::Kind::Walls, out.wstring(), false, always).saved ==
        1);
    assert(
        scextract::run(reader, {8}, sccontent::Kind::Floors, out.wstring(), false, always).saved ==
        1);
    assert(scbackup::read((out / "blue.wll").wstring()) == iff);
    assert(scbackup::read((out / "green.flr").wstring()) == iff);
    auto skipped = scextract::run(reader, {0, 2}, kind, out.wstring(), false, always);
    assert(skipped.skipped == 2 && !skipped.saved);
    auto cancelled = scextract::run(
        reader, {0, 2}, kind, out.wstring(), true, [](size_t i, const auto&) { return i == 0; });
    assert(cancelled.saved == 1 && !fs::exists(out / "plant (4).iff"));
    assert(scbackup::read((out / "plant.iff").wstring()) == iff);
    assert(scbackup::read(pack.wstring()) == original);
    scsearch::Index index;
    scinventory::Options options;
    options.include[3] = false;
    scinventory::Scan search(root.wstring(), options);
    search.visit = [&](auto type, const auto& source, const auto& bytes, int entry) {
        index.add(root.wstring(), type, source, bytes, entry);
    };
    run(search);
    bool found = false, loose = false, packed = false;
    app::Location match;
    for (auto& hit : index.rows) {
        if (hit.key.find(L"autumn bouquet") != hit.key.npos && hit.entry == 2) {
            match = hit.location();
            assert(match.path == pack.wstring() && match.primary == 8 && match.archive);
            found = true;
        }
        if (hit.key.find(L"0x00000042") != hit.key.npos) {
            if (hit.entry < 0)
                loose = true;
            else
                packed = true;
        }
    }
    assert(found && loose && packed);

    // Exercise actual Win32 controls without invoking startup vault maintenance.
    scui::instance = GetModuleHandleW(nullptr);
    scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    INITCOMMONCONTROLSEX init{sizeof(init), ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES};
    assert(InitCommonControlsEx(&init));
    app::State state;
    auto owner = CreateWindowExW(0,
                                 L"STATIC",
                                 L"Test",
                                 WS_OVERLAPPEDWINDOW,
                                 0,
                                 0,
                                 800,
                                 600,
                                 nullptr,
                                 nullptr,
                                 scui::instance,
                                 nullptr);
    assert(owner);
    state.hwnd = owner;
    SetWindowLongPtrW(owner, GWLP_USERDATA, (LONG_PTR)&state);
    state.list =
        scui::control(owner, WC_LISTVIEWW, L"", app::Files, LVS_ICON | LVS_SHAREIMAGELISTS);
    state.object = scui::control(owner, L"COMBOBOX", L"", app::ObjectChoice, CBS_DROPDOWNLIST);
    state.objectLabel = scui::label(owner, L"");
    state.filter = scui::edit(owner, app::Filter);
    state.preview = scui::label(owner, L"");
    state.badge = scui::label(owner, L"");
    state.status = scui::label(owner, L"");
    app::navigate(&state, match);
    assert(state.doc && state.doc->objects.size() == 2 && state.primary == 8);
    for (int event : {CBN_SETFOCUS, CBN_DROPDOWN, CBN_CLOSEUP, CBN_KILLFOCUS})
        app::procedure(
            owner, WM_COMMAND, MAKEWPARAM(app::ObjectChoice, event), (LPARAM)state.object);
    SendMessageW(state.object, CB_SETCURSEL, 0, 0);
    app::procedure(
        owner, WM_COMMAND, MAKEWPARAM(app::ObjectChoice, CBN_SELCHANGE), (LPARAM)state.object);
    assert(state.primary == 7 && state.viewerSelection.primary == 7);
    SetWindowTextW(state.filter, L"plant");
    app::filter(&state, state.selectedPath);
    assert(app::selectedItems(&state).size() == 1);
    assert(state.items.at(size_t(state.selected)).archiveIndex == 2);
    app::selectAll(&state, true);
    assert(app::selectedItems(&state).size() == 3);
    app::loadArchive(&state, (root / "objects.FAR").wstring());
    assert(state.back.size() == 1);
    app::travel(&state, true);
    assert(state.current == pack.wstring() && app::selectedItems(&state).size() == 3 &&
           app::query(&state) == L"plant");
    app::travel(&state, false);
    assert(state.current == (root / "objects.FAR").wstring() && state.forward.empty());
    DestroyWindow(owner);
    ImageList_Destroy(state.images);
    puts("PASS: batch collision, unsafe paths, cancellation, search, archive dropdown and "
         "navigation");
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
    browserChecks(root, iff);
    puts("PASS: loose and FAR records, matching fingerprints, skipped entries, scope and partial "
         "CSV");
    return 0;
} catch (const std::exception& error) {
    fprintf(stderr, "FAIL: %s\n", error.what());
    return 1;
}
