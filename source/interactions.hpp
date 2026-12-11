/* SPDX-License-Identifier: MPL-2.0
 * TS1 TTAB/TTAs editor. Format references: FreeSO TTAB.cs, IffFieldEncode.cs,
 * TTAs.cs and OBJD.cs, commit 4c6b3e8f5835b228723caea3c9f683c62f244f73.
 * Implemented independently; no original executable is loaded or executed.
 */
#pragma once
#include "catalog.hpp"
#include <limits>

namespace scinteract {
using sc::Bytes;
inline constexpr uint32_t visitors = 1, consecutive = 8, noChild = 16, noAdult = 64,
                          autoFirst = 256;
inline constexpr uint32_t editableFlags = visitors | consecutive | noChild | noAdult | autoFirst;
enum class Purpose {
    Protected,
    Flags,
    AttenuationCode,
    AttenuationValue,
    Autonomy,
    Minimum,
    Delta,
    Personality
};
struct Field {
    size_t start = 0, end = 0;
    unsigned width = 0;
    uint32_t value = 0;
    Purpose purpose = Purpose::Protected;
};
struct Motive {
    std::optional<size_t> minimum, personality;
    size_t delta = 0;
    bool editable = false;
};
struct Entry {
    size_t action = 0, test = 0, count = 0, flags = 0, stringIndex = 0, attenuationValue = 0,
           autonomy = 0, joining = 0;
    std::optional<size_t> attenuationCode;
    std::vector<Motive> motives;
};
inline bool standardMotive(size_t index) {
    return index == 3 || (index >= 5 && index <= 9) || (index >= 13 && index <= 15);
}
inline int signed16(uint32_t value) {
    return value < 32768 ? int(value) : int(value) - 65536;
}
inline uint32_t floatBits(float value) {
    uint32_t bits;
    memcpy(&bits, &value, 4);
    return bits;
}
inline float asFloat(uint32_t bits) {
    float value;
    memcpy(&value, &bits, 4);
    return value;
}
inline unsigned bit(const Bytes& b, size_t p) {
    sc::require(p / 8 < b.size(), "Truncated interaction bit stream");
    return (b[p / 8] >> (7 - p % 8)) & 1;
}
struct BitOutput {
    Bytes data;
    size_t position = 0;
    void add(unsigned value) {
        if (position % 8 == 0)
            data.push_back(0);
        data.back() |= uint8_t((value & 1) << (7 - position % 8));
        position++;
    }
    void bits(uint32_t value, unsigned n) {
        for (unsigned i = n; i > 0; i--)
            add((value >> (i - 1)) & 1);
    }
    void copy(const Bytes& from, size_t start, size_t end) {
        for (size_t p = start; p < end; p++)
            add(bit(from, p));
    }
};
inline void encodeField(BitOutput& out, uint32_t raw, unsigned width) {
    sc::require(width == 16 || width == 32, "Invalid interaction field width");
    if (!raw) {
        out.add(0);
        return;
    }
    out.add(1);
    int64_t value = width == 16 ? signed16(raw)
                                : (raw <= 0x7fffffff ? int64_t(raw) : int64_t(raw) - 0x100000000LL);
    const unsigned small[] = {5, 8, 13, 16}, large[] = {6, 11, 21, 32};
    const unsigned* widths = width == 16 ? small : large;
    unsigned code = 3;
    for (unsigned i = 0; i < 4; i++)
        if (value >= -(int64_t(1) << (widths[i] - 1)) && value < (int64_t(1) << (widths[i] - 1))) {
            code = i;
            break;
        }
    out.bits(code, 2);
    out.bits(raw, widths[code]);
}
enum class ReadMode { Strict, Preview };
class Table {
    size_t cursor = 0, payloadEnd = 0;
    bool allowTail = false;
    uint32_t bits(unsigned n) {
        size_t end = original.size() * 8;
        unsigned available = unsigned(std::min<size_t>(n, end - std::min(cursor, end)));
        sc::require(available == n || (allowTail && cursor + n - end <= 7),
                    "Truncated interaction bit stream");
        uint32_t value = 0;
        for (unsigned i = 0; i < available; i++)
            value = (value << 1) | bit(original, cursor++);
        cursor += n - available;
        return value << (n - available);
    }
    size_t read(unsigned width, Purpose purpose = Purpose::Protected) {
        sc::require(fields.size() < 262144, "Interaction table exceeds the field budget");
        Field f;
        f.start = cursor;
        f.width = width;
        f.purpose = purpose;
        if (encoded) {
            if (bits(1)) {
                unsigned code = bits(2);
                const unsigned small[] = {5, 8, 13, 16}, large[] = {6, 11, 21, 32};
                unsigned n = (width == 16 ? small : large)[code];
                f.value = bits(n);
                if (n < 32 && (f.value & (uint32_t(1) << (n - 1))))
                    f.value |= ~((uint32_t(1) << n) - 1);
                if (width == 16)
                    f.value &= 65535;
            }
        } else {
            sc::require(cursor % 8 == 0 && cursor / 8 <= original.size() &&
                            width / 8 <= original.size() - cursor / 8,
                        "Truncated interaction field");
            for (unsigned i = 0; i < width / 8; i++)
                f.value |= uint32_t(original[cursor / 8 + i]) << (8 * i);
            cursor += width;
        }
        f.end = cursor;
        fields.push_back(f);
        return fields.size() - 1;
    }

  public:
    Bytes original;
    uint16_t version = 0;
    bool encoded = false;
    size_t prefix = 0;
    std::vector<Field> fields;
    std::vector<Entry> entries;
    explicit Table(Bytes bytes, ReadMode mode = ReadMode::Strict) : original(std::move(bytes)) {
        sc::require(original.size() >= 2 && original.size() <= 4 * 1024 * 1024,
                    "Invalid interaction table size");
        sc::Reader r(original);
        unsigned count = r.u16();
        sc::require(count <= 4096, "Too many interactions in one table");
        if (!count) {
            payloadEnd = cursor = 16;
            prefix = 2;
            return;
        }
        version = r.u16();
        sc::require(version >= 4 && version <= 9,
                    "This interaction table version is not supported for editing");
        if (version == 9) {
            uint8_t mode = r.u8();
            sc::require(mode <= 1, "Unsupported interaction table compression");
            encoded = mode == 1;
        }
        prefix = r.p;
        cursor = prefix * 8;
        size_t motives = 0;
        std::set<uint32_t> indexes;
        for (unsigned i = 0; i < count; i++) {
            Entry e;
            e.action = read(16);
            e.test = read(16);
            e.count = read(32);
            uint32_t n = fields[e.count].value;
            sc::require(n <= 64 && motives + n <= 65536,
                        "Interaction motive count exceeds the supported budget");
            motives += n;
            e.flags = read(32, Purpose::Flags);
            e.stringIndex = read(32);
            sc::require(indexes.insert(fields[e.stringIndex].value).second,
                        "Duplicate interaction string indexes are ambiguous");
            // Only the final encoded entry's scalar values may use virtual
            // zero bits. Its identity, count, and flags are fully present.
            allowTail = mode == ReadMode::Preview && encoded && i + 1 == count;
            if (version > 6)
                e.attenuationCode = read(32, Purpose::AttenuationCode);
            e.attenuationValue = read(32, Purpose::AttenuationValue);
            e.autonomy = read(32, Purpose::Autonomy);
            e.joining = read(32);
            for (uint32_t j = 0; j < n; j++) {
                Motive m;
                m.editable = standardMotive(j);
                if (version > 6)
                    m.minimum = read(16, m.editable ? Purpose::Minimum : Purpose::Protected);
                m.delta = read(16, m.editable ? Purpose::Delta : Purpose::Protected);
                if (version > 6)
                    m.personality =
                        read(16, m.editable ? Purpose::Personality : Purpose::Protected);
                e.motives.push_back(m);
            }
            entries.push_back(std::move(e));
        }
        payloadEnd = cursor;
    }
    size_t endBit() const {
        return payloadEnd;
    }
    bool hasMissingTail() const {
        return payloadEnd > original.size() * 8;
    }
    uint32_t value(size_t field, const std::map<size_t, uint32_t>& changes = {}) const {
        sc::require(field < fields.size(), "Invalid interaction field");
        auto i = changes.find(field);
        return i == changes.end() ? fields[field].value : i->second;
    }
    Bytes edited(const std::map<size_t, uint32_t>& changes) const {
        sc::require(!hasMissingTail(), "An incomplete interaction table is read-only");
        bool changed = false;
        for (const auto& c : changes) {
            sc::require(c.first < fields.size(), "Invalid interaction field");
            const auto& f = fields[c.first];
            if (c.second == f.value)
                continue;
            sc::require(f.purpose != Purpose::Protected,
                        "Attempt to change a protected interaction field");
            sc::require(f.width == 32 || c.second <= 65535,
                        "Interaction field value is outside its stored range");
            if (f.purpose == Purpose::Flags)
                sc::require(((c.second ^ f.value) & ~editableFlags) == 0,
                            "Unknown interaction flag bits cannot be changed");
            if (f.purpose == Purpose::AttenuationCode)
                sc::require(c.second <= 4, "Select a supported distance attenuation preset");
            if (f.purpose == Purpose::AttenuationValue)
                sc::require(std::isfinite(asFloat(c.second)) && asFloat(c.second) >= 0,
                            "Custom attenuation must be a finite nonnegative number");
            if (f.purpose == Purpose::Personality)
                sc::require(c.second <= 12,
                            "This personality modifier is not supported for editing");
            changed = true;
        }
        if (!changed)
            return original;
        for (const auto& e : entries)
            if (e.attenuationCode) {
                auto i = changes.find(*e.attenuationCode);
                if (i != changes.end() && i->second == 0 &&
                    i->second != fields[*e.attenuationCode].value) {
                    float custom = asFloat(value(e.attenuationValue, changes));
                    sc::require(std::isfinite(custom) && custom >= 0,
                                "Choose a valid custom attenuation before enabling Custom");
                }
            }
        Bytes out;
        if (!encoded) {
            out = original;
            for (const auto& c : changes) {
                const auto& f = fields[c.first];
                if (c.second == f.value)
                    continue;
                for (unsigned i = 0; i < f.width / 8; i++)
                    out[f.start / 8 + i] = uint8_t(c.second >> (8 * i));
            }
        } else {
            BitOutput result;
            result.copy(original, 0, prefix * 8);
            for (size_t i = 0; i < fields.size(); i++) {
                const auto& f = fields[i];
                auto c = changes.find(i);
                if (c == changes.end() || c->second == f.value)
                    result.copy(original, f.start, f.end);
                else
                    encodeField(result, c->second, f.width);
            }
            // Full trailing bytes are opaque and retained. Only the final
            // partial-byte alignment changes when a field's encoded width
            // changes; no-op edits above retain the complete original stream.
            size_t aligned = (payloadEnd + 7) & ~size_t(7);
            unsigned padding = unsigned(aligned - payloadEnd),
                     needed = unsigned((8 - result.position % 8) % 8);
            uint32_t oldPadding = 0;
            for (unsigned i = 0; i < padding; i++)
                oldPadding = (oldPadding << 1) | bit(original, payloadEnd + i);
            result.bits(oldPadding, needed);
            result.copy(original, aligned, original.size() * 8);
            out = std::move(result.data);
        }
        Table check(out);
        sc::require(check.version == version && check.encoded == encoded &&
                        check.entries.size() == entries.size() &&
                        check.fields.size() == fields.size(),
                    "Interaction table verification failed");
        for (size_t i = 0; i < fields.size(); i++)
            sc::require(check.fields[i].value == value(i, changes),
                        "An interaction field changed unexpectedly");
        return out;
    }
};
struct Changes {
    std::map<size_t, uint32_t> fields;
    std::map<size_t, std::string> names;
};
class Document {
  public:
    sccatalog::Document catalog;
    uint16_t primary = 0, tableId = 0;
    size_t tableResource = 0;
    Table table;
    std::optional<size_t> nameResource;
    std::optional<sccatalog::StringTable> names;
    bool shared = false;
    std::string nameWarning;
    static size_t findTable(const sccatalog::Document& doc, uint16_t selected) {
        auto id = doc.value(selected, 14);
        for (size_t i = 0; i < doc.resources.size(); i++)
            if (doc.resources[i].type() == "TTAB" && doc.resources[i].id() == id)
                return i;
        throw std::runtime_error(
            id == 65535
                ? "This object has no local interaction table. Shared game menus are not modified."
                : "The selected object's interaction table is missing or external. Shared game "
                  "menus are not modified.");
    }
    Document(Bytes bytes, uint16_t selected, ReadMode mode = ReadMode::Strict)
        : catalog(std::move(bytes)), primary(selected), tableId(catalog.value(selected, 14)),
          tableResource(findTable(catalog, selected)),
          table(catalog.resources[tableResource].data, mode) {
        uint16_t family = catalog.value(primary, 20);
        for (const auto& r : catalog.resources)
            if (r.type() == "OBJD" && r.data.size() >= 24 && r.id() != primary &&
                sc::word(r.data, 14) == tableId) {
                bool otherPrimary =
                    int16_t(sc::word(r.data, 22)) == -1 || sc::word(r.data, 20) == 0;
                if (otherPrimary || !family || sc::word(r.data, 20) != family)
                    shared = true;
            }
        for (size_t i = 0; i < catalog.resources.size(); i++)
            if (catalog.resources[i].type() == "TTAs" && catalog.resources[i].id() == tableId) {
                nameResource = i;
                try {
                    names.emplace(catalog.resources[i].data);
                } catch (const std::exception& e) {
                    nameWarning = e.what();
                }
                break;
            }
        if (!nameResource)
            nameWarning =
                "The interaction names are missing or external; name editing is unavailable.";
    }
    std::optional<size_t> nameRecord(size_t entry, uint8_t language) const {
        sc::require(entry < table.entries.size(), "Select an interaction");
        if (!names)
            return {};
        auto indexes = names->indexes(language);
        auto index = table.fields[table.entries[entry].stringIndex].value;
        if (index >= indexes.size())
            return {};
        return indexes[index];
    }
    Bytes edited(const Changes& changes) const {
        auto updated = catalog.resources;
        updated[tableResource].data = table.edited(changes.fields);
        if (!changes.names.empty()) {
            sc::require(names.has_value() && nameResource.has_value(),
                        "Interaction name editing is unavailable");
            auto edited = *names;
            std::set<size_t> allowed;
            for (size_t entry = 0; entry < table.entries.size(); entry++)
                for (auto language : names->languages())
                    if (auto index = nameRecord(entry, language))
                        allowed.insert(*index);
            for (const auto& c : changes.names) {
                sc::require(c.first < edited.records.size() && allowed.count(c.first),
                            "Attempt to modify an unrelated interaction string");
                edited.records[c.first].value = c.second;
            }
            updated[*nameResource].data = edited.bytes();
        }
        bool changed = false;
        for (size_t i = 0; i < updated.size(); i++)
            if (updated[i].data != catalog.resources[i].data)
                changed = true;
        if (!changed)
            return catalog.original;
        sc::require(!shared,
                    "This interaction table is shared with another object. Editing is disabled to "
                    "protect it.");
        auto out = scwrite::rebuild(catalog.original, updated);
        Document check(out, primary);
        scwrite::verifyResources(updated, check.catalog.resources);
        sc::require(check.tableId == tableId && check.table.entries.size() == table.entries.size(),
                    "The interaction mapping changed unexpectedly");
        return out;
    }
};
} // namespace scinteract
