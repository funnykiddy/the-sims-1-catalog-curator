/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include <string>
#include <stdexcept>
namespace sccontent {
enum class Kind { Objects, Walls, Floors };
inline const char* extension(Kind k) {
    return k == Kind::Objects ? ".iff" : k == Kind::Walls ? ".wll" : ".flr";
}
inline const wchar_t* wideExtension(Kind k) {
    return k == Kind::Objects ? L".iff" : k == Kind::Walls ? L".wll" : L".flr";
}
inline const wchar_t* plural(Kind k) {
    return k == Kind::Objects ? L"objects" : k == Kind::Walls ? L"walls" : L"floors";
}
inline const wchar_t* singular(Kind k) {
    return k == Kind::Objects ? L"object" : k == Kind::Walls ? L"wall" : L"floor";
}
inline bool matches(std::string name, Kind k) {
    for (auto& c : name)
        if (c >= 'A' && c <= 'Z')
            c += 32;
    auto dot = name.find_last_of('.');
    return dot != std::string::npos && dot > 0 && name.substr(dot) == extension(k);
}
inline bool supported(const std::wstring& name) {
    auto dot = name.find_last_of(L'.');
    if (dot == std::wstring::npos || dot == 0)
        return false;
    auto e = name.substr(dot);
    for (auto& c : e)
        if (c >= L'A' && c <= L'Z')
            c += 32;
    return e == L".iff" || e == L".wll" || e == L".flr";
}
inline bool folderName(const std::wstring& name) {
    if (name.empty() || name.size() > 200 || name == L"." || name == L".." || name.back() == L' ' ||
        name.back() == L'.')
        return false;
    for (auto c : name)
        if (c < 32 || std::wstring(L"<>:\"/\\|?*").find(c) != std::wstring::npos)
            return false;
    auto base = name.substr(0, name.find(L'.'));
    for (auto& c : base)
        if (c >= L'a' && c <= L'z')
            c -= 32;
    if (base == L"CON" || base == L"PRN" || base == L"AUX" || base == L"NUL" || base == L"CLOCK$")
        return false;
    if (base.size() == 4 && (base.substr(0, 3) == L"COM" || base.substr(0, 3) == L"LPT") &&
        (base[3] >= L'1' && base[3] <= L'9'))
        return false;
    return true;
}
} // namespace sccontent
