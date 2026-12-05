/* SPDX-License-Identifier: MPL-2.0
 * Preserve IFF resources while embedding a generated catalog bitmap.
 * Resource-map layout reference: SimTech rsmp documentation and the
 * simtactics/mysimulation IFF format documentation.
 */
#pragma once
#include "renderer.hpp"
#include <array>
#include <set>

namespace scwrite {
using sc::Bytes;
struct Resource {
    std::array<uint8_t, 76> header{};
    Bytes data;
    std::string type() const {
        return std::string((const char*)header.data(), 4);
    }
    uint16_t id() const {
        return uint16_t(header[8]) << 8 | header[9];
    }
    uint16_t flags() const {
        return uint16_t(header[10]) << 8 | header[11];
    }
    std::string label() const {
        size_t n = 0;
        while (n < 64 && header[12 + n])
            n++;
        return std::string((const char*)header.data() + 12, n);
    }
};
inline void putBE(Bytes& data, size_t p, uint32_t value, int count) {
    sc::require(p + count <= data.size(), "Invalid IFF write offset");
    for (int i = 0; i < count; i++)
        data[p + i] = uint8_t(value >> (8 * (count - 1 - i)));
}
inline void le(Bytes& out, uint32_t v, int n = 4) {
    for (int i = 0; i < n; i++)
        out.push_back(uint8_t(v >> (8 * i)));
}
/** Reads validated resources without changing the input. Duplicate active IDs,
 * malformed chunk ranges and ambiguous maps are refused. Opaque inactive
 * resources retain their order; callers must preserve them when editing.
 */
inline std::vector<Resource> parse(const Bytes& file) {
    auto layout = sc::iffLayout(file);
    std::vector<Resource> result;
    for (const auto& range : layout.chunks) {
        size_t p = range.offset, n = range.size;
        Resource resource;
        std::copy(file.begin() + p, file.begin() + p + 76, resource.header.begin());
        resource.data.assign(file.begin() + p + 76, file.begin() + p + n);
        result.push_back(std::move(resource));
    }
    return result;
}
inline void verifyResources(const std::vector<Resource>& expected,
                            const std::vector<Resource>& actual) {
    size_t a = 0;
    // Positional comparison preserves distinct XXXX occurrences that can share
    // an ID. Looking them up by (type,ID) would compare only the first copy.
    for (const auto& resource : expected)
        if (resource.type() != "rsmp") {
            while (a < actual.size() && actual[a].type() == "rsmp")
                a++;
            sc::require(a < actual.size(), "A resource was lost during IFF serialization");
            auto header = resource.header;
            uint32_t size = uint32_t(resource.data.size() + 76);
            for (int i = 0; i < 4; i++)
                header[4 + i] = uint8_t(size >> (8 * (3 - i)));
            sc::require(header == actual[a].header && resource.data == actual[a].data,
                        "A resource changed unexpectedly during IFF serialization");
            a++;
        }
    while (a < actual.size() && actual[a].type() == "rsmp")
        a++;
    sc::require(a == actual.size(), "An unexpected resource appeared during IFF serialization");
}
inline bool catalog(const Resource& r) {
    if (r.type() != "BMP_")
        return false;
    auto label = r.label();
    for (char& c : label)
        if (c >= 'A' && c <= 'Z')
            c += 32;
    if (label == "catalog")
        return true;
    if (r.id() < 2000 || r.id() >= 4000 || r.data.size() < 54 || r.data[0] != 'B' ||
        r.data[1] != 'M')
        return false;
    sc::Reader info(r.data, 18);
    int w = info.i32(), h = info.i32();
    return w == 74 && (h == 37 || h == -37);
}
inline Resource newResource(const char* type, uint16_t id, uint16_t flags, const char* label) {
    Resource r;
    memcpy(r.header.data(), type, 4);
    r.header[8] = id >> 8;
    r.header[9] = id;
    r.header[10] = flags >> 8;
    r.header[11] = flags;
    memcpy(r.header.data() + 12, label, std::min(size_t(64), strlen(label)));
    return r;
}
inline void append(Bytes& out, const Resource& r) {
    size_t start = out.size();
    out.insert(out.end(), r.header.begin(), r.header.end());
    putBE(out, start + 4, uint32_t(r.data.size() + 76), 4);
    out.insert(out.end(), r.data.begin(), r.data.end());
    sc::require(out.size() <= 268435456, "Updated IFF exceeds the supported file size");
}
inline Bytes resourceMap(const std::vector<Resource>& resources,
                         const std::vector<uint32_t>& offsets) {
    std::map<std::string, std::vector<size_t>> groups;
    for (size_t i = 0; i < resources.size(); i++)
        if (resources[i].type() != "rsmp" && resources[i].type() != "XXXX")
            groups[resources[i].type()].push_back(i);
    Bytes body;
    le(body, 0);
    le(body, 0);
    body.insert(body.end(), {'p', 'm', 's', 'r'});
    le(body, 0);
    le(body, uint32_t(groups.size()));
    for (const auto& group : groups) {
        for (auto it = group.first.rbegin(); it != group.first.rend(); it++)
            body.push_back(*it);
        le(body, uint32_t(group.second.size()));
        for (size_t index : group.second) {
            const auto& r = resources[index];
            le(body, offsets[index]);
            le(body, r.id(), 2);
            le(body, r.flags(), 2);
            auto name = r.label();
            body.insert(body.end(), name.begin(), name.end());
            body.push_back(0);
            if (body.size() & 1)
                body.push_back(0);
        }
    }
    uint32_t size = uint32_t(body.size() + 76);
    for (int i = 0; i < 4; i++)
        body[12 + i] = uint8_t(size >> (8 * i));
    return body;
}
/** Rebuilds a container and its resource-map offsets in memory only.
 * The original supplies container/version/trailer context. This does not write
 * a file or create a backup; disk commits belong to the Windows save adapter.
 */
inline Bytes rebuild(const Bytes& original, const std::vector<Resource>& resources) {
    auto layout = sc::iffLayout(original);
    bool hasMap = false;
    for (const auto& r : resources)
        if (r.type() == "rsmp")
            hasMap = true;
    bool modern = !memcmp(original.data() + 9, "2.5", 3);
    sc::require(modern || !hasMap, "IFF 2.0 files with a resource map require a different writer");
    std::vector<Resource> regular;
    for (auto& r : resources)
        if (r.type() != "rsmp")
            regular.push_back(r);
    Bytes out(original.begin(), original.begin() + 64);
    std::vector<uint32_t> offsets;
    for (const auto& r : regular) {
        offsets.push_back(uint32_t(out.size()));
        append(out, r);
    }
    if (modern) {
        uint32_t location = uint32_t(out.size());
        auto r = newResource("rsmp", 0, 16, "");
        r.data = resourceMap(regular, offsets);
        append(out, r);
        putBE(out, 60, location, 4);
    }
    out.insert(out.end(), layout.tail.begin(), layout.tail.end());
    sc::require(out.size() <= 268435456, "Updated IFF exceeds the supported file size");
    auto verified = parse(out);
    verifyResources(resources, verified);
    sc::require(sc::iffLayout(out).tail == layout.tail,
                "The legacy IFF trailer changed unexpectedly");
    return out;
}
struct Result {
    Bytes file;
    unsigned catalogCount = 0;
};
inline Result embedThumbnail(const Bytes& original) {
    auto resources = parse(original);
    auto bmp = sc::bitmap(sc::render(original));
    unsigned count = 0;
    bool conflicting2000 = false;
    for (auto& r : resources) {
        if (catalog(r)) {
            r.data = bmp;
            count++;
        }
        if (r.type() == "BMP_" && r.id() == 2000)
            conflicting2000 = true;
    }
    if (!count) {
        sc::require(!conflicting2000, "BMP resource 2000 is not a recognized catalog image");
        auto r = newResource("BMP_", 2000, 16, "Catalog");
        r.data = bmp;
        resources.push_back(std::move(r));
        count = 1;
    }
    auto out = rebuild(original, resources);
    // Independently reparse before the caller is allowed to touch the original file.
    auto verified = parse(out);
    unsigned saved = 0;
    for (const auto& r : verified)
        if (catalog(r)) {
            sc::require(r.data == bmp, "Stored thumbnail validation failed");
            saved++;
        }
    sc::require(saved == count, "Catalog resource count changed unexpectedly");
    return {std::move(out), count};
}
} // namespace scwrite
