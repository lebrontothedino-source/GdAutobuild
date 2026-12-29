#pragma once
// Level and decoration generation. No Geode dependencies, so it can be tested alone.
#include <algorithm>
#include <cctype>
#include <cmath>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace gen {
constexpr int BUILD_LAYER = 50, DECO_LAYER = 51, RED = 10, DARK = 11;
inline char const* DIFFICULTIES[7] = {"Easy","Normal","Hard","Harder","Insane","Demon","Extreme"};
inline char const* DECOS[20] = {"edges","sides","cores","dots","towers","ruins","river","debris","stars","chains",
    "pillars","girders","windows","crystals","rain","speedlines","rings","arches","fog","embers"};

struct Out {
    std::string data;
    int count = 0;
    void raw(std::string const& s) { data += s + ";"; ++count; }
    void obj(int id, float x, float y, std::string const& extra = "") {
        raw("1," + std::to_string(id) + ",2," + std::to_string(x) + ",3," + std::to_string(y) +
            ",20," + std::to_string(BUILD_LAYER) + extra);
    }
    void deco(float x, float y, float sx, float sy, int color, int z, int rot = 0) {
        raw("1,1,2," + std::to_string(x) + ",3," + std::to_string(y) + ",20," + std::to_string(DECO_LAYER) +
            ",121,1,128," + std::to_string(sx) + ",129," + std::to_string(sy) + ",21," + std::to_string(color) +
            ",24," + std::to_string(z) + ",6," + std::to_string(rot));
    }
};

inline std::string lower(std::string s) {
    for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
inline bool has(std::string const& p, char const* w) { return p.find(w) != std::string::npos; }

// Picks decoration types from the prompt: names, "all", or a theme. Otherwise six by seed.
inline std::vector<int> pickDecos(std::string prompt, unsigned seed) {
    prompt = lower(prompt);
    std::set<int> s;
    if (has(prompt, "all deco")) for (int i = 0; i < 20; ++i) s.insert(i);
    for (int i = 0; i < 20; ++i) if (has(prompt, DECOS[i])) s.insert(i);
    auto theme = [&](std::initializer_list<char const*> words, std::initializer_list<int> ids) {
        for (auto w : words) if (has(prompt, w)) s.insert(ids);
    };
    theme({"hell","crimson","blood","grief"}, {0,2,6,9,19});
    theme({"space","galaxy","night"}, {0,3,8,16,13});
    theme({"industrial","factory"}, {0,10,11,12,4});
    theme({"ruin","ancient"}, {1,5,7,17,18});
    theme({"storm","speed"}, {0,14,15,18});
    if (s.empty()) {
        std::mt19937 rng(seed);
        s.insert(0);
        while (s.size() < 6) s.insert(static_cast<int>(rng() % 20));
    }
    return {s.begin(), s.end()};
}

inline void decorate(Out& out, std::set<std::pair<int,int>> const& blocks, float start, float end,
                     std::vector<int> const& types, unsigned seed) {
    for (int t : types) {
        std::mt19937 rng(seed * 31 + t);
        auto r = [&](int n) { return static_cast<float>(rng() % n); };
        int n = 0;
        for (auto [bx, by] : blocks) {
            float x = bx, y = by;
            bool top = !blocks.count({bx, by + 30}), bottom = !blocks.count({bx, by - 30});
            ++n;
            if (t == 0) { if (top) out.deco(x, y+13.5f, 1, .1f, RED, 3); if (bottom) out.deco(x, y-13.5f, 1, .1f, RED, 3); }
            if (t == 1 && n % 2 == 0) { out.deco(x-13.5f, y, .1f, 1, RED, 3); out.deco(x+13.5f, y, .1f, 1, RED, 3); }
            if (t == 2) out.deco(x, y, .5f, .5f, DARK, 3);
            if (t == 3) out.deco(x, y, .15f, .15f, RED, 5, 45);
            if (t == 9 && bottom && n % 7 == 0) for (int i = 1; i <= 3; ++i) out.deco(x, y - 12.f - i*9, .12f, .25f, DARK, -1, i % 2 ? 20 : -20);
            if (t == 10 && bottom && n % 9 == 0 && y > 45) out.deco(x, (y-15)/2, .35f, (y-15)/30, DARK, -3);
            if (t == 11 && n % 5 == 0) { out.deco(x, y, .08f, 1.3f, RED, 5, 45); out.deco(x, y, .08f, 1.3f, RED, 5, -45); }
            if (t == 12 && n % 4 == 0) out.deco(x, y, .25f, .4f, RED, 5);
            if (t == 13 && top && n % 6 == 0) { out.deco(x, y+22, .45f, .45f, RED, -1, 45); out.deco(x+10, y+18, .25f, .25f, DARK, 1, 45); }
        }
        for (float x = start; x < end; x += 30) {
            int i = static_cast<int>((x - start) / 30);
            if (t == 4 && i % 8 == 0) { float h = 3 + r(6); out.deco(x, h*15, 1.5f, h, DARK, -3); }
            if (t == 5 && i % 11 == 0) for (int k = 0; k < 5; ++k) out.deco(x + r(30) - 15, 15.f + k*28, 1.8f - k*.25f, .8f, DARK, -3, static_cast<int>(r(17)) - 8);
            if (t == 6) { float w = std::sin(x/90) * 5; out.deco(x, 8+w, 1.05f, .5f, RED, -1); out.deco(x, 18+w, .6f, .08f, RED, 1); }
            if (t == 7 && i % 3 == 0) out.deco(x, 60 + r(240), .2f + r(3)*.15f, .2f, DARK, -3, static_cast<int>(r(90)));
            if (t == 8 && i % 2 == 0) out.deco(x + r(30), 120 + r(220), .08f, .08f, RED, -3, 45);
            if (t == 14 && i % 2 == 0) out.deco(x + r(30), 40 + r(260), .04f, .8f, RED, -3, 20);
            if (t == 15 && i % 5 == 0) out.deco(x, 40 + r(260), 3, .05f, RED, -3);
            if (t == 16 && i % 20 == 0) for (int a = 0; a < 360; a += 30) out.deco(x + 70*std::cos(a*.01745f), 190 + 70*std::sin(a*.01745f), .15f, 1.1f, RED, -3, -a);
            if (t == 17 && i % 14 == 0) { out.deco(x-60, 75, .5f, 5, DARK, -3); out.deco(x+60, 75, .5f, 5, DARK, -3); out.deco(x, 160, 4.5f, .5f, DARK, -3); }
            if (t == 18 && i % 4 == 0) out.deco(x, 40 + std::sin(x/200)*20, 4.5f, .7f, DARK, -1);
            if (t == 19 && i % 2 == 0) out.deco(x + r(30), 25 + r(120), .12f, .12f, RED, 1, static_cast<int>(r(90)));
        }
    }
}

// Builds cube, ship, UFO and wave sections. Flying sections start and end at the ground.
inline void level(Out& out, std::set<std::pair<int,int>>& blocks, std::string prompt, int difficulty,
                  float start, unsigned seed) {
    prompt = lower(prompt);
    difficulty = std::clamp(difficulty, 0, 6);
    std::mt19937 rng(seed);
    std::vector<int> modes;
    if (has(prompt, "cube")) modes.push_back(12);
    if (has(prompt, "ship")) modes.push_back(13);
    if (has(prompt, "ufo")) modes.push_back(111);
    if (has(prompt, "wave")) modes.push_back(660);
    if (modes.empty()) modes = {12, 13, 660, 12, 111};
    int total = has(prompt, "xl") ? 2400 : has(prompt, "long") ? 1500 : has(prompt, "short") ? 400 : 900;
    int const speeds[7] = {201,201,201,202,202,203,203};
    float const stretch = speeds[difficulty] == 201 ? 1.f : speeds[difficulty] == 202 ? 1.29f : 1.56f;
    auto block = [&](float x, float y) {
        out.obj(1, x, y);
        blocks.insert({static_cast<int>(std::lround(x)), static_cast<int>(std::lround(y))});
    };
    float x = start + 15;
    out.obj(speeds[difficulty], x, 45);
    x += 300;
    int const section = 120;
    for (int s = 0; s * section < total; ++s) {
        int mode = modes[s % modes.size()];
        out.obj(mode, x, 45);
        x += 240;
        if (mode == 12) {
            float const stop = x + section * 30.f;
            auto spike = [&](int col, float y) { out.obj(8, x + col*30, y); };
            auto wall = [&](int col, int high) { for (int h = 0; h < high; ++h) block(x + col*30, 15.f + h*30); };
            int last = -1;
            while (x < stop) {
                // Easy uses spikes and platforms; higher levels add stairs, then pads.
                int kinds = difficulty < 1 ? 2 : difficulty < 2 ? 3 : 4;
                int kind = static_cast<int>(rng() % kinds);
                if (kind == last) kind = (kind + 1) % kinds;
                last = kind;
                int width = 0;
                if (kind == 0) {
                    width = 1 + static_cast<int>(rng() % (difficulty < 2 ? 1 : difficulty < 5 ? 2 : 3));
                    for (int i = 0; i < width; ++i) spike(i, 15);
                } else if (kind == 1) {
                    width = 4 + static_cast<int>(rng() % 4);
                    for (int i = 0; i < width; ++i) wall(i, 1);
                    if (difficulty >= 3 && width >= 6) spike(width - 2, 45);
                } else if (kind == 2) {
                    int steps = difficulty < 3 ? 2 : 3;
                    width = steps * 4;
                    for (int i = 0; i < width; ++i) wall(i, 1 + i / 4);
                } else {
                    out.obj(35, x, 3); // yellow pad over a spike run
                    for (int i = 2; i <= 4; ++i) spike(i, 15);
                    width = 6;
                }
                int space = std::max(4, 9 - difficulty) + static_cast<int>(rng() % 3);
                x += (width + std::ceil(space * stretch)) * 30;
            }
        } else {
            // Half of the opening, in units.
            float half = (mode == 660 ? 75.f : 90.f) - difficulty * (mode == 660 ? 7.5f : 7.f);
            if (mode == 111) half += 15;
            float y = half, target = half;
            int hold = 6;
            for (int i = 0; i < section; ++i, x += 30) {
                float before = y;
                float step = mode == 660 ? 30.f : 7.5f;
                if (i > section - 14) target = half;
                else if (--hold <= 0) {
                    target = half + rng() % static_cast<int>(270 - 2*half);
                    hold = mode == 660 ? 3 + rng() % 4 : 12 + rng() % 8;
                }
                if (mode == 660 && std::fabs(target - y) < 30 && i < section - 14) hold = 0;
                if (y < target) y = std::min(y + step, target);
                else y = std::max(y - step, target);
                float top = std::ceil((std::max(y, before) + half) / 30) * 30;
                float bottom = std::floor((std::min(y, before) - half) / 30) * 30;
                block(x, top + 15);
                if (bottom >= 30) {
                    block(x, bottom - 15);
                    if (difficulty >= 4 && i % 6 == 3) out.obj(39, x, bottom + 6);
                }
            }
        }
        // Back to cube for a short rest before the next section.
        out.obj(12, x + 30, 45);
        x += 300;
    }
}
}
