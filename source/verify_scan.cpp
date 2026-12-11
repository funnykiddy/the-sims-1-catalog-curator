/* SPDX-License-Identifier: MPL-2.0 */
#include "folder_scan.hpp"
#include "content_inventory.hpp"
#include <cassert>
#include <fstream>
#include <set>
#include <chrono>

namespace fs = std::filesystem;
static void write(const fs::path& path) {
    std::ofstream file(path, std::ios::binary);
    file << "test bytes";
    assert(file.good());
}
static std::vector<scscan::File> collect(scscan::Scanner& scan, size_t budget = 2) {
    std::vector<scscan::File> result;
    size_t calls = 0;
    while (scan.active()) {
        scan.step(result, budget);
        assert(++calls < 100000);
    }
    return result;
}
int main() {
    auto unique = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    auto base = fs::temp_directory_path() / ("simcat-scan-" + unique);
    fs::create_directories(base);
    struct Cleanup {
        fs::path path;
        ~Cleanup() {
            std::error_code ec;
            fs::permissions(path, fs::perms::owner_all, fs::perm_options::add, ec);
            fs::remove_all(path, ec);
        }
    } cleanup{base};
    auto root = base / "FolderA", deep = root / "FolderB" / "FolderC", outside = base / "Outside";
    fs::create_directories(deep);
    fs::create_directories(root / "Empty");
    fs::create_directories(outside);
    write(root / "chair.iff");
    write(deep / "chair.iff");
    write(deep / "BED.IFF");
    write(deep / "not-an-object.txt");
    write(deep / "old.iff.bak");
    write(outside / "outside.iff");
    // Include non-ASCII paths without locale-dependent wide-string conversion.
    auto international = root / fs::u8path("中文") / fs::u8path("café.iff");
    fs::create_directories(international.parent_path());
    write(international);
    std::error_code ec;
    fs::create_directory_symlink(outside, root / "External-link", ec);
    bool linked = !ec;
    ec.clear();
    fs::create_directory_symlink(root, deep / "Cycle-link", ec);
    bool cycle = !ec;
    ec.clear();
    fs::create_symlink(outside / "outside.iff", root / "file-link.iff", ec);
    bool fileLink = !ec;
    scscan::Scanner all(root, true);
    std::vector<scscan::File> first;
    all.step(first, 1);
    assert(first.empty() && all.active());
    auto files = collect(all);
    assert(files.size() == 4 && all.found == 4 && !all.limitReached);
    std::set<std::string> relative;
    for (const auto& f : files) {
        assert(fs::exists(f.full));
        assert(f.full.lexically_relative(root) == f.relative);
        relative.insert(f.relative.generic_u8string());
    }
    assert(relative.count("chair.iff") && relative.count("FolderB/FolderC/chair.iff") &&
           relative.count("FolderB/FolderC/BED.IFF") && relative.count(u8"中文/café.iff"));
    assert(all.skippedLinks == size_t(linked) + size_t(cycle) + size_t(fileLink));
    scscan::Scanner shallow(root, false);
    auto top = collect(shallow, 1);
    assert(top.size() == 1 && top[0].relative == "chair.iff");
    scscan::Scanner onlyDeep(deep, true);
    auto children = collect(onlyDeep);
    assert(children.size() == 2);
    for (const auto& f : children)
        assert(f.relative.parent_path().empty());
    scscan::Scanner cancelled(root, true);
    cancelled.step(first, 2);
    cancelled.cancel();
    std::vector<scscan::File> after;
    cancelled.step(after, 1000);
    assert(after.empty() && !cancelled.active());
    scscan::Scanner limited(root, true, 2);
    auto partial = collect(limited);
    assert(partial.size() == 2 && limited.limitReached);
    fs::remove(deep / "chair.iff");
    scscan::Scanner refreshed(root, true);
    assert(collect(refreshed).size() == 3);
    assert(scscan::iffName("object.IFF") && !scscan::iffName("object.iff.bak") &&
           !scscan::iffName(".iff"));
    write(root / "brick.WLL");
    write(deep / "tile.FLR");
    write(deep / "wall.wll");
    write(deep / "old.flr.bak");
    scscan::Scanner walls(root, true, 100000, 100000, sccontent::Kind::Walls);
    assert(collect(walls).size() == 2);
    scscan::Scanner floors(root, true, 100000, 100000, sccontent::Kind::Floors);
    assert(collect(floors).size() == 1);
    scscan::Scanner shallowWalls(root, false, 100000, 100000, sccontent::Kind::Walls);
    assert(collect(shallowWalls).size() == 1);
    scscan::Scanner objectsAgain(root, true);
    assert(collect(objectsAgain).size() == 3);
    fs::create_directories(root / "GameData" / "SkinsBuy");
    write(root / "GameData" / "SkinsBuy" / "Body.BMP");
    write(root / "Image.bmp");
    write(deep / "Objects.FAR");
    scinventory::Options inventory;
    scscan::Scanner mixed(
        root, true, 100000, 100000, sccontent::Kind::Objects, [&](const fs::path& path) {
            return inventory.matches(path.u8string());
        });
    auto contents = collect(mixed);
    assert(contents.size() == 8);
    using scinventory::Kind;
    assert(inventory.classify("SKINS\\Head.BMP") == Kind::Skin);
    assert(inventory.classify("Head.BMP", "GameData/textures.FAR") == Kind::Skin);
    assert(inventory.classify("Skins/Head.bmp", "Expansion.far") == Kind::Skin);
    assert(inventory.classify("Unrelated.bmp", "UI.far") == Kind::None);
    inventory.include[0] = false;
    inventory.archives = false;
    assert(!inventory.matches("objects.far") && !inventory.matches("chair.iff"));
    assert(inventory.matches("GameData/Skins/Body.bmp"));
    scinventory::Report report;
    report.partial = true;
    report.append(Kind::Object,
                  {"loose.iff", "", "2026-12-11T00:00:00Z", ""},
                  "=Name",
                  12,
                  "hash",
                  "0x00000001",
                  "1");
    report.append(Kind::Object,
                  {"Objects.far", "packed.iff", "", "2026-12-11T00:00:00Z"},
                  "Name",
                  12,
                  "hash",
                  "0x00000001",
                  "1");
    report.issue({"Bad.far", "broken.iff", "", ""}, "Unreadable entry");
    auto csv = report.csv();
    assert(report.counts[0] == 2 && csv.find("Partial scan") != csv.npos);
    assert(csv.find("\"'=Name\",\"0x00000001\"") != csv.npos);
    assert(csv.find("\"loose.iff\",\"\",\"12\",\"hash\",\"2026-12-11T00:00:00Z\",\"\"") !=
           csv.npos);
    assert(
        csv.find("\"Objects.far\",\"packed.iff\",\"12\",\"hash\",\"\",\"2026-12-11T00:00:00Z\"") !=
        csv.npos);
    assert(csv.find("\"Warning\",\"\",\"\",\"\",\"\",\"Bad.far\",\"broken.iff\"") != csv.npos);
    puts("PASS: content inventory discovery, skin contexts, duplicate GUIDs, CSV dates and "
         "warnings");
    puts("PASS: FolderA recursively includes FolderB/FolderC objects; shallow mode includes only "
         "the chosen folder");
    puts("PASS: duplicate filenames retain distinct full paths; uppercase extensions and Unicode "
         "subfolders work");
    puts("PASS: links outside the folder and directory cycles are skipped; scans are incremental "
         "and cancellable");
    puts("PASS: refresh removes deleted results and file-count limits are reported without "
         "silently overflowing");
    puts("PASS: Objects, Walls and Floors modes isolate their extensions, include uppercase names "
         "and respect subfolder scope");
}
