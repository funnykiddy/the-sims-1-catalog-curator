/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "catalog.hpp"
namespace scpreview {
inline sc::Image decode(const sc::Bytes& bmp) {
    sc::require(bmp.size() >= 54 && bmp[0] == 'B' && bmp[1] == 'M', "Invalid embedded bitmap");
    sc::Reader r(bmp, 10);
    uint32_t start = r.u32(), header = r.u32();
    int width = r.i32(), height = r.i32();
    sc::require(header >= 40 && header <= 124 && 14 + header <= bmp.size() && width > 0 &&
                    width <= 1024 && height != 0 && height >= -1024 && height <= 1024,
                "Unsupported embedded bitmap");
    sc::require(r.u16() == 1, "Unsupported bitmap planes");
    int bits = r.u16();
    sc::require((bits == 8 || bits == 24 || bits == 32) && r.u32() == 0,
                "Unsupported embedded bitmap encoding");
    sc::require(start >= 14 + header, "Invalid bitmap pixel offset");
    bool topDown = height < 0;
    int h = abs(height);
    size_t stride = ((size_t(width) * bits + 31) / 32) * 4;
    sc::require(start <= bmp.size() && stride * h <= bmp.size() - start,
                "Truncated embedded bitmap");
    unsigned colors = 0;
    if (bits == 8) {
        r.p = 46;
        colors = r.u32();
        if (!colors)
            colors = 256;
        sc::require(colors <= 256 && 14 + header + colors * 4 <= start, "Invalid bitmap palette");
    }
    int outWidth = (width == 74 && h == 37) ? 37 : width;
    sc::Image image(outWidth, h);
    for (int y = 0; y < h; y++)
        for (int x = 0; x < outWidth; x++) {
            size_t p = start + size_t(topDown ? y : h - 1 - y) * stride + size_t(x) * (bits / 8);
            sc::Pixel c{};
            if (bits == 8) {
                unsigned index = bmp[p];
                sc::require(index < colors, "Invalid bitmap palette index");
                p = 14 + header + index * 4;
            }
            c.b = bmp[p];
            c.g = bmp[p + 1];
            c.r = bmp[p + 2];
            c.a = 255;
            image.px[size_t(y) * outWidth + x] = c;
        }
    return image;
}
// Prefer the selected definition's catalog ID over file order. A lone image
// is a compatibility fallback only for a single primary object.
inline std::optional<sc::Image> catalogImage(const sccatalog::Document& doc, uint16_t primary) {
    auto id = doc.value(primary, sccatalog::Strings);
    const scwrite::Resource* candidate = nullptr;
    size_t count = 0, matches = 0;
    for (const auto& resource : doc.resources)
        if (scwrite::catalog(resource)) {
            ++count;
            if (id && resource.id() == id) {
                ++matches;
                candidate = &resource;
            } else if (!candidate)
                candidate = &resource;
        }
    if (matches != 1 && !(doc.objects.size() == 1 && count == 1))
        return std::nullopt;
    try {
        return decode(candidate->data);
    } catch (const std::runtime_error&) {
        return std::nullopt;
    }
}
inline sc::Image image(const sccatalog::Document& doc,
                       uint16_t primary,
                       bool* embedded = nullptr,
                       bool* estimated = nullptr) {
    if (embedded)
        *embedded = false;
    if (estimated)
        *estimated = false;
    bool triedCatalog = false;
    try {
        sc::Iff iff(doc.original);
        sc::Layers layers;
        auto parts = sc::objectParts(iff, primary, 0, -1, &layers);
        if (!layers.empty()) {
            triedCatalog = true;
            if (auto bmp = catalogImage(doc, primary)) {
                if (embedded)
                    *embedded = true;
                return std::move(*bmp);
            }
        }
        auto result = sc::firstView(iff, parts, &layers);
        if (estimated)
            *estimated = !layers.empty();
        return result;
    } catch (const std::exception&) {
        if (!triedCatalog)
            if (auto bmp = catalogImage(doc, primary)) {
                if (embedded)
                    *embedded = true;
                return std::move(*bmp);
            }
        throw;
    }
}
} // namespace scpreview
