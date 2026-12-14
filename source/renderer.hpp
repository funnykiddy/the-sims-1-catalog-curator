/* SPDX-License-Identifier: MPL-2.0
 * Sims 1 static object preview renderer, 2026.
 * Format reference: riperiperi/FreeSO FSO.Files SPR2.cs, DGRP.cs, OBJD.cs.
 * This Source Code Form is subject to the Mozilla Public License, v. 2.0.
 * https://mozilla.org/MPL/2.0/
 */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace sc {
using Bytes = std::vector<uint8_t>;
inline void require(bool yes, const char* why) {
    if (!yes)
        throw std::runtime_error(why);
}
struct Reader {
    const Bytes& b;
    size_t p, end;
    Reader(const Bytes& bytes, size_t pos = 0) : b(bytes), p(pos), end(bytes.size()) {
    }
    Reader(const Bytes& bytes, size_t pos, size_t limit) : b(bytes), p(pos), end(limit) {
        require(pos <= limit && limit <= bytes.size(), "Invalid resource read range");
    }
    uint8_t u8() {
        require(p < end, "Truncated resource");
        return b[p++];
    }
    uint16_t u16() {
        uint16_t v = u8();
        return v | uint16_t(u8()) << 8;
    }
    int16_t i16() {
        return int16_t(u16());
    }
    uint32_t u32() {
        uint32_t v = u16();
        return v | uint32_t(u16()) << 16;
    }
    int32_t i32() {
        return int32_t(u32());
    }
    uint32_t be32() {
        uint32_t v = 0;
        for (int i = 0; i < 4; i++)
            v = (v << 8) | u8();
        return v;
    }
    uint16_t be16() {
        uint16_t v = u8();
        return (v << 8) | u8();
    }
    float f32() {
        uint32_t v = u32();
        float f;
        memcpy(&f, &v, 4);
        require(std::isfinite(f), "Invalid sprite position");
        return f;
    }
};
struct ChunkRange {
    size_t offset, size;
};
struct IffLayout {
    std::vector<ChunkRange> chunks;
    Bytes tail;
};
inline IffLayout iffLayout(const Bytes& file) {
    require(file.size() >= 64 && !memcmp(file.data(), "IFF FILE ", 9), "Not a Sims IFF file");
    bool modern = !memcmp(file.data() + 9, "2.5", 3);
    require(modern || !memcmp(file.data() + 9, "2.0", 3), "Unsupported IFF container version");
    IffLayout result;
    std::set<std::pair<std::string, uint16_t>> keys;
    size_t p = 64;
    while (p < file.size()) {
        // jack.iff has a single 0xA3 byte after its last complete chunk.
        // Treat only this bounded legacy trailer as opaque, retained data.
        // Other partial headers and all invalid declared lengths still fail.
        if (modern && !result.chunks.empty() && file.size() - p == 1 && file[p] == 0xa3) {
            result.tail = {0xa3};
            break;
        }
        require(file.size() - p >= 76, "Truncated IFF resource header");
        Reader r(file, p + 4);
        size_t size = r.be32();
        uint16_t id = r.be16();
        require(size >= 76 && size <= file.size() - p, "Invalid IFF resource length");
        std::string type((const char*)file.data() + p, 4);
        // XXXX entries have no active resource-map identity. Retain every
        // occurrence in its original order, including different payloads.
        if (type != "XXXX" && !keys.insert({type, id}).second)
            throw std::runtime_error(
                "Duplicate active resource " + type + " ID " + std::to_string(id) +
                " is ambiguous; this IFF cannot be safely loaded or edited yet");
        result.chunks.push_back({p, size});
        require(result.chunks.size() <= 65536, "Too many IFF resources");
        p += size;
    }
    return result;
}
struct Chunk {
    std::string type;
    uint16_t id;
    Bytes data;
    std::string label;
};
struct SpriteFrameRange {
    size_t begin, end;
};
struct Iff {
  private:
    std::vector<Chunk> parts;
    // An IFF's resource bytes are immutable. Extend each v1001 frame index
    // on demand, so repeated views reuse the validated prefix of the resource.
    mutable std::map<uint32_t, std::vector<SpriteFrameRange>> spriteFrames;

  public:
    explicit Iff(const Bytes& file) {
        auto layout = iffLayout(file);
        for (const auto& range : layout.chunks) {
            size_t p = range.offset, size = range.size;
            Reader r(file, p + 8);
            uint16_t id = r.be16();
            size_t labelSize = 0;
            while (labelSize < 64 && file[p + 12 + labelSize])
                labelSize++;
            parts.push_back({std::string((const char*)file.data() + p, 4),
                             id,
                             Bytes(file.begin() + p + 76, file.begin() + p + size),
                             std::string((const char*)file.data() + p + 12, labelSize)});
        }
    }
    const Bytes* get(const char* type, uint32_t id) const {
        for (const auto& c : parts)
            if (c.type == type && c.id == id)
                return &c.data;
        return nullptr;
    }
    const std::vector<Chunk>& resources() const {
        return parts;
    }
    SpriteFrameRange indexedSpriteFrame(uint32_t id, uint32_t frame, const Bytes& sprite) const {
        auto& frames = spriteFrames[id];
        Reader reader(sprite, frames.empty() ? 12 : frames.back().end);
        while (frames.size() <= frame) {
            require(reader.u32() == 1001, "Unsupported SPR2 frame version");
            auto size = reader.u32();
            require(size <= sprite.size() - reader.p, "Truncated SPR2 frame");
            frames.push_back({reader.p, reader.p + size});
            reader.p += size;
        }
        return frames[frame];
    }
};
struct Pixel {
    uint8_t r = 0, g = 0, b = 0, a = 0;
};
inline constexpr size_t imagePixelBudget = 4096u * 4096u;
inline size_t imagePixels(int width, int height) {
    require(width > 0 && height > 0 && width <= 4096 && height <= 4096, "Invalid image dimensions");
    return size_t(width) * height;
}
struct Image {
    int w = 0, h = 0;
    std::vector<Pixel> px;
    std::vector<float> depth;
    Image() {
    }
    Image(int width, int height) : w(width), h(height) {
        auto count = imagePixels(w, h);
        px.resize(count);
        depth.resize(count, 1.e9f);
    }
};
inline uint16_t word(const Bytes& b, size_t p) {
    Reader r(b, p);
    return r.u16();
}
struct SpriteColorMap {
    static constexpr size_t absent = size_t(-1);
    uint32_t palette = 0;
    uint16_t transparent = 0;
    std::vector<size_t> offsets;
};
inline Image decodeFrame(const Iff& iff,
                         uint32_t id,
                         uint32_t frame,
                         size_t pixelBudget = imagePixelBudget,
                         bool omitTransparent = false,
                         SpriteColorMap* colorMap = nullptr,
                         bool allowEmptyMarker = false) {
    auto sp = iff.get("SPR2", id);
    require(sp, "SPR2 resource missing (SPR# and external resources are not supported yet)");
    Reader r(*sp);
    uint32_t version = r.u32(), count, palette;
    size_t frameEnd;
    if (version == 1000) {
        count = r.u32();
        palette = r.u32();
        require(count <= 65536 && frame < count, "Invalid SPR2 frame index");
        Reader off(*sp, 12 + 4 * frame);
        size_t start = off.u32();
        frameEnd = (frame + 1 < count) ? off.u32() : sp->size();
        require(start >= 12 + 4 * count && start <= frameEnd && frameEnd <= sp->size(),
                "Invalid SPR2 frame range");
        r.p = start;
    } else if (version == 1001) {
        palette = r.u32();
        count = r.u32();
        require(count <= 65536 && frame < count, "Invalid SPR2 frame index");
        auto range = iff.indexedSpriteFrame(id, frame, *sp);
        r.p = range.begin;
        frameEnd = range.end;
    } else
        throw std::runtime_error("Unsupported SPR2 version");
    Reader header(*sp, r.p, frameEnd);
    int w = header.u16(), h = header.u16();
    uint32_t flags = header.u32();
    uint16_t framePal = header.u16();
    uint16_t transparent = header.u16();
    int yOffset = header.i16(), xOffset = header.i16();
    // Original FARs contain empty SPR2 v1000 placeholders. Only recognize
    // the complete 0x0 record with an immediate end packet during preview.
    if (allowEmptyMarker && !colorMap && version == 1000 && !w && !h && flags == 7 &&
        framePal == 0xa3a3 && !xOffset && !yOffset && frameEnd - header.p == 2 &&
        header.u16() == 0xa000)
        return {};
    size_t pixels = imagePixels(w, h);
    if (version == 1001 && framePal != 0 && framePal != 0xa3a3)
        palette = framePal;
    require((flags & 1) != 0, "Sprite has no colour channel");
    auto pal = iff.get("PALT", palette);
    require(pal, "Palette is external or missing");
    Reader pr(*pal);
    auto paletteVersion = pr.u32();
    require(paletteVersion == 0 || paletteVersion == 1, "Unsupported palette version");
    uint32_t n = pr.u32();
    require(n > 0 && n <= 256 && pal->size() >= 16 + 3 * n, "Invalid palette");
    auto walk = [&](Image* image) {
        Reader frameData(*sp, header.p, frameEnd);
        int y = 0;
        bool visible = false;
        while (frameData.p < frameEnd) {
            uint16_t mark = frameData.u16();
            int cmd = mark >> 13, number = mark & 8191;
            if (cmd == 5)
                return visible;
            if (cmd == 4) {
                y += number;
                require(y <= h, "Sprite row overflow");
                continue;
            }
            require(cmd == 0 && number >= 2 && y < h, "Invalid SPR2 row packet");
            size_t end = frameData.p + number - 2;
            require(end <= frameEnd, "SPR2 row outside frame");
            Reader row(*sp, frameData.p, end);
            int x = 0;
            while (row.p < end) {
                uint16_t marker = row.u16();
                int op = marker >> 13, count = marker & 8191;
                require(x + count <= w, "Sprite column overflow");
                if (op == 3) {
                    x += count;
                    continue;
                }
                require(op == 1 || op == 2 || op == 6, "Unsupported SPR2 pixel packet");
                for (int i = 0; i < count; i++, x++) {
                    uint8_t z = op == 6 ? 0 : row.u8();
                    auto offset = row.p;
                    uint8_t index = row.u8(), alpha = op == 2 ? row.u8() : 31;
                    require(alpha <= 31, "Invalid SPR2 alpha");
                    require(index < n, "Palette index outside range");
                    visible |= alpha != 0;
                    if (image) {
                        size_t p = size_t(y) * w + x;
                        image->px[p] = {(*pal)[16 + 3 * index],
                                        (*pal)[17 + 3 * index],
                                        (*pal)[18 + 3 * index],
                                        uint8_t((alpha * 255 + 15) / 31)};
                        image->depth[p] = (flags & 2) ? z : 0;
                        if (colorMap && alpha)
                            colorMap->offsets[p] = offset;
                    }
                }
                if ((op == 2 || op == 6) && (count & 1))
                    row.u8();
            }
            frameData.p = end;
            y++;
        }
        throw std::runtime_error("SPR2 frame has no end marker");
    };
    bool visible = walk(nullptr);
    if (omitTransparent && !visible)
        return {};
    require(pixels <= pixelBudget, "Sprite exceeds the preview pixel budget");
    Image out(w, h);
    if (colorMap)
        *colorMap = {palette, transparent, std::vector<size_t>(pixels, SpriteColorMap::absent)};
    walk(&out);
    return out;
}
struct Sprite {
    uint32_t id, index, flags;
    int x, y;
    float ox = 0, oy = 0, oz = 0;
};
using Views = std::map<std::pair<int, int>, std::vector<Sprite>>;
inline Views readGroup(const Bytes& b) {
    Reader r(b);
    uint16_t v = r.u16();
    require(v == 20000 || v == 20001 || v == 20003 || v == 20004, "Unsupported DGRP version");
    uint32_t count = v < 20003 ? r.u16() : r.u32();
    require(count <= 256, "Invalid DGRP image count");
    Views result;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t d, z, n;
        if (v < 20003) {
            n = r.u16();
            d = r.u8();
            z = r.u8();
        } else {
            d = r.u32();
            z = r.u32();
            n = r.u32();
        }
        require(n <= 4096, "Too many sprites in DGRP");
        auto& out = result[{int(d), int(z)}];
        for (uint32_t j = 0; j < n; j++) {
            Sprite s{};
            if (v < 20003) {
                r.u16();
                s.id = r.u16();
                s.index = r.u16();
                s.flags = r.u16();
                s.x = r.i16();
                s.y = r.i16();
                if (v == 20001)
                    s.oz = r.f32();
            } else {
                s.id = r.u32();
                s.index = r.u32();
                s.x = r.i32();
                s.y = r.i32();
                s.oz = r.f32();
                s.flags = r.u32();
                if (v == 20004) {
                    s.ox = r.f32();
                    s.oy = r.f32();
                }
            }
            require(s.x > -8192 && s.x < 8192 && s.y > -8192 && s.y < 8192 && fabs(s.ox) < 1024 &&
                        fabs(s.oy) < 1024 && fabs(s.oz) < 1024,
                    "Sprite position outside supported range");
            out.push_back(s);
        }
    }
    return result;
}
struct ObjectPart {
    uint16_t graphic;
    int x, y;
    uint16_t dynamicBase, dynamicCount;
    uint16_t graphicsCount = 1, level = 0;
};
inline std::vector<ObjectPart> baseParts(const Iff& iff, int selectedId = -1) {
    const Bytes* primary = nullptr;
    unsigned candidates = 0;
    for (const auto& c : iff.resources())
        if (c.type == "OBJD" && c.data.size() >= 24 && (selectedId < 0 || c.id == selectedId)) {
            if (int16_t(word(c.data, 22)) == -1) {
                primary = &c.data;
                candidates++;
            } else if (word(c.data, 20) == 0) {
                if (!primary)
                    primary = &c.data;
                candidates++;
            }
        }
    require(candidates == 1,
            "Multiple primary objects require explicit selection; retaining embedded thumbnail");
    require(primary, "No primary object definition");
    uint16_t master = word(*primary, 20);
    std::vector<ObjectPart> parts;
    for (const auto& c : iff.resources())
        if (c.type == "OBJD" && c.data.size() >= 24) {
            int sub = int16_t(word(c.data, 22));
            if ((master && word(c.data, 20) == master && sub >= 0) ||
                (!master && &c.data == primary)) {
                uint16_t dyn = c.data.size() >= 132 ? word(c.data, 130) : 0,
                         base = c.data.size() >= 130 ? word(c.data, 128) : 0;
                unsigned declaredCount = word(c.data, 8), baseGraphic = word(c.data, 6);
                // Noninteractive portal pads can retain a copied graphic count
                // even though their graphic is zero and no DGRP 0 exists. This
                // does not exempt real groups, other object types or dynamic data.
                bool portalPad = word(c.data, 18) == 8 && word(c.data, 14) == 0xffff;
                if (master && !baseGraphic && !dyn && !iff.get("DGRP", 0) &&
                    (!declaredCount || portalPad))
                    continue;
                unsigned count = std::max(1u, declaredCount);
                uint16_t level = c.data.size() >= 114 ? word(c.data, 112) : 0;
                parts.push_back({uint16_t(baseGraphic),
                                 master ? int(int8_t(sub >> 8)) : 0,
                                 master ? int(int8_t(sub & 255)) : 0,
                                 base,
                                 dyn,
                                 uint16_t(count),
                                 level});
            }
        }
    require(!parts.empty() && parts.size() <= 256, "No supported drawable object parts");
    return parts;
}
inline std::vector<uint16_t> objectLevels(const Iff& iff, int selectedId = -1) {
    auto parts = baseParts(iff, selectedId);
    std::set<uint16_t> levels;
    for (const auto& p : parts)
        levels.insert(p.level);
    return {levels.begin(), levels.end()};
}
inline std::vector<ObjectPart>
definitionParts(const Iff& iff, int selectedId = -1, int graphicState = 0, int level = -1) {
    require(graphicState >= 0 && graphicState < 64 && level >= -1 && level <= 65535,
            "Graphic state or storey is outside the supported range");
    auto parts = baseParts(iff, selectedId);
    if (level < 0) {
        level = 65535;
        for (auto p : parts)
            level = std::min(level, int(p.level));
    }
    parts.erase(
        std::remove_if(parts.begin(), parts.end(), [&](const auto& p) { return p.level != level; }),
        parts.end());
    require(!parts.empty(), "No drawable parts are stored for this storey");
    for (auto& p : parts) {
        unsigned graphic = unsigned(p.graphic) + unsigned(graphicState);
        require(unsigned(graphicState) < p.graphicsCount && graphic <= 65535,
                "This tile has no matching stored graphic state");
        p.graphic = uint16_t(graphic);
    }
    return parts;
}
// Visibility belongs to a tile, even when several tiles reuse a sprite.
// Only read-only callers opt into estimates. Thumbnail writes stay strict.
using LayerKey = std::pair<size_t, uint32_t>;
using Layers = std::map<LayerKey, bool>;
inline void automaticLayers(Layers& layers) {
    // A complete stored state can narrow the choice to a single layer per
    // tile. Leave competing layers off until the user chooses explicitly.
    for (auto it = layers.begin(); it != layers.end();) {
        auto first = it++;
        const auto tile = first->first.first;
        while (it != layers.end() && it->first.first == tile)
            ++it;
        bool single = std::next(first) == it;
        for (auto entry = first; entry != it; ++entry)
            entry->second = single;
    }
}
inline std::vector<ObjectPart> objectParts(const Iff& iff,
                                           int selectedId = -1,
                                           int graphicState = 0,
                                           int level = -1,
                                           Layers* preview = nullptr) {
    auto parts = definitionParts(iff, selectedId, graphicState, level);
    std::map<std::pair<uint32_t, uint32_t>, bool> checked;
    Layers layers;
    size_t pixels = 0;
    for (size_t tile = 0; tile < parts.size(); ++tile) {
        const auto& part = parts[tile];
        if (!part.dynamicCount)
            continue;
        auto group = iff.get("DGRP", part.graphic);
        require(group, "Object DGRP is missing or external");
        for (const auto& view : readGroup(*group))
            for (const auto& sprite : view.second) {
                uint32_t end = uint32_t(part.dynamicBase) + part.dynamicCount;
                if (sprite.id < part.dynamicBase || sprite.id >= end)
                    continue;
                auto entry = checked.emplace(std::make_pair(sprite.id, sprite.index), false);
                if (entry.second) {
                    require(checked.size() <= 65536, "Too many dynamic frames");
                    auto image = decodeFrame(iff,
                                             sprite.id,
                                             sprite.index,
                                             imagePixelBudget - pixels,
                                             false,
                                             nullptr,
                                             preview != nullptr);
                    pixels += image.px.size();
                    entry.first->second =
                        std::any_of(image.px.begin(), image.px.end(), [](const Pixel& pixel) {
                            return pixel.a != 0;
                        });
                }
                if (entry.first->second) {
                    require(preview,
                            "This state uses dynamic layers. View object can preview them, "
                            "but saving a thumbnail requires verified visibility.");
                    layers[{tile, sprite.id}] = false;
                    require(layers.size() <= 256, "Too many dynamic layers to preview");
                }
            }
    }
    if (preview) {
        automaticLayers(layers);
        *preview = std::move(layers);
    }
    return parts;
}
struct GraphicState {
    int index = 0;
    std::string label;
};
inline std::vector<GraphicState> storedStates(const Iff& iff, int selectedId = -1, int level = -1) {
    auto parts = definitionParts(iff, selectedId, 0, level);
    unsigned count = 64;
    for (const auto& part : parts)
        count = std::min(count, unsigned(part.graphicsCount));
    std::vector<GraphicState> result;
    for (unsigned state = 0; state < count; state++) {
        bool present = true;
        for (const auto& part : parts)
            if (unsigned(part.graphic) + state > 65535 ||
                !iff.get("DGRP", unsigned(part.graphic) + state)) {
                present = false;
                break;
            }
        if (!present)
            continue;
        std::string label;
        for (const auto& chunk : iff.resources())
            if (chunk.type == "DGRP" && chunk.id == unsigned(parts[0].graphic) + state) {
                label = chunk.label;
                break;
            }
        if (label.empty())
            label = "Graphic state " + std::to_string(state);
        result.push_back({int(state), std::move(label)});
    }
    require(!result.empty(), "No complete stored graphic states are available in this IFF");
    return result;
}
struct Placed {
    Image image;
    int x, y;
    float tileDepth;
    bool flip;
};
inline Image renderDirection(const Iff& iff,
                             const std::vector<ObjectPart>& parts,
                             int direction,
                             int zoom = 3,
                             const Layers* layers = nullptr) {
    require(zoom >= 1 && zoom <= 3, "Zoom must be Far (1), Medium (2) or Near (3)");
    require(direction == 1 || direction == 4 || direction == 16 || direction == 64,
            "Invalid rotation");
    const int tileX = 16 << (zoom - 1), tileY = tileX / 2, zHeight = 4 << (zoom - 1);
    std::vector<Placed> placed;
    int minX = 100000, minY = 100000, maxX = -100000, maxY = -100000;
    size_t pixelBudget = 0;
    for (size_t tile = 0; tile < parts.size(); ++tile) {
        const auto& part = parts[tile];
        auto b = iff.get("DGRP", part.graphic);
        require(b, "Object DGRP is missing or external");
        auto g = readGroup(*b);
        auto it = g.find({direction, zoom});
        require(it != g.end(), "This rotation / zoom has no stored DGRP view");
        int tx = part.x, ty = part.y;
        if (direction == 4) {
            tx = -part.y;
            ty = part.x;
        }
        if (direction == 16) {
            tx = -part.x;
            ty = -part.y;
        }
        if (direction == 64) {
            tx = part.y;
            ty = -part.x;
        }
        for (auto s : it->second) {
            if (layers) {
                auto choice = layers->find({tile, s.id});
                if (choice != layers->end() && !choice->second)
                    continue;
            }
            Image im = decodeFrame(iff,
                                   s.id,
                                   s.index,
                                   imagePixelBudget - pixelBudget,
                                   true,
                                   nullptr,
                                   layers != nullptr);
            if (im.px.empty())
                continue;
            pixelBudget += im.px.size();
            require(placed.size() < 1024, "Object exceeds preview rendering budget");
            float ox = s.ox / 16.f, oy = s.oy / 16.f;
            if (direction == 4) {
                float a = ox;
                ox = -oy;
                oy = a;
            }
            if (direction == 16) {
                ox = -ox;
                oy = -oy;
            }
            if (direction == 64) {
                float a = ox;
                ox = oy;
                oy = -a;
            }
            int x = (tx - ty) * tileX + s.x + int(lround((ox - oy) * tileX));
            int y =
                (tx + ty) * tileY - im.h + s.y + int(lround((ox + oy) * tileY - s.oz * zHeight));
            minX = std::min(minX, x);
            minY = std::min(minY, y);
            maxX = std::max(maxX, x + im.w);
            maxY = std::max(maxY, y + im.h);
            placed.push_back({std::move(im), x, y, float((tx + ty) * 64), bool(s.flags & 1)});
        }
    }
    require(!placed.empty(), "Object has no visible sprites in this direction");
    require(maxX - minX <= 4096 && maxY - minY <= 4096, "Object preview is too large");
    Image canvas(maxX - minX, maxY - minY);
    // Larger tile distance is closer to the viewer; per-pixel depth resolves overlapping sprites.
    for (auto& p : placed)
        for (int y = 0; y < p.image.h; y++)
            for (int x = 0; x < p.image.w; x++) {
                int source = y * p.image.w + (p.flip ? p.image.w - 1 - x : x);
                Pixel c = p.image.px[source];
                if (!c.a)
                    continue;
                int target = (p.y - minY + y) * canvas.w + p.x - minX + x;
                float z = p.image.depth[source] - p.tileDepth;
                if (z > canvas.depth[target])
                    continue;
                Pixel& dst = canvas.px[target];
                unsigned a = c.a, remain = 255 - a, combined = a + (dst.a * remain + 127) / 255;
                if (combined) {
                    dst.r =
                        (c.r * a + (dst.r * dst.a * remain + 127) / 255 + combined / 2) / combined;
                    dst.g =
                        (c.g * a + (dst.g * dst.a * remain + 127) / 255 + combined / 2) / combined;
                    dst.b =
                        (c.b * a + (dst.b * dst.a * remain + 127) / 255 + combined / 2) / combined;
                }
                dst.a = uint8_t(combined);
                if (a >= 128)
                    canvas.depth[target] = z;
            }
    int x0 = canvas.w, y0 = canvas.h, x1 = 0, y1 = 0;
    for (int y = 0; y < canvas.h; y++)
        for (int x = 0; x < canvas.w; x++)
            if (canvas.px[y * canvas.w + x].a) {
                x0 = std::min(x0, x);
                y0 = std::min(y0, y);
                x1 = std::max(x1, x + 1);
                y1 = std::max(y1, y + 1);
            }
    require(x1 > x0 && y1 > y0, "Empty rendered preview");
    Image out(x1 - x0, y1 - y0);
    for (int y = 0; y < out.h; y++)
        for (int x = 0; x < out.w; x++)
            out.px[y * out.w + x] = canvas.px[(y + y0) * canvas.w + x + x0];
    return out;
}
inline Image
firstView(const Iff& iff, const std::vector<ObjectPart>& parts, const Layers* layers = nullptr) {
    std::string errors;
    // Wall objects often have two empty back views. Select the first visible front view.
    for (int d : {4, 16, 1, 64})
        try {
            return renderDirection(iff, parts, d, 3, layers);
        } catch (const std::exception& e) {
            errors = e.what();
        }
    throw std::runtime_error(errors);
}
inline Image render(const Bytes& file, int selectedId = -1, int graphicState = 0) {
    Iff iff(file);
    auto parts = objectParts(iff, selectedId, graphicState);
    return firstView(iff, parts);
}
inline Bytes nativeBitmap(const Image& im) {
    require(im.w > 0 && im.h > 0 && im.px.size() == size_t(im.w) * im.h,
            "No object image to display");
    int stride = (im.w * 3 + 3) & ~3;
    Bytes b(54 + size_t(stride) * im.h, 0);
    auto put = [&](int p, uint32_t v) {
        for (int i = 0; i < 4; i++)
            b[p + i] = uint8_t(v >> (8 * i));
    };
    b[0] = 'B';
    b[1] = 'M';
    put(2, uint32_t(b.size()));
    put(10, 54);
    put(14, 40);
    put(18, im.w);
    put(22, im.h);
    b[26] = 1;
    b[28] = 24;
    put(34, stride * im.h);
    for (int y = 0; y < im.h; y++)
        for (int x = 0; x < im.w; x++) {
            auto c = im.px[size_t(y) * im.w + x];
            size_t p = 54 + size_t(im.h - 1 - y) * stride + 3 * x;
            unsigned a = c.a;
            b[p] = uint8_t((c.b * a + 238 * (255 - a) + 127) / 255);
            b[p + 1] = uint8_t((c.g * a + 238 * (255 - a) + 127) / 255);
            b[p + 2] = uint8_t((c.r * a + 238 * (255 - a) + 127) / 255);
        }
    return b;
}
inline Bytes bitmap(const Image& im, int size = 37, bool pair = true) {
    require(size >= 16 && size <= 1024, "Invalid thumbnail size");
    int width = size * (pair ? 2 : 1), height = size, stride = (width * 3 + 3) & ~3;
    Bytes b(54 + size_t(stride) * height, 0);
    auto put = [&](int pos, uint32_t v) {
        for (int i = 0; i < 4; i++)
            b[pos + i] = (v >> (8 * i)) & 255;
    };
    b[0] = 'B';
    b[1] = 'M';
    put(2, uint32_t(b.size()));
    put(10, 54);
    put(14, 40);
    put(18, width);
    put(22, height);
    b[26] = 1;
    b[28] = 24;
    put(34, stride * height);
    float scale = std::min(float(size - 4) / im.w, float(size - 4) / im.h);
    float dw = im.w * scale, dh = im.h * scale;
    for (int tile = 0; tile < (pair ? 2 : 1); tile++)
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++) {
                float red = 0, green = 0, blue = 0;
                const int ss = 4;
                for (int yy = 0; yy < ss; yy++)
                    for (int xx = 0; xx < ss; xx++) {
                        float fx = ((x + (xx + .5f) / ss) - (size - dw) / 2) / scale,
                              fy = ((y + (yy + .5f) / ss) - (size - dh) / 2) / scale;
                        Pixel p{};
                        if (fx >= 0 && fy >= 0 && fx < im.w && fy < im.h)
                            p = im.px[int(fy) * im.w + int(fx)];
                        int br = pair ? (tile ? 143 : 106) : 238,
                            bg = pair ? (tile ? 193 : 167) : 238,
                            bb = pair ? (tile ? 204 : 184) : 238;
                        float a = p.a / 255.f;
                        red += p.r * a + br * (1 - a);
                        green += p.g * a + bg * (1 - a);
                        blue += p.b * a + bb * (1 - a);
                    }
                size_t o = 54 + size_t(size - 1 - y) * stride + 3 * (tile * size + x);
                b[o] = uint8_t(blue / (ss * ss) + .5f);
                b[o + 1] = uint8_t(green / (ss * ss) + .5f);
                b[o + 2] = uint8_t(red / (ss * ss) + .5f);
            }
    return b;
}
inline Bytes readFile(FILE* f) {
    require(f, "Cannot open input file");
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    require(n >= 0 && n <= 268435456, "Input file exceeds supported size");
    rewind(f);
    Bytes b(n);
    require(fread(b.data(), 1, b.size(), f) == b.size(), "Cannot read complete input file");
    return b;
}
inline void writeFile(FILE* f, const Bytes& b) {
    require(f, "Cannot open output file");
    require(fwrite(b.data(), 1, b.size(), f) == b.size(), "Cannot write complete output image");
}
} // namespace sc
