/* SPDX-License-Identifier: MPL-2.0 */
#ifdef NDEBUG
#undef NDEBUG
#endif
#include "object_viewer.hpp"
#include "win_ui.hpp"
#include "dynamic_test_data.hpp"
#include "presets_ui.hpp"
#include <cassert>

int wmain() {
    scui::instance = GetModuleHandleW(nullptr);
    scui::font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    INITCOMMONCONTROLSEX init{sizeof(init), ICC_STANDARD_CLASSES};
    assert(InitCommonControlsEx(&init));
    HWND owner = CreateWindowExW(0,
                                 L"STATIC",
                                 L"Viewer test",
                                 WS_OVERLAPPEDWINDOW,
                                 0,
                                 0,
                                 800,
                                 600,
                                 nullptr,
                                 nullptr,
                                 scui::instance,
                                 nullptr);
    assert(owner);
    auto sub = sccategoryui::definitions()[2];
    sccategoryui::setSubcategories(sub, 32);
    sub.list = CreateWindowW(L"LISTBOX",
                             L"",
                             WS_CHILD | LBS_MULTIPLESEL,
                             0,
                             0,
                             100,
                             100,
                             owner,
                             nullptr,
                             scui::instance,
                             nullptr);
    assert(sub.list);
    auto groups = sccategoryui::definitions();
    auto verifyRows = [&](sccategoryui::Category group, std::vector<uint16_t> flags) {
        group.list = sub.list;
        assert(group.names.size() == flags.size());
        for (size_t row = 0; row < flags.size(); ++row) {
            auto value = uint16_t(0xa500 | flags[row]);
            sccategoryui::fill(group, value);
            assert(SendMessageW(group.list, LB_GETSEL, row, 0) == 1);
            assert(sccategoryui::selection(group) == value);
            sccategoryui::fill(group, 0xa500);
            SendMessageW(group.list, LB_SETCARETINDEX, row, FALSE);
            SendMessageW(group.list, LB_SETSEL, TRUE, row);
            sccategoryui::changed(group);
            assert(sccategoryui::selection(group) == value);
        }
    };
    verifyRows(groups[0], {1, 2, 4, 8, 16, 32, 64, 128});
    verifyRows(groups[1], {1, 2, 4, 8, 16, 32, 64, 128});
    assert(groups[0].names[3] == L"Family Room");
    const wchar_t* categories[] = {L"Seating",
                                   L"Surfaces",
                                   L"Appliances",
                                   L"Electronics",
                                   L"Plumbing",
                                   L"Decorative",
                                   L"Miscellaneous",
                                   L"Lighting"};
    for (size_t i = 0; i < 8; ++i) {
        assert(groups[1].names.at(i) == categories[i]);
        sccategoryui::setSubcategories(sub, uint16_t(1u << i));
        assert(sub.names.at(4) == L"Other");
        if (i == 6) {
            verifyRows(sub, {1, 2, 4, 8, 16, 32, 64});
            assert(sub.names[5] == L"Pets" && sub.names[6] == L"Magic");
        } else
            verifyRows(sub, {1, 2, 4, 8, 16});
    }
    for (size_t i = 4; i < groups.size(); ++i) {
        auto& lot = groups[i];
        lot.list = sub.list;
        verifyRows(lot, {0, 1, 2, 4, 8, 128});
        sccategoryui::fill(lot, 0x8589);
        assert(SendMessageW(lot.list, LB_GETSEL, 0, 0) == 0);
        assert(sccategoryui::selection(lot) == 0x8589);
        SendMessageW(lot.list, LB_SETCARETINDEX, 0, FALSE);
        SendMessageW(lot.list, LB_SETSEL, TRUE, 0);
        sccategoryui::changed(lot);
        assert(sccategoryui::selection(lot) == 0x8500);
    }
    auto& build = groups[3];
    build.list = CreateWindowW(
        L"LISTBOX", L"", WS_CHILD, 0, 0, 100, 100, owner, nullptr, scui::instance, nullptr);
    assert(build.list);
    for (unsigned i = 0; i < 8; ++i) {
        sccategoryui::fill(build, uint16_t(0xa500 | i));
        assert(SendMessageW(build.list, LB_GETCURSEL, 0, 0) == int(i));
        SendMessageW(build.list, LB_SETCURSEL, 7 - i, 0);
        assert(sccategoryui::selection(build) == int(0xa507 - i));
    }
    DestroyWindow(build.list);
    sccategoryui::setSubcategories(sub, 32 | 64);
    assert(sub.names.size() == 5 && sub.names.at(3) == L"Plants");
    sccategoryui::fill(sub, 0x8080);
    sccategoryui::changed(sub);
    assert(sccategoryui::selection(sub) == 0x8080);
    assert(scpresetsui::describeField(2, {0, 32, 128}) == L"Unlisted setting");
    SendMessageW(sub.list, LB_SETSEL, TRUE, 4);
    sccategoryui::changed(sub);
    assert(sccategoryui::selection(sub) == 0x8010);
    assert(scpresetsui::describeField(2, {0, 32, 8}) == L"Plants");
    assert(scpresetsui::describeField(2, {0, 32, 16}) == L"Other");
    assert(scpresetsui::describeField(2, {0, 64, 100}) == L"Creativity, Pets, Magic");
    assert(scpresetsui::describeField(4, {0, 0, 0, 0, 128}) == L"Miscellaneous");
    sccategoryui::setSubcategories(sub, 0);
    assert(sub.names.empty());
    DestroyWindow(sub.list);
    auto original = dynamic_test::sample();
    auto resources = scwrite::parse(original);
    for (auto& r : resources)
        if (r.type() == "SPR2" && r.id() == 6000)
            r.data = dynamic_test::sprite(false);
    auto visible = scwrite::rebuild(original, resources);
    scviewer::SelectionContext context;
    scviewer::select(context, visible, L"Dynamic", 1);
    scviewer::show(context, owner, scui::instance);
    HWND viewer = context.window;
    auto s = (scviewer::State*)GetWindowLongPtrW(viewer, GWLP_USERDATA);
    assert(s && s->layers.size() == 1 && !s->bitmap.empty());
    auto button = GetDlgItem(viewer, scviewer::layerMenu);
    assert(button && IsWindowEnabled(button));
    s->layers.begin()->second = false;
    SendMessageW(viewer, WM_COMMAND, scviewer::rotateRight, 0);
    assert(!s->layers.begin()->second && !s->bitmap.empty());
    SendMessageW(s->graphics, CB_SETCURSEL, 1, 0);
    SendMessageW(viewer, WM_COMMAND, MAKEWPARAM(scviewer::graphicChoice, CBN_SELCHANGE), 0);
    assert(s->graphicState == 1 && s->layers.at({0, 6000}) && context.input == visible);
    scviewer::select(context, original, L"Transparent", 1);
    SendMessageW(viewer, scviewer::refreshMessage, 0, 0);
    assert(s->layers.empty() && !IsWindowEnabled(button) && !s->bitmap.empty());
    DestroyWindow(viewer);
    DestroyWindow(owner);
    puts("PASS: viewer layer controls follow state and selection, retain choices on rotation");
    return 0;
}
