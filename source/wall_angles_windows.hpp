/* SPDX-License-Identifier: MPL-2.0
 * Read user-supplied angle templates with the Windows PNG codec and commit
 * reviewed wall bytes through the normal verified backup/replace path.
 */
#pragma once
#include "wall_angles.hpp"
#include "windows_file_actions.hpp"
#include <wincodec.h>

namespace scwallwin {
inline sc::Image readPng(const std::wstring& path,
                         int width,
                         int height,
                         const char* dimensions = "Use a PNG matching the selected angled view") {
    scfiles::ComPtr<IWICImagingFactory> factory;
    auto hr = CoCreateInstance(CLSID_WICImagingFactory,
                               nullptr,
                               CLSCTX_INPROC_SERVER,
                               IID_IWICImagingFactory,
                               reinterpret_cast<void**>(factory.put()));
    sc::require(SUCCEEDED(hr), "Cannot start Windows image decoding");
    scfiles::ComPtr<IWICStream> stream;
    sc::require(SUCCEEDED(factory->CreateStream(stream.put())) &&
                    SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_READ)),
                "Cannot open the selected PNG");
    STATSTG info{};
    sc::require(SUCCEEDED(stream->Stat(&info, STATFLAG_NONAME)) &&
                    info.cbSize.QuadPart <= 16 * 1024 * 1024,
                "The PNG exceeds the 16 MB import limit");

    scfiles::ComPtr<IWICBitmapDecoder> decoder;
    hr = CoCreateInstance(CLSID_WICPngDecoder,
                          nullptr,
                          CLSCTX_INPROC_SERVER,
                          IID_IWICBitmapDecoder,
                          reinterpret_cast<void**>(decoder.put()));
    scfiles::ComPtr<IWICBitmapFrameDecode> frame;
    sc::require(SUCCEEDED(hr) &&
                    SUCCEEDED(decoder->Initialize(stream.get(), WICDecodeMetadataCacheOnDemand)) &&
                    SUCCEEDED(decoder->GetFrame(0, frame.put())),
                "Cannot decode the selected file as PNG");
    UINT w = 0, h = 0;
    sc::require(SUCCEEDED(frame->GetSize(&w, &h)), "Cannot read the PNG dimensions");
    if (w != UINT(width) || h != UINT(height))
        throw std::runtime_error(std::string(dimensions) + " (" + std::to_string(width) + " x " +
                                 std::to_string(height) + " pixels).");

    scfiles::ComPtr<IWICFormatConverter> rgba;
    sc::require(SUCCEEDED(factory->CreateFormatConverter(rgba.put())) &&
                    SUCCEEDED(rgba->Initialize(frame.get(),
                                               GUID_WICPixelFormat32bppRGBA,
                                               WICBitmapDitherTypeNone,
                                               nullptr,
                                               0,
                                               WICBitmapPaletteTypeCustom)),
                "Cannot convert the PNG to colour and transparency");
    static_assert(sizeof(sc::Pixel) == 4);
    sc::Image image(width, height);
    sc::require(SUCCEEDED(rgba->CopyPixels(nullptr,
                                           w * sizeof(sc::Pixel),
                                           UINT(image.px.size() * sizeof(sc::Pixel)),
                                           reinterpret_cast<BYTE*>(image.px.data()))),
                "Cannot read the PNG pixels");
    return image;
}
inline scfiles::Saved save(const std::wstring& path,
                           const sc::Bytes& expected,
                           const sc::Bytes& updated,
                           const std::wstring& vault = {}) {
    scfiles::LockedIff file(path);
    sc::require(!file.readonly(), "This file is read-only. Make it writable before saving images.");
    return scfiles::replaceBytes(file, expected, updated, false, false, vault);
}
} // namespace scwallwin
