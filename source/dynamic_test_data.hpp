/* SPDX-License-Identifier: MPL-2.0 */
#pragma once
#include "catalog.hpp"
namespace dynamic_test {
using sc::Bytes;
inline Bytes sprite(bool empty) {
    Bytes out;
    scwrite::le(out, 1000);
    scwrite::le(out, 1);
    scwrite::le(out, 7);
    scwrite::le(out, 16);
    scwrite::le(out, 1, 2);
    scwrite::le(out, 1, 2);
    scwrite::le(out, 1);
    scwrite::le(out, 7, 2);
    scwrite::le(out, 0, 2);
    scwrite::le(out, 0, 2);
    scwrite::le(out, 0, 2);
    if (empty)
        scwrite::le(out, 2, 2);
    else {
        scwrite::le(out, 6, 2);
        scwrite::le(out, 0xc001, 2);
        out.push_back(1);
        out.push_back(0);
    }
    scwrite::le(out, 0xa000, 2);
    return out;
}
inline Bytes group(int dynamic = 1) {
    Bytes b;
    scwrite::le(b, 20004, 2);
    scwrite::le(b, 12);
    for (int z = 1; z <= 3; z++)
        for (int dir : {1, 4, 16, 64}) {
            scwrite::le(b, dir);
            scwrite::le(b, z);
            scwrite::le(b, 1 + dynamic);
            for (int i = 0; i < (1 + dynamic); i++) {
                scwrite::le(b, i ? 5999 + i : 1000);
                scwrite::le(b, 0);
                for (int n = 0; n < 6; n++)
                    scwrite::le(b, 0);
            }
        }
    return b;
}
inline Bytes sample() {
    Bytes h(64, 0);
    memcpy(h.data(), "IFF FILE 2.5:TYPE FOLLOWED BY SIZE", 32);
    auto obj = scwrite::newResource("OBJD", 1, 16, "Test");
    obj.data.resize(216);
    obj.data[0] = 138;
    sccatalog::put(obj.data, 6, 100);
    sccatalog::put(obj.data, 8, 2);
    sccatalog::put(obj.data, 128, 6000);
    sccatalog::put(obj.data, 130, 1);
    auto pal = scwrite::newResource("PALT", 7, 16, "");
    scwrite::le(pal.data, 1);
    scwrite::le(pal.data, 2);
    scwrite::le(pal.data, 0);
    scwrite::le(pal.data, 0);
    pal.data.insert(pal.data.end(), {0, 0, 0, 255, 0, 0});
    auto base = scwrite::newResource("SPR2", 1000, 16, "");
    base.data = sprite(false);
    auto empty = scwrite::newResource("SPR2", 6000, 16, "");
    empty.data = sprite(true);
    auto a = scwrite::newResource("DGRP", 100, 16, "made"),
         b = scwrite::newResource("DGRP", 101, 16, "alternative");
    a.data = group();
    b.data = group();
    return scwrite::rebuild(h, {obj, pal, base, empty, a, b});
}
} // namespace dynamic_test
