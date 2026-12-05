/* SPDX-License-Identifier: MPL-2.0
 * Independently implemented TS1 OBJD / CTSS catalog editor.
 * Field layout reference: FreeSO OBJD and STR format readers (MPL-2.0).
 * No game scripts are executed. Unknown bytes, flags and languages are retained.
 */
#pragma once
#include "iff_writer.hpp"
#include <optional>

namespace sccatalog {
using sc::Bytes;
enum Field : size_t {
    Disabled = 32,
    Price = 36,
    Room = 78,
    Function = 80,
    Strings = 82,
    Build = 138,
    Subcategory = 188,
    Downtown = 190,
    Vacation = 194,
    Community = 198,
    Studio = 206,
    Magic = 208
};
inline uint16_t get(const Bytes& b, size_t offset) {
    return sc::word(b, offset);
}
inline void put(Bytes& b, size_t offset, uint16_t v) {
    sc::require(offset + 2 <= b.size(),
                "This object definition does not contain that catalog field");
    b[offset] = uint8_t(v);
    b[offset + 1] = uint8_t(v >> 8);
}
struct TextRecord {
    uint8_t language = 1;
    std::string value, comment;
};
struct StringTable {
    int16_t format = 0;
    std::vector<TextRecord> records;
    Bytes tail;
    explicit StringTable(const Bytes& b) {
        sc::require(b.size() >= 4, "Catalog string table is truncated");
        format = int16_t(get(b, 0));
        sc::require(format >= -3 && format <= 0,
                    "Unsupported catalog string format; text editing is unavailable");
        size_t n = get(b, 2), p = 4;
        auto text = [&]() {
            sc::require(p < b.size(), "Truncated catalog string");
            size_t start = p;
            while (p < b.size() && b[p])
                p++;
            sc::require(p < b.size(), "Unterminated catalog string");
            std::string value((const char*)b.data() + start, p - start);
            p++;
            return value;
        };
        for (size_t i = 0; i < n; i++) {
            TextRecord r;
            if (format == -3) {
                sc::require(p < b.size(), "Truncated language code");
                r.language = b[p++];
            }
            if (format == 0) {
                sc::require(p < b.size(), "Truncated catalog string");
                size_t size = b[p++];
                sc::require(size <= b.size() - p, "Truncated catalog string");
                r.value.assign((const char*)b.data() + p, size);
                p += size;
            } else {
                r.value = text();
                if (format <= -2)
                    r.comment = text();
            }
            records.push_back(std::move(r));
        }
        tail.assign(b.begin() + p, b.end());
    }
    std::vector<uint8_t> languages() const {
        std::vector<uint8_t> result;
        for (const auto& r : records) {
            uint8_t l = r.language ? r.language : 1;
            if (std::find(result.begin(), result.end(), l) == result.end())
                result.push_back(l);
        }
        return result;
    }
    std::vector<size_t> indexes(uint8_t language) const {
        std::vector<size_t> found;
        for (size_t i = 0; i < records.size(); i++)
            if ((records[i].language ? records[i].language : 1) == language)
                found.push_back(i);
        return found;
    }
    Bytes bytes() const {
        sc::require(records.size() <= 65535, "Too many catalog strings");
        Bytes b;
        scwrite::le(b, uint16_t(format), 2);
        scwrite::le(b, uint16_t(records.size()), 2);
        auto text = [&](const std::string& s) {
            sc::require(s.find('\0') == std::string::npos,
                        "Catalog text cannot contain a NUL character");
            sc::require(s.size() <= 65535, "Catalog text is too long");
            b.insert(b.end(), s.begin(), s.end());
            b.push_back(0);
        };
        for (const auto& r : records) {
            if (format == -3)
                b.push_back(r.language);
            if (format == 0) {
                sc::require(r.value.size() <= 255,
                            "This older catalog format permits 255 bytes per string");
                b.push_back(uint8_t(r.value.size()));
                b.insert(b.end(), r.value.begin(), r.value.end());
            } else {
                text(r.value);
                if (format <= -2)
                    text(r.comment);
            }
        }
        b.insert(b.end(), tail.begin(), tail.end());
        return b;
    }
};
struct Object {
    uint16_t id = 0;
    size_t resource = 0;
    std::string label;
};
struct TextEdit {
    uint8_t language = 1;
    std::string name, description;
};
struct Changes {
    std::map<size_t, uint16_t> words;
    std::vector<TextEdit> text;
};
class Document {
  public:
    Bytes original;
    std::vector<scwrite::Resource> resources;
    std::vector<Object> objects;
    explicit Document(Bytes file) : original(std::move(file)), resources(scwrite::parse(original)) {
        for (size_t i = 0; i < resources.size(); i++) {
            const auto& r = resources[i];
            if (r.type() != "OBJD" || r.data.size() < 84)
                continue;
            auto version = sc::Reader(r.data).u32();
            if (version != 136 && (version < 138 || version > 142))
                continue;
            if (int16_t(get(r.data, 22)) == -1 || get(r.data, 20) == 0)
                objects.push_back({r.id(), i, r.label()});
        }
        sc::require(!objects.empty(), "This IFF has no supported primary object definition");
    }
    const Object& object(uint16_t id) const {
        for (const auto& o : objects)
            if (o.id == id)
                return o;
        throw std::runtime_error("Select a primary object in this file");
    }
    const Bytes& definition(uint16_t id) const {
        return resources[object(id).resource].data;
    }
    bool has(uint16_t id, size_t field) const {
        return field + 2 <= definition(id).size();
    }
    uint16_t value(uint16_t id, size_t field) const {
        return has(id, field) ? get(definition(id), field) : 0;
    }
    size_t stringResource(uint16_t id) const {
        uint16_t strings = value(id, Strings);
        sc::require(strings != 0, "This object has no catalog string resource");
        for (size_t i = 0; i < resources.size(); i++)
            if (resources[i].type() == "CTSS" && resources[i].id() == strings)
                return i;
        throw std::runtime_error("Catalog strings are missing or external to this IFF");
    }
    StringTable strings(uint16_t id) const {
        return StringTable(resources[stringResource(id)].data);
    }
    bool sharedStrings(uint16_t id) const {
        auto key = value(id, Strings);
        for (const auto& o : objects)
            if (o.id != id && value(o.id, Strings) == key)
                return true;
        return false;
    }
    Bytes edit(uint16_t id, const Changes& changes) const {
        auto updated = resources;
        auto& definition = updated[object(id).resource].data;
        const std::set<size_t> editable = {Disabled,
                                           Price,
                                           Room,
                                           Function,
                                           Build,
                                           Subcategory,
                                           Downtown,
                                           Vacation,
                                           Community,
                                           Studio,
                                           Magic};
        for (const auto& entry : changes.words) {
            sc::require(editable.count(entry.first), "Attempt to edit a protected object field");
            put(definition, entry.first, entry.second);
        }
        if (!changes.text.empty()) {
            sc::require(!sharedStrings(id),
                        "This catalog text is shared by multiple objects. Text editing is disabled "
                        "to protect the other objects.");
            auto index = stringResource(id);
            StringTable table(updated[index].data);
            for (const auto& entry : changes.text) {
                auto indexes = table.indexes(entry.language);
                sc::require(indexes.size() >= 2,
                            "This language does not contain both a name and a description");
                table.records[indexes[0]].value = entry.name;
                table.records[indexes[1]].value = entry.description;
            }
            updated[index].data = table.bytes();
        }
        bool changed = false;
        for (size_t i = 0; i < resources.size(); i++)
            if (resources[i].data != updated[i].data)
                changed = true;
        if (!changed)
            return original;
        auto output = scwrite::rebuild(original, updated);
        Document check(output);
        sc::require(check.objects.size() == objects.size(), "Catalog validation failed");
        scwrite::verifyResources(updated, check.resources);
        return output;
    }
    scwrite::Result thumbnail() const {
        // A file can contain multiple unrelated catalogs. Refuse to overwrite
        // their images until an unambiguous per-object bitmap mapping is known.
        sc::require(objects.size() == 1,
                    "Thumbnail saving currently requires a file with one primary object. Other "
                    "objects in this file have been left unchanged.");
        return scwrite::embedThumbnail(original);
    }
    unsigned expansionCheck() const {
        unsigned highest = 0;
        for (const auto& r : resources)
            if (r.type() == "BHAV" && r.data.size() >= 12) {
                uint16_t version = get(r.data, 0);
                if (version < 0x8000 || version > 0x8002)
                    continue;
                size_t count = get(r.data, 2);
                if (count > (r.data.size() - 12) / 12)
                    continue;
                for (size_t i = 0; i < count; i++) {
                    size_t p = 12 + i * 12;
                    // Expression: Global 20 IsFlagSet Literal <pack bit>.
                    // This is evidence of a check, not proof of minimum compatibility.
                    if (get(r.data, p) == 2 && get(r.data, p + 4) == 20 && r.data[p + 8] == 0 &&
                        r.data[p + 9] == 8 && r.data[p + 10] == 6 && r.data[p + 11] == 7) {
                        unsigned pack = get(r.data, p + 6);
                        if (pack >= 1 && pack <= 8)
                            highest = std::max(highest, pack);
                    }
                }
            }
        return highest;
    }
};
} // namespace sccatalog
