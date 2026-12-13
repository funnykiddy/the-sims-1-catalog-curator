/* SPDX-License-Identifier: MPL-2.0
 * Display-only comparison scene. Rendered sprites are already cropped; their
 * base is estimated from the bottom of the visible image, never a routing mask.
 */
#pragma once
#include "renderer.hpp"
namespace scguides {
struct Size {
    int x = 0, y = 0;
};
inline Size bounds(const std::vector<sc::ObjectPart>& parts, int direction) {
    if (parts.empty())
        return {};
    int left = parts[0].x, right = left, top = parts[0].y, bottom = top;
    for (auto& tile : parts) {
        left = std::min(left, tile.x);
        right = std::max(right, tile.x);
        top = std::min(top, tile.y);
        bottom = std::max(bottom, tile.y);
    }
    Size size{right - left + 1, bottom - top + 1};
    if (direction == 4 || direction == 64)
        std::swap(size.x, size.y);
    return size;
}
struct Options {
    bool grid, walls, person;
};
inline sc::Image scene(const sc::Image& sprite, Size size, int zoom, Options options) {
    sc::require(zoom >= 1 && zoom <= 3, "Unknown comparison zoom");
    // Same half-tile projection as renderDirection and artwork height as wall_angles.
    int dx = 16 << (zoom - 1), dy = dx / 2, wall = 232 >> (3 - zoom), adult = 160 >> (3 - zoom);
    int nx = std::clamp(size.x + 2, 3, 16), ny = std::clamp(size.y + 2, 3, 16);
    int floorWidth = (nx + ny) * dx, depth = (nx + ny) * dy;
    int side = options.person ? dx : 0;
    int half = std::max(floorWidth / 2, sprite.w / 2 + side) + 8;
    int baseline = std::max({sprite.h,
                             depth / 2 + dy / 2 + (options.walls ? wall : 0),
                             options.person ? adult : 0}) +
                   8;
    int cx = half, cy = baseline - dy / 2;
    sc::Image out(half * 2, baseline + depth / 2 + 8);
    auto dot = [&](int x, int y, sc::Pixel c) {
        if (x >= 0 && x < out.w && y >= 0 && y < out.h)
            out.px[size_t(y) * out.w + x] = c;
    };
    int backX = cx - (nx - ny) * dx / 2, backY = cy - depth / 2;
    if (options.walls) {
        for (int x = -ny * dx; x <= nx * dx; ++x) {
            int base = backY + std::abs(x) / 2;
            for (int h = 0; h <= wall; ++h) {
                auto color = x < 0 ? sc::Pixel{205, 220, 225, 255} : sc::Pixel{224, 233, 236, 255};
                if (h == wall || h == 0 || x % dx == 0)
                    color = {155, 176, 184, 255};
                dot(backX + x, base - h, color);
            }
        }
    }
    if (options.grid) {
        for (int y = 0; y <= depth; ++y)
            for (int x = -ny * dx; x <= nx * dx; ++x) {
                int u = 2 * y + x, v = 2 * y - x;
                if (u < 0 || u > 2 * dx * nx || v < 0 || v > 2 * dx * ny)
                    continue;
                bool line = u % (2 * dx) < 2 || v % (2 * dx) < 2;
                bool footprint = size.x && size.y && u >= 2 * dx && u <= 2 * dx * (nx - 1) &&
                                 v >= 2 * dx && v <= 2 * dx * (ny - 1) && size.x <= 14 &&
                                 size.y <= 14;
                dot(backX + x,
                    backY + y,
                    line        ? sc::Pixel{148, 167, 174, 255}
                    : footprint ? sc::Pixel{182, 218, 207, 255}
                                : sc::Pixel{224, 230, 231, 255});
            }
    }
    if (options.person) {
        // Original neutral adult outline for approximate scale only.
        int px = cx + (sprite.w + 1) / 2 + dx / 2;
        for (int y = 0; y < adult; ++y) {
            double t = double(y) / adult;
            for (int x = -dx / 2; x <= dx / 2; ++x) {
                double u = std::abs(double(x) / adult);
                auto head = (t - .068) / .068;
                bool inside =
                    head * head + (u / .05) * (u / .05) <= 1 || (t > .11 && t < .18 && u < .032) ||
                    (t >= .16 && t < .54 && u < .092 - .026 * std::sin((t - .16) * 8)) ||
                    (t >= .17 && t < .56 && std::abs(u - (.09 + .09 * (t - .17))) < .022) ||
                    (t >= .51 && t < .98 &&
                     std::abs(u - (.045 + .046 * (t - .51))) < .047 - .025 * (t - .51) / .47) ||
                    (t >= .97 && u > .041 && u < .111);
                if (inside)
                    dot(px + x, baseline - adult + y, {64, 91, 111, 255});
            }
        }
    }
    for (int y = 0; y < sprite.h; ++y)
        for (int x = 0; x < sprite.w; ++x) {
            auto c = sprite.px[size_t(y) * sprite.w + x];
            if (!c.a)
                continue;
            auto& dest = out.px[size_t(baseline - sprite.h + y) * out.w + cx - sprite.w / 2 + x];
            if (!dest.a || c.a == 255) {
                dest = c;
                continue;
            }
            auto mix = [&](int a, int b) {
                return uint8_t((a * c.a + b * (255 - c.a) + 127) / 255);
            };
            dest = {mix(c.r, dest.r), mix(c.g, dest.g), mix(c.b, dest.b), 255};
        }
    return out;
}
} // namespace scguides
