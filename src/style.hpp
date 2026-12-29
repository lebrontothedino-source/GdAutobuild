#pragma once
// Learns decoration from example blocks and reapplies it by block kind and shape.
#include <cmath>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace style {
// Positions are in half units, so small blocks stay exact.
using Pos = std::pair<int,int>;
// kind: "b" full block, "s" small block, "p..." slope with its orientation.
struct Block { float x, y; std::string kind; };
struct Item { float x, y; std::string data; };

inline Pos key(float x, float y) {
    return {static_cast<int>(std::lround(x * 2)), static_cast<int>(std::lround(y * 2))};
}

// Bits 0-3: up, right, down, left. Bits 4-7: up-right, down-right, down-left, up-left.
// A diagonal only counts when both sides next to it are filled (inner corners).
inline int mask(std::set<std::pair<std::string, Pos>> const& all, Block const& b) {
    if (b.kind[0] == 'p') return 0;
    int s = b.kind == "s" ? 30 : 60;
    auto [x, y] = key(b.x, b.y);
    int const d[8][2] = {{0,1},{1,0},{0,-1},{-1,0},{1,1},{1,-1},{-1,-1},{-1,1}};
    int m = 0;
    for (int i = 0; i < 8; ++i)
        if (all.count({b.kind, {x + d[i][0]*s, y + d[i][1]*s}})) m |= 1 << i;
    for (int i = 0; i < 4; ++i)
        if (!(m >> i & 1) || !(m >> ((i+1) % 4) & 1)) m &= ~(1 << (i+4));
    return m;
}

inline int turnMask(int m) { // 90 degrees clockwise
    int lo = m & 15, hi = m >> 4;
    return (((lo << 1) | (lo >> 3)) & 15) | ((((hi << 1) | (hi >> 3)) & 15) << 4);
}

// Rewrites position, layer and rotation in an object string.
inline std::string place(std::string const& obj, float x, float y, int layer, int turns) {
    std::stringstream in(obj);
    std::string k, v;
    std::map<std::string, std::string> props;
    while (std::getline(in, k, ',') && std::getline(in, v, ',')) {
        if (!v.empty() && v.back() == ';') v.pop_back();
        props[k] = v;
    }
    props["2"] = std::to_string(x);
    props["3"] = std::to_string(y);
    props["20"] = std::to_string(layer);
    if (turns) props["6"] = std::to_string((props.count("6") ? std::stof(props["6"]) : 0.f) + 90.f * turns);
    std::string out = "1," + props["1"];
    for (auto const& [pk, pv] : props) if (pk != "1") out += "," + pk + "," + pv;
    return out;
}

// One line per example block: "kind mask", then "dx|dy|object" for each decoration.
inline std::string learn(std::vector<Block> const& blocks, std::vector<Item> const& decos) {
    std::set<std::pair<std::string, Pos>> all;
    for (auto const& b : blocks) all.insert({b.kind, key(b.x, b.y)});
    std::map<std::size_t, std::string> found;
    for (auto const& d : decos) {
        float best = 46.f * 46.f;
        std::size_t anchor = blocks.size();
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            float dx = d.x - blocks[i].x, dy = d.y - blocks[i].y, dist = dx*dx + dy*dy;
            if (dist < best) { best = dist; anchor = i; }
        }
        if (anchor < blocks.size())
            found[anchor] += "\t" + std::to_string(d.x - blocks[anchor].x) + "|" +
                             std::to_string(d.y - blocks[anchor].y) + "|" + d.data;
    }
    std::string out;
    std::map<std::pair<std::string, Pos>, int> index;
    int n = 0;
    for (auto const& [i, items] : found) {
        out += blocks[i].kind + " " + std::to_string(mask(all, blocks[i])) + items + "\n";
        index[{blocks[i].kind, key(blocks[i].x, blocks[i].y)}] = n++;
    }
    for (auto const& [at, a] : index) {
        auto const& [kind, pos] = at;
        int step = kind == "s" ? 30 : 60;
        auto r = index.find({kind, {pos.first + step, pos.second}});
        auto u = index.find({kind, {pos.first, pos.second + step}});
        if (r != index.end()) out += "@R " + std::to_string(a) + " " + std::to_string(r->second) + "\n";
        if (u != index.end()) out += "@U " + std::to_string(a) + " " + std::to_string(u->second) + "\n";
    }
    return out;
}

inline std::string apply(std::string const& saved, std::vector<Block> const& every,
                         std::vector<Block> const& targets, int layer, unsigned seed, int& count,
                         int density = 100, bool noRepeat = true, bool rotate = true, bool patterns = true) {
    struct Variant { std::string kind; int mask; std::string items; };
    std::vector<Variant> variants;
    std::stringstream in(saved);
    std::string line;
    std::set<std::pair<int,int>> right, above;
    while (std::getline(in, line)) {
        if (!line.empty() && line[0] == '@') {
            std::stringstream row(line.substr(2));
            int a = 0, b = 0;
            row >> a >> b;
            (line[1] == 'R' ? right : above).insert({a, b});
            continue;
        }
        auto tab = line.find('\t');
        auto space = line.find(' ');
        if (tab == std::string::npos || space > tab) continue; // skips colour lines
        variants.push_back({line.substr(0, space), std::stoi(line.substr(space+1, tab-space-1)),
                            line.substr(tab+1)});
    }
    std::set<std::pair<std::string, Pos>> all;
    for (auto const& b : every) all.insert({b.kind, key(b.x, b.y)});
    std::map<std::pair<std::string, Pos>, std::string const*> used;
    std::mt19937 rng(seed);
    std::string out;
    for (auto const& b : targets) {
        int shape = mask(all, b), best = 1 << 20;
        std::vector<std::pair<std::string const*, int>> pick; // items, quarter turns
        bool slope = b.kind[0] == 'p';
        for (auto const& v : variants) {
            if (v.kind != b.kind) continue;
            int m = v.mask;
            for (int t = 0; t < (rotate && !slope ? 4 : 1); ++t, m = turnMask(m)) {
                int cost = t ? 1 : 0; // prefer unrotated examples
                for (int bit = 0; bit < 8; ++bit)
                    if ((m ^ shape) >> bit & 1) cost += bit < 4 ? 20 : 3;
                if (cost < best) { best = cost; pick.clear(); }
                if (cost == best) pick.push_back({&v.items, t});
            }
        }
        if (pick.empty() || static_cast<int>(rng() % 100) >= density) continue;
        if (patterns) {
            // Prefer neighbours that were also neighbours in your example.
            int s = b.kind == "s" ? 30 : 60;
            auto [x, y] = key(b.x, b.y);
            auto l = used.find({b.kind, {x-s, y}}), d = used.find({b.kind, {x, y-s}});
            auto id = [&](std::string const* p) {
                for (std::size_t i = 0; i < variants.size(); ++i) if (&variants[i].items == p) return static_cast<int>(i);
                return -1;
            };
            std::vector<std::pair<std::string const*, int>> fit;
            int top = 0;
            for (auto const& c : pick) {
                int score = (l != used.end() && right.count({id(l->second), id(c.first)}) ? 1 : 0) +
                            (d != used.end() && above.count({id(d->second), id(c.first)}) ? 1 : 0);
                if (score > top) { top = score; fit.clear(); }
                if (score == top) fit.push_back(c);
            }
            pick = fit;
        }
        std::size_t index = rng() % pick.size();
        if (noRepeat) {
            int s = b.kind == "s" ? 30 : 60;
            auto [x, y] = key(b.x, b.y);
            for (std::size_t tries = 0; tries < pick.size(); ++tries) {
                auto l = used.find({b.kind, {x-s, y}}), d = used.find({b.kind, {x, y-s}});
                if ((l == used.end() || l->second != pick[index].first) &&
                    (d == used.end() || d->second != pick[index].first)) break;
                index = (index + 1) % pick.size();
            }
        }
        used[{b.kind, key(b.x, b.y)}] = pick[index].first;
        int turns = pick[index].second;
        std::stringstream items(*pick[index].first);
        std::string item;
        while (std::getline(items, item, '\t')) {
            auto a = item.find('|'), c = item.find('|', a+1);
            float dx = std::stof(item.substr(0, a)), dy = std::stof(item.substr(a+1, c-a-1));
            for (int t = 0; t < turns; ++t) { float old = dx; dx = dy; dy = -old; }
            out += place(item.substr(c+1), b.x + dx, b.y + dy, layer, turns) + ";";
            ++count;
        }
    }
    return out;
}

// Built-in styles: 0 tech, 1 hell, 2 modern. Full blocks only.
inline std::string builtin(int kind) {
    std::string out;
    auto item = [](float dx, float dy, float sx, float sy, int color, int z, int rot) {
        auto n = [](float v) { return std::to_string(v); };
        return "\t" + n(dx) + "|" + n(dy) + "|1,1,2,0,3,0,121,1,128," + n(sx) + ",129," + n(sy) +
               ",21," + std::to_string(color) + ",24," + std::to_string(z) + ",6," + std::to_string(rot);
    };
    int const main = kind == 1 ? 10 : 11, accent = kind == 1 ? 11 : 10;
    for (int m = 0; m < 16; ++m) {
        for (int v = 0; v < 3; ++v) {
            std::string line = "b " + std::to_string(m);
            float const thick = kind == 2 ? .06f : .14f;
            if (!(m & 1)) line += item(0, 13.5f, 1, thick, 10, 3, 0);
            if (!(m & 2)) line += item(13.5f, 0, thick, 1, 10, 3, 0);
            if (!(m & 4)) line += item(0, -13.5f, 1, thick, 10, 3, 0);
            if (!(m & 8)) line += item(-13.5f, 0, thick, 1, 10, 3, 0);
            if (kind == 0) line += v == 0 ? item(0, 0, .6f, .6f, main, 3, 0) + item(0, 0, .2f, .2f, accent, 5, 0)
                                 : v == 1 ? item(0, 5, .7f, .1f, accent, 3, 0) + item(0, -5, .7f, .1f, accent, 3, 0)
                                          : item(0, 0, .1f, 1, main, 3, 45);
            if (kind == 1) line += item(0, 0, .25f * (v+1), .25f * (v+1), accent, 3, 45);
            if (kind == 1 && !(m & 1) && v == 2) line += item(0, 22, .3f, .3f, main, -1, 45);
            if (kind == 2) line += item(0, 0, .75f - .15f * v, .75f - .15f * v, main, 3, 0);
            out += line + "\n";
        }
    }
    return out;
}
}
