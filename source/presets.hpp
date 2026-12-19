/* SPDX-License-Identifier: MPL-2.0
 * Optional categorization recipes. No IFF write or automatic application.
 */
#pragma once
#include "catalog.hpp"
#include <array>

namespace scpresets {
using Settings = std::array<uint16_t, 9>;
inline constexpr std::array<size_t, 9> fields = {sccatalog::Room,
                                                 sccatalog::Function,
                                                 sccatalog::Subcategory,
                                                 sccatalog::Build,
                                                 sccatalog::Downtown,
                                                 sccatalog::Vacation,
                                                 sccatalog::Community,
                                                 sccatalog::Studio,
                                                 sccatalog::Magic};
inline constexpr std::array<const char*, 8> groupNames = {"Rooms",
                                                          "Function / subfunction",
                                                          "Build mode",
                                                          "Downtown",
                                                          "Vacation Island",
                                                          "Old Town",
                                                          "Studio Town",
                                                          "Magic Town"};
inline constexpr unsigned allGroups = 255;
struct Preset {
    uint32_t id = 0;
    std::string name;
    unsigned groups = 0;
    Settings values{};
    bool starter = false;
};
inline unsigned groupFor(size_t field) {
    return field == 0 ? 0 : field <= 2 ? 1 : unsigned(field - 1);
}
// SimCategorizer 3.06.0004 sums selected item values into one byte.
// Other belongs to the fifth subcategory row, not the last Away Lot row.
inline constexpr uint16_t buyOther = 16;
inline constexpr uint16_t awayMisc = 128;
inline constexpr uint16_t firstFunction(uint16_t flags) {
    flags &= 255;
    return uint16_t(flags & -int(flags));
}
inline constexpr uint16_t replaceLow(uint16_t word, uint16_t value) {
    return uint16_t((word & 0xff00) | (value & 255));
}
inline constexpr uint16_t lotMask = 15 | awayMisc;
inline uint16_t rowFlag(uint16_t mask, size_t row) {
    for (unsigned bit = 0; bit < 16; ++bit) {
        uint16_t flag = uint16_t(1u << bit);
        if (mask & flag) {
            if (!row)
                return flag;
            --row;
        }
    }
    return 0;
}
inline uint16_t subMask(uint16_t function) {
    auto active = firstFunction(function);
    if (!active)
        return 0;
    return uint16_t(15 | buyOther | (active == 64 ? 96 : 0));
}
inline uint16_t knownMask(size_t field, const Settings& values) {
    return field == 0 || field == 1 ? 255
           : field == 2             ? subMask(values[1])
           : field == 3             ? 255
                                    : lotMask;
}
inline Settings capture(const Settings& values) {
    Settings result = values;
    for (size_t i = 0; i < result.size(); i++)
        result[i] &= knownMask(i, values);
    return result;
}
inline unsigned availableGroups(unsigned fieldsPresent) {
    unsigned groups = 0;
    for (size_t i = 0; i < fields.size(); i++)
        if (fieldsPresent & (1u << i))
            groups |= 1u << groupFor(i);
    return groups;
}
inline Settings apply(const Settings& current,
                      const Preset& preset,
                      unsigned groups,
                      unsigned fieldsPresent = 511) {
    sc::require(groups && !(groups & ~allGroups), "Choose at least one category group to use");
    sc::require(!(groups & ~preset.groups),
                "This preset does not contain one of the selected groups");
    Settings result = current;
    for (size_t i = 0; i < fields.size(); i++)
        if ((groups & (1u << groupFor(i))) && (fieldsPresent & (1u << i))) {
            uint16_t value = preset.values[i] & knownMask(i, preset.values);
            if (i == 3)
                sc::require(value <= 7, "Choose a supported build-mode category");
            // A stored custom recipe from prerelease6 may encode Other as 128.
            // Never reinterpret raw object bytes or an editor draft this way.
            if (i == 2 && preset.id && firstFunction(preset.values[1]) && (preset.values[2] & 128))
                value |= buyOther;
            result[i] = replaceLow(current[i], value);
        }
    return result;
}
inline bool validName(const std::string& name) {
    if (name.empty() || name.size() > 384 || name.front() == ' ' || name.back() == ' ')
        return false;
    for (size_t i = 0; i < name.size();) {
        uint32_t c = uint8_t(name[i++]);
        if (c < 128) {
            if (c < 32 || c == 127)
                return false;
            continue;
        }
        unsigned extra = 0;
        uint32_t min = 0;
        if (c >= 0xc2 && c <= 0xdf) {
            extra = 1;
            min = 128;
            c &= 31;
        } else if (c >= 0xe0 && c <= 0xef) {
            extra = 2;
            min = 2048;
            c &= 15;
        } else if (c >= 0xf0 && c <= 0xf4) {
            extra = 3;
            min = 65536;
            c &= 7;
        } else
            return false;
        if (extra > name.size() - i)
            return false;
        while (extra--) {
            uint8_t next = uint8_t(name[i++]);
            if ((next & 0xc0) != 0x80)
                return false;
            c = (c << 6) | (next & 63);
        }
        if (c < min || c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
            return false;
    }
    return true;
}
inline std::vector<Preset> starters() {
    std::vector<Preset> out;
    auto add = [&](const char* name, int function, int sub, int room) {
        Preset p;
        p.name = name;
        p.starter = true;
        p.groups = 3;
        p.values[0] = uint16_t(room);
        p.values[1] = uint16_t(function);
        p.values[2] = uint16_t(sub);
        out.push_back(std::move(p));
    };
    add("Paintings", 32, 1, 64);
    add("Floor lamps", 128, 2, 64);
    add("Table lamps", 128, 1, 64);
    add("Mirrors", 64, 8, 2);
    add("Beds", 1, 8, 2);
    add("Bookcases", 64, 2, 128);
    add("Lounge chairs", 1, 2, 8);
    add("Computers", 8, 2, 128);
    add("Counters", 2, 1, 1);
    add("Desks", 2, 8, 128);
    add("Dining chairs", 1, 1, 32);
    add("Dining tables", 2, 2, 32);
    add("Dressers", 64, 8, 2);
    add("Refrigerators", 4, 2, 1);
    add("Plants", 32, 8, 64);
    add("End tables", 2, 4, 8);
    add("Toilets", 16, 1, 4);
    add("Showers / tubs", 16, 2, 4);
    add("Televisions", 8, 2, 8);
    add("Stoves", 4, 1, 1);
    add("Sofas", 1, 4, 8);
    add("Rugs", 32, 4, 128);
    Preset clear;
    clear.name = "Clear recognized categories";
    clear.groups = allGroups;
    clear.starter = true;
    out.push_back(clear);
    return out;
}
inline sc::Bytes serialize(const std::vector<Preset>& presets) {
    sc::require(presets.size() <= 256, "The preset library can contain at most 256 custom presets");
    sc::Bytes bytes = {'T', 'S', '1', 'C', 'C', 'P', '1', 0};
    std::set<uint32_t> ids;
    auto le = [&](uint32_t value, unsigned n) {
        while (n--) {
            bytes.push_back(uint8_t(value));
            value >>= 8;
        }
    };
    le(uint32_t(presets.size()), 2);
    for (const auto& p : presets) {
        sc::require(!p.starter && p.id && ids.insert(p.id).second && validName(p.name) &&
                        p.groups && !(p.groups & ~allGroups),
                    "Invalid custom preset");
        if (p.groups & 4)
            sc::require(p.values[3] <= 7, "Unsupported build-mode preset");
        le(p.id, 4);
        le(uint32_t(p.name.size()), 2);
        bytes.insert(bytes.end(), p.name.begin(), p.name.end());
        le(p.groups, 1);
        for (auto value : p.values)
            le(value, 2);
    }
    return bytes;
}
inline std::vector<Preset> deserialize(const sc::Bytes& bytes) {
    sc::require(bytes.size() >= 10 && bytes.size() <= 131072 &&
                    !memcmp(bytes.data(), "TS1CCP1\0", 8),
                "Unsupported or damaged custom preset library");
    sc::Reader r(bytes, 8);
    unsigned count = r.u16();
    sc::require(count <= 256, "Too many custom presets");
    std::vector<Preset> result;
    for (unsigned i = 0; i < count; i++) {
        Preset p;
        p.id = r.u32();
        size_t size = r.u16();
        sc::require(size <= 384 && size <= bytes.size() - r.p, "Invalid preset name length");
        p.name = std::string((const char*)bytes.data() + r.p, size);
        r.p += size;
        p.groups = r.u8();
        for (auto& value : p.values)
            value = r.u16();
        result.push_back(std::move(p));
    }
    sc::require(r.p == bytes.size(), "Unexpected data at the end of the preset library");
    sc::require(serialize(result) == bytes, "Preset library verification failed");
    return result;
}
inline uint32_t nextId(const std::vector<Preset>& presets) {
    uint32_t id = 1;
    for (const auto& p : presets) {
        sc::require(p.id < 0xffffffff, "Preset identifiers are exhausted");
        id = std::max(id, p.id + 1);
    }
    return id;
}
} // namespace scpresets
