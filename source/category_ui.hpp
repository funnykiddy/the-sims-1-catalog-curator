/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "win_ui.hpp"
#include "presets.hpp"
namespace sccategoryui {
using namespace scui;
// Function order determines the subcategory list when several are checked.
inline const std::vector<std::wstring> functions = {L"Seating",
                                                    L"Surfaces",
                                                    L"Appliances",
                                                    L"Electronics",
                                                    L"Plumbing",
                                                    L"Decorative",
                                                    L"Miscellaneous",
                                                    L"Lighting"};
inline const std::vector<std::vector<std::wstring>> subs = {
    {L"Dining Chairs", L"Lounge Chairs", L"Sofas", L"Beds", L"Other"},
    {L"Counters", L"Tables", L"End Tables", L"Desks", L"Other"},
    {L"Stoves", L"Refrigerators", L"Small Appliances", L"Large Appliances", L"Other"},
    {L"Entertainment", L"Video", L"Audio", L"Phones", L"Other"},
    {L"Toilets", L"Showers/Tubs", L"Sinks", L"Hot Tubs", L"Other"},
    {L"Paintings", L"Sculptures", L"Rugs", L"Plants", L"Other"},
    {L"Recreation", L"Knowledge", L"Creativity", L"Wardrobe", L"Other", L"Pets", L"Magic"},
    {L"Table Lamps", L"Standing Lamps", L"Wall Lamps", L"Hanging Lamps", L"Other"}};
struct Category {
    size_t field;
    const wchar_t* title;
    std::vector<std::wstring> names;
    int tab;
    HWND label = nullptr, list = nullptr;
    uint16_t original = 0, known = 0;
    bool enumeration = false;
    uint16_t activeFunction = 0;
    uint16_t flag(size_t row) const {
        if (tab == 2)
            return row ? scpresets::rowFlag(scpresets::lotMask, row - 1) : 0;
        return uint16_t(1u << row);
    }
};
inline void setSubcategories(Category& sub, uint16_t functionsWord) {
    sub.activeFunction = scpresets::firstFunction(functionsWord);
    sub.names.clear();
    for (size_t i = 0; i < subs.size(); ++i)
        if (sub.activeFunction == (1u << i)) {
            sub.names = subs[i];
            break;
        }
}
inline uint16_t selection(const Category& c) {
    if (c.enumeration) {
        int i = int(SendMessageW(c.list, LB_GETCURSEL, 0, 0));
        return i >= 0 && i < 8 ? scpresets::replaceLow(c.original, uint16_t(i)) : c.original;
    }
    uint16_t value = c.original & ~c.known;
    for (size_t i = 0; i < c.names.size() && i < 16; i++)
        if (SendMessageW(c.list, LB_GETSEL, i, 0) > 0)
            value |= c.flag(i);
    return value;
}
// Only an explicit edit replaces the low byte. Preserve the untouched value
// even if it contains a bit for which the reference tool has no checkbox.
inline void changed(Category& c) {
    if (c.enumeration)
        return;
    // LBN_SELCHANGE can also mean keyboard focus moved without a toggle.
    bool clear = false;
    if (c.tab == 2) {
        clear = SendMessageW(c.list, LB_GETCARETINDEX, 0, 0) == 0 &&
                SendMessageW(c.list, LB_GETSEL, 0, 0) > 0;
        if (clear)
            SendMessageW(c.list, LB_SETSEL, FALSE, -1);
        bool any = false;
        for (size_t i = 1; i < c.names.size(); ++i)
            any |= SendMessageW(c.list, LB_GETSEL, i, 0) > 0;
        if (!any && !clear && (c.original & 255) && !(c.original & c.known))
            return;
        SendMessageW(c.list, LB_SETSEL, !any, 0);
    }
    uint16_t value = selection(c);
    if (clear || value != c.original)
        c.original = uint16_t(value & (0xff00 | c.known));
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
        value &= 255;
        if (value >= c.names.size()) {
            auto name = L"Unknown value (" + std::to_wstring(value) + L")";
            SendMessageW(c.list, LB_ADDSTRING, 0, (LPARAM)name.c_str());
        }
        SendMessageW(c.list, LB_SETCURSEL, std::min(size_t(value), c.names.size()), 0);
    } else {
        for (size_t i = 0; i < c.names.size(); i++)
            SendMessageW(c.list, LB_SETSEL, (value & c.flag(i)) != 0, i);
        if (c.tab == 2 && !(value & 255))
            SendMessageW(c.list, LB_SETSEL, TRUE, 0);
    }
}
inline std::vector<Category> definitions() {
    return {
        {sccatalog::Room,
         L"Room flags",
         {L"Kitchen",
          L"Bedroom",
          L"Bathroom",
          L"Family Room",
          L"Outside",
          L"Dining Room",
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
         {L"None", L"Dining", L"Shops", L"Outdoor", L"Street", L"Miscellaneous"},
         2},
        {sccatalog::Vacation,
         L"Vacation Island",
         {L"None", L"Lodging", L"Shops", L"Recreation", L"Amenities", L"Miscellaneous"},
         2},
        {sccatalog::Community,
         L"Old Town",
         {L"None", L"Dining", L"Shops", L"Outdoor", L"Street", L"Miscellaneous"},
         2},
        {sccatalog::Studio,
         L"Studio Town",
         {L"None", L"Food", L"Shops", L"Studio", L"Spa", L"Miscellaneous"},
         2},
        {sccatalog::Magic,
         L"Magic Town",
         {L"None", L"Food", L"Shops", L"MagiCo", L"Outdoors", L"Miscellaneous"},
         2}};
}
} // namespace sccategoryui
