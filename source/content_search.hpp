/* SPDX-License-Identifier: MPL-2.0
 * Session-only index over the inventory reader. Never retain source bytes.
 */
#pragma once
#include "content_inventory_windows.hpp"
namespace scsearch {
using namespace scui;
inline std::wstring fold(std::wstring value) {
    CharLowerBuffW(value.data(), DWORD(value.size()));
    return value;
}
struct Hit {
    std::wstring name, path, guid, key;
    int entry = -1, primary = -1;
    sccontent::Kind kind = sccontent::Kind::Objects;
    app::Location location() const {
        app::Location v;
        v.archive = entry >= 0;
        v.kind = kind;
        v.path = v.archive ? path.substr(0, path.find(L" :: ")) : scfiles::parentDirectory(path);
        v.recursive = false;
        v.reveal = true;
        v.focus = path;
        v.selected.emplace(path, entry);
        v.primary = primary;
        v.entry = entry;
        return v;
    }
};
struct Index {
    std::vector<std::wstring> roots;
    std::wstring query;
    std::vector<Hit> rows;
    size_t chars = 0, warnings = 0;
    bool partial = false;
    void add(const std::wstring& root,
             scinventory::Kind kind,
             const scinventory::Source& source,
             const sc::Bytes& bytes,
             int entry) {
        auto full = (std::filesystem::path(root) / std::filesystem::u8path(source.path)).wstring();
        if (entry >= 0)
            full += L" :: " + wide(source.entry);
        auto append = [&](std::wstring title,
                          const std::wstring& description,
                          std::wstring guid,
                          int primary,
                          std::wstring extra) {
            if (title.empty())
                title = scfiles::basename(entry < 0 ? full : wide(source.entry));
            auto key =
                fold(title + L"\n" + full + L"\n" + guid + L"\n" + description + L"\n" + extra);
            auto size = key.size() + title.size() + full.size() + guid.size();
            if (rows.size() >= 100000 || size + chars > 48 * 1024 * 1024)
                throw scinventory::Limit();
            chars += size;
            auto type = kind == scinventory::Kind::Wall    ? sccontent::Kind::Walls
                        : kind == scinventory::Kind::Floor ? sccontent::Kind::Floors
                                                           : sccontent::Kind::Objects;
            rows.push_back(
                {std::move(title), full, std::move(guid), std::move(key), entry, primary, type});
        };
        std::wstring title, description;
        try {
            if (kind == scinventory::Kind::Object) {
                auto parsed = scids::parse(bytes, true);
                warnings += parsed.warnings.size();
                for (const auto& d : parsed.definitions) {
                    auto cp = d.catalogName ? codepage(d.textFormat, d.language) : 1252;
                    append(wide(d.name, cp),
                           wide(d.description, cp),
                           L"0x" + wide(scids::hex(d.guid)),
                           d.primary,
                           std::to_wstring(d.guid) + L"\n" + wide(d.label, 1252));
                }
                if (!parsed.definitions.empty())
                    return;
            } else
                title = wide(scinventory::surfaceName(bytes, &description));
        } catch (const scinventory::Limit&) {
            throw;
        } catch (const std::exception&) {
            ++warnings;
        }
        append(title, description, L"", -1, L"");
    }
};
} // namespace scsearch
