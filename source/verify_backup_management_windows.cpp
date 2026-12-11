/* SPDX-License-Identifier: MPL-2.0
 * Windows-only integration checks. Creates its own temporary vault and IFFs;
 * does not use the user's real backup folder or game directory.
 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "backup_management_windows.hpp"
#include "image_export.hpp"
#include "wall_angles_windows.hpp"
#include <cassert>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <stdexcept>
static void expectFailure(const char* action, const std::function<void()>& f) {
    try {
        f();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error(std::string("Expected rejection: ") + action);
}
static sc::Bytes iff(int value) {
    sc::Bytes h(64);
    memcpy(h.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    auto r = scwrite::newResource("TEST", 1, 16, "Temporary fixture");
    r.data.resize(size_t(value + 1), uint8_t(value));
    return scwrite::rebuild(h, {r});
}
struct Temp {
    std::wstring path;
    Temp() {
        wchar_t base[32768], name[32768];
        assert(GetTempPathW(32768, base) && GetTempFileNameW(base, L"scb", 0, name));
        assert(DeleteFileW(name) && CreateDirectoryW(name, nullptr));
        path = name;
    }
    ~Temp() {
        std::error_code ec;
        for (std::filesystem::recursive_directory_iterator it(path, ec), end; !ec && it != end;
             it.increment(ec))
            if (!it->is_directory(ec))
                SetFileAttributesW(it->path().c_str(), FILE_ATTRIBUTE_NORMAL);
        std::filesystem::remove_all(path, ec);
    }
};
static scmanagewin::Record find(const std::wstring& vault, const std::wstring& path) {
    auto list = scmanagewin::inventory(vault);
    for (const auto& r : list.records)
        if (r.path == path)
            return r;
    throw std::runtime_error("Expected backup is missing");
}
static void verifyVaultLocation() {
    Temp fresh;
    auto newVault = fresh.path + L"\\The Sims 1 Catalog Curator\\Backups";
    assert(scbackup::rootAt(fresh.path, false) == newVault && !scbackup::directory(newVault));
    assert(scbackup::rootAt(fresh.path) == newVault && scbackup::directory(newVault));

    Temp upgrade;
    auto oldParent = upgrade.path + L"\\SimCategorizer";
    auto oldVault = oldParent + L"\\Backups";
    auto newParent = upgrade.path + L"\\The Sims 1 Catalog Curator";
    newVault = newParent + L"\\Backups";
    scbackup::mkdir(oldParent);
    scbackup::mkdir(oldVault);
    std::wstring source = upgrade.path + L"\\chair.iff", sibling = oldParent + L"\\settings.txt";
    auto original = iff(1), other = iff(2);
    scbackup::writeChecked(sibling, other);
    auto stored = scbackup::store(oldVault, source, original);
    // Occupy the destination with a file so the vault rename must fail.
    scbackup::mkdir(newParent);
    scbackup::writeChecked(newVault, other);
    assert(scbackup::rootAt(upgrade.path) == oldVault);
    assert(scbackup::read(stored) == original && scbackup::read(newVault) == other);
    assert(DeleteFileW(scbackup::longPath(newVault).c_str()));
    assert(scbackup::rootAt(upgrade.path) == newVault && !scbackup::directory(oldVault));
    auto moved = find(newVault, newVault + stored.substr(oldVault.size()));
    assert(moved.source == source && scbackup::read(moved.path) == original);
    assert(scbackup::read(sibling) == other);
    auto review = scmanagewin::review(newVault, moved, source);
    assert(scmanagewin::restore(newVault, moved, review, true).changed);
    assert(scbackup::read(source) == original);

    // An older app can recreate its vault after the upgrade. A conflicting
    // name must keep both contents and the recorded original IFF path.
    scbackup::mkdir(oldVault);
    auto folder = scbackup::objectFolder(oldVault, source);
    auto collision = folder + L"\\" + scfiles::basename(moved.path);
    auto unrelated = folder + L"\\notes.txt";
    scbackup::writeChecked(collision, other);
    scbackup::writeChecked(unrelated, original);
    assert(scbackup::rootAt(upgrade.path) == newVault && scbackup::read(moved.path) == original);
    auto listing = scmanagewin::inventory(newVault);
    assert(listing.records.size() == 2);
    for (const auto& record : listing.records) {
        assert(record.source == source);
        if (record.path != moved.path)
            assert(scbackup::read(record.path) == other && record.captured == moved.captured);
    }
    assert(scfiles::missing(collision) && scbackup::read(unrelated) == original);
    assert(scbackup::rootAt(upgrade.path) == newVault &&
           scmanagewin::inventory(newVault).records.size() == 2);
    puts("PASS: renamed vault, blocked-destination retry, mixed-folder migration and collision "
         "safety");
}
static void verifyWallAngleIo() {
    scfiles::ComSession apartment;
    assert(SUCCEEDED(apartment.hr));
    Temp temp;
    auto png = temp.path + L"\\angle-中文.png";
    sc::Image image(2, 2);
    image.px = {{199, 88, 22, 255}, {22, 127, 199, 128}, {0, 0, 0, 0}, {44, 55, 66, 255}};
    scbackup::writeChecked(png, scimageexport::png(image));
    auto decoded = scwallwin::readPng(png, 2, 2);
    assert(decoded.w == 2 && decoded.h == 2);
    assert(std::equal(image.px.begin(), image.px.end(), decoded.px.begin(), scwall::equal));
    expectFailure("PNG with the wrong dimensions", [&] { scwallwin::readPng(png, 2, 3); });
    auto wrong = temp.path + L"\\wrong.png";
    scbackup::writeChecked(wrong, sc::nativeBitmap(image));
    expectFailure("BMP renamed to PNG", [&] { scwallwin::readPng(wrong, 2, 2); });

    auto wall = temp.path + L"\\wall.wll", vault = temp.path + L"\\vault";
    const auto before = iff(1), after = iff(2);
    scbackup::mkdir(vault);
    scbackup::writeChecked(wall, before);
    assert(SetFileAttributesW(wall.c_str(), FILE_ATTRIBUTE_READONLY));
    expectFailure("save to a read-only wall", [&] { scwallwin::save(wall, before, after, vault); });
    assert(scbackup::read(wall) == before && scmanagewin::inventory(vault).records.empty());
    assert(SetFileAttributesW(wall.c_str(), FILE_ATTRIBUTE_NORMAL));
    auto saved = scwallwin::save(wall, before, after, vault);
    assert(saved.changed && scbackup::read(saved.backup) == before &&
           scbackup::read(wall) == after);
    expectFailure("save from an outdated wall snapshot",
                  [&] { scwallwin::save(wall, before, iff(3), vault); });
    assert(scbackup::read(wall) == after && scmanagewin::inventory(vault).records.size() == 1);
    puts("PASS: native PNG import, reviewed wall save, verified backup and stale edit refusal");
}
int wmain() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        verifyVaultLocation();
        verifyWallAngleIo();
        Temp temp;
        auto vault = temp.path + L"\\Backups", objects = temp.path + L"\\Objects",
             source = objects + L"\\chair.iff";
        scbackup::mkdir(vault);
        scbackup::mkdir(objects);
        const auto old = iff(1), current = iff(2), other = iff(3);
        scbackup::writeChecked(source, current);
        auto stored = scbackup::store(vault, source, old);
        auto record = find(vault, stored);
        assert(record.source == source);
        auto review = scmanagewin::review(vault, record, source);
        auto restored = scmanagewin::restore(vault, record, review, true);
        assert(restored.changed && !restored.undo.empty());
        assert(scbackup::read(source) == old && scbackup::read(restored.undo) == current);
        // Successive backup captures can have the same Windows clock timestamp.
        // Use the exact undo path from each restore instead of inventory order.
        auto undo = find(vault, restored.undo);
        review = scmanagewin::review(vault, undo, source);
        auto undone = scmanagewin::restore(vault, undo, review, true);
        assert(undone.changed && !undone.undo.empty());
        assert(scbackup::read(source) == current && scbackup::read(undone.undo) == old);
        // Refuse ReplaceFile by holding a separate non-delete-shared handle.
        // A failed restore with an intact original must not displace the
        // selected backup with a redundant provisional undo copy.
        record = find(vault, undone.undo);
        review = scmanagewin::review(vault, record, source);
        size_t beforeFailure = scmanagewin::inventory(vault).records.size();
        {
            scbackup::File blocker(CreateFileW(
                source.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr));
            assert(blocker.h != INVALID_HANDLE_VALUE);
            expectFailure("replacement while another reader denies delete sharing",
                          [&] { scmanagewin::restore(vault, record, review, true); });
        }
        assert(scbackup::read(source) == current && scbackup::read(record.path) == old &&
               scmanagewin::inventory(vault).records.size() == beforeFailure);
        auto flags = GetFileAttributesW(source.c_str());
        assert(SetFileAttributesW(source.c_str(), flags | FILE_ATTRIBUTE_READONLY));
        review = scmanagewin::review(vault, record, source);
        restored = scmanagewin::restore(vault, record, review, true);
        assert(restored.changed && scbackup::read(source) == old);
        assert(GetFileAttributesW(source.c_str()) == (flags | FILE_ATTRIBUTE_READONLY));
        assert(SetFileAttributesW(source.c_str(), flags));
        // An identical restore has no replacement and does not rotate backups.
        stored = scbackup::store(vault, source, old);
        record = find(vault, stored);
        size_t count = scmanagewin::inventory(vault).records.size();
        review = scmanagewin::review(vault, record, source);
        restored = scmanagewin::restore(vault, record, review, true);
        assert(!restored.changed && restored.undo.empty() &&
               scmanagewin::inventory(vault).records.size() == count);
        auto recovered = objects + L"\\recovered.iff";
        review = scmanagewin::review(vault, record, recovered);
        restored = scmanagewin::restore(vault, record, review, false);
        assert(restored.changed && restored.undo.empty() && scbackup::read(recovered) == old &&
               scbackup::read(record.path) == old);
        auto race = objects + L"\\arrived.iff";
        review = scmanagewin::review(vault, record, race);
        scbackup::writeChecked(race, other);
        expectFailure("restore to a destination created after review",
                      [&] { scmanagewin::restore(vault, record, review, false); });
        assert(scbackup::read(race) == other);
        // Changes after review, including attribute-only changes, must abort.
        review = scmanagewin::review(vault, record, source);
        assert(SetFileAttributesW(source.c_str(), flags | FILE_ATTRIBUTE_READONLY));
        expectFailure("restore after the destination's attributes changed",
                      [&] { scmanagewin::restore(vault, record, review, true); });
        assert(scbackup::read(source) == old);
        assert(SetFileAttributesW(source.c_str(), flags));
        // A held backup cannot be renamed, deleted or written behind the UI.
        {
            scmanagewin::Lease held(vault, record);
            assert(!DeleteFileW(record.path.c_str()));
            HANDLE write = CreateFileW(record.path.c_str(),
                                       GENERIC_WRITE,
                                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                       nullptr,
                                       OPEN_EXISTING,
                                       0,
                                       nullptr);
            assert(write == INVALID_HANDLE_VALUE);
        }
        // A replaced .bak at the same name cannot inherit an earlier approval.
        assert(DeleteFileW(record.path.c_str()));
        scbackup::writeChecked(record.path, other);
        expectFailure("review a replaced backup",
                      [&] { scmanagewin::review(vault, record, source); });
        expectFailure("delete a replaced backup", [&] { scmanagewin::remove(vault, record); });
        assert(scbackup::read(source) == old);
        record = find(vault, record.path);
        auto marker = vault + L"\\" + record.object + L"\\original-path.txt";
        assert(DeleteFileW(marker.c_str()));
        scbackup::writeChecked(marker, scbackup::pathBytes(objects + L"\\different.iff"));
        record = find(vault, record.path);
        assert(record.source.empty());
        auto orphan = objects + L"\\orphan-recovered.iff";
        review = scmanagewin::review(vault, record, orphan);
        assert(scmanagewin::restore(vault, record, review, false).changed);
        assert(scbackup::read(orphan) == other);
        // No deletion outside strict managed names and exact vault paths.
        auto forged = record;
        forged.path = source;
        expectFailure("delete a file outside the vault",
                      [&] { scmanagewin::remove(vault, forged); });
        forged = record;
        forged.object = L"..";
        expectFailure("delete using a forged backup object name",
                      [&] { scmanagewin::remove(vault, forged); });
        assert(scbackup::read(source) == old);
        auto unrelated = vault + L"\\" + record.object + L"\\keep-me.bak";
        scbackup::writeChecked(unrelated, {1, 2, 3});
        auto rows = scmanagewin::inventory(vault).records;
        for (const auto& r : rows)
            scmanagewin::remove(vault, r);
        scmanagewin::pruneEmpty(vault, record.object);
        assert(scbackup::read(unrelated) == sc::Bytes({1, 2, 3}));
        assert(scmanagewin::inventory(vault).records.empty());
        assert(scbackup::read(source) == old && scbackup::read(recovered) == old &&
               scbackup::read(orphan) == other);
        puts("PASS: native restore/undo, read-only preservation, no-op, missing destination and "
             "restore-as");
        puts("PASS: review races and replaced backups rejected; marker mismatch supports "
             "restore-as; deletion touches only exact managed backups");
        puts("PASS: unrelated vault files and every restored IFF remain; all test data stayed in "
             "the disposable temporary tree");
        return 0;
    } catch (const std::exception& e) {
        fprintf(stderr, "FAIL: %s\n", e.what());
        return 1;
    }
}
