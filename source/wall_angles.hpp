/* SPDX-License-Identifier: MPL-2.0
 * Wall-angle drafts. Only the pixel packets of selected local SPR# frames are
 * replaced. Placement, transparency, palettes, other frames and catalog data
 * come from the original wall. No disk writes take place in this module.
 */
#pragma once
#include "surfaces.hpp"
#include "surface_filter.hpp"
#include <optional>

namespace scwall {
using sc::Bytes;
using sc::Image;
using sc::Pixel;
using scsurface::Document;
using scsurface::Frame;

inline bool angled(const Frame& frame) {
    return frame.legacy && frame.index < 2 && frame.zoom >= 1 && frame.zoom <= 3 &&
           frame.resource == scsurface::wallSpriteId(frame.zoom);
}
inline const Bytes* resource(const Document& wall, const char* type, uint32_t id) {
    for (const auto& chunk : wall.resources)
        if (chunk.id() == id && chunk.type() == type)
            return &chunk.data;
    return nullptr;
}
inline const Bytes& spriteBytes(const Document& wall, int zoom) {
    auto data = resource(wall, "SPR#", scsurface::wallSpriteId(zoom));
    sc::require(data, "This zoom has no local SPR# wall sprites");
    return *data;
}
inline std::pair<int, int> angleSize(const scsurface::Legacy& sprite, const Frame& frame) {
    auto size = sprite.dimensions(frame.index);
    sc::require(size.first == (16 << (frame.zoom - 1)) && size.second > 0 && size.second <= 272,
                "This angled sprite has unsupported canvas dimensions");
    return size;
}
struct Template {
    Image image;
    std::vector<Pixel> palette;
    scsurface::Range packets;
    scsurface::LiteralAngle literal;
};
inline Template readAngle(const Document& wall, const Frame& frame) {
    scsurface::Legacy sprite(spriteBytes(wall, frame.zoom));
    angleSize(sprite, frame);
    Template result;
    result.palette = scsurface::wallPalette(resource(wall, "PALT", sprite.palette));
    result.image = sprite.decode(result.palette, frame.index, &result.packets);
    if (sprite.version == 505)
        scsurface::maskLiteralAngle(
            sprite.bytes, result.packets, frame, result.image, &result.literal);
    return result;
}

inline Image flatArtwork(const Document& wall) {
    scsurface::Legacy sprite(spriteBytes(wall, 3));
    auto [width, height] = sprite.dimensions(2);
    sc::require(width == 128 && (height == 232 || height == 240),
                "Regeneration needs a standard Near flat texture");
    auto image = sprite.decode(scsurface::wallPalette(resource(wall, "PALT", sprite.palette)), 2);
    Image art(width, 232);
    // The standard 240-pixel canvas has eight rows above the wall artwork.
    std::copy_n(image.px.begin() + (height - art.h) * width, art.px.size(), art.px.begin());
    sc::require(std::all_of(art.px.begin(), art.px.end(), [](Pixel p) { return p.a == 255; }),
                "Regeneration needs a complete flat texture. You can import angled PNGs instead.");
    return art;
}

using Color = std::array<float, 3>;
inline Color rgb(Pixel p) {
    return {float(p.r), float(p.g), float(p.b)};
}
using scfilter::cubic;
using scfilter::equal;
using scfilter::paletteIndex;
struct Column {
    int top, bottom;
};
inline std::vector<Column> wallColumns(const Image& original, int height, float slope) {
    std::vector<Column> columns;
    float minOrigin = float(original.h), maxOrigin = -float(original.h);
    for (int x = 0; x < original.w; x++) {
        int top = original.h, bottom = 0, opaque = 0;
        for (int y = 0; y < original.h; y++)
            if (original.px[size_t(y) * original.w + x].a) {
                top = std::min(top, y);
                bottom = y + 1;
                opaque++;
            }
        sc::require(bottom - top == opaque && (opaque == height || opaque == height - 1),
                    "This wall has an unusual outline. You can import angled PNGs instead.");
        float origin = top - slope * (x + 0.5f);
        minOrigin = std::min(minOrigin, origin);
        maxOrigin = std::max(maxOrigin, origin);
        columns.push_back({top, bottom});
    }
    sc::require(maxOrigin - minOrigin <= 1,
                "This wall has an unusual slope. You can import angled PNGs instead.");
    return columns;
}
/** Inverse-map the flat artwork into the template's 2:1 projection. Evaluate
 * bicubic colours on an 8 x 8 grid inside each opaque destination pixel, then
 * average the samples. The filter clamps at the source artwork's edges.
 */
inline Image project(const Image& art, const Image& original, const Frame& frame) {
    constexpr int samples = 8;
    float slope = frame.index == 0 ? -0.5f : 0.5f;
    int wallHeight = art.h >> (3 - frame.zoom);
    auto outline = wallColumns(original, wallHeight, slope);
    float baseline = 0;
    for (int x = 0; x < original.w; x++)
        baseline += outline[x].top - slope * (x + 0.5f);
    baseline /= original.w;
    float xScale = float(art.w) / original.w, yScale = float(art.h) / wallHeight;
    std::vector<Color> pixels(original.px.size()), column(art.h);
    for (int x = 0; x < original.w; x++)
        for (int subX = 0; subX < samples; subX++) {
            float xCenter = x + (subX + 0.5f) / samples;
            auto cx = cubic(xCenter * xScale - 0.5f, art.w);
            for (int y = 0; y < art.h; y++) {
                Color value{};
                for (int i = 0; i < 4; i++) {
                    auto color = rgb(art.px[size_t(y) * art.w + cx.index[i]]);
                    for (int c = 0; c < 3; c++)
                        value[c] += color[c] * cx.weight[i];
                }
                column[y] = value;
            }
            float top = baseline + slope * xCenter;
            for (int y = outline[x].top; y < outline[x].bottom; y++) {
                auto& pixel = pixels[size_t(y) * original.w + x];
                for (int subY = 0; subY < samples; subY++) {
                    float yCenter = y + (subY + 0.5f) / samples;
                    auto cy = cubic((yCenter - top) * yScale - 0.5f, art.h);
                    for (int c = 0; c < 3; c++) {
                        float value = 0;
                        for (int i = 0; i < 4; i++)
                            value += column[cy.index[i]][c] * cy.weight[i];
                        pixel[c] += std::clamp(value, 0.0f, 255.0f);
                    }
                }
            }
        }

    // Retain the existing light/dark treatment of each side by matching its
    // average colour inside the wall, excluding the irregular perimeter rows.
    Color shade{};
    size_t count = 0;
    for (int x = 0; x < original.w; x++)
        for (int y = outline[x].top + 1; y + 1 < outline[x].bottom; y++) {
            auto i = size_t(y) * original.w + x;
            auto old = rgb(original.px[i]);
            for (int c = 0; c < 3; c++)
                shade[c] += old[c] - pixels[i][c] / (samples * samples);
            count++;
        }
    for (auto& shift : shade)
        shift /= float(count);
    Image result(original.w, original.h);
    auto channel = [](float value) {
        return uint8_t(std::lround(std::clamp(value, 0.0f, 255.0f)));
    };
    for (size_t i = 0; i < pixels.size(); i++)
        if (original.px[i].a)
            result.px[i] = {channel(pixels[i][0] / (samples * samples) + shade[0]),
                            channel(pixels[i][1] / (samples * samples) + shade[1]),
                            channel(pixels[i][2] / (samples * samples) + shade[2]),
                            255};
    return result;
}
inline Bytes encodeRows(const Image& image, const Bytes& indices) {
    Bytes result;
    for (int y = 0; y < image.h; y++) {
        size_t start = size_t(y) * image.w;
        auto first = image.px.begin() + start;
        if (std::none_of(first, first + image.w, [](Pixel p) { return p.a != 0; })) {
            result.insert(result.end(), {9, 1});
            continue;
        }
        size_t packet = result.size();
        result.insert(result.end(), {4, 0});
        for (int x = 0; x < image.w;) {
            int begin = x++;
            bool visible = image.px[start + begin].a != 0;
            while (x < image.w && (image.px[start + x].a != 0) == visible)
                x++;
            int run = x - begin;
            result.insert(result.end(), {uint8_t(visible ? 3 : 1), uint8_t(run)});
            if (visible) {
                result.insert(
                    result.end(), indices.begin() + start + begin, indices.begin() + start + x);
                if (run % 2)
                    result.push_back(0);
            }
        }
        sc::require(result.size() - packet <= 255, "Wall pixel packet exceeds the format limit");
        result[packet + 1] = uint8_t(result.size() - packet);
    }
    return result;
}

struct Replacement {
    scsurface::Range original;
    Image preview;
    Bytes rows;
};
inline std::optional<Replacement> stage(const Template& target, const Image& image) {
    sc::require(target.image.w == image.w && target.image.h == image.h &&
                    target.image.px.size() == image.px.size(),
                "Use a PNG with the exact dimensions of the selected angled view");
    Image mapped(image.w, image.h);
    Bytes indices(image.px.size());
    for (size_t i = 0; i < image.px.size(); i++)
        if (target.image.px[i].a) {
            sc::require(
                image.px[i].a == 255,
                "The PNG must be opaque inside the wall outline. Export the view as a template.");
            indices[i] = paletteIndex(image.px[i], target.palette);
            mapped.px[i] = target.palette[indices[i]];
        }
    if (std::equal(mapped.px.begin(), mapped.px.end(), target.image.px.begin(), equal))
        return std::nullopt;
    auto rows = target.literal.rows;
    if (rows.empty())
        rows = encodeRows(mapped, indices);
    else {
        for (int y = 0; y < image.h; ++y)
            for (int x = 0; x < image.w; ++x) {
                auto i = size_t(y) * image.w + x;
                if (mapped.px[i].a)
                    rows.at(target.literal.offsets.at(y) + x) = indices[i];
            }
    }
    return Replacement{target.packets, std::move(mapped), std::move(rows)};
}

using Sides = std::array<std::optional<Replacement>, 2>;
inline Bytes rewriteSprite(const Bytes& bytes, const Sides& sides) {
    scsurface::Legacy sprite(bytes);
    bool offsets = sprite.version != 1001;
    size_t prefix = offsets ? sprite.frames.front().begin : 12;
    Bytes result(bytes.begin(), bytes.begin() + prefix);
    auto put = [&](size_t pos, size_t n) {
        scwrite::putBE(result, pos, uint32_t(n), 4);
        if (!sprite.big)
            std::reverse(result.begin() + pos, result.begin() + pos + 4);
    };
    for (size_t i = 0; i < sprite.frames.size(); i++) {
        auto frame = sprite.frames[i];
        if (offsets)
            put(12 + i * 4, result.size());
        else
            result.insert(
                result.end(), bytes.begin() + frame.begin - 8, bytes.begin() + frame.begin);
        size_t start = result.size();
        if (i < sides.size() && sides[i]) {
            const auto& edit = *sides[i];
            result.insert(
                result.end(), bytes.begin() + frame.begin, bytes.begin() + edit.original.begin);
            result.insert(result.end(), edit.rows.begin(), edit.rows.end());
            result.insert(
                result.end(), bytes.begin() + edit.original.end, bytes.begin() + frame.end);
        } else
            result.insert(result.end(), bytes.begin() + frame.begin, bytes.begin() + frame.end);
        if (!offsets)
            put(start - 4, result.size() - start);
    }
    result.insert(result.end(), bytes.begin() + sprite.frames.back().end, bytes.end());
    return result;
}

/** A draft belongs to one immutable wall snapshot owned by the viewer.
 * Multi-zoom operations replace their slots only after all of them succeed.
 */
class Draft {
    const Document& wall;
    std::array<Sides, 3> edits;

  public:
    explicit Draft(const Document& original) : wall(original) {
        sc::require(wall.kind == scsurface::Kind::Walls, "Angled image editing requires a wall");
    }
    size_t count() const {
        size_t n = 0;
        for (const auto& zoom : edits)
            for (const auto& side : zoom)
                n += side.has_value();
        return n;
    }
    const Image* preview(const Frame& frame) const {
        if (!angled(frame))
            return nullptr;
        const auto& slot = edits[size_t(frame.zoom - 1)][frame.index];
        return slot ? &slot->preview : nullptr;
    }
    std::pair<int, int> importSize(const Frame& frame) const {
        sc::require(angled(frame), "Select a stored Left view or Right view to import");
        return angleSize(scsurface::Legacy(spriteBytes(wall, frame.zoom)), frame);
    }
    void import(const Frame& frame, const Image& png) {
        sc::require(angled(frame), "Select a stored Left view or Right view to import");
        edits[size_t(frame.zoom - 1)][frame.index] = stage(readAngle(wall, frame), png);
    }
    void importScaled(uint32_t side, Image png) {
        Frame nearFrame{scsurface::wallSpriteId(3), side, 3, true};
        sc::require(angled(nearFrame), "Select a Left view or Right view first");
        auto target = readAngle(wall, nearFrame);
        std::array<std::optional<Replacement>, 3> next;
        next[2] = stage(target, png);
        for (size_t i = 0; i < png.px.size(); i++)
            png.px[i].a = target.image.px[i].a;
        for (int zoom = 1; zoom <= 2; zoom++) {
            auto smaller = readAngle(wall, {scsurface::wallSpriteId(zoom), side, zoom, true});
            next[size_t(zoom - 1)] = stage(smaller, scfilter::scale(png, smaller.image));
        }
        for (size_t i = 0; i < next.size(); i++)
            edits[i][side] = std::move(next[i]);
    }
    void regenerate() {
        auto art = flatArtwork(wall);
        std::array<Sides, 3> next;
        for (int zoom = 1; zoom <= 3; zoom++)
            for (uint32_t side = 0; side < 2; side++) {
                Frame frame{scsurface::wallSpriteId(zoom), side, zoom, true};
                auto target = readAngle(wall, frame);
                next[size_t(zoom - 1)][side] = stage(target, project(art, target.image, frame));
            }
        edits = std::move(next);
    }
    Bytes build() const {
        if (!count())
            return wall.original;
        auto resources = wall.resources;
        for (int zoom = 1; zoom <= 3; zoom++) {
            const auto& sides = edits[size_t(zoom - 1)];
            if (!sides[0] && !sides[1])
                continue;
            auto id = scsurface::wallSpriteId(zoom);
            auto chunk = std::find_if(resources.begin(), resources.end(), [&](const auto& r) {
                return r.id() == id && r.type() == "SPR#";
            });
            sc::require(chunk != resources.end(), "The wall sprite resource is missing");
            chunk->data = rewriteSprite(chunk->data, sides);
        }
        Document check(scwrite::rebuild(wall.original, resources), wall.kind);
        for (int zoom = 1; zoom <= 3; zoom++)
            for (uint32_t side = 0; side < 2; side++) {
                Frame frame{scsurface::wallSpriteId(zoom), side, zoom, true};
                if (const auto* expected = preview(frame)) {
                    auto actual = readAngle(check, frame).image;
                    sc::require(
                        actual.w == expected->w && actual.h == expected->h &&
                            std::equal(
                                actual.px.begin(), actual.px.end(), expected->px.begin(), equal),
                        "The saved angled view did not match its preview");
                }
            }
        return std::move(check.original);
    }
};
} // namespace scwall
