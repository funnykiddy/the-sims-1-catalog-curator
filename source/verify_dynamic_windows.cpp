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
    const size_t counts[] = {5, 5, 5, 5, 5, 5, 5, 7};
    auto verifyRows = [](sccategoryui::Category& group, size_t count) {
        assert(group.names.size() == count);
        for (size_t row = 0; row < count; ++row) {
            const uint16_t flags[] = {1, 2, 4, 8, 32, 64, 128};
            auto expected = row + 1 == count ? uint16_t(128) : flags[row];
            sccategoryui::fill(group, uint16_t(0x8000 | expected));
            assert(SendMessageW(group.list, LB_GETSEL, row, 0) == 1);
            assert(sccategoryui::selection(group) == (0x8000 | expected));
            SendMessageW(group.list, LB_SETSEL, FALSE, row);
            assert(sccategoryui::selection(group) == 0x8000);
        }
    };
    auto groups = sccategoryui::definitions();
    for (size_t i = 0; i < 8; ++i) {
        auto group = groups[2];
        group.list = sub.list;
        constexpr uint16_t bits[] = {1, 2, 32, 8, 4, 16, 128, 64};
        auto function = groups[1];
        function.list = sub.list;
        sccategoryui::fill(function, bits[i]);
        assert(SendMessageW(function.list, LB_GETSEL, i, 0) == 1);
        assert(sccategoryui::selection(function) == bits[i]);
        sccategoryui::setSubcategories(group, bits[i]);
        assert(group.names == sccategoryui::subs.at(i));
        verifyRows(group, counts[i]);
        assert(group.names.back() == L"Other");
    }
    for (size_t i = 4; i < groups.size(); ++i) {
        groups[i].list = sub.list;
        verifyRows(groups[i], 5);
        assert(groups[i].names.back() == L"Miscellaneous");
    }
    sccategoryui::fill(sub, 0x8078);
    assert(sub.names.at(3) == L"Plants" && sub.names.at(4) == L"Other");
    assert(SendMessageW(sub.list, LB_GETSEL, 3, 0) == 1);
    assert(SendMessageW(sub.list, LB_GETSEL, 4, 0) == 0);
    assert(sccategoryui::selection(sub) == 0x8078);
    SendMessageW(sub.list, LB_SETSEL, FALSE, 3);
    SendMessageW(sub.list, LB_SETSEL, TRUE, 4);
    assert(sccategoryui::selection(sub) == 0x80f0);
    assert(scpresetsui::describeField(2, {0, 32, 8}) == L"Plants");
    assert(scpresetsui::describeField(2, {0, 32, 128}) == L"Other");
    assert(scpresetsui::describeField(2, {0, 64, 100}) == L"Creativity, Pets, Magic");
    assert(scpresetsui::describeField(2, {0, 32, 16}) == L"None");
    assert(scpresetsui::describeField(1, {0, 32, 8}) == L"Decorative");
    sccategoryui::setSubcategories(sub, 0);
    assert(sub.names.empty());
    sccategoryui::setSubcategories(sub, 32 | 64);
    assert(sub.names.size() == 7 && sub.names.at(3) == L"Plants / Wardrobe");
    verifyRows(sub, 7);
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
