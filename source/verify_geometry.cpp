/* SPDX-License-Identifier: MPL-2.0 */
#include "layout.hpp"
#include <cassert>
#include <cstdio>
static bool intersects(sclayout::Rect a, sclayout::Rect b) {
    return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}
static bool contains(sclayout::Rect parent, sclayout::Rect c) {
    return c.x >= parent.x && c.y >= parent.y && c.x + c.w <= parent.x + parent.w &&
           c.y + c.h <= parent.y + parent.h;
}
int main() {
    using namespace sclayout;
    for (int w : {744, 784, 984, 1264, 1904, 3824})
        for (int h : {441, 521, 641, 1001, 2101}) {
            Rect client{0, 0, w, h};
            auto a = selectionReview(w, h);
            for (auto r : a)
                assert(r.w > 0 && r.h > 0 && contains(client, r));
            for (size_t i = 0; i < a.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(a[i], a[j]));
        }
    for (int w : {744, 784, 884, 984, 1084, 1264, 1904, 3824})
        for (int h : {521, 561, 641, 701, 1001, 2101}) {
            Rect client{0, 0, w, h};
            auto controls = repair(w, h);
            for (auto r : controls)
                assert(r.w > 0 && r.h > 0 && contains(client, r));
            for (size_t i = 0; i < controls.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(controls[i], controls[j]));
        }
    for (int w : {744, 824, 984, 1264, 1904, 3824})
        for (int h : {521, 601, 701, 1001, 2101}) {
            Rect client{0, 0, w, h};
            auto controls = ids(w, h);
            for (auto r : controls)
                assert(r.w > 0 && r.h > 0 && contains(client, r));
            for (size_t i = 0; i < controls.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(controls[i], controls[j]));
        }
    for (int w : {824, 984, 1264, 1904, 3824})
        for (int h : {521, 641, 1001, 2101}) {
            Rect client{0, 0, w, h};
            auto a = help(w, h);
            for (const auto& r : a)
                assert(r.w > 0 && r.h > 0 && contains(client, r));
            for (size_t i = 0; i < a.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(a[i], a[j]));
            auto b = about(w, h);
            for (size_t i = 0; i < b.size(); i++)
                if (b[i].w) {
                    assert(contains(client, b[i]));
                    for (size_t j = 0; j < i; j++)
                        if (b[j].w)
                            assert(!intersects(b[i], b[j]));
                }
        }
    for (int w : {824, 944, 964, 1044, 1264, 1904})
        for (int h : {601, 641, 681, 721, 1001, 2101}) {
            Rect client{0, 0, w, h};
            auto p = presets(w, h);
            for (const auto& r : p)
                assert(r.w > 0 && r.h > 0 && contains(client, r));
            for (size_t i = 0; i < p.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(p[i], p[j]));
            for (int columns : {1, 2})
                for (int i = 0; i < columns; i++) {
                    auto label = presetCategory(w, columns, i, true),
                         list = presetCategory(w, columns, i, false);
                    assert(contains(client, label) && contains(client, list) &&
                           !intersects(label, list));
                    for (const auto& r : p)
                        assert(!intersects(label, r) && !intersects(list, r));
                }
        }
    for (int w : {650, 784, 944, 1904, 3824})
        for (int h : {360, 541, 1001, 2101})
            for (bool storeys : {false, true}) {
                Rect client{0, 0, w, h};
                auto v = viewer(w, h, storeys);
                for (size_t i = 0; i < v.size(); i++) {
                    auto r = v[i];
                    if (!r.w) {
                        assert(!storeys && (i == ViewerLevelLabel || i == ViewerLevel));
                        continue;
                    }
                    assert(r.w > 0 && r.h > 0 && contains(client, r));
                }
                for (size_t i = 0; i < v.size(); i++)
                    for (size_t j = 0; j < i; j++)
                        if (v[i].w && v[j].w)
                            assert(!intersects(v[i], v[j]));
                assert(v[ViewerExport].w >= 122 && v[ViewerName].w >= 182);
            }
    for (int w : {784, 944, 1264, 1904, 3824})
        for (int h : {541, 661, 1001, 2101}) {
            Rect client{0, 0, w, h};
            auto m = main(w, h);
            for (const auto& r : m) {
                assert(r.w > 0 && r.h > 0);
                assert(contains(client, r));
            }
            for (size_t i = 0; i < m.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(m[i], m[j]));
            assert(m[Save].w >= 140 && m[Delete].w >= 140);
            auto surface = surfaceEditor(w, h);
            for (auto r : surface)
                assert(r.w > 0 && r.h > 0 && contains(client, r));
            for (size_t i = 0; i < surface.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(surface[i], surface[j]));
            auto e = editor(w, h);
            for (const auto& r : e) {
                assert(r.w > 0 && r.h > 0);
                assert(contains(client, r));
            }
            for (size_t i = 0; i < e.size(); i++)
                for (size_t j = 0; j < i; j++)
                    if (i != Tab && j != Tab)
                        assert(!intersects(e[i], e[j]));
            assert(e[DescriptionBox].w * e[DescriptionBox].h >= 2 * 313 * 105);
            assert(e[AllLanguages].w >= 500);
            for (int columns : {1, 3, 5})
                for (int i = 0; i < columns; i++) {
                    auto label = category(e[Tab], columns, i, true),
                         list = category(e[Tab], columns, i, false);
                    assert(contains(e[Tab], label) && contains(e[Tab], list));
                    assert(!intersects(label, list));
                    assert(!intersects(e[Help], list));
                }
            auto b = backups(w, h);
            for (const auto& r : b) {
                assert(r.w > 0 && r.h > 0);
                assert(contains(client, r));
            }
            for (size_t i = 0; i < b.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(b[i], b[j]));
            assert(e[EditorView].w >= 132 && e[EditorInteractions].w >= 156 &&
                   b[RestoreOriginal].w >= 136 && b[DeleteSelected].w >= 132);
        }
    for (int w : {634, 784, 944, 1904, 3824})
        for (int h : {341, 541, 1001, 2101}) {
            Rect client{0, 0, w, h};
            for (int mode = 0; mode < 3; mode++) {
                auto a = surfaceViewer(w, h, mode != 0, mode == 1);
                for (size_t i = 0; i < a.size(); i++) {
                    auto r = a[i];
                    if ((!mode && i >= SurfaceRegenerate && i <= SurfaceDiscardAngles) ||
                        (mode == 2 && (i == SurfaceImportAngle || i == SurfaceImportScaled))) {
                        assert(r.w == 0 && r.h == 0);
                        continue;
                    }
                    assert(r.w > 0 && r.h > 0 && contains(client, r));
                    for (size_t j = 0; j < i; j++)
                        if (a[j].w > 0)
                            assert(!intersects(r, a[j]));
                }
            }
        }
    for (int w : {884, 944, 1264, 1904, 3824})
        for (int h : {621, 681, 1001, 2101}) {
            Rect client{0, 0, w, h};
            auto outer = interactions(w, h);
            for (const auto& r : outer)
                assert(r.w > 0 && r.h > 0 && contains(client, r));
            for (size_t i = 0; i < outer.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(outer[i], outer[j]));
            auto check = [&](const auto& panel) {
                for (const auto& r : panel)
                    assert(r.w > 0 && r.h > 0 && contains(outer[InteractionTab], r));
                for (size_t i = 0; i < panel.size(); i++)
                    for (size_t j = 0; j < i; j++)
                        assert(!intersects(panel[i], panel[j]));
            };
            auto general = interactionGeneral(w, h);
            auto advanced = interactionAdvanced(w, h);
            check(general);
            check(advanced);
            assert(general[InteractionConsecutive].w >= 592 && advanced[Personality].w >= 312);
        }
    for (int w : {744, 784, 944, 1904})
        for (int h : {441, 461, 541, 1001}) {
            Rect client{0, 0, w, h};
            auto b = backups(w, h);
            for (const auto& r : b) {
                assert(r.w > 0 && r.h > 0 && contains(client, r));
            }
            for (size_t i = 0; i < b.size(); i++)
                for (size_t j = 0; j < i; j++)
                    assert(!intersects(b[i], b[j]));
        }
    puts("PASS: main controls fit without overlap at 800x600 outer-window geometry and larger "
         "sizes");
    puts("PASS: material-mode selector, wall/floor editor and image-viewer layouts fit without "
         "overlap at compact and large sizes");
    puts("PASS: object-ID scanner results, preview, search, scope, report and viewer actions fit "
         "without overlap at compact and large sizes");
    puts("PASS: editor description area exceeds twice the original at minimum size; checkbox has "
         "at least 500 logical pixels");
    puts("PASS: category pages stay within their tab at compact and large window sizes");
    puts("PASS: editor View object and backup manager actions fit without overlap at compact and "
         "large sizes");
    puts("PASS: interaction popup and both tab pages fit without overlap at minimum and large "
         "sizes");
    puts("PASS: viewer Export image button, filename, state and viewing controls fit without "
         "overlap at minimum and large sizes");
    puts("PASS: optional preset controls/previews and separate Help/About layouts fit without "
         "overlap at minimum and large sizes");
}
