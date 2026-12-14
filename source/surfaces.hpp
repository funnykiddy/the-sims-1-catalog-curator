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
inline uint16_t wallSpriteId(int zoom) {
    sc::require(zoom >= 1 && zoom <= 3, "Invalid wall zoom");
    return std::array<uint16_t, 3>{1, 1793, 2049}[size_t(zoom - 1)];
}
inline std::vector<sc::Pixel> wallPalette(const Bytes* data) {
    sc::require(data && data->size() >= 16, "The wall palette is missing or external");
    sc::Reader r(*data);
    auto version = r.u32(), colors = r.u32();
    sc::require((version == 0 || version == 1) && colors > 0 && colors <= 256 &&
                    data->size() >= 16 + 3 * colors,
                "Invalid wall palette");
    r.p = 16;
    std::vector<sc::Pixel> result;
    result.reserve(colors);
    for (uint32_t i = 0; i < colors; i++)
        result.push_back({r.u8(), r.u8(), r.u8(), 255});
    return result;
}
struct Legacy {
    const Bytes& bytes;
    bool big = false;
    uint32_t version = 0, palette = 0;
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
        version = u32(0);
        uint32_t count = u32(4);
        palette = u32(8);
        // 505 uses the same frame offset table as 504. Retain the original
        // version word when rewriting angle packets.
        sc::require(version == 504 || version == 505 || version == 1000 || version == 1001,
                    "Unsupported SPR# sprite version");
        sc::require(count > 0 && count <= 256, "Invalid SPR# frame count");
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
    std::pair<int, int> dimensions(uint32_t index) const {
        sc::require(index < frames.size(), "Stored wall frame is unavailable");
        auto f = frames[index];
        sc::require(f.end - f.begin >= 8, "Truncated SPR# frame header");
        return {u16(f.begin + 6), u16(f.begin + 4)};
    }
    sc::Image
    decode(const std::vector<sc::Pixel>& colors, uint32_t index, Range* packets = nullptr) const {
        auto size = dimensions(index);
        int w = size.first, h = size.second;
        sc::imagePixels(w, h);
        auto f = frames[index];
        size_t start = f.begin + 8;
        // Keep leading marker words and the terminator outside the editable rows.
        while (start + 2 <= f.end && (bytes[start] == 0 || bytes[start] == 16))
            start += 2;
        auto color = [&](uint8_t c) {
            sc::require(c < colors.size(), "Wall palette index is out of range");
            return colors[c];
        };
        auto walk = [&](sc::Image* image) {
            sc::Reader frame(bytes, start, f.end);
            int y = 0;
            while (frame.p < f.end) {
                unsigned cmd = frame.u8(), count = frame.u8();
                if (cmd == 5)
                    return frame.p - 2;
                if (cmd == 0 || cmd == 16)
                    continue;
                if (cmd == 9) {
                    sc::require(count <= unsigned(h - y), "SPR# transparent rows exceed the image");
                    y += int(count);
                    continue;
                }
                sc::require(cmd == 4 && count >= 2 && y < h, "Invalid SPR# row packet");
                size_t end = frame.p + count - 2;
                sc::require(end <= f.end, "SPR# row exceeds the frame");
                sc::Reader row(bytes, frame.p, end);
                int x = 0;
                while (row.p < end) {
                    unsigned op = row.u8(), n = row.u8();
                    sc::require(n <= unsigned(w - x), "SPR# pixels exceed the row");
                    if (op == 2) {
                        auto c = color(row.u8());
                        row.u8();
                        if (image)
                            std::fill_n(image->px.begin() + size_t(y) * w + x, n, c);
                    } else if (op == 3) {
                        for (unsigned i = 0; i < n; i++) {
                            auto c = color(row.u8());
                            if (image)
                                image->px[size_t(y) * w + x + i] = c;
                        }
                        if (n & 1)
                            row.u8();
                    } else if (op != 1)
                        throw std::runtime_error("Unsupported SPR# pixel command");
                    x += int(n);
                }
                frame.p = end;
                y++;
            }
            throw std::runtime_error("SPR# frame has no end marker");
        };
        size_t end = walk(nullptr);
        sc::Image out(w, h);
        walk(&out);
        if (packets)
            *packets = {start, end};
        return out;
    }
    sc::Image decode(const sc::Iff& iff, uint32_t index) const {
        return decode(wallPalette(iff.get("PALT", palette)), index);
    }
};
// Some 505 walls store a full literal run per row, including zero-filled
// triangular margins. Palette index zero is also a valid interior colour.
// Recognize only the observed canvases and packet layout. Keep the original
// rows for edits so margins and packet boundaries survive byte-for-byte.
struct LiteralAngle {
    Bytes rows;
    std::vector<size_t> offsets;
};
inline void maskLiteralAngle(const Bytes& data,
                             Range packets,
                             const Frame& frame,
                             sc::Image& image,
                             LiteralAngle* edit = nullptr) {
    if (packets.begin > packets.end || packets.end > data.size() || frame.index > 1 ||
        frame.zoom < 1 || frame.zoom > 3 || frame.resource != wallSpriteId(frame.zoom))
        return;
    const bool right = frame.index == 1;
    const int w = image.w, h = image.h;
    if (w != (16 << (frame.zoom - 1)) || h != (272 >> (3 - frame.zoom)) - (right ? 0 : 1))
        return;
    const int start = right ? w / 8 : std::max(3, w / 8);
    std::vector<size_t> offsets(h);
    size_t p = packets.begin;
    for (int y = 0; y < start; ++y) {
        if (packets.end - p < 2 || data[p] != 9 || data[p + 1] != 1)
            return;
        p += 2;
    }
    // The left canvas is one row shorter. Its downsampled top and
    // bottom edges round at different half-tile boundaries.
    auto inside = [&](int x, int y) {
        int top, bottom;
        if (right) {
            top = w / 8 + (x + 1) / 2;
            bottom = top + (232 >> (3 - frame.zoom));
        } else {
            const int firstTop = std::array<int, 3>{10, 20, 39}[frame.zoom - 1];
            top = firstTop - (x + (frame.zoom == 2 ? 1 : 0)) / 2;
            bottom = h - (frame.zoom == 3 ? x / 2 : std::max(0, (x - 1) / 2));
        }
        return y >= top && y < bottom;
    };
    for (int y = start; y < h; ++y) {
        if (packets.end - p < size_t(w + 4) || data[p] != 4 || data[p + 1] != w + 4 ||
            data[p + 2] != 3 || data[p + 3] != w)
            return;
        offsets[y] = p + 4 - packets.begin;
        for (int x = 0; x < w; ++x)
            if (!inside(x, y) && data[p + 4 + x] != 0)
                return;
        p += 4 + w;
    }
    if (p != packets.end)
        return;
    for (int y = start; y < h; ++y)
        for (int x = 0; x < w; ++x)
            if (!inside(x, y))
                image.px[size_t(y) * w + x] = {};
    if (edit) {
        edit->rows.assign(data.begin() + packets.begin, data.begin() + packets.end);
        edit->offsets = std::move(offsets);
    }
}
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
            uint16_t id = kind == Kind::Walls ? wallSpriteId(zoom) : uint16_t(1 + (zoom - 1) * 256);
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
        Legacy sprite(*b);
        Range packets{};
        auto decoded =
            sprite.decode(wallPalette(iff.get("PALT", sprite.palette)), f.index, &packets);
        if (kind == Kind::Walls && sprite.version == 505)
            maskLiteralAngle(*b, packets, f, decoded);
        return decoded;
    }
    sc::Image image() const {
        return image(preferredFrame());
    }
};
} // namespace scsurface
