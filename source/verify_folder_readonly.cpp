/* SPDX-License-Identifier: MPL-2.0 */
#include "folder_readonly.hpp"
#include <cassert>
#include <fstream>
#include <map>
#include <set>
#include <chrono>
#include <cstdio>
namespace fs = std::filesystem;
static void write(const fs::path& path) {
    std::ofstream file(path, std::ios::binary);
    file << "attribute-only input; not a parsed IFF";
    assert(file.good());
}
static void complete(scattrfolder::Plan& plan) {
    size_t steps = 0;
    while (plan.phase() == scattrfolder::Phase::Scanning) {
        plan.step(1);
        assert(++steps < 10000);
    }
}
static bool refused(const scattrfolder::Plan& plan) {
    try {
        plan.paths();
        return false;
    } catch (const std::exception&) {
        return true;
    }
}
static std::set<std::string> names(const scattrfolder::Plan& plan, const fs::path& root) {
    std::set<std::string> out;
    for (const auto& p : plan.paths())
        out.insert(p.lexically_relative(root).generic_u8string());
    return out;
}
int main() {
    auto base = fs::temp_directory_path() /
                ("curator-folder-attrs-" +
                 std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    struct Cleanup {
        fs::path path;
        ~Cleanup() {
            std::error_code ec;
            fs::remove_all(path, ec);
        }
    } cleanup{base};
    auto root = base / "FolderA", deep = root / "FolderB" / "FolderC", sibling = base / "Outside";
    fs::create_directories(deep);
    fs::create_directories(sibling);
    fs::create_directories(root / "Empty");
    for (auto p : {root / "same.iff",
                   deep / "same.iff",
                   deep / "UPPER.IFF",
                   deep / fs::u8path("café.iff"),
                   root / "wall.WLL",
                   deep / "tile.FLR",
                   root / "readme.txt",
                   root / "old.iff.bak",
                   sibling / "outside.iff"})
        write(p);
    std::error_code ec;
    fs::create_directory_symlink(sibling, root / "External", ec);
    bool link = !ec;
    std::map<fs::path, std::pair<std::string, fs::file_time_type>> originals;
    for (auto i = fs::recursive_directory_iterator(base); i != fs::recursive_directory_iterator{};
         ++i)
        if (i->is_regular_file() && !i->is_symlink()) {
            std::ifstream f(i->path(), std::ios::binary);
            originals[i->path()] = {std::string(std::istreambuf_iterator<char>(f), {}),
                                    fs::last_write_time(i->path())};
        }
    // An unfinished/limited browser scan must not disable or truncate a fresh
    // folder plan. No grid selection, text filter or parsed object is needed.
    scscan::Scanner browser(root, true, 1);
    std::vector<scscan::File> partial;
    browser.step(partial, 1);
    assert(browser.active());
    scattrfolder::Plan plan(root, true, sccontent::Kind::Objects);
    assert(refused(plan));
    plan.step(1);
    assert(plan.phase() == scattrfolder::Phase::Scanning && refused(plan));
    complete(plan);
    auto expected = std::set<std::string>{"same.iff",
                                          "FolderB/FolderC/same.iff",
                                          "FolderB/FolderC/UPPER.IFF",
                                          u8"FolderB/FolderC/café.iff"};
    assert(plan.phase() == scattrfolder::Phase::Ready && names(plan, root) == expected &&
           plan.scan().skippedLinks == size_t(link));
    while (browser.active())
        browser.step(partial, 128);
    assert(browser.limitReached);
    scattrfolder::Plan afterLimited(root, true, sccontent::Kind::Objects);
    complete(afterLimited);
    assert(names(afterLimited, root) == expected);
    scattrfolder::Plan shallow(root, false, sccontent::Kind::Objects);
    complete(shallow);
    assert(names(shallow, root) == std::set<std::string>{"same.iff"});
    scattrfolder::Plan walls(root, true, sccontent::Kind::Walls);
    complete(walls);
    assert(names(walls, root) == std::set<std::string>{"wall.WLL"});
    scattrfolder::Plan floors(root, true, sccontent::Kind::Floors);
    complete(floors);
    assert(names(floors, root) == std::set<std::string>{"FolderB/FolderC/tile.FLR"});
    scattrfolder::Plan stopped(root, true, sccontent::Kind::Objects);
    stopped.step(2);
    stopped.cancel();
    stopped.step(1000);
    assert(stopped.phase() == scattrfolder::Phase::Stopped && refused(stopped));
    plan.cancel();
    assert(refused(plan));
    scattrfolder::Plan limited(root, true, sccontent::Kind::Objects, 2);
    complete(limited);
    assert(limited.phase() == scattrfolder::Phase::Incomplete && refused(limited));
    scattrfolder::Plan directories(root, true, sccontent::Kind::Objects, 100, 1);
    complete(directories);
    assert(directories.phase() == scattrfolder::Phase::Incomplete && refused(directories));
    scattrfolder::Plan empty(root / "Empty", true, sccontent::Kind::Objects);
    complete(empty);
    assert(empty.phase() == scattrfolder::Phase::Empty && refused(empty));
    // Later filesystem arrivals are included by the next invocation, without
    // rebuilding the browser. An already reviewed plan remains a snapshot.
    write(root / "new.iff");
    assert(names(afterLimited, root) == expected);
    scattrfolder::Plan fresh(root, true, sccontent::Kind::Objects);
    complete(fresh);
    expected.insert("new.iff");
    assert(names(fresh, root) == expected);
    for (auto& entry : originals) {
        std::ifstream f(entry.first, std::ios::binary);
        assert(std::string(std::istreambuf_iterator<char>(f), {}) == entry.second.first &&
               fs::last_write_time(entry.first) == entry.second.second);
    }
    puts("PASS: folder read-only preparation is independent of unfinished/limited browser results, "
         "text filtering, selection and IFF parsing");
    puts("PASS: exact recursive/shallow type scopes preserve duplicate/Unicode paths and skip "
         "links; a fresh invocation discovers new files");
    puts("PASS: cancellation, empty scopes and scan limits expose no applyable paths; preparation "
         "preserves all file bytes and write times");
}
