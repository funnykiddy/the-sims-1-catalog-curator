/* SPDX-License-Identifier: MPL-2.0
 * Read-only TS1 object-GUID inventory. No identifier or IFF write operations.
 * OBJD layout reference: FreeSO OBJD.cs, pinned commit in THIRD_PARTY_NOTICES.
 */
#pragma once
#include "catalog.hpp"
#include "sha256.hpp"
#include <sstream>
#include <iomanip>
namespace scids {
inline std::string hex(uint32_t id) {
    std::ostringstream s;
    s << std::uppercase << std::hex << std::setw(8) << std::setfill('0') << id;
    return s.str();
}
struct Definition {
    uint32_t guid = 0, version = 0;
    uint16_t resource = 0, master = 0;
    int16_t subIndex = 0;
    int primary = -1;
    std::string label, name, description;
    int16_t textFormat = 0;
    uint8_t language = 1;
    bool catalogName = false;
};
struct Parsed {
    std::vector<Definition> definitions;
    std::vector<std::string> warnings;
};
inline size_t definitionMinimum(uint32_t version) {
    return version == 136                       ? 160
           : version == 138                     ? 190
           : version == 139                     ? 192
           : (version == 140 || version == 141) ? 194
           : version == 142                     ? 210
                                                : 0;
}
inline Parsed parse(const sc::Bytes& bytes, bool descriptions = false) {
    auto layout = sc::iffLayout(bytes);
    Parsed result;
    std::map<uint16_t, sc::ChunkRange> strings, definitions;
    for (const auto& r : layout.chunks) {
        size_t p = r.offset;
        if (!memcmp(bytes.data() + p, "CTSS", 4))
            strings.emplace(sc::Reader(bytes, p + 8).be16(), r);
        else if (!memcmp(bytes.data() + p, "OBJD", 4))
            definitions.emplace(sc::Reader(bytes, p + 8).be16(), r);
    }
    for (const auto& r : layout.chunks) {
        size_t p = r.offset;
        if (memcmp(bytes.data() + p, "OBJD", 4))
            continue;
        uint16_t id = sc::Reader(bytes, p + 8).be16();
        size_t n = r.size - 76;
        if (n < 4) {
            result.warnings.push_back("OBJD " + std::to_string(id) + ": truncated version");
            continue;
        }
        uint32_t version = sc::Reader(bytes, p + 76).u32();
        size_t minimum = definitionMinimum(version);
        if (!minimum || n < minimum) {
            result.warnings.push_back("OBJD " + std::to_string(id) +
                                      (minimum
                                           ? ": truncated definition"
                                           : ": unsupported version " + std::to_string(version)));
            continue;
        }
        Definition d;
        d.version = version;
        d.resource = id;
        d.master = sc::word(bytes, p + 76 + 20);
        d.subIndex = int16_t(sc::word(bytes, p + 76 + 22));
        d.guid = sc::Reader(bytes, p + 76 + 28).u32();
        size_t len = 0;
        while (len < 64 && bytes[p + 12 + len])
            len++;
        d.label.assign((const char*)bytes.data() + p + 12, len);
        result.definitions.push_back(std::move(d));
    }
    std::map<uint16_t, const Definition*> masters;
    std::set<uint16_t> ambiguous;
    for (const auto& d : result.definitions)
        if (d.master && d.subIndex == -1) {
            if (!masters.emplace(d.master, &d).second)
                ambiguous.insert(d.master);
        }
    struct Catalog {
        std::string name;
        int16_t format;
        uint8_t language;
        std::string description;
    };
    std::map<uint16_t, std::optional<Catalog>> names;
    for (auto& d : result.definitions) {
        if (!d.master || d.subIndex == -1)
            d.primary = d.resource;
        else if (masters.count(d.master) && !ambiguous.count(d.master))
            d.primary = masters[d.master]->resource;
        // The resource label is always available even when catalog text is absent.
        d.name = d.label.empty() ? "Object definition " + std::to_string(d.resource) : d.label;
        if (d.primary < 0)
            continue;
        auto resource = definitions.find(uint16_t(d.primary));
        if (resource == definitions.end())
            continue;
        uint16_t textID = sc::word(bytes, resource->second.offset + 76 + 82);
        if (!textID)
            continue;
        if (!names.count(textID)) {
            names[textID] = std::nullopt;
            auto found = strings.find(textID);
            if (textID && found != strings.end())
                try {
                    const auto& r = found->second;
                    sccatalog::StringTable table(sc::Bytes(bytes.begin() + r.offset + 76,
                                                           bytes.begin() + r.offset + r.size));
                    auto languages = table.languages();
                    if (!languages.empty()) {
                        uint8_t language =
                            std::find(languages.begin(), languages.end(), uint8_t(1)) !=
                                    languages.end()
                                ? 1
                                : languages.front();
                        auto indexes = table.indexes(language);
                        if (!indexes.empty())
                            names[textID] = Catalog{table.records[indexes[0]].value.substr(0, 512),
                                                    table.format,
                                                    language};
                        if (descriptions && indexes.size() > 1)
                            names[textID]->description =
                                table.records[indexes[1]].value.substr(0, 4096);
                    }
                } catch (const std::exception&) { /* Invalid/external text does not conceal a
                                                     readable GUID. */
                }
        }
        if (names[textID]) {
            const auto& name = *names[textID];
            d.name = name.name;
            d.description = name.description;
            d.textFormat = name.format;
            d.language = name.language;
            d.catalogName = true;
        }
    }
    return result;
}
enum class Finding { Unique, Zero, Copies, WithinFile, Potential };
struct Limit : std::runtime_error {
    Limit() : std::runtime_error("Object definition limit reached; choose a smaller folder") {
    }
};
inline const char* label(Finding f) {
    switch (f) {
    case Finding::Unique:
        return "Unique in scanned scope";
    case Finding::Zero:
        return "Unassigned ID (zero)";
    case Finding::Copies:
        return "Identical file copies (SHA-256)";
    case Finding::WithinFile:
        return "Potential conflict within one IFF";
    default:
        return "Potential conflict: different file content";
    }
}
struct File {
    std::string path, relative, sha256;
    size_t bytes = 0;
};
struct Row {
    size_t file = 0;
    Definition definition;
};
struct Group {
    uint32_t guid = 0;
    Finding finding = Finding::Unique;
    std::vector<size_t> rows;
    size_t files = 0;
    std::map<size_t, size_t> identicalAt;
};
inline std::string copyNote(const Group& g, size_t file) {
    auto found = g.identicalAt.find(file);
    return found == g.identicalAt.end()
               ? ""
               : "Identical full-file content at " + std::to_string(found->second) +
                     " file locations in this ID group (size and SHA-256)";
}
struct Issue {
    std::string path, message;
};
struct Inventory {
    std::string scope, started;
    bool recursive = true, cancelled = false, limited = false, finished = false;
    size_t discovered = 0, failed = 0, skippedDefinitions = 0, entryErrors = 0, links = 0,
           noObjects = 0;
    static constexpr size_t maxDefinitions = 200000;
    size_t definitionLimit = maxDefinitions;
    std::vector<File> files;
    std::vector<Row> rows;
    std::vector<Group> groups;
    std::vector<Issue> issues;
    void issue(std::string path, std::string why) {
        if (issues.size() < 2000)
            issues.push_back({std::move(path), std::move(why)});
    }
    void add(const std::string& path,
             const std::string& relative,
             const sc::Bytes& bytes,
             const std::string& fingerprint = {}) {
        auto parsed = parse(bytes);
        if (rows.size() > definitionLimit ||
            parsed.definitions.size() > definitionLimit - rows.size())
            throw Limit();
        size_t index = files.size();
        files.push_back({path,
                         relative,
                         fingerprint.empty() ? scsha256::digest(bytes) : fingerprint,
                         bytes.size()});
        if (parsed.definitions.empty())
            noObjects++;
        skippedDefinitions += parsed.warnings.size();
        for (const auto& w : parsed.warnings)
            issue(path, w);
        for (auto& d : parsed.definitions)
            rows.push_back({index, std::move(d)});
    }
    void regroup() {
        groups.clear();
        std::map<uint32_t, std::vector<size_t>> ids;
        for (size_t i = 0; i < rows.size(); i++)
            ids[rows[i].definition.guid].push_back(i);
        for (auto& pair : ids) {
            Group g;
            g.guid = pair.first;
            g.rows = std::move(pair.second);
            std::map<size_t, size_t> counts;
            std::map<std::pair<size_t, std::string>, std::set<size_t>> content;
            for (size_t row : g.rows) {
                size_t file = rows[row].file;
                counts[file]++;
                content[{files[file].bytes, files[file].sha256}].insert(file);
            }
            for (const auto& set : content)
                if (set.second.size() > 1)
                    for (size_t file : set.second)
                        g.identicalAt[file] = set.second.size();
            g.files = counts.size();
            bool repeated = false;
            for (auto c : counts)
                if (c.second > 1)
                    repeated = true;
            g.finding = !g.guid                            ? Finding::Zero
                        : g.rows.size() == 1               ? Finding::Unique
                        : g.files == 1                     ? Finding::WithinFile
                        : content.size() == 1 && !repeated ? Finding::Copies
                                                           : Finding::Potential;
            groups.push_back(std::move(g));
        }
    }
    size_t potential() const {
        size_t count = 0;
        for (const auto& g : groups)
            if (g.finding == Finding::Potential || g.finding == Finding::WithinFile)
                count++;
        return count;
    }
    size_t copies() const {
        size_t count = 0;
        for (const auto& g : groups)
            if (g.finding == Finding::Copies)
                count++;
        return count;
    }
    std::string status() const {
        if (!finished)
            return "Scanning - incomplete";
        if (cancelled)
            return "Stopped - partial results";
        if (limited)
            return "Limit reached - partial results";
        return failed || skippedDefinitions || entryErrors ? "Finished with omissions"
                                                           : "Finished for selected scope";
    }
    std::string summary() const {
        return status() + ". " + std::to_string(files.size()) + " IFFs read / " +
               std::to_string(discovered) + " found; " + std::to_string(rows.size()) +
               " definitions; " + std::to_string(potential()) + " potential-conflict ID groups; " +
               std::to_string(copies()) +
               " identical-copy ID groups. Unreadable IFFs: " + std::to_string(failed) +
               "; skipped definitions: " + std::to_string(skippedDefinitions) +
               "; folder/entry errors: " + std::to_string(entryErrors) +
               "; links/junctions skipped: " + std::to_string(links) +
               "; IFFs without supported definitions: " + std::to_string(noObjects) + ".";
    }
};
inline bool matched(const Inventory& scan, const Group& group, const std::string& query) {
    auto lower = [](std::string s) {
        for (auto& c : s)
            if (c >= 'A' && c <= 'Z')
                c += 32;
        return s;
    };
    auto q = lower(query);
    auto idQuery = q;
    if (idQuery.compare(0, 2, "0x") == 0)
        idQuery = idQuery.substr(2);
    if (q.empty() || lower(hex(group.guid)).find(idQuery) != std::string::npos ||
        std::to_string(group.guid).find(q) != std::string::npos)
        return true;
    for (size_t index : group.rows) {
        const auto& r = scan.rows[index];
        const auto& f = scan.files[r.file];
        if (lower(r.definition.name + " " + r.definition.label + " " + f.path + " " + f.relative)
                .find(q) != std::string::npos)
            return true;
    }
    return false;
}
// Quotes alone do not prevent spreadsheet formulas. Prefix text cells whose
// first non-space character could start a formula; numeric columns are generated.
inline std::string csvCell(std::string value, bool text = true) {
    if (text) {
        auto pos = value.find_first_not_of(" \t\r\n");
        if ((!value.empty() && (value[0] == '\t' || value[0] == '\r' || value[0] == '\n')) ||
            (pos != std::string::npos && std::string("=+-@").find(value[pos]) != std::string::npos))
            value = "'" + value;
    }
    std::string result = "\"";
    for (char c : value) {
        if (c == '\"')
            result += '\"';
        result += c;
    }
    return result + '\"';
}
inline std::string csv(const Inventory& scan) {
    std::string result = "\xef\xbb\xbf";
    auto emit = [&](std::vector<std::string> cells) {
        for (size_t i = 0; i < cells.size(); i++) {
            if (i)
                result += ',';
            result += csvCell(cells[i], i != 5 && i != 9 && i != 10 && i != 11 && i != 14);
        }
        result += "\r\n";
        sc::require(result.size() <= 134217728, "Report exceeds 128 MB; choose a smaller folder");
    };
    emit({"Record type",
          "Scan status",
          "Folder",
          "Subfolders",
          "GUID hex",
          "GUID decimal",
          "Finding",
          "Object name",
          "Resource label",
          "OBJD resource ID",
          "Master ID",
          "Sub-index",
          "Full path",
          "Relative path",
          "File bytes",
          "File SHA-256",
          "Notes"});
    emit({"Summary",
          scan.status(),
          scan.scope,
          scan.recursive ? "Included" : "Excluded",
          "",
          "",
          "",
          "",
          "",
          "",
          "",
          "",
          "",
          "",
          "",
          "",
          scan.summary() + " Started: " + scan.started +
              ". Reports contain all results, independent of the search filter. Potential matches "
              "can be intentional replacements; this inventory scan does not change IDs."});
    for (const auto& g : scan.groups)
        for (size_t i : g.rows) {
            const auto& r = scan.rows[i];
            const auto& d = r.definition;
            const auto& f = scan.files[r.file];
            emit({"Object",
                  scan.status(),
                  scan.scope,
                  scan.recursive ? "Included" : "Excluded",
                  hex(g.guid),
                  std::to_string(g.guid),
                  label(g.finding),
                  d.name,
                  d.label,
                  std::to_string(d.resource),
                  std::to_string(d.master),
                  std::to_string(d.subIndex),
                  f.path,
                  f.relative,
                  std::to_string(f.bytes),
                  f.sha256,
                  copyNote(g, r.file)});
        }
    for (const auto& issue : scan.issues)
        emit({"Warning",
              scan.status(),
              scan.scope,
              scan.recursive ? "Included" : "Excluded",
              "",
              "",
              "",
              "",
              "",
              "",
              "",
              "",
              issue.path,
              "",
              "",
              "",
              issue.message});
    return result;
}
inline std::string plain(const Inventory& scan) {
    std::string result =
        "The Sims 1 Catalog Curator - object-ID inventory\r\nFolder: " + scan.scope +
        "\r\nSubfolders: " + (scan.recursive ? "included" : "excluded") +
        "\r\nStarted: " + scan.started + "\r\n" + scan.summary() +
        "\r\n\r\nPotential matches can be intentional replacements. This inventory scan does not "
        "change IDs. Zero is unassigned. Identical copies use full-file size and SHA-256. Reports "
        "include every indexed definition, independent of filters. Scope covers standalone IFFs, "
        "not FAR entries or saved lots.\r\n";
    for (const auto& g : scan.groups) {
        result += "\r\nGUID " + hex(g.guid) + " (" + std::to_string(g.guid) + ") - " +
                  label(g.finding) + "\r\n";
        for (size_t i : g.rows) {
            const auto& r = scan.rows[i];
            const auto& d = r.definition;
            const auto& f = scan.files[r.file];
            result += "  " + d.name + " [OBJD " + std::to_string(d.resource) + ", master " +
                      std::to_string(d.master) + ", sub-index " + std::to_string(d.subIndex) +
                      "]\r\n  Resource: " + d.label + "\r\n  " + f.path + "\r\n  " +
                      std::to_string(f.bytes) + " bytes; SHA-256 " + f.sha256 + "\r\n";
            auto note = copyNote(g, r.file);
            if (!note.empty())
                result += "  " + note + "\r\n";
        }
        sc::require(result.size() <= 134217728, "Report exceeds 128 MB; choose a smaller folder");
    }
    if (!scan.issues.empty())
        result += "\r\nWarnings (up to 2,000 detailed entries):\r\n";
    for (const auto& i : scan.issues)
        result += i.path + "\r\n  " + i.message + "\r\n";
    sc::require(result.size() <= 134217728, "Report exceeds 128 MB; choose a smaller folder");
    return result;
}
} // namespace scids
