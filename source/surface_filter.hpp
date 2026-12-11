/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "renderer.hpp"
#include <array>

namespace scfilter {
struct Cubic {
    std::array<int, 4> index;
    std::array<float, 4> weight;
};
inline Cubic cubic(float at, int size) {
    int origin = int(std::floor(at));
    float t = at - origin, t2 = t * t, t3 = t2 * t;
    Cubic taps;
    for (int i = 0; i < 4; i++)
        taps.index[i] = std::clamp(origin + i - 1, 0, size - 1);
    taps.weight = {-0.5f * t + t2 - 0.5f * t3,
                   1 - 2.5f * t2 + 1.5f * t3,
                   0.5f * t + 2 * t2 - 1.5f * t3,
                   -0.5f * t2 + 0.5f * t3};
    return taps;
}
inline bool equal(sc::Pixel a, sc::Pixel b) {
    return a.r == b.r && a.g == b.g && a.b == b.b && a.a == b.a;
}
inline uint8_t
paletteIndex(sc::Pixel input, const std::vector<sc::Pixel>& palette, size_t reserved = 256) {
    size_t best = 0;
    int distance = 3 * 256 * 256;
    for (size_t i = 0; i < palette.size(); i++) {
        if (i == reserved)
            continue;
        auto c = palette[i];
        int r = int(c.r) - input.r, g = int(c.g) - input.g, b = int(c.b) - input.b;
        int next = r * r + g * g + b * b;
        if (next < distance) {
            best = i;
            distance = next;
            if (!distance)
                break;
        }
    }
    return uint8_t(best);
}
struct Bounds {
    int left, top, right, bottom;
};
inline Bounds visibleBounds(const sc::Image& image) {
    Bounds bounds{image.w, image.h, 0, 0};
    for (int y = 0; y < image.h; y++)
        for (int x = 0; x < image.w; x++)
            if (image.px[size_t(y) * image.w + x].a) {
                bounds.left = std::min(bounds.left, x);
                bounds.top = std::min(bounds.top, y);
                bounds.right = std::max(bounds.right, x + 1);
                bounds.bottom = std::max(bounds.bottom, y + 1);
            }
    sc::require(bounds.right > bounds.left && bounds.bottom > bounds.top,
                "The stored view has no visible artwork to scale");
    return bounds;
}
// Integrate the bicubic kernel over each destination pixel. Use the source
// coverage when mixing colors so transparent margins cannot darken the edge.
using Weights = std::vector<std::vector<std::pair<int, float>>>;
inline Weights weights(int first, int last, int sourceSize, int targetSize) {
    constexpr int samples = 8;
    float factor = float(last - first) / targetSize;
    Weights result(static_cast<size_t>(targetSize));
    std::vector<float> sums(static_cast<size_t>(sourceSize));
    for (int target = 0; target < targetSize; target++) {
        std::fill(sums.begin(), sums.end(), 0);
        for (int sub = 0; sub < samples; sub++) {
            float at = first + (target + (sub + 0.5f) / samples) * factor - 0.5f;
            auto taps = cubic(at, sourceSize);
            for (size_t i = 0; i < taps.index.size(); i++)
                sums[taps.index[i]] += taps.weight[i] / samples;
        }
        for (int i = first; i < last; i++)
            if (sums[i])
                result[target].emplace_back(i, sums[i]);
    }
    return result;
}
inline sc::Image scale(const sc::Image& source, const sc::Image& target) {
    auto from = visibleBounds(source);
    auto to = visibleBounds(target);
    int width = to.right - to.left, height = to.bottom - to.top;
    auto xWeights = weights(from.left, from.right, source.w, width);
    auto yWeights = weights(from.top, from.bottom, source.h, height);
    using Coverage = std::array<float, 4>;
    std::vector<Coverage> columns(size_t(width) * source.h);
    for (int y = from.top; y < from.bottom; y++)
        for (int tx = 0; tx < width; tx++) {
            auto& mix = columns[size_t(y) * width + tx];
            for (auto [x, weight] : xWeights[tx]) {
                auto p = source.px[size_t(y) * source.w + x];
                float w = p.a * weight;
                mix[0] += w * p.r;
                mix[1] += w * p.g;
                mix[2] += w * p.b;
                mix[3] += w;
            }
        }
    auto out = target;
    for (int ty = 0; ty < height; ty++)
        for (int tx = 0; tx < width; tx++) {
            auto& pixel = out.px[size_t(ty + to.top) * out.w + tx + to.left];
            if (!pixel.a)
                continue;
            Coverage result{};
            for (auto [y, weight] : yWeights[ty]) {
                auto& mix = columns[size_t(y) * width + tx];
                for (size_t c = 0; c < mix.size(); c++)
                    result[c] += mix[c] * weight;
            }
            if (result[3] > 0.01f) {
                auto channel = [&](int c) {
                    return uint8_t(std::lround(std::clamp(result[c] / result[3], 0.0f, 255.0f)));
                };
                pixel = {channel(0), channel(1), channel(2), pixel.a};
            }
        }
    return out;
}
} // namespace scfilter
