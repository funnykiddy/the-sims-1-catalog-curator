/* SPDX-License-Identifier: MPL-2.0
 * Independent wall/floor catalog and bounded stored-image reader.
 * Format references: FreeSO WorldWallProvider, WorldFloorProvider, SPR and PALT.
 * Only STR# 0 is edited. Sprite/palette/unknown resources are retained.
 */
#pragma once
#include "catalog.hpp"
#include "content_types.hpp"
namespace scsurface {
using sc::Bytes;
using sccontent::Kind;
struct Frame {
    uint16_t resource = 0;
    uint32_t index = 0;
    int zoom = 3;
    bool legacy = false;
};
struct Range {
    size_t begin = 0, end = 0;
};
struct Legacy {
    const Bytes& bytes;
    bool big = false;
    uint32_t palette = 0;
    std::vector<Range> frames;
    uint16_t u16(size_t p) const {
        sc::require(p + 2 <= bytes.size(), "Truncated wall sprite");
        return big ? (uint16_t(bytes[p]) << 8 | bytes[p + 1])
                   : (uint16_t(bytes[p + 1]) << 8 | bytes[p]);
    }
    uint32_t u32(size_t p) const {
        sc::require(p + 4 <= bytes.size(), "Truncated wall sprite");
        return big ? (uint32_t(u16(p)) << 16 | u16(p + 2)) : (uint32_t(u16(p + 2)) << 16 | u16(p));
    }
    explicit Legacy(const Bytes& b) : bytes(b) {
        sc::require(b.size() >= 12, "Truncated SPR# header");
        big = b[0] == 0 && b[1] == 0;
        uint32_t version = u32(0), count = u32(4);
        palette = u32(8);
        sc::require((version == 504 || version == 1000 || version == 1001) && count > 0 &&
                        count <= 256,
                    "Unsupported SPR# version or frame count");
        if (version != 1001) {
            sc::require(12 + 4 * count <= b.size(), "Truncated SPR# offset table");
            for (uint32_t i = 0; i < count; i++) {
                size_t start = u32(12 + i * 4), end = i + 1 < count ? u32(16 + i * 4) : b.size();
                sc::require(start >= 12 + 4 * count && start <= end && end <= b.size(),
                            "Invalid SPR# frame offsets");
                frames.push_back({start, end});
            }
        } else {
            size_t p = 12;
            for (uint32_t i = 0; i < count; i++) {
                sc::require(p + 8 <= b.size() && u32(p) == 1001, "Unsupported SPR# frame version");
                size_t n = u32(p + 4);
                p += 8;
                sc::require(n <= b.size() - p, "Truncated SPR# frame data");
                frames.push_back({p, p + n});
                p += n;
            }
        }
    }
    sc::Image decode(const sc::Iff& iff, uint32_t index) const {
        sc::require(index < frames.size(), "Stored wall frame is unavailable");
        auto f = frames[index];
        sc::require(f.end - f.begin >= 8, "Truncated SPR# frame header");
        int h = u16(f.begin + 4), w = u16(f.begin + 6);
        sc::Image out(w, h);
        auto pal = iff.get("PALT", palette);
        sc::require(pal && pal->size() >= 16, "The wall palette is missing or external");
        sc::Reader pr(*pal);
        auto version = pr.u32(), colors = pr.u32();
        sc::require((version == 0 || version == 1) && colors > 0 && colors <= 256 &&
                        pal->size() >= 16 + 3 * colors,
                    "Invalid wall palette");
        size_t p = f.begin + 8;
        int y = 0;
        bool ended = false;
        auto byte = [&]() {
            sc::require(p < f.end, "Truncated SPR# pixel packet");
            return bytes[p++];
        };
        auto color = [&](uint8_t c) {
            sc::require(c < colors, "Wall palette index is out of range");
            return sc::Pixel{(*pal)[16 + 3 * c], (*pal)[17 + 3 * c], (*pal)[18 + 3 * c], 255};
        };
        while (p < f.end) {
            unsigned cmd = byte(), count = byte();
            if (cmd == 5) {
                ended = true;
                break;
            }
            if (cmd == 0 || cmd == 16)
                continue;
            if (cmd == 9) {
                sc::require(count <= unsigned(h - y), "SPR# transparent rows exceed the image");
                y += int(count);
                continue;
            }
            sc::require(cmd == 4 && count >= 2 && y < h, "Invalid SPR# row packet");
            size_t end = p + count - 2;
            sc::require(end <= f.end, "SPR# row exceeds the frame");
            int x = 0;
            while (p < end) {
                sc::require(end - p >= 2, "Truncated SPR# pixel command");
                unsigned op = byte(), n = byte();
                sc::require(n <= unsigned(w - x), "SPR# pixels exceed the row");
                if (op == 1) {
                    x += int(n);
                    continue;
                }
                if (op == 2) {
                    sc::require(end - p >= 2, "Truncated SPR# repeated color");
                    auto c = color(byte());
                    byte();
                    for (unsigned i = 0; i < n; i++)
                        out.px[size_t(y) * w + x++] = c;
                } else if (op == 3) {
                    sc::require(n + (n & 1) <= end - p, "Truncated SPR# colors");
                    for (unsigned i = 0; i < n; i++)
                        out.px[size_t(y) * w + x++] = color(byte());
                    if (n & 1)
                        byte();
                } else
                    throw std::runtime_error("Unsupported SPR# pixel command");
            }
            sc::require(p == end, "Invalid SPR# row byte count");
            y++;
        }
        sc::require(ended, "SPR# frame has no end marker");
        return out;
    }
};
inline uint32_t price(const std::string& input) {
    size_t a = input.find_first_not_of(" \t\r\n"), b = input.find_last_not_of(" \t\r\n");
    sc::require(a != std::string::npos, "Enter a price from 0 to 2147483647");
    if (input[a] == '+')
        a++;
    sc::require(a <= b, "Enter a whole-number price");
    uint64_t v = 0;
    for (size_t i = a; i <= b; i++) {
        sc::require(input[i] >= '0' && input[i] <= '9',
                    "Enter a whole-number price from 0 to 2147483647");
        v = v * 10 + unsigned(input[i] - '0');
        sc::require(v <= 2147483647, "Enter a price from 0 to 2147483647");
    }
    return uint32_t(v);
}
struct Edit {
    uint8_t language = 1;
    std::string name, description;
    uint32_t cost = 0;
};
class Document {
    size_t catalogIndex() const {
        for (size_t i = 0; i < resources.size(); i++)
            if (resources[i].type() == "STR#" && resources[i].id() == 0)
                return i;
        throw std::runtime_error("This file has no STR# 0 catalog; its text cannot be edited");
    }

  public:
    Bytes original;
    Kind kind;
    std::vector<scwrite::Resource> resources;
    Document(Bytes bytes, Kind type)
        : original(std::move(bytes)), kind(type), resources(scwrite::parse(original)) {
        sc::require(kind == Kind::Walls || kind == Kind::Floors, "Choose Walls or Floors mode");
        for (const auto& r : resources)
            sc::require(r.type() != "OBJD",
                        "This file contains object definitions; use an object IFF instead");
    }
    sccatalog::StringTable strings() const {
        return sccatalog::StringTable(resources[catalogIndex()].data);
    }
    std::vector<uint8_t> languages() const {
        auto t = strings();
        std::vector<uint8_t> out;
        for (auto l : t.languages())
            if (t.indexes(l).size() >= 3)
                out.push_back(l);
        sc::require(!out.empty(), "No complete name / price / description translations were found");
        return out;
    }
    Edit catalog(uint8_t language) const {
        auto t = strings();
        auto i = t.indexes(language);
        sc::require(i.size() >= 3, "This translation is incomplete");
        return {
            language, t.records[i[0]].value, t.records[i[2]].value, price(t.records[i[1]].value)};
    }
    uint8_t preferredLanguage() const {
        auto l = languages();
        return std::find(l.begin(), l.end(), uint8_t(1)) != l.end() ? 1 : l.front();
    }
    Bytes edit(const std::vector<Edit>& changes) const {
        if (changes.empty())
            return original;
        auto updated = resources;
        auto n = catalogIndex();
        sccatalog::StringTable t(updated[n].data);
        std::set<uint8_t> seen;
        for (const auto& c : changes) {
            sc::require(seen.insert(c.language).second && c.cost <= 2147483647,
                        "Invalid wall/floor catalog edit");
            auto keys = t.indexes(c.language);
            sc::require(keys.size() >= 3, "This translation has no complete catalog triple");
            t.records[keys[0]].value = c.name;
            if (price(t.records[keys[1]].value) != c.cost)
                t.records[keys[1]].value = std::to_string(c.cost);
            t.records[keys[2]].value = c.description;
        }
        updated[n].data = t.bytes();
        if (updated[n].data == resources[n].data)
            return original;
        auto out = scwrite::rebuild(original, updated);
        Document check(out, kind);
        scwrite::verifyResources(updated, check.resources);
        return out;
    }
    std::vector<Frame> frames() const {
        std::vector<Frame> out;
        for (int zoom = 1; zoom <= 3; zoom++) {
            uint16_t id = kind == Kind::Walls ? (zoom == 1   ? 1
                                                 : zoom == 2 ? 1793
                                                             : 2049)
                                              : uint16_t(1 + (zoom - 1) * 256);
            for (const auto& r : resources)
                if (r.id() == id && (r.type() == "SPR#" || r.type() == "SPR2")) {
                    bool legacy = r.type() == "SPR#";
                    size_t count;
                    if (legacy)
                        count = Legacy(r.data).frames.size();
                    else {
                        sc::Reader reader(r.data);
                        auto version = reader.u32();
                        sc::require(version == 1000 || version == 1001,
                                    "Unsupported floor sprite version");
                        auto a = reader.u32(), b = reader.u32();
                        count = version == 1000 ? a : b;
                        sc::require(count > 0 && count <= 256, "Unsupported floor frame count");
                    }
                    for (size_t i = 0; i < count; i++)
                        out.push_back({id, uint32_t(i), zoom, legacy});
                }
        }
        sc::require(!out.empty(), "No supported stored wall/floor images were found");
        return out;
    }
    Frame preferredFrame() const {
        auto f = frames();
        for (auto i = f.rbegin(); i != f.rend(); i++)
            if (i->index == (kind == Kind::Walls ? 2u : 0u))
                return *i;
        return f.back();
    }
    sc::Image image(const Frame& f) const {
        sc::Iff iff(original);
        if (!f.legacy)
            return sc::decodeFrame(iff, f.resource, f.index);
        auto b = iff.get("SPR#", f.resource);
        sc::require(b, "Stored wall image is missing");
        return Legacy(*b).decode(iff, f.index);
    }
    sc::Image image() const {
        return image(preferredFrame());
    }
};
} // namespace scsurface
