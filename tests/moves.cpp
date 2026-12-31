// g++ -std=c++20 -O2 -Wall -Wextra -fsanitize=address,undefined -Isrc -o /tmp/moves tests/moves.cpp && /tmp/moves
// SPDX-License-Identifier: GPL-2.0-or-later
#include "moves.h"
#include <cstdio>
#include <random>
#include <string>
#include <vector>
using namespace moves;

static int wrong = 0, all = 0;
static void ok(bool good, const std::string &what) { ++all; if (!good) { ++wrong; std::printf("WRONG %s\n", what.c_str()); } }
static const std::vector<std::pair<Style, const char *>> styles{{Style::Zoom, "zoom"}, {Style::Point, "point"}, {Style::Rise, "rise"}, {Style::Fade, "fade"}, {Style::Genie, "genie"}, {Style::Unroll, "unroll"}, {Style::Stretch, "stretch"}, {Style::Tilt, "tilt"}, {Style::Drop, "drop"}};
static const Stage stage{{400, 200, 900, 600}, {120, 950}, {}, {0, 0, 1920, 1080}}, dock{{400, 200, 900, 600}, {924, 1056}, {900, 1032, 48, 48}, {0, 0, 1920, 1080}};

static std::vector<Spot> net(const Flight &f, const Stage &s) { std::vector<Spot> l; for (int i = 0; i <= 4; ++i) for (int j = 0; j <= 4; ++j) l.push_back(carry(f, {s.window.w * i / 4, s.window.h * j / 4}, s)); return l; }
static double far(const std::vector<Spot> &a, const std::vector<Spot> &b) { double m = 0; for (size_t i = 0; i < a.size(); ++i) m = std::max(m, std::hypot(a[i].x - b[i].x, a[i].y - b[i].y)); return m; }
static double until(Flight &f) { double t = 0; while (!f.done() && t < 10) { f.step(0.001); t += 0.001; } return t; }

int main()
{
    for (const auto &[style, name] : styles) for (const Stage &s : {stage, dock}) {
        const std::string n = std::string(name) + (s.icon.w ? " to the dock" : "");
        // from nothing to exactly its place, and away again
        Flight f(style, true, 0.45, 0.18); double t = until(f); const auto there = net(f, s); std::vector<Spot> home;
        for (int i = 0; i <= 4; ++i) for (int j = 0; j <= 4; ++j) home.push_back({400 + 900 * i / 4.0, 200 + 600 * j / 4.0});
        ok(t < 1.4, n + " opens in time: " + std::to_string(t)); ok(far(there, home) < 1.2, n + " ends at its place: " + std::to_string(far(there, home))); ok(f.solid() > 0.999, n + " is solid when open");
        f.turn(false, 0.26, 0); t = until(f); ok(t < 0.45, n + " closes in time: " + std::to_string(t)); ok(f.solid() < 0.08 && f.open() < 0.001, n + " is gone when closed: " + std::to_string(f.solid()));
        // turned round at any moment, both ways: no jump, and no kink that anybody could see
        for (bool first : {true, false}) for (int at = 5; at < 400; at += 7) {
            Flight g(style, first, first ? 0.45 : 0.26, first ? 0.18 : 0); g.step(at / 1000.0); if (g.done()) break;
            auto a = net(g, s); g.step(0.001); auto b = net(g, s); const double solid = g.solid();
            g.turn(!first, first ? 0.26 : 0.45, first ? 0 : 0.18); const auto same = net(g, s); g.step(0.001); auto c = net(g, s);
            std::vector<Spot> on; for (size_t i = 0; i < b.size(); ++i) on.push_back({2 * b[i].x - a[i].x, 2 * b[i].y - a[i].y});     // where it would be without the turn
            const std::string w = n + (first ? " opening" : " closing") + ", turned after " + std::to_string(at) + " ms";
            ok(far(b, same) < 1e-9, w + " jumps"); ok(solid < 0.02 || far(c, on) < (style == Style::Genie ? 4 : 1.6), w + " loses its speed: " + std::to_string(far(c, on))); ok(std::abs(g.solid() - solid) < 0.06, w + " flickers");
            t = until(g); ok(t < 1.6, w + " never ends"); if (!first) ok(far(net(g, s), home) < 1.2, w + " does not come home");
        }
        // a nervous hand
        std::mt19937 dice(7); Flight g(style, true, 0.45, 0.18); bool open = true, sane = true; double most = 0; auto before = net(g, s);
        for (int i = 0; i < 4000; ++i) {
            if (dice() % 9 == 0) { open = !open; g.turn(open, open ? 0.45 : 0.26, open ? 0.18 : 0); }
            g.step(0.004); auto now = net(g, s); most = std::max(most, far(before, now)); before = now;
            for (const Spot &p : now) sane = sane && std::isfinite(p.x) && std::isfinite(p.y) && std::abs(p.x) < 6000 && std::abs(p.y) < 6000;
            sane = sane && g.solid() >= 0 && g.solid() <= 1;
        }
        ok(sane, n + " stays sane"); ok(most < 95, n + " leaps under a nervous hand: " + std::to_string(most) + " px in 4 ms");
        // the same on every screen
        Flight slow(style, true, 0.45, 0.18), fast = slow; for (int i = 0; i < 6; ++i) slow.step(1 / 30.0); for (int i = 0; i < 48; ++i) fast.step(1 / 240.0);
        ok(far(net(slow, s), net(fast, s)) < 2.5, n + " differs between 30 and 240 pictures a second: " + std::to_string(far(net(slow, s), net(fast, s))));
    }
    const auto gap = [](const Box &a, const Box &b) { return std::max({std::abs(a.x - b.x), std::abs(a.y - b.y), std::abs(a.w - b.w), std::abs(a.h - b.h)}); };
    const Box small{400, 200, 900, 600}, full{0, 0, 1920, 1040};
    Leap l; l.begin(small, full); l.step(0.08); const Box a = l.at(full); l.step(0.001); const Box b = l.at(full); l.begin(b, small); ok(gap(l.at(small), b) < 1e-9, "a leap that turns round jumps");
    l.step(0.001); const Box c = l.at(small); ok(gap(c, {2 * b.x - a.x, 2 * b.y - a.y, 2 * b.w - a.w, 2 * b.h - a.h}) < 1.6, "a leap that turns round loses its speed");
    double t = 0; while (!l.done() && t < 5) { l.step(0.001); t += 0.001; } ok(t < 1.2 && gap(l.at(small), small) < 0.5, "a leap comes home: " + std::to_string(t));
    std::printf("%d checks, %d wrong\n", all, wrong); return wrong > 0;
}
