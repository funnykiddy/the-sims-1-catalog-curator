/* SPDX-License-Identifier: MPL-2.0
 * Read-only DGRP resource viewing when no active OBJD exists. Never treats
 * XXXX data as a recovered object definition or enables catalog writes.
 */
#pragma once
#include "previews.hpp"
namespace scgraphics {
inline bool eligible(const sc::Bytes& bytes) {
    bool group = false;
    for (auto r : sc::iffLayout(bytes).chunks) {
        if (!memcmp(bytes.data() + r.offset, "OBJD", 4))
            return false;
        if (!memcmp(bytes.data() + r.offset, "DGRP", 4))
            group = true;
    }
    return group;
}
inline std::vector<sc::GraphicState> groups(const sc::Iff& iff) {
    std::vector<sc::GraphicState> out;
    for (const auto& c : iff.resources())
        sc::require(c.type != "OBJD",
                    "Graphics-only viewing is available only when this file has no active object "
                    "definition");
    for (const auto& c : iff.resources())
        if (c.type == "DGRP") {
            sc::readGroup(c.data);
            out.push_back({c.id, c.label.empty() ? "DGRP " + std::to_string(c.id) : c.label});
        }
    sc::require(!out.empty() && out.size() <= 4096,
                "No supported stored graphics groups were found");
    std::sort(
        out.begin(), out.end(), [](const auto& a, const auto& b) { return a.index < b.index; });
    return out;
}
inline std::vector<sc::ObjectPart> parts(const sc::Iff& iff, int group) {
    auto available = groups(iff);
    sc::require(group >= 0 && group <= 65535 &&
                    std::any_of(available.begin(),
                                available.end(),
                                [&](const auto& g) { return g.index == group; }),
                "Select a stored graphics group");
    return {{uint16_t(group), 0, 0, 0, 0}};
}
class Document {
  public:
    sc::Bytes original;
    sc::Iff iff;
    std::vector<sc::GraphicState> states;
    std::vector<scwrite::Resource> resources;
    explicit Document(sc::Bytes file)
        : original(std::move(file)), iff(original), states(groups(iff)),
          resources(scwrite::parse(original)) {
    }
    sc::Image image(int group = -1) const {
        if (group < 0)
            group = states.front().index;
        std::string last;
        for (int d : {4, 16, 1, 64})
            try {
                return sc::renderDirection(iff, parts(iff, group), d, 3);
            } catch (const std::exception& e) {
                last = e.what();
            }
        throw std::runtime_error(last);
    }
    sc::Image thumbnail(bool* embedded = nullptr, int group = -1) const {
        if (embedded)
            *embedded = false;
        try {
            return image(group);
        } catch (const std::exception& e) {
            auto reason = std::string(e.what());
            if (states.size() == 1)
                for (const auto& r : resources)
                    if (scwrite::catalog(r))
                        try {
                            auto im = scpreview::decode(r.data);
                            if (embedded)
                                *embedded = true;
                            return im;
                        } catch (const std::exception&) {
                        }
            throw std::runtime_error(reason);
        }
    }
    sccatalog::StringTable strings() const {
        const scwrite::Resource* found = nullptr;
        for (const auto& r : resources)
            if (r.type() == "CTSS") {
                sc::require(!found,
                            "Multiple catalog string resources have no active object mapping");
                found = &r;
            }
        sc::require(found, "No unambiguous catalog strings are stored");
        return sccatalog::StringTable(found->data);
    }
};
} // namespace scgraphics
