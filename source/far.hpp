/* SPDX-License-Identifier: MPL-2.0
 * Read-only FAR v1a/v1b manifest reader. Layout reference: FreeSO FAR1Archive.
 */
#pragma once
#include "renderer.hpp"
namespace scfar {
struct Entry {
    std::string name;
    uint32_t offset = 0, size = 0, storedSize = 0;
    bool readable() const {
        return size == storedSize;
    }
};
inline uint32_t manifestOffset(const sc::Bytes& header, uint64_t fileSize) {
    sc::require(header.size() >= 16 && !memcmp(header.data(), "FAR!byAZ", 8), "Not a FAR archive");
    sc::Reader r(header, 8);
    sc::require(r.u32() == 1, "Only FAR version 1 is supported");
    auto offset = r.u32();
    sc::require(offset >= 16 && uint64_t(offset) + 4 <= fileSize &&
                    fileSize - offset <= 64 * 1024 * 1024,
                "Invalid or oversized FAR manifest");
    return offset;
}
inline std::vector<Entry>
parse(const sc::Bytes& table, uint64_t fileSize, uint32_t manifest, bool shortName) {
    sc::Reader r(table);
    uint32_t count = r.u32();
    sc::require(count <= 1000000, "Too many archive entries");
    std::vector<Entry> entries;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t size = r.u32(), stored = r.u32(), offset = r.u32(),
                 length = shortName ? r.u16() : r.u32();
        sc::require(length > 0 && length <= 32767 && r.p + length <= table.size(),
                    "Invalid FAR filename length");
        std::string name((const char*)table.data() + r.p, length);
        r.p += length;
        // Keep unusable entries visible with a specific error. Neither length
        // is trusted for a data read unless the two fields agree.
        uint64_t end = uint64_t(offset) + std::min(size, stored);
        sc::require(name.find('\0') == std::string::npos && offset >= 16 && end <= manifest &&
                        end <= fileSize,
                    "Invalid FAR entry range");
        entries.push_back({std::move(name), offset, size, stored});
    }
    // Tail padding is permitted only when zero, so the two name-length layouts
    // cannot be confused by silently ignoring an unparsed second manifest.
    for (; r.p < table.size(); r.p++)
        sc::require(table[r.p] == 0, "Unrecognized FAR manifest suffix");
    return entries;
}
inline std::vector<Entry>
readManifest(const sc::Bytes& table, uint64_t fileSize, uint32_t manifest) {
    try {
        return parse(table, fileSize, manifest, true);
    } catch (const std::exception&) {
        return parse(table, fileSize, manifest, false);
    }
}
} // namespace scfar
