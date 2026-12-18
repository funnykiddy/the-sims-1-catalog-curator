/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "win_ui.hpp"
#include "presets.hpp"
namespace sccategoryui {
using namespace scui;
// Buy Mode displays categories in a different order from their OBJD bits.
inline constexpr std::array<uint16_t, 8> functionFlags = {1, 2, 32, 8, 4, 16, 128, 64};
inline const std::vector<std::wstring> functions = {L"Seating",
                                                    L"Surfaces",
                                                    L"Decorative",
                                                    L"Electronics",
                                                    L"Appliances",
                                                    L"Plumbing",
                                                    L"Lighting",
                                                    L"Miscellaneous"};
inline const std::vector<std::vector<std::wstring>> subs = {
    {L"Dining Chairs", L"Lounge Chairs", L"Sofas", L"Beds", L"Other"},
    {L"Counters", L"Tables", L"End Tables", L"Desks", L"Other"},
    {L"Paintings", L"Sculptures", L"Rugs", L"Plants", L"Other"},
    {L"Entertainment", L"Video", L"Audio", L"Phones", L"Other"},
    {L"Stoves", L"Refrigerators", L"Small Appliances", L"Large Appliances", L"Other"},
    {L"Toilets", L"Showers/Tubs", L"Sinks", L"Hot Tubs", L"Other"},
    {L"Table Lamps", L"Standing Lamps", L"Wall Lamps", L"Hanging Lamps", L"Other"},
    {L"Recreation", L"Knowledge", L"Creativity", L"Wardrobe", L"Pets", L"Magic", L"Other"}};
struct Category {
    size_t field;
    const wchar_t* title;
    std::vector<std::wstring> names;
    int tab;
    HWND label = nullptr, list = nullptr;
    uint16_t original = 0, known = 0;
    bool enumeration = false;
    uint16_t subFunctions = 0;
    uint16_t flag(size_t row) const {
        if (field == sccatalog::Function)
            return functionFlags.at(row);
        if (field == sccatalog::Subcategory)
            return scpresets::rowFlag(scpresets::subMask(subFunctions), row);
        if (tab == 2)
            return scpresets::rowFlag(scpresets::lotMask, row);
        return uint16_t(1u << row);
    }
};
// Multiple functions share one word. Show the names for each shared bit together.
inline void setSubcategories(Category& sub, uint16_t functionsWord) {
    sub.subFunctions = functionsWord & 255;
    sub.names.clear();
    for (size_t i = 0; i < functionFlags.size(); ++i) {
        if (!(sub.subFunctions & functionFlags[i]))
            continue;
        for (size_t j = 0; j < subs[i].size(); ++j) {
            auto bit = scpresets::rowFlag(scpresets::subMask(functionFlags[i]), j);
            size_t row = 0;
            while (row < 7 && sub.flag(row) != bit)
                ++row;
            sc::require(row < 7, "Unsupported subcategory mapping");
            if (sub.names.size() <= row)
                sub.names.resize(row + 1);
            auto& name = sub.names[row];
            if (name == subs[i][j])
                continue;
            if (!name.empty())
                name += L" / ";
            name += subs[i][j];
        }
    }
}
inline uint16_t selection(const Category& c) {
    if (c.enumeration) {
        int i = int(SendMessageW(c.list, LB_GETCURSEL, 0, 0));
        return i >= 0 && i < 8 ? uint16_t(i) : c.original;
    }
    uint16_t value = c.original & ~c.known;
    for (size_t i = 0; i < c.names.size() && i < 16; i++)
        if (SendMessageW(c.list, LB_GETSEL, i, 0) > 0)
            value |= c.flag(i);
    return value;
}
inline void fill(Category& c, uint16_t value) {
    c.original = value;
    SendMessageW(c.list, LB_RESETCONTENT, 0, 0);
    c.known = c.enumeration ? 0xffff : 0;
    for (size_t i = 0; i < c.names.size() && i < 16 && !c.enumeration; i++)
        c.known |= c.flag(i);
    for (const auto& n : c.names)
        SendMessageW(c.list, LB_ADDSTRING, 0, (LPARAM)n.c_str());
    if (c.enumeration) {
        if (value >= c.names.size()) {
            auto name = L"Unknown value (" + std::to_wstring(value) + L")";
            SendMessageW(c.list, LB_ADDSTRING, 0, (LPARAM)name.c_str());
        }
        SendMessageW(c.list, LB_SETCURSEL, std::min(size_t(value), c.names.size()), 0);
    } else
        for (size_t i = 0; i < c.names.size(); i++)
            SendMessageW(c.list, LB_SETSEL, (value & c.flag(i)) != 0, i);
}
inline std::vector<Category> definitions() {
    return {
        {sccatalog::Room,
         L"Room flags",
         {L"Kitchen",
          L"Bedroom",
          L"Bathroom",
          L"Living room",
          L"Outside",
          L"Dining room",
          L"Miscellaneous",
          L"Study"},
         0},
        {sccatalog::Function, L"Function categories", functions, 0},
        {sccatalog::Subcategory, L"Subcategories", {}, 0},
        {sccatalog::Build,
         L"Build mode",
         {L"None", L"Doors", L"Windows", L"Stairs", L"Plants", L"Fireplaces", L"Columns", L"Pool"},
         1,
         nullptr,
         nullptr,
         0,
         0,
         true},
        {sccatalog::Downtown,
         L"Downtown",
         {L"Dining", L"Shops", L"Outdoor", L"Street", L"Miscellaneous"},
         2},
        {sccatalog::Vacation,
         L"Vacation Island",
         {L"Lodging", L"Shops", L"Recreation", L"Amenities", L"Miscellaneous"},
         2},
        {sccatalog::Community,
         L"Old Town",
         {L"Dining", L"Shops", L"Outdoor", L"Street", L"Miscellaneous"},
         2},
        {sccatalog::Studio,
         L"Studio Town",
         {L"Food", L"Shops", L"Studio", L"Spa", L"Miscellaneous"},
         2},
        {sccatalog::Magic,
         L"Magic Town",
         {L"Food", L"Shops", L"MagiCo", L"Outdoors", L"Miscellaneous"},
         2}};
}
} // namespace sccategoryui
