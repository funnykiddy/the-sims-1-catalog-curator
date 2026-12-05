/* SPDX-License-Identifier: MPL-2.0
 * Lossless object-image export. No screenshots, scaling or IFF content writes.
 */
#pragma once
#include "renderer.hpp"

namespace scimageexport {
enum class Format { Png, Bmp };
inline void validate(const sc::Image& image) {
    sc::require(image.w > 0 && image.h > 0 && image.w <= 4096 && image.h <= 4096 &&
                    image.px.size() == size_t(image.w) * image.h,
                "No complete object image is available to export");
}
inline void be32(sc::Bytes& out, uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8)
        out.push_back(uint8_t(value >> shift));
}
inline uint32_t crc(const uint8_t* bytes, size_t size) {
    uint32_t value = 0xffffffff;
    for (size_t i = 0; i < size; i++) {
        value ^= bytes[i];
        for (int bit = 0; bit < 8; bit++)
            value = (value >> 1) ^ ((value & 1) ? 0xedb88320u : 0u);
    }
    return value ^ 0xffffffff;
}
inline void chunk(sc::Bytes& out, const char* type, const sc::Bytes& bytes) {
    be32(out, uint32_t(bytes.size()));
    size_t start = out.size();
    out.insert(out.end(), type, type + 4);
    out.insert(out.end(), bytes.begin(), bytes.end());
    be32(out, crc(out.data() + start, out.size() - start));
}
inline sc::Bytes png(const sc::Image& image) {
    validate(image);
    sc::Bytes rows;
    rows.reserve((size_t(image.w) * 4 + 1) * image.h);
    for (int y = 0; y < image.h; y++) {
        rows.push_back(0); // PNG filter None; rows are top to bottom, straight RGBA.
        for (int x = 0; x < image.w; x++) {
            const auto& pixel = image.px[size_t(y) * image.w + x];
            rows.insert(rows.end(), {pixel.r, pixel.g, pixel.b, pixel.a});
        }
    }
    // RFC 1950 zlib stream with RFC 1951 stored blocks. This deliberately
    // avoids an additional codec/runtime dependency; large images use more
    // space than a compression-optimized PNG but retain identical pixels.
    sc::Bytes zlib{0x78, 0x01};
    zlib.reserve(rows.size() + rows.size() / 65535 * 5 + 16);
    for (size_t start = 0; start < rows.size();) {
        uint16_t count = uint16_t(std::min(size_t(65535), rows.size() - start));
        bool last = start + count == rows.size();
        zlib.push_back(last ? 1 : 0);
        zlib.push_back(uint8_t(count));
        zlib.push_back(uint8_t(count >> 8));
        uint16_t inverse = uint16_t(~count);
        zlib.push_back(uint8_t(inverse));
        zlib.push_back(uint8_t(inverse >> 8));
        zlib.insert(zlib.end(), rows.begin() + start, rows.begin() + start + count);
        start += count;
    }
    uint32_t a = 1, b = 0;
    for (uint8_t byte : rows) {
        a = (a + byte) % 65521;
        b = (b + a) % 65521;
    }
    be32(zlib, (b << 16) | a);
    sc::Bytes output{137, 80, 78, 71, 13, 10, 26, 10}, header;
    be32(header, uint32_t(image.w));
    be32(header, uint32_t(image.h));
    header.insert(header.end(), {8, 6, 0, 0, 0});
    output.reserve(zlib.size() + 57);
    chunk(output, "IHDR", header);
    chunk(output, "IDAT", zlib);
    chunk(output, "IEND", {});
    return output;
}
inline sc::Bytes encode(const sc::Image& image, Format format) {
    validate(image);
    return format == Format::Png ? png(image) : sc::nativeBitmap(image);
}
inline std::wstring suffix(Format format) {
    return format == Format::Png ? L".png" : L".bmp";
}
struct Destination {
    std::wstring path;
    Format format = Format::Png;
};
inline Destination destination(std::wstring path, Format selected) {
    sc::require(!path.empty() && path.find(L'\0') == std::wstring::npos,
                "Choose an image filename");
    auto separator = path.find_last_of(L"\\/");
    auto dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos || (separator != std::wstring::npos && dot < separator)) {
        path += suffix(selected);
        return {std::move(path), selected};
    }
    std::wstring extension = path.substr(dot);
    for (auto& c : extension)
        if (c >= L'A' && c <= L'Z')
            c = wchar_t(c - L'A' + L'a');
    sc::require(extension == L".png" || extension == L".bmp",
                "Use a .png or .bmp filename for image export");
    return {std::move(path), extension == L".png" ? Format::Png : Format::Bmp};
}
inline std::wstring suggestedName(std::wstring name, int state, int rotation, int zoom) {
    auto separator = name.find_last_of(L"\\/");
    if (separator != std::wstring::npos)
        name.erase(0, separator + 1);
    if (name.size() >= 4) {
        auto ext = name.substr(name.size() - 4);
        for (auto& c : ext)
            if (c >= L'A' && c <= L'Z')
                c = wchar_t(c - L'A' + L'a');
        if (ext == L".iff" || ext == L".wll" || ext == L".flr")
            name.resize(name.size() - 4);
    }
    for (auto& c : name)
        if (c < 32 || std::wstring(L"<>:\"/\\|?*").find(c) != std::wstring::npos)
            c = L'_';
    if (name.size() > 100) {
        name.resize(100);
        if (name.back() >= 0xd800 && name.back() <= 0xdbff)
            name.pop_back();
    }
    while (!name.empty() && (name.back() == L'.' || name.back() == L' '))
        name.pop_back();
    if (name.empty())
        name = L"object";
    const wchar_t* size = zoom == 3 ? L"near" : zoom == 2 ? L"medium" : L"far";
    return name + L"_state" + std::to_wstring(state) + L"_" + size + L"_angle" +
           std::to_wstring((rotation & 3) + 1);
}
} // namespace scimageexport
