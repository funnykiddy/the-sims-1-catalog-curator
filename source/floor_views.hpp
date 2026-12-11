/* SPDX-License-Identifier: MPL-2.0
 * Rebuild floor zoom colors in the existing SPR2 packets. Dimensions,
 * transparency, depth, placement and all other packet bytes are retained.
 */
#pragma once
#include "surfaces.hpp"
#include "surface_filter.hpp"
#include <map>

namespace scfloor {
using scsurface::Document;
using scsurface::Frame;
inline uint16_t spriteId(int zoom) {
    return uint16_t(1 + (zoom - 1) * 256);
}
inline bool supports(const std::vector<Frame>& frames, uint32_t index) {
    for (int zoom = 1; zoom <= 3; zoom++) {
        if (std::none_of(frames.begin(), frames.end(), [&](const Frame& frame) {
                return frame.index == index && frame.zoom == zoom && !frame.legacy &&
                       frame.resource == spriteId(zoom);
            }))
            return false;
    }
    return true;
}
struct Replacement {
    sc::Image preview;
    std::vector<std::pair<size_t, uint8_t>> pixels;
};
inline sc::Image
image(const sc::Iff& iff, int zoom, uint32_t index, sc::SpriteColorMap* map = nullptr) {
    auto result = sc::decodeFrame(iff, spriteId(zoom), index, 512 * 512, false, map);
    sc::require(result.w <= 512 && result.h <= 512, "This floor view is too large to rescale");
    return result;
}
inline Replacement stage(const sc::Iff& iff, int zoom, uint32_t index, const sc::Image& nearImage) {
    sc::SpriteColorMap colors;
    auto original = image(iff, zoom, index, &colors);
    sc::require(original.w < nearImage.w && original.h < nearImage.h,
                "Medium and Far floor canvases must be smaller than Near");
    const auto& sprite = *iff.get("SPR2", spriteId(zoom));
    auto palette = scsurface::wallPalette(iff.get("PALT", colors.palette));
    auto scaled = scfilter::scale(nearImage, original);
    Replacement result{std::move(original), {}};
    for (size_t i = 0; i < scaled.px.size(); i++) {
        auto offset = colors.offsets[i];
        if (offset == sc::SpriteColorMap::absent || sprite[offset] == colors.transparent)
            continue;
        auto& pixel = result.preview.px[i];
        auto paletteIndex = scfilter::paletteIndex(scaled.px[i], palette, colors.transparent);
        auto color = palette[paletteIndex];
        color.a = pixel.a;
        if (!scfilter::equal(color, pixel)) {
            result.pixels.emplace_back(offset, paletteIndex);
            pixel = color;
        }
    }
    return result;
}
class Draft {
    const Document& floor;
    std::map<uint32_t, std::array<Replacement, 2>> edits;

  public:
    explicit Draft(const Document& original) : floor(original) {
        sc::require(floor.kind == scsurface::Kind::Floors, "Floor scaling requires a floor file");
    }
    size_t count() const {
        size_t changed = 0;
        for (const auto& entry : edits)
            for (const auto& view : entry.second)
                changed += !view.pixels.empty();
        return changed;
    }
    void regenerate(uint32_t index) {
        sc::Iff iff(floor.original);
        auto nearImage = image(iff, 3, index);
        std::array<Replacement, 2> next{stage(iff, 1, index, nearImage),
                                        stage(iff, 2, index, nearImage)};
        edits.insert_or_assign(index, std::move(next));
    }
    const sc::Image* preview(const Frame& frame) const {
        if (frame.legacy || frame.zoom < 1 || frame.zoom > 2 ||
            frame.resource != spriteId(frame.zoom))
            return nullptr;
        auto found = edits.find(frame.index);
        if (found == edits.end())
            return nullptr;
        const auto& view = found->second[size_t(frame.zoom - 1)];
        return view.pixels.empty() ? nullptr : &view.preview;
    }
    sc::Bytes build() const {
        if (!count())
            return floor.original;
        auto resources = floor.resources;
        for (auto& chunk : resources)
            if (chunk.type() == "SPR2")
                for (int zoom = 1; zoom <= 2; zoom++)
                    if (chunk.id() == spriteId(zoom))
                        for (const auto& entry : edits)
                            for (auto [offset, color] : entry.second[size_t(zoom - 1)].pixels)
                                chunk.data.at(offset) = color;
        Document checked(scwrite::rebuild(floor.original, resources), floor.kind);
        scwrite::verifyResources(resources, checked.resources);
        for (const auto& frame : checked.frames())
            if (auto expected = preview(frame)) {
                auto actual = checked.image(frame);
                sc::require(actual.w == expected->w && actual.h == expected->h &&
                                actual.depth == expected->depth &&
                                std::equal(actual.px.begin(),
                                           actual.px.end(),
                                           expected->px.begin(),
                                           scfilter::equal),
                            "The saved floor view did not match its preview");
            }
        return std::move(checked.original);
    }
};
} // namespace scfloor
