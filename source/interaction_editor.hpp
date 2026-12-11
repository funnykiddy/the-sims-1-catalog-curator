/* SPDX-License-Identifier: MPL-2.0
 * Interaction settings are staged in memory and committed by the parent editor.
 */
#pragma once
#include "win_ui.hpp"
#include "object_viewer.hpp"
#include "interactions.hpp"
#include "help_about.hpp"
#include <cerrno>
#include <cwchar>

namespace scinteractionui {
using namespace scui;
inline constexpr size_t none = size_t(-1);
enum {
    Entries = 5001,
    Tabs,
    Name,
    Language,
    Adults,
    Children,
    Visitors,
    Consecutive,
    Attenuation,
    Custom,
    Threshold,
    AutoFirst,
    Motives,
    Minimum,
    Maximum,
    Personality,
    View,
    Apply,
    Cancel
};
inline const std::vector<std::wstring> personalities = {L"None",
                                                        L"Nice",
                                                        L"Grouchy",
                                                        L"Active",
                                                        L"Lazy",
                                                        L"Generous",
                                                        L"Selfish",
                                                        L"Playful",
                                                        L"Serious",
                                                        L"Outgoing",
                                                        L"Shy",
                                                        L"Neat",
                                                        L"Sloppy"};
inline std::wstring personalityName(uint32_t value) {
    return value < personalities.size()
               ? personalities[value]
               : L"Stored modifier " + std::to_wstring(value) + L" (preserved)";
}
inline std::wstring motiveName(size_t value) {
    switch (value) {
    case 3:
        return L"Mood";
    case 5:
        return L"Energy";
    case 6:
        return L"Comfort";
    case 7:
        return L"Hunger";
    case 8:
        return L"Hygiene";
    case 9:
        return L"Bladder";
    case 13:
        return L"Room";
    case 14:
        return L"Social";
    case 15:
        return L"Fun";
    default:
        return L"Internal motive " + std::to_wstring(value) + L" (preserved)";
    }
}
inline std::wstring floatText(uint32_t value) {
    wchar_t buffer[64];
    swprintf(buffer, 64, L"%.9g", double(scinteract::asFloat(value)));
    return buffer;
}
struct State {
    HWND hwnd = nullptr, summary = nullptr, listLabel = nullptr, list = nullptr, tabs = nullptr,
         status = nullptr, viewer = nullptr;
    std::array<HWND, sclayout::InteractionGeneralCount> general{};
    std::array<HWND, sclayout::InteractionAdvancedCount> advanced{};
    std::unique_ptr<scinteract::Document> doc;
    sc::Bytes original, output;
    std::wstring path, reason, displayedName;
    uint16_t primary = 0;
    uint8_t language = 1;
    std::vector<uint8_t> languages;
    std::vector<size_t> motiveIndexes;
    scinteract::Changes changes;
    size_t entry = none, motive = none;
    int tab = 0;
    bool initial = true, dirty = false, applied = false;
};
inline HWND name(State* s) {
    return s->general[sclayout::InteractionName];
}
inline bool editable(State* s) {
    return s->doc && !s->doc->shared && !s->doc->table.hasMissingTail() &&
           s->entry < s->doc->table.entries.size();
}
inline uint32_t value(State* s, size_t field) {
    return s->doc->table.value(field, s->changes.fields);
}
inline void patch(State* s, scinteract::Changes& changes, size_t field, uint32_t newValue) {
    if (newValue == s->doc->table.fields[field].value)
        changes.fields.erase(field);
    else
        changes.fields[field] = newValue;
}
inline uint32_t combo(HWND control) {
    int index = int(SendMessageW(control, CB_GETCURSEL, 0, 0));
    sc::require(index >= 0, "Select a value from the list");
    LRESULT v = SendMessageW(control, CB_GETITEMDATA, index, 0);
    sc::require(v != CB_ERR, "The selected value is unavailable");
    return uint32_t(v);
}
inline void item(HWND control, const std::wstring& text, uint32_t data) {
    LRESULT index = SendMessageW(control, CB_ADDSTRING, 0, (LPARAM)text.c_str());
    sc::require(index >= 0, "Cannot populate an interaction setting");
    SendMessageW(control, CB_SETITEMDATA, WPARAM(index), data);
}
inline uint32_t unsignedNumber(const std::wstring& text) {
    sc::require(
        !text.empty() &&
            std::all_of(text.begin(), text.end(), [](wchar_t c) { return c >= L'0' && c <= L'9'; }),
        "Enter an autonomy threshold from 0 to 4294967295");
    auto n = std::stoull(text);
    sc::require(n <= 0xffffffffULL, "Enter an autonomy threshold from 0 to 4294967295");
    return uint32_t(n);
}
inline int number(const std::wstring& text) {
    sc::require(!text.empty() && text.size() <= 8, "Enter a whole-number advertising score");
    size_t end = 0;
    long n = std::stol(text, &end);
    sc::require(end == text.size() && n >= -65536 && n <= 65535,
                "Enter a representable whole-number advertising score");
    return int(n);
}
inline uint32_t customNumber(const std::wstring& text) {
    sc::require(!text.empty(), "Enter a custom attenuation value");
    wchar_t* end = nullptr;
    errno = 0;
    float value = std::wcstof(text.c_str(), &end);
    sc::require(end == text.c_str() + text.size() && errno != ERANGE && std::isfinite(value) &&
                    value >= 0,
                "Custom attenuation must be a finite nonnegative number");
    return scinteract::floatBits(value);
}
inline void permissions(State* s) {
    bool valid = s->doc && s->entry < s->doc->table.entries.size(), can = editable(s);
    std::optional<size_t> record;
    if (valid)
        record = s->doc->nameRecord(s->entry, s->language);
    EnableWindow(name(s), can && record.has_value());
    EnableWindow(s->general[sclayout::InteractionLanguage], !s->languages.empty());
    for (int i : {sclayout::InteractionAdults,
                  sclayout::InteractionChildren,
                  sclayout::InteractionVisitors,
                  sclayout::InteractionConsecutive})
        EnableWindow(s->general[size_t(i)], can);
    for (int i : {sclayout::Autonomy, sclayout::InteractionAutoFirst})
        EnableWindow(s->advanced[size_t(i)], can);
    bool code = valid && s->doc->table.entries[s->entry].attenuationCode.has_value();
    EnableWindow(s->advanced[sclayout::Attenuation], can && code);
    bool custom =
        valid &&
        (!code || SendMessageW(s->advanced[sclayout::Attenuation], CB_GETCURSEL, 0, 0) == 0);
    EnableWindow(s->advanced[sclayout::CustomAttenuation], can && custom);
    EnableWindow(s->advanced[sclayout::MotiveList], valid && !s->motiveIndexes.empty());
    bool motive = valid && s->motive < s->doc->table.entries[s->entry].motives.size();
    const scinteract::Motive* m =
        motive ? &s->doc->table.entries[s->entry].motives[s->motive] : nullptr;
    EnableWindow(s->advanced[sclayout::MotiveMinimum],
                 can && m && m->editable && m->minimum.has_value());
    EnableWindow(s->advanced[sclayout::MotiveMaximum], can && m && m->editable);
    EnableWindow(s->advanced[sclayout::Personality],
                 can && m && m->editable && m->personality.has_value());
    EnableWindow(GetDlgItem(s->hwnd, Apply), can);
}
inline void stage(State* s) {
    if (!editable(s))
        return;
    auto next = s->changes;
    const auto& entry = s->doc->table.entries[s->entry];
    uint32_t flags = value(s, entry.flags);
    auto flag = [&](int i, uint32_t bit, bool inverse = false) {
        bool checked = SendMessageW(s->general[size_t(i)], BM_GETCHECK, 0, 0) == BST_CHECKED;
        if (checked != inverse)
            flags |= bit;
        else
            flags &= ~bit;
    };
    flag(sclayout::InteractionAdults, scinteract::noAdult, true);
    flag(sclayout::InteractionChildren, scinteract::noChild, true);
    flag(sclayout::InteractionVisitors, scinteract::visitors);
    flag(sclayout::InteractionConsecutive, scinteract::consecutive);
    if (SendMessageW(s->advanced[sclayout::InteractionAutoFirst], BM_GETCHECK, 0, 0) == BST_CHECKED)
        flags |= scinteract::autoFirst;
    else
        flags &= ~scinteract::autoFirst;
    patch(s, next, entry.flags, flags);
    if (auto index = s->doc->nameRecord(s->entry, s->language)) {
        auto current = text(name(s));
        if (current != s->displayedName) {
            auto encoded = narrow(current, codepage(s->doc->names->format, s->language));
            if (encoded == s->doc->names->records[*index].value)
                next.names.erase(*index);
            else
                next.names[*index] = std::move(encoded);
        }
    }
    patch(s, next, entry.autonomy, unsignedNumber(text(s->advanced[sclayout::Autonomy])));
    if (entry.attenuationCode)
        patch(s, next, *entry.attenuationCode, combo(s->advanced[sclayout::Attenuation]));
    auto custom = text(s->advanced[sclayout::CustomAttenuation]);
    if (custom != floatText(value(s, entry.attenuationValue)))
        patch(s, next, entry.attenuationValue, customNumber(custom));
    if (s->motive < entry.motives.size()) {
        const auto& m = entry.motives[s->motive];
        if (m.editable) {
            int oldMin = m.minimum ? scinteract::signed16(value(s, *m.minimum)) : 0,
                oldMax = oldMin + scinteract::signed16(value(s, m.delta));
            auto minText = text(s->advanced[sclayout::MotiveMinimum]),
                 maxText = text(s->advanced[sclayout::MotiveMaximum]);
            if (minText != std::to_wstring(oldMin) || maxText != std::to_wstring(oldMax)) {
                int base = m.minimum ? number(minText) : 0, maximum = number(maxText);
                sc::require(
                    base >= -32768 && base <= 32767 && maximum - base >= -32768 &&
                        maximum - base <= 32767,
                    "The base and variation must each fit a signed 16-bit advertising value");
                if (m.minimum)
                    patch(s, next, *m.minimum, uint16_t(base));
                patch(s, next, m.delta, uint16_t(maximum - base));
            }
            if (m.personality)
                patch(s, next, *m.personality, combo(s->advanced[sclayout::Personality]));
        }
    }
    // Validate the complete staged row before replacing the working changes.
    s->doc->table.edited(next.fields);
    s->changes = std::move(next);
    s->displayedName = text(name(s));
}
inline std::wstring entryName(State* s, size_t entry) {
    auto index = s->doc->nameRecord(entry, s->language);
    uint8_t language = s->language;
    bool fallback = false;
    if (!index) {
        index = s->doc->nameRecord(entry, 1);
        language = 1;
        fallback = index.has_value();
    }
    std::wstring result =
        L"Interaction " +
        std::to_wstring(s->doc->table.fields[s->doc->table.entries[entry].stringIndex].value);
    if (index) {
        auto change = s->changes.names.find(*index);
        auto& name = change == s->changes.names.end() ? s->doc->names->records[*index].value
                                                      : change->second;
        result = wide(name, codepage(s->doc->names->format, language));
        if (fallback)
            result += L" [English fallback]";
    }
    return result;
}
inline void entries(State* s) {
    bool before = s->initial;
    s->initial = true;
    SendMessageW(s->list, LB_RESETCONTENT, 0, 0);
    if (s->doc)
        for (size_t i = 0; i < s->doc->table.entries.size(); i++) {
            auto label = std::to_wstring(i) + L": " + entryName(s, i);
            SendMessageW(s->list, LB_ADDSTRING, 0, (LPARAM)label.c_str());
        }
    if (s->entry != none)
        SendMessageW(s->list, LB_SETCURSEL, s->entry, 0);
    s->initial = before;
}
inline void fillMotive(State* s) {
    bool before = s->initial;
    s->initial = true;
    SendMessageW(s->advanced[sclayout::Personality], CB_RESETCONTENT, 0, 0);
    if (s->doc && s->entry < s->doc->table.entries.size() &&
        s->motive < s->doc->table.entries[s->entry].motives.size()) {
        const auto& m = s->doc->table.entries[s->entry].motives[s->motive];
        int base = m.minimum ? scinteract::signed16(value(s, *m.minimum)) : 0,
            maximum = base + scinteract::signed16(value(s, m.delta));
        SetWindowTextW(s->advanced[sclayout::MotiveMinimum], std::to_wstring(base).c_str());
        SetWindowTextW(s->advanced[sclayout::MotiveMaximum], std::to_wstring(maximum).c_str());
        uint32_t modifier = m.personality ? value(s, *m.personality) : 0;
        for (size_t i = 0; i < personalities.size(); i++)
            item(s->advanced[sclayout::Personality], personalities[i], uint32_t(i));
        if (modifier >= personalities.size())
            item(s->advanced[sclayout::Personality], personalityName(modifier), modifier);
        SendMessageW(s->advanced[sclayout::Personality],
                     CB_SETCURSEL,
                     modifier < personalities.size() ? modifier : personalities.size(),
                     0);
        SetWindowTextW(s->advanced[sclayout::MotiveNote],
                       !m.editable ? L"This internal motive is retained without editing."
                       : m.minimum
                           ? L"Maximum = base + stored variation. These advertise appeal to Sims."
                           : L"Older table: only a single motive score is stored.");
    } else {
        SetWindowTextW(s->advanced[sclayout::MotiveMinimum], L"");
        SetWindowTextW(s->advanced[sclayout::MotiveMaximum], L"");
        SetWindowTextW(s->advanced[sclayout::MotiveNote],
                       L"No advertised motive values in this interaction.");
    }
    s->initial = before;
    permissions(s);
}
inline void fill(State* s) {
    bool before = s->initial;
    s->initial = true;
    if (!s->doc || s->entry >= s->doc->table.entries.size()) {
        s->initial = before;
        permissions(s);
        return;
    }
    const auto& entry = s->doc->table.entries[s->entry];
    auto record = s->doc->nameRecord(s->entry, s->language);
    s->displayedName.clear();
    if (record) {
        auto change = s->changes.names.find(*record);
        const auto& v = change == s->changes.names.end() ? s->doc->names->records[*record].value
                                                         : change->second;
        s->displayedName = wide(v, codepage(s->doc->names->format, s->language));
    }
    SetWindowTextW(name(s), s->displayedName.c_str());
    uint32_t flags = value(s, entry.flags);
    auto check = [&](HWND control, bool yes) {
        SendMessageW(control, BM_SETCHECK, yes ? BST_CHECKED : BST_UNCHECKED, 0);
    };
    check(s->general[sclayout::InteractionAdults], !(flags & scinteract::noAdult));
    check(s->general[sclayout::InteractionChildren], !(flags & scinteract::noChild));
    check(s->general[sclayout::InteractionVisitors], flags & scinteract::visitors);
    check(s->general[sclayout::InteractionConsecutive], flags & scinteract::consecutive);
    check(s->advanced[sclayout::InteractionAutoFirst], flags & scinteract::autoFirst);
    SetWindowTextW(s->advanced[sclayout::Autonomy],
                   std::to_wstring(value(s, entry.autonomy)).c_str());
    SetWindowTextW(s->advanced[sclayout::CustomAttenuation],
                   floatText(value(s, entry.attenuationValue)).c_str());
    SendMessageW(s->advanced[sclayout::Attenuation], CB_RESETCONTENT, 0, 0);
    if (entry.attenuationCode) {
        uint32_t code = value(s, *entry.attenuationCode);
        const wchar_t* presets[] = {L"Custom", L"None", L"Low", L"Moderate", L"High"};
        for (uint32_t i = 0; i < 5; i++)
            item(s->advanced[sclayout::Attenuation], presets[i], i);
        if (code > 4)
            item(s->advanced[sclayout::Attenuation],
                 L"Stored preset " + std::to_wstring(code) + L" (preserved)",
                 code);
        SendMessageW(s->advanced[sclayout::Attenuation], CB_SETCURSEL, code <= 4 ? code : 5, 0);
    }
    s->motiveIndexes.clear();
    SendMessageW(s->advanced[sclayout::MotiveList], LB_RESETCONTENT, 0, 0);
    for (size_t i = 0; i < entry.motives.size(); i++) {
        const auto& m = entry.motives[i];
        int base = m.minimum ? scinteract::signed16(value(s, *m.minimum)) : 0,
            delta = scinteract::signed16(value(s, m.delta));
        if (!m.editable && !base && !delta)
            continue;
        s->motiveIndexes.push_back(i);
        auto label =
            motiveName(i) + L": " + std::to_wstring(base) + L" .. " + std::to_wstring(base + delta);
        SendMessageW(s->advanced[sclayout::MotiveList], LB_ADDSTRING, 0, (LPARAM)label.c_str());
    }
    size_t selected = 0;
    for (size_t i = 0; i < s->motiveIndexes.size(); i++)
        if (s->motiveIndexes[i] == s->motive) {
            selected = i;
            break;
        }
    s->motive = s->motiveIndexes.empty() ? none : s->motiveIndexes[selected];
    if (s->motive != none)
        SendMessageW(s->advanced[sclayout::MotiveList], LB_SETCURSEL, selected, 0);
    s->initial = before;
    fillMotive(s);
}
inline void layout(State* s) {
    auto size = client(s->hwnd);
    auto r = sclayout::interactions(size.cx, size.cy);
    HWND controls[] = {s->summary,
                       s->listLabel,
                       s->list,
                       s->tabs,
                       s->status,
                       GetDlgItem(s->hwnd, View),
                       GetDlgItem(s->hwnd, Apply),
                       GetDlgItem(s->hwnd, Cancel)};
    for (size_t i = 0; i < r.size(); i++)
        place(controls[i], r[i]);
    auto general = sclayout::interactionGeneral(size.cx, size.cy);
    auto advanced = sclayout::interactionAdvanced(size.cx, size.cy);
    for (size_t i = 0; i < general.size(); i++) {
        auto rect = general[i];
        if (i == sclayout::InteractionLanguage)
            rect.h = 280;
        place(s->general[i], rect);
        ShowWindow(s->general[i], s->tab == 0 ? SW_SHOW : SW_HIDE);
    }
    for (size_t i = 0; i < advanced.size(); i++) {
        auto rect = advanced[i];
        if (i == sclayout::Attenuation || i == sclayout::Personality)
            rect.h = 280;
        place(s->advanced[i], rect);
        ShowWindow(s->advanced[i], s->tab == 1 ? SW_SHOW : SW_HIDE);
    }
}
inline void create(State* s) {
    auto hwnd = s->hwnd;
    s->summary = label(hwnd,
                       L"Editing existing interactions. Changes are staged; Save object in the "
                       L"parent editor writes them and creates a backup.");
    s->listLabel = label(hwnd, L"Interactions");
    s->list = control(hwnd,
                      L"LISTBOX",
                      L"",
                      Entries,
                      WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                      WS_EX_CLIENTEDGE);
    s->tabs = control(hwnd, WC_TABCONTROLW, L"", Tabs, WS_TABSTOP);
    for (int i = 0; i < 2; i++) {
        TCITEMW item{};
        item.mask = TCIF_TEXT;
        item.pszText = (LPWSTR)(i == 0 ? L"Menu and access" : L"Advanced autonomy");
        TabCtrl_InsertItem(s->tabs, i, &item);
    }
    auto& g = s->general;
    g[sclayout::InteractionNameLabel] = label(hwnd, L"Menu name");
    g[sclayout::InteractionName] = edit(hwnd, Name);
    limit(name(s), 65535);
    g[sclayout::InteractionLanguageLabel] = label(hwnd, L"Menu language");
    g[sclayout::InteractionLanguage] =
        control(hwnd, L"COMBOBOX", L"", Language, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
    g[sclayout::InteractionAvailability] = label(hwnd, L"Available to");
    g[sclayout::InteractionAdults] = button(hwnd, L"Adults", Adults, BS_AUTOCHECKBOX);
    g[sclayout::InteractionChildren] = button(hwnd, L"Children", Children, BS_AUTOCHECKBOX);
    g[sclayout::InteractionVisitors] = button(hwnd, L"Visitors", Visitors, BS_AUTOCHECKBOX);
    g[sclayout::InteractionConsecutive] = button(
        hwnd, L"Allow the same action to be queued repeatedly", Consecutive, BS_AUTOCHECKBOX);
    g[sclayout::InteractionAccessNote] =
        label(hwnd,
              L"Names are edited for the selected language; other languages are "
              L"preserved.\r\n\r\nScripts can still hide an interaction. Enabling children does "
              L"not add supporting animations or behavior.");
    auto& a = s->advanced;
    a[sclayout::AttenuationLabel] = label(hwnd, L"Distance attenuation");
    a[sclayout::Attenuation] =
        control(hwnd, L"COMBOBOX", L"", Attenuation, WS_TABSTOP | CBS_DROPDOWNLIST);
    a[sclayout::CustomAttenuationLabel] = label(hwnd, L"Custom attenuation");
    a[sclayout::CustomAttenuation] = edit(hwnd, Custom);
    limit(a[sclayout::CustomAttenuation], 40);
    a[sclayout::AutonomyLabel] = label(hwnd, L"Autonomy threshold");
    a[sclayout::Autonomy] = edit(hwnd, Threshold, ES_NUMBER);
    limit(a[sclayout::Autonomy], 10);
    a[sclayout::InteractionAutoFirst] =
        button(hwnd, L"Auto first select", AutoFirst, BS_AUTOCHECKBOX);
    a[sclayout::MotiveLabel] =
        label(hwnd, L"Advertised motives — appeal used for autonomous choices");
    a[sclayout::MotiveList] = control(hwnd,
                                      L"LISTBOX",
                                      L"",
                                      Motives,
                                      WS_TABSTOP | WS_VSCROLL | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                                      WS_EX_CLIENTEDGE);
    a[sclayout::MotiveMinimumLabel] = label(hwnd, L"Base score");
    a[sclayout::MotiveMinimum] = edit(hwnd, Minimum);
    limit(a[sclayout::MotiveMinimum], 8);
    a[sclayout::MotiveMaximumLabel] = label(hwnd, L"Base + variation");
    a[sclayout::MotiveMaximum] = edit(hwnd, Maximum);
    limit(a[sclayout::MotiveMaximum], 8);
    a[sclayout::PersonalityLabel] = label(hwnd, L"Vary by personality");
    a[sclayout::Personality] =
        control(hwnd, L"COMBOBOX", L"", Personality, WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL);
    a[sclayout::MotiveNote] = label(hwnd, L"");
    s->status = label(hwnd, L"");
    button(hwnd, L"View object…", View);
    button(hwnd, L"Apply to object editor", Apply, BS_DEFPUSHBUTTON);
    button(hwnd, L"Cancel", Cancel);
    try {
        s->doc = std::make_unique<scinteract::Document>(
            s->original, s->primary, scinteract::ReadMode::Preview);
    } catch (const std::exception& e) {
        s->reason = wide(e.what());
    }
    if (s->doc) {
        if (s->doc->names) {
            s->languages = s->doc->names->languages();
            for (auto l : s->languages)
                item(g[sclayout::InteractionLanguage], languageName(l), l);
            if (!s->languages.empty()) {
                auto english = std::find(s->languages.begin(), s->languages.end(), uint8_t(1));
                size_t index =
                    english == s->languages.end() ? 0 : size_t(english - s->languages.begin());
                s->language = s->languages[index];
                SendMessageW(g[sclayout::InteractionLanguage], CB_SETCURSEL, index, 0);
            }
        }
        if (!s->doc->table.entries.empty())
            s->entry = 0;
        if (s->doc->table.hasMissingTail())
            s->reason = L"Read-only preview. Missing bits at the end of the interaction table "
                        L"are shown as zero.";
        else if (s->doc->shared)
            s->reason = L"This table is shared with another object. Its settings are read-only.";
        else if (s->doc->table.entries.empty())
            s->reason = L"This local interaction table has no entries.";
        else if (!s->doc->names)
            s->reason = wide(s->doc->nameWarning);
    }
    if (s->reason.empty())
        s->reason = L"Apply stages these changes. Save object in the parent editor writes the IFF. "
                    L"Advertising values do not create new behaviors.";
    SetWindowTextW(s->status, s->reason.c_str());
    entries(s);
    fill(s);
    layout(s);
    s->initial = false;
}
inline void apply(State* s) {
    sc::require(editable(s), "This interaction table cannot be edited");
    stage(s);
    auto out = s->doc->edited(s->changes);
    s->applied = out != s->original;
    s->output = std::move(out);
    DestroyWindow(s->hwnd);
}
inline LRESULT CALLBACK procedure(HWND hwnd, UINT message, WPARAM wp, LPARAM lp) {
    auto s = (State*)GetWindowLongPtrW(hwnd, GWLP_USERDATA);
    if (message == WM_NCCREATE) {
        s = (State*)((CREATESTRUCTW*)lp)->lpCreateParams;
        s->hwnd = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)s);
    }
    if (!s)
        return DefWindowProcW(hwnd, message, wp, lp);
    try {
        if (message == WM_CREATE) {
            create(s);
            return 0;
        }
        if (message == WM_HELP) {
            sccuratorassist::show(hwnd, false, "interactions");
            return TRUE;
        }
        if (message == WM_SIZE) {
            if (s->tabs)
                layout(s);
            return 0;
        }
        if (message == WM_GETMINMAXINFO) {
            auto limits = (MINMAXINFO*)lp;
            limits->ptMinTrackSize = {scale(hwnd, 900), scale(hwnd, 660)};
            return 0;
        }
        if (message == WM_NOTIFY && ((NMHDR*)lp)->idFrom == Tabs &&
            ((NMHDR*)lp)->code == TCN_SELCHANGE) {
            int selected = TabCtrl_GetCurSel(s->tabs);
            try {
                stage(s);
            } catch (...) {
                TabCtrl_SetCurSel(s->tabs, s->tab);
                throw;
            }
            s->tab = selected;
            entries(s);
            fill(s);
            layout(s);
            return 0;
        }
        if (message == WM_COMMAND) {
            int id = LOWORD(wp), event = HIWORD(wp);
            if (id == View) {
                s->viewer = scviewer::showSnapshot(
                    hwnd, instance, s->original, scfiles::basename(s->path), s->primary, s->viewer);
                return 0;
            }
            if (id == Apply) {
                apply(s);
                return 0;
            }
            if (id == Cancel || id == IDCANCEL) {
                SendMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
            }
            if (s->initial)
                return 0;
            if (id == Entries && event == LBN_SELCHANGE) {
                int selected = int(SendMessageW(s->list, LB_GETCURSEL, 0, 0));
                if (selected < 0)
                    return 0;
                try {
                    stage(s);
                } catch (...) {
                    SendMessageW(s->list, LB_SETCURSEL, s->entry, 0);
                    throw;
                }
                s->entry = size_t(selected);
                s->motive = none;
                entries(s);
                fill(s);
                return 0;
            }
            if (id == Language && event == CBN_SELCHANGE) {
                uint32_t selected = combo(s->general[sclayout::InteractionLanguage]);
                try {
                    stage(s);
                } catch (...) {
                    auto old = std::find(s->languages.begin(), s->languages.end(), s->language);
                    SendMessageW(s->general[sclayout::InteractionLanguage],
                                 CB_SETCURSEL,
                                 old - s->languages.begin(),
                                 0);
                    throw;
                }
                s->language = uint8_t(selected);
                entries(s);
                fill(s);
                return 0;
            }
            if (id == Motives && event == LBN_SELCHANGE) {
                int selected =
                    int(SendMessageW(s->advanced[sclayout::MotiveList], LB_GETCURSEL, 0, 0));
                if (selected < 0 || size_t(selected) >= s->motiveIndexes.size())
                    return 0;
                try {
                    stage(s);
                } catch (...) {
                    auto old =
                        std::find(s->motiveIndexes.begin(), s->motiveIndexes.end(), s->motive);
                    SendMessageW(s->advanced[sclayout::MotiveList],
                                 LB_SETCURSEL,
                                 old - s->motiveIndexes.begin(),
                                 0);
                    throw;
                }
                s->motive = s->motiveIndexes[size_t(selected)];
                fill(s);
                return 0;
            }
            if (id >= Name && id <= Personality &&
                (event == EN_CHANGE || event == BN_CLICKED || event == CBN_SELCHANGE)) {
                s->dirty = true;
                if (id == Attenuation)
                    permissions(s);
            }
            return 0;
        }
        if (message == WM_CLOSE) {
            if (s->dirty && MessageBoxW(hwnd,
                                        L"Discard the interaction changes in this window?",
                                        L"Close interactions editor?",
                                        MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
                return 0;
            DestroyWindow(hwnd);
            return 0;
        }
    } catch (const std::exception& e) {
        error(hwnd, e);
        if (message == WM_CREATE)
            return -1;
        return 0;
    }
    return DefWindowProcW(hwnd, message, wp, lp);
}
inline bool show(HWND owner,
                 const std::wstring& path,
                 const sc::Bytes& bytes,
                 uint16_t primary,
                 sc::Bytes& output) {
    State s;
    s.path = path;
    s.original = bytes;
    s.primary = primary;
    WNDCLASSEXW cls{};
    cls.cbSize = sizeof(cls);
    cls.lpfnWndProc = scui::dpiWindowProcedure<procedure>;
    cls.hInstance = instance;
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    cls.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    cls.lpszClassName = L"SimCatInteractions17";
    sc::require(RegisterClassExW(&cls) || GetLastError() == ERROR_CLASS_ALREADY_EXISTS,
                "Cannot create the interactions editor");
    RECT r;
    GetWindowRect(owner, &r);
    auto title = L"Edit interactions — " + scfiles::basename(path);
    HWND window = CreateWindowExW(WS_EX_CONTROLPARENT,
                                  cls.lpszClassName,
                                  title.c_str(),
                                  WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                  r.left + 20,
                                  r.top + 20,
                                  scale(owner, 960),
                                  scale(owner, 720),
                                  owner,
                                  nullptr,
                                  instance,
                                  &s);
    sc::require(window != nullptr, "Cannot open the interactions editor");
    EnableWindow(owner, FALSE);
    ShowWindow(window, SW_SHOW);
    SetForegroundWindow(window);
    SetFocus(s.list);
    MSG message{};
    while (IsWindow(window)) {
        int result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            DestroyWindow(window);
            if (result == 0)
                PostQuitMessage(int(message.wParam));
            break;
        }
        bool local = message.hwnd == window || IsChild(window, message.hwnd);
        if (!sccuratorassist::route(message) && (!local || !IsDialogMessageW(window, &message))) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    if (IsWindow(owner)) {
        EnableWindow(owner, TRUE);
        SetForegroundWindow(owner);
    }
    if (s.applied)
        output = std::move(s.output);
    return s.applied;
}
} // namespace scinteractionui
