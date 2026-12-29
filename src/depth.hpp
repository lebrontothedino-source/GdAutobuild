#pragma once
// 3D edges: draws a back face offset up and to the right of exposed sides.
#include "gen.hpp"
#include <cmath>
#include <set>
#include <utility>

namespace depth {
constexpr int LAYER = 52;

inline void line(gen::Out& out, float x, float y, float sx, float sy, int rot) {
    out.raw("1,1,2," + std::to_string(x) + ",3," + std::to_string(y) + ",20," + std::to_string(LAYER) +
            ",121,1,128," + std::to_string(sx) + ",129," + std::to_string(sy) + ",21," +
            std::to_string(gen::RED) + ",24,-1,6," + std::to_string(rot));
}

// Full blocks only; positions are rounded block centres.
inline void build(gen::Out& out, std::set<std::pair<int,int>> const& b, float d) {
    float const len = d * 1.41421f / 30.f;
    for (auto [x, y] : b) {
        bool up = !b.count({x, y+30}), right = !b.count({x+30, y});
        bool left = !b.count({x-30, y}), down = !b.count({x, y-30});
        auto corner = [&](float cx, float cy) { line(out, cx + d/2, cy + d/2, len, .05f, -45); };
        if (up) line(out, x + d, y + 15 + d, 1, .05f, 0);
        if (right) line(out, x + 15 + d, y + d, .05f, 1, 0);
        if (up && left) corner(x - 15, y + 15);
        if (up && right) corner(x + 15, y + 15);
        if (right && down) corner(x + 15, y - 15);
    }
}
}
