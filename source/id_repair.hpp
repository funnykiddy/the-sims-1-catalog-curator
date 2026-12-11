/* SPDX-License-Identifier: MPL-2.0
 * Independently implemented, reviewed object-GUID repair model.
 * No filesystem writes. Format references: pinned FreeSO OBJD/BHAV readers
 * and Create Object Instance / Set To Next / Test Object Type operands.
 */
#pragma once
#include "object_ids.hpp"
#include <functional>
#include <memory>
namespace scidrepair {
enum class RefKind { LocalOperand, Uncertain, House };
struct Reference {
    size_t file = 0, offset = 0;
    std::string type;
    uint16_t resource = 0;
    RefKind kind = RefKind::Uncertain;
};
struct ReferenceIndex {
    std::vector<std::string> paths;
    std::map<uint32_t, std::vector<Reference>> hits;
    std::set<uint32_t> used;
    std::map<uint32_t, std::map<size_t, size_t>> owners;
    size_t hitCount = 0;
    bool complete = false;
    static constexpr size_t maxHits = 200000, maxKnown = 2000000;
};
inline uint32_t u32(const sc::Bytes& b, size_t p) {
    return sc::Reader(b, p).u32();
}
inline bool graphics(const std::string& type) {
    return type == "SPR2" || type == "SPR#" || type == "DGRP" || type == "PALT" || type == "BMP_" ||
           type == "rsmp" || type == "FWAV";
}
inline bool savedLot(const sc::Bytes& bytes) {
    for (const auto& r : sc::iffLayout(bytes).chunks)
        if (!memcmp(bytes.data() + r.offset, "OBJT", 4) ||
            !memcmp(bytes.data() + r.offset, "OBJM", 4) ||
            !memcmp(bytes.data() + r.offset, "SIMI", 4))
            return true;
    return false;
}
inline void reserve(ReferenceIndex& index, uint32_t guid) {
    if (guid) {
        index.used.insert(guid);
        sc::require(index.used.size() <= ReferenceIndex::maxKnown,
                    "Reference-ID limit reached; scan a smaller folder");
    }
}
inline void indexFile(ReferenceIndex& index,
                      const std::string& path,
                      const sc::Bytes& bytes,
                      const std::set<uint32_t>& targets) {
    auto layout = sc::iffLayout(bytes);
    size_t file = index.paths.size();
    index.paths.push_back(path);
    size_t inspected = 0;
    bool house = false;
    for (const auto& r : layout.chunks)
        if (!memcmp(bytes.data() + r.offset, "OBJT", 4) ||
            !memcmp(bytes.data() + r.offset, "OBJM", 4) ||
            !memcmp(bytes.data() + r.offset, "SIMI", 4))
            house = true;
    for (const auto& range : layout.chunks) {
        size_t header = range.offset, start = header + 76, end = header + range.size;
        std::string type((const char*)bytes.data() + header, 4);
        uint16_t rid = sc::Reader(bytes, header + 8).be16();
        if (graphics(type))
            continue;
        inspected += end - start;
        sc::require(inspected <= 64 * 1024 * 1024,
                    "Non-graphic resource data exceeds the reference-check budget");
        std::set<size_t> typed;
        if (type == "OBJD" && end - start >= 32) {
            auto guid = u32(bytes, start + 28);
            reserve(index, guid);
            auto minimum = scids::definitionMinimum(u32(bytes, start));
            if (!house && minimum && end - start >= minimum)
                index.owners[guid][file]++;
        }
        if (type == "BHAV" && end - start >= 12) {
            uint16_t version = sc::word(bytes, start), count = sc::word(bytes, start + 2);
            if (version >= 0x8000 && version <= 0x8002 && size_t(count) * 12 == end - start - 12) {
                for (size_t i = 0; i < count; i++) {
                    size_t p = start + 12 + 12 * i;
                    uint16_t opcode = sc::word(bytes, p);
                    bool guid = opcode == 0x20 || opcode == 0x2a;
                    if (opcode == 0x1f) {
                        unsigned search = bytes[p + 8] & 0x7f;
                        guid = search == 4 || search == 7;
                    }
                    if (guid) {
                        typed.insert(p + 4);
                        reserve(index, u32(bytes, p + 4));
                    }
                }
            }
        }
        if (type == "OBJT" && end - start >= 12) {
            // Saved-lot type lists reserve their known GUIDs, but are never edited.
            uint32_t version = u32(bytes, start + 4);
            size_t p = start + 12;
            if (version == 2 || version == 3)
                while (p + 4 <= end) {
                    auto guid = u32(bytes, p);
                    reserve(index, guid);
                    if (!guid) {
                        p += 4;
                        continue;
                    }
                    if (end - p < 16)
                        break;
                    p += 16;
                    size_t name = p;
                    while (p < end && bytes[p])
                        p++;
                    if (p == end)
                        break;
                    size_t length = p - name;
                    p++;
                    if (!(length & 1))
                        p++;
                    if (version == 3)
                        p += 4;
                    if (p > end)
                        break;
                }
        }
        for (size_t p = start; p + 4 <= end; p++) {
            auto guid = u32(bytes, p);
            if (!targets.count(guid))
                continue;
            if (type == "OBJD" && p == start + 28)
                continue; // Definition ownership, not a reference.
            reserve(index, guid);
            sc::require(index.hitCount < ReferenceIndex::maxHits,
                        "Too many direct ID references; choose a smaller folder");
            RefKind kind = (type == "OBJT" || type == "OBJM") ? RefKind::House
                           : typed.count(p)                   ? RefKind::LocalOperand
                                                              : RefKind::Uncertain;
            index.hits[guid].push_back({file, p, type, rid, kind});
            index.hitCount++;
        }
    }
}
struct Assessment {
    bool allowed = false;
    std::string reason;
    std::vector<size_t> offsets;
    size_t localReferences = 0, houseReferences = 0;
};
inline Assessment assess(const scids::Inventory& scan,
                         size_t row,
                         const sc::Bytes& bytes,
                         const ReferenceIndex& index) {
    Assessment a;
    auto reject = [&](std::string why) {
        a.reason = std::move(why);
        return a;
    };
    if (!index.complete)
        return reject("Finish the reference check before proposing an ID change.");
    if (row >= scan.rows.size())
        return reject("This definition is no longer in the inventory.");
    const auto& selected = scan.rows[row];
    const auto& file = scan.files[selected.file];
    const auto& d = selected.definition;
    if (!d.guid)
        return reject("Zero is unassigned; it is not repaired as a duplicate ID.");
    if (scsha256::digest(bytes) != file.sha256)
        return reject("The file changed since scanning. Rescan before repairing it.");
    auto parsed = scids::parse(bytes);
    if (!parsed.warnings.empty())
        return reject(
            "This IFF has unsupported or truncated definitions; review it before changing IDs.");
    if (d.primary < 0)
        return reject("This part has no unambiguous primary family.");
    auto layout = sc::iffLayout(bytes);
    size_t found = 0;
    auto own = std::count_if(parsed.definitions.begin(),
                             parsed.definitions.end(),
                             [&](const auto& definition) { return definition.guid == d.guid; });
    for (const auto& r : layout.chunks) {
        std::string type((const char*)bytes.data() + r.offset, 4);
        size_t start = r.offset + 76;
        if (type == "OBJT" || type == "OBJM" || type == "SIMI")
            return reject("This is saved-lot data. Guided repair changes object IFFs, not houses.");
        if (type == "BHAV") {
            size_t length = r.size - 76;
            if (length < 12)
                return reject("A behaviour script is truncated.");
            unsigned version = sc::word(bytes, start), count = sc::word(bytes, start + 2);
            if (version < 0x8000 || version > 0x8002 || size_t(count) * 12 != length - 12)
                return reject("An unsupported behaviour-script format needs specialist review.");
        }
        if (type != "OBJD")
            continue;
        uint16_t rid = sc::Reader(bytes, r.offset + 8).be16();
        if (rid == d.resource) {
            if (r.size < 160 || u32(bytes, start + 28) != d.guid ||
                sc::word(bytes, start + 20) != d.master ||
                int16_t(sc::word(bytes, start + 22)) != d.subIndex)
                return reject("The object definition no longer matches the reviewed entry.");
            unsigned typeID = sc::word(bytes, start + 18);
            if (typeID != 4 && typeID != 8 && typeID != 34)
                return reject(
                    "Character, controller and internal object types need specialist review.");
            a.offsets.push_back(start + 28);
            found++;
        }
    }
    if (found != 1)
        return reject("The selected resource is missing or ambiguous.");
    auto refs = index.hits.find(d.guid);
    if (refs != index.hits.end())
        for (const auto& ref : refs->second) {
            if (ref.kind == RefKind::House) {
                a.houseReferences++;
                continue;
            }
            std::string source =
                ref.file < index.paths.size() ? index.paths[ref.file] : "unknown source";
            if (source != file.path) {
                auto owners = index.owners.find(d.guid);
                bool ownReference = false;
                if (owners != index.owners.end()) {
                    auto owner = owners->second.find(ref.file);
                    ownReference = owner != owners->second.end() && owner->second == 1;
                }
                if (ref.kind == RefKind::LocalOperand && ownReference)
                    continue;
                return reject("Another file references this ID (" + ref.type + " " +
                              std::to_string(ref.resource) + "): " + source +
                              ". Automatic reassignment cannot choose its intended object.");
            }
            if (ref.kind != RefKind::LocalOperand)
                return reject("An unrecognised reference uses this ID in " + ref.type + " " +
                              std::to_string(ref.resource) +
                              ". Leave the group unchanged or remove an unwanted file.");
            if (own != 1)
                return reject("Local scripts share this ID between definitions in one IFF; the "
                              "intended target is ambiguous.");
            if (ref.offset + 4 > bytes.size() || u32(bytes, ref.offset) != d.guid)
                return reject("The reference check is stale. Rescan before repairing.");
            a.offsets.push_back(ref.offset);
            a.localReferences++;
        }
    std::sort(a.offsets.begin(), a.offsets.end());
    if (std::adjacent_find(a.offsets.begin(), a.offsets.end()) != a.offsets.end())
        return reject("A repair field was identified more than once.");
    a.allowed = true;
    a.reason = "Only the selected definition's GUID and " + std::to_string(a.localReferences) +
               " recognised local script reference(s) change.";
    if (a.houseReferences)
        a.reason += " Saved-house references were found; placed objects may need replacement.";
    return a;
}
struct Change {
    size_t row = 0;
    uint32_t next = 0;
    bool reviewed = false;
    Assessment assessment;
};
struct Removal {
    size_t file = 0, keeper = 0;
    uint32_t group = 0;
    bool reviewed = false;
};
struct Plan {
    struct Graph {
        std::set<uint32_t> ids;
        std::map<uint32_t, std::vector<size_t>> rows;
        std::vector<std::vector<size_t>> fileRows;
    };
    const scids::Inventory* scan = nullptr;
    std::map<size_t, Change> changes;
    std::map<size_t, Removal> removals;
    std::set<uint32_t> leave;
    std::shared_ptr<const Graph> graph;

  private:
    std::map<uint32_t, size_t> replacements;
    void eraseChange(size_t row) {
        auto change = changes.find(row);
        if (change != changes.end()) {
            replacements.erase(change->second.next);
            changes.erase(change);
        }
    }
    bool keepsOriginal(uint32_t id, size_t changing = SIZE_MAX) const {
        const auto& group = graph->rows.at(id);
        return std::any_of(group.begin(), group.end(), [&](size_t row) {
            return row != changing && !changes.count(row) && !removals.count(scan->rows[row].file);
        });
    }

  public:
    explicit Plan(const scids::Inventory& value) : scan(&value) {
        auto g = std::make_shared<Graph>();
        g->fileRows.resize(value.files.size());
        for (size_t i = 0; i < value.rows.size(); i++) {
            auto id = value.rows[i].definition.guid;
            g->ids.insert(id);
            g->rows[id].push_back(i);
            g->fileRows.at(value.rows[i].file).push_back(i);
        }
        graph = std::move(g);
    }
    static constexpr size_t maxActions = 4096;
    size_t reviewed() const {
        size_t n = 0;
        for (const auto& c : changes)
            n += c.second.reviewed;
        for (const auto& r : removals)
            n += r.second.reviewed;
        return n;
    }
    std::set<uint32_t> touchedGroups() const {
        auto groups = leave;
        for (const auto& c : changes)
            groups.insert(scan->rows[c.first].definition.guid);
        for (const auto& r : removals)
            groups.insert(r.second.group);
        return groups;
    }
    bool usesReplacement(uint32_t id) const {
        return replacements.count(id) != 0;
    }
    void validate() const {
        sc::require(scan && changes.size() + removals.size() <= maxActions,
                    "Repair-plan limit reached; apply a smaller batch");
        std::set<uint32_t> next, active;
        for (const auto& entry : changes) {
            const auto& c = entry.second;
            sc::require(c.row == entry.first && c.row < scan->rows.size(), "Invalid repair row");
            const auto& r = scan->rows[c.row];
            sc::require(c.next && c.next != 0xffffffff && c.next != r.definition.guid &&
                            next.insert(c.next).second,
                        "Replacement IDs must be different and unique");
            sc::require(c.assessment.allowed && !c.assessment.offsets.empty(),
                        "An unsupported repair cannot be queued");
            sc::require(!removals.count(r.file) && !leave.count(r.definition.guid),
                        "Conflicting queued choices; clear the group first");
            active.insert(r.definition.guid);
            sc::require(!graph->ids.count(c.next),
                        "A replacement ID is already in the scanned inventory");
        }
        for (const auto& entry : removals) {
            const auto& r = entry.second;
            sc::require(r.file == entry.first && r.file < scan->files.size() &&
                            r.keeper < scan->files.size() && r.file != r.keeper &&
                            !removals.count(r.keeper),
                        "A kept file cannot also be recycled");
            sc::require(!leave.count(r.group), "This group is marked to remain unchanged");
            active.insert(r.group);
            for (size_t row : graph->fileRows[r.file])
                sc::require(!leave.count(scan->rows[row].definition.guid),
                            "This file also belongs to a group marked to remain unchanged");
        }
        for (uint32_t guid : active)
            sc::require(keepsOriginal(guid),
                        "At least one entry must keep the original ID. Clear the group's choice "
                        "before changing its keeper.");
    }
    void change(size_t row, uint32_t next, const Assessment& assessment, bool reviewed = true) {
        sc::require(row < scan->rows.size(), "Invalid repair row");
        const auto& definition = scan->rows[row];
        auto previous = changes.find(row);
        sc::require(previous != changes.end() || changes.size() + removals.size() < maxActions,
                    "Repair-plan limit reached; apply a smaller batch");
        sc::require(assessment.allowed && !assessment.offsets.empty(),
                    "An unsupported repair cannot be queued");
        sc::require(!removals.count(definition.file),
                    "A file queued for recycling cannot also change ID");
        auto sameID = replacements.find(next);
        sc::require(next && next != 0xffffffff && !graph->ids.count(next) &&
                        (sameID == replacements.end() || sameID->second == row),
                    "Replacement IDs must be different and unique");
        auto id = definition.definition.guid;
        sc::require(keepsOriginal(id, row),
                    "At least one entry must keep the original ID. Clear the group's choice "
                    "before changing its keeper.");

        Change draft{row, next, reviewed, assessment};
        uint32_t old = previous == changes.end() ? 0 : previous->second.next;
        auto reserved = replacements.try_emplace(next, row);
        try {
            changes.insert_or_assign(row, std::move(draft));
        } catch (...) {
            if (reserved.second)
                replacements.erase(reserved.first);
            throw;
        }
        if (old && old != next)
            replacements.erase(old);
        leave.erase(id);
    }
    void remove(size_t row, size_t keeper, bool reviewed = true) {
        sc::require(row < scan->rows.size() && keeper < scan->rows.size() &&
                        scan->rows[row].definition.guid == scan->rows[keeper].definition.guid,
                    "Compare entries sharing the same ID before recycling");
        Plan candidate = *this;
        auto file = scan->rows[row].file, keep = scan->rows[keeper].file;
        uint32_t guid = scan->rows[row].definition.guid;
        for (size_t row : graph->fileRows[file])
            candidate.eraseChange(row);
        candidate.removals[file] = {file, keep, guid, reviewed};
        candidate.leave.erase(guid);
        candidate.validate();
        *this = std::move(candidate);
    }
    void clearGroup(uint32_t guid, bool ignore = false) {
        Plan candidate = *this;
        auto group = graph->rows.find(guid);
        if (group != graph->rows.end())
            for (size_t row : group->second)
                candidate.eraseChange(row);
        for (auto it = candidate.removals.begin(); it != candidate.removals.end();)
            if (it->second.group == guid)
                it = candidate.removals.erase(it);
            else
                ++it;
        if (ignore)
            candidate.leave.insert(guid);
        else
            candidate.leave.erase(guid);
        candidate.validate();
        *this = std::move(candidate);
    }
    void reviewGroup(uint32_t guid) {
        for (auto& c : changes)
            if (scan->rows[c.first].definition.guid == guid)
                c.second.reviewed = true;
        for (auto& r : removals)
            if (r.second.group == guid)
                r.second.reviewed = true;
    }
    void reviewAll() {
        for (auto& c : changes)
            c.second.reviewed = true;
        for (auto& r : removals)
            r.second.reviewed = true;
    }
    void clear() {
        changes.clear();
        replacements.clear();
        removals.clear();
        leave.clear();
    }
};
inline uint32_t
allocate(const ReferenceIndex& index, const Plan& plan, const std::function<uint32_t()>& random) {
    for (size_t tries = 0; tries < 4096; tries++) {
        uint32_t value = random();
        if (value && value != 0xffffffff && !index.used.count(value) &&
            !plan.usesReplacement(value))
            return value;
    }
    throw std::runtime_error("Could not allocate a new unused ID; try again after rescanning");
}
inline sc::Bytes patch(const sc::Bytes& original,
                       const scids::Inventory& scan,
                       size_t file,
                       const std::vector<Change>& changes,
                       const ReferenceIndex& index) {
    sc::require(file < scan.files.size() && scsha256::digest(original) == scan.files[file].sha256,
                "The source changed; review a fresh scan");
    sc::Bytes updated = original;
    std::set<size_t> written;
    std::set<uint32_t> generated;
    for (const auto& change : changes) {
        sc::require(change.row < scan.rows.size() && scan.rows[change.row].file == file &&
                        change.reviewed,
                    "Only reviewed changes for this file may be applied");
        const auto& d = scan.rows[change.row].definition;
        sc::require(change.next && change.next != 0xffffffff && !index.used.count(change.next) &&
                        generated.insert(change.next).second,
                    "The proposed replacement ID is no longer unused");
        auto assessment = assess(scan, change.row, original, index);
        sc::require(assessment.allowed, "Reference checks no longer permit this repair");
        sc::require(assessment.offsets == change.assessment.offsets,
                    "The proposed reference changes differ from the reviewed plan");
        for (size_t offset : assessment.offsets) {
            sc::require(offset + 4 <= updated.size() && u32(original, offset) == d.guid,
                        "A reviewed GUID field changed");
            for (size_t i = 0; i < 4; i++)
                sc::require(written.insert(offset + i).second, "Repair fields overlap");
            for (size_t i = 0; i < 4; i++)
                updated[offset + i] = uint8_t(change.next >> (8 * i));
        }
    }
    auto before = scids::parse(original), after = scids::parse(updated);
    sc::require(before.definitions.size() == after.definitions.size(),
                "A definition was lost during repair");
    auto oldLayout = sc::iffLayout(original), newLayout = sc::iffLayout(updated);
    sc::require(oldLayout.chunks.size() == newLayout.chunks.size() &&
                    oldLayout.tail == newLayout.tail,
                "IFF structure changed unexpectedly");
    for (size_t i = 0; i < original.size(); i++)
        sc::require(original[i] == updated[i] || written.count(i),
                    "An unrelated byte changed during repair");
    for (const auto& change : changes) {
        auto found =
            std::find_if(after.definitions.begin(), after.definitions.end(), [&](const auto& d) {
                return d.resource == scan.rows[change.row].definition.resource;
            });
        sc::require(found != after.definitions.end() && found->guid == change.next,
                    "The repaired definition could not be verified");
    }
    return updated;
}
struct Job {
    size_t file = 0;
    bool recycle = false;
    std::vector<Change> changes;
    size_t keeper = SIZE_MAX;
};
inline std::vector<Job> jobs(const Plan& plan) {
    plan.validate();
    std::map<size_t, Job> files;
    for (const auto& entry : plan.changes)
        if (entry.second.reviewed) {
            size_t file = plan.scan->rows[entry.first].file;
            files[file].file = file;
            files[file].changes.push_back(entry.second);
        }
    std::vector<Job> result;
    for (auto& f : files)
        result.push_back(std::move(f.second));
    for (const auto& r : plan.removals)
        if (r.second.reviewed)
            result.push_back({r.first, true, {}, r.second.keeper});
    return result;
}
inline std::string describe(const Plan& plan, bool reviewedOnly = false) {
    std::string out = "Reviewed ID repair plan\r\nFolder: " + plan.scan->scope + "\r\n" +
                      plan.scan->summary() + "\r\n\r\n";
    out += "Nothing is saved by planning or reviewing. Suggestions choose the first path/resource "
           "entry as keeper, not a preferred or correct version. Only reviewed choices are "
           "applied. Recycling removes the whole IFF. New IDs are checked against scanned "
           "definitions and recognised reference IDs; archives/out-of-scope/unreadable files and "
           "computed references remain unverified. Saved houses are not migrated.\r\n\r\n";
    for (const auto& entry : plan.changes) {
        const auto& c = entry.second;
        if (reviewedOnly && !c.reviewed)
            continue;
        const auto& r = plan.scan->rows[c.row];
        out += std::string(c.reviewed ? "[REVIEWED] " : "[DRAFT] ") +
               "New ID: " + scids::hex(r.definition.guid) + " -> " + scids::hex(c.next) + "\r\n" +
               r.definition.name + " [OBJD " + std::to_string(r.definition.resource) + "]\r\n" +
               plan.scan->files[r.file].path + "\r\n" + c.assessment.reason + "\r\n\r\n";
        sc::require(out.size() <= 16 * 1024 * 1024,
                    "Plan is too large to display; use a smaller batch");
    }
    for (const auto& entry : plan.removals) {
        const auto& r = entry.second;
        if (reviewedOnly && !r.reviewed)
            continue;
        out += std::string(r.reviewed ? "[REVIEWED] " : "[DRAFT] ") +
               "Recycle entire IFF: " + plan.scan->files[r.file].path +
               "\r\nKeep file: " + plan.scan->files[r.keeper].path + "\r\n\r\n";
        sc::require(out.size() <= 16 * 1024 * 1024,
                    "Plan is too large to display; use a smaller batch");
    }
    for (uint32_t guid : plan.leave)
        out += "[LEAVE UNCHANGED] " + scids::hex(guid) + "\r\n";
    sc::require(out.size() <= 16 * 1024 * 1024,
                "Plan is too large to display; use a smaller batch");
    return out;
}
} // namespace scidrepair
