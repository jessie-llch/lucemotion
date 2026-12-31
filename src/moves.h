// Lucemotion: how windows move. Only maths, nothing of KWin, so that it can be tested on its own (tests/moves.cpp).
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <numbers>

namespace moves
{

enum class Style { None, Zoom, Point, Genie, Rise, Fade, Unroll, Stretch, Tilt, Drop };

struct Spot { double x = 0, y = 0; };
struct Box { double x = 0, y = 0, w = 0, h = 0; };

inline double mix(double a, double b, double t) { return a + (b - a) * t; }
inline double smooth(double t) { t = std::clamp(t, 0.0, 1.0); return t * t * (3 - 2 * t); }

// One step of a spring that rests at 0. "length" is how long it feels, "bounce" how far it swings over
inline void spring(double &x, double &v, double length, double bounce, double dt)
{
    const double omega = 2 * std::numbers::pi / length;
    v += (-omega * omega * x - 2 * (1 - bounce) * omega * v) * dt;
    x += v * dt;
}

// How far parts of the window lag behind the first one, in seconds
inline double longest(Style s) { return s == Style::Unroll ? 0.10 : s == Style::Stretch ? 0.16 : 0.0; }

// How open a window is: 0 gone, 1 there. It has a place and a speed, so it can be turned round at any moment and goes on from there, like a thing with weight.
class Flight
{
public:
    Style style = Style::Zoom;
    double length = 0.4, bounce = 0.2;

    Flight() = default;
    Flight(Style s, bool opening, double length_, double bounce_) : style(s), length(length_), bounce(bounce_), m_x(opening ? 0 : 1), m_solid(opening ? 0 : 1), m_order(opening ? 0 : 1), m_opening(opening) { m_past.push_back({0, m_x}); }

    void turn(bool opening, double length_, double bounce_) { m_opening = opening; length = length_; bounce = bounce_; m_still = 0; }
    bool opening() const { return m_opening; }
    double open() const { return m_x; }
    double speed() const { return m_v; }

    void step(double seconds)
    {
        for (double left = seconds; left > 1e-9; left -= 0.001) {
            move(std::min(left, 0.001));
        }
    }

    // How open the part is that lags by so much. When closing, the last ones go first
    double open(double lag) const
    {
        const double back = mix(lag, (longest(style) - lag) * 0.5, smooth(m_order)), when = m_time - back;
        if (back <= 0 || m_past.size() < 2) return m_x;
        if (when <= m_past.front().first) return m_past.front().second;
        const auto after = std::lower_bound(m_past.begin(), m_past.end(), when, [](const auto &p, double t) { return p.first < t; });
        if (after == m_past.end() || after == m_past.begin()) return m_x;
        const auto before = std::prev(after);
        return mix(before->second, after->second, (when - before->first) / (after->first - before->first));
    }

    double solid() const { return style == Style::Genie ? 1 - smooth((1 - m_x - 0.90) / 0.10) : smooth(m_solid); }

    bool done() const { return m_still > longest(style) + 0.001; }

private:
    void move(double dt)
    {
        m_time += dt;
        if (style == Style::Genie) {       // runs evenly, its shape has its own rhythm. Only turning round takes a moment
            const double wanted = (m_opening ? 1 : -1) / length;
            m_v = m_v == 0 ? wanted : mix(wanted, m_v, std::exp(-dt / 0.035));
            m_x += m_v * dt;
            if (m_opening ? m_x >= 1 : m_x <= 0) { m_x = m_opening; m_v = 0; m_still += dt; }
        } else if (m_opening) {
            double away = m_x - 1;
            spring(away, m_v, length, bounce, dt);
            m_x = away + 1;
            m_still = std::abs(away) < 0.0008 && std::abs(m_v) < 0.02 ? m_still + dt : 0;
            m_solid = std::min(1.0, m_solid + dt / (0.36 * length));
        } else {                           // falls away, faster and faster
            m_v -= 2 / (length * length) * dt;
            m_x += m_v * dt;
            if (m_x <= 0) { m_x = 0; m_v = 0; m_still += dt; }
            if (m_x < 0.9) m_solid = std::max(0.0, m_solid - dt / (0.75 * length));
        }
        m_order = std::clamp(m_order + (m_opening ? -dt : dt) / 0.16, 0.0, 1.0);
        m_past.push_back({m_time, m_x});
        while (m_past.size() > 2 && m_past[1].first < m_time - 0.2) m_past.pop_front();
    }

    double m_x = 0, m_v = 0, m_time = 0, m_solid = 0, m_order = 0, m_still = 0;
    bool m_opening = true;
    std::deque<std::pair<double, double>> m_past;
};

// A window that leaps to another place or size: what is on screen follows, and keeps its speed when it leaps again
class Leap
{
public:
    double length = 0.38, bounce = 0.1;

    void begin(const Box &seen, const Box &real) { m_off = {seen.x - real.x, seen.y - real.y, seen.w - real.w, seen.h - real.h}; }
    Box at(const Box &real) const { return {real.x + m_off[0], real.y + m_off[1], std::max(1.0, real.w + m_off[2]), std::max(1.0, real.h + m_off[3])}; }
    void step(double seconds)
    {
        for (double left = seconds; left > 1e-9; left -= 0.001)
            for (int i = 0; i < 4; ++i) spring(m_off[i], m_v[i], length, bounce, std::min(left, 0.001));
    }
    bool done() const
    {
        for (int i = 0; i < 4; ++i) if (std::abs(m_off[i]) > 0.4 || std::abs(m_v[i]) > 12) return false;
        return true;
    }

private:
    std::array<double, 4> m_off{}, m_v{};
};

struct Stage
{
    Box window;      // where the window belongs
    Spot point;      // the pointer, or the icon it belongs to
    Box icon;        // empty without one
    Box screen{0, 0, 1920, 1080};
};

// Where a point of the window is now. u and v run from 0 to 1 over the window
inline Spot place(const Flight &f, double u, double v, const Stage &s)
{
    const Box &w = s.window;
    const double q = f.open(), cx = w.x + w.w / 2, cy = w.y + w.h / 2;
    const auto shrink = [&](double size, Spot to) {
        const double k = std::max(0.0, mix(size, 1, q));
        return Spot{mix(to.x, cx, q) + (u - 0.5) * w.w * k, mix(to.y, cy, q) + (v - 0.5) * w.h * k};
    };
    switch (f.style) {
    case Style::Zoom:
        return s.icon.w > 0 ? shrink(std::max(s.icon.w / w.w, 0.02), {s.icon.x + s.icon.w / 2, s.icon.y + s.icon.h / 2}) : shrink(0.8, {cx, cy});
    case Style::Point:
        return shrink(0.12, s.point);
    case Style::Rise:
        return shrink(0.97, {cx, cy + 70});
    case Style::Unroll: {      // from the title bar down, like a blind
        const double g = std::max(0.0, f.open(0.10 * v));
        return {w.x + w.w * (u + (u - 0.5) * 0.05 * (1 - q)), w.y + w.h * v * g - 22 * (1 - q)};
    }
    case Style::Stretch: {     // the corner nearest to the pointer lets go first
        const auto corner = [&](double a, double b) {
            const double far = std::hypot(w.x + w.w * a - s.point.x, w.y + w.h * b - s.point.y) / std::hypot(s.screen.w, s.screen.h), g = f.open(0.16 * std::min(far, 1.0));
            return Spot{w.x + w.w * mix(mix(0.5, a, 0.62), a, g), w.y + w.h * mix(mix(0.5, b, 0.62), b, g)};
        };
        const Spot a = corner(0, 0), b = corner(1, 0), c = corner(0, 1), d = corner(1, 1);
        return {mix(mix(a.x, b.x, u), mix(c.x, d.x, u), v), mix(mix(a.y, b.y, u), mix(c.y, d.y, u), v)};
    }
    case Style::Tilt: {        // stands up from the desk, hinged at its lower edge
        const double turn = 1 - q, up = (v - 1) * w.h, k = 1400 / (1400 - up * std::sin(turn) * 1.6);
        return {cx + (u - 0.5) * w.w * k, w.y + w.h + up * std::cos(turn) * k + 26 * turn};
    }
    case Style::Drop: {        // a drop that spreads out into the window
        const double x = 2 * u - 1, y = 2 * v - 1, r = std::clamp(1 - q * 1.05, 0.0, 1.0), round = smooth(r * 1.6), even = smooth(r), size = std::max(0.0, mix(0.06, 1, q));
        const double half = std::min(w.w, w.h) / 2, hx = mix(w.w / 2, half, even) * size, hy = mix(w.h / 2, half, even) * size, go = std::clamp(q, 0.0, 1.02);
        return {mix(s.point.x, cx, go) + mix(x, x * std::sqrt(1 - y * y / 2), round) * hx, mix(s.point.y, cy, go) + mix(y, y * std::sqrt(1 - x * x / 2), round) * hy};
    }
    default:
        return {w.x + w.w * u, w.y + w.h * v};
    }
}

// The window turns to cloth: first its sides bend into a funnel that ends at the icon, then it runs down the funnel. "at" is counted from the window's corner
inline Spot genie(const Flight &f, Spot at, const Stage &s)
{
    const double gone = 1 - f.open();
    const Box &w = s.window, icon = s.icon.w > 0 ? s.icon : Box{s.point.x - 24, s.point.y - 24, 48, 48};
    // The funnel opens towards the screen edge that the icon sits at
    const Spot c{icon.x + icon.w / 2, icon.y + icon.h / 2};
    const double edges[] = {c.y - s.screen.y, s.screen.y + s.screen.h - c.y, c.x - s.screen.x, s.screen.x + s.screen.w - c.x};
    const auto side = std::distance(std::begin(edges), std::min_element(std::begin(edges), std::end(edges)));     // top, bottom, left, right
    const bool upright = side < 2, flipped = side == 0 || side == 2;

    // From here on "along" runs from the far end of the window to the icon, "across" is the other direction
    const double length = upright ? w.h : w.w, breadth = upright ? w.w : w.h, x = c.x - w.x, y = c.y - w.y;
    double goal = upright ? y : x;
    goal = std::max(flipped ? length - goal : goal, length * 0.35);     // an icon beside or behind the window still gives a funnel
    const double mouth = upright ? x - icon.w * 0.4 : y - icon.h * 0.4, mouthEnd = upright ? x + icon.w * 0.4 : y + icon.h * 0.4;
    const double bend = smooth(gone / 0.42), run = std::clamp((gone - 0.16) / 0.84, 0.0, 1.0);
    const double slide = goal * run * run * (1.6 - 0.6 * run), stop = mix(std::max(length, goal), goal, smooth(gone / 0.30));
    double along = upright ? at.y : at.x;
    const double across = upright ? at.x : at.y;
    along = flipped ? length - along : along;
    along = std::min(along * mix(1.0, stop / std::max(length, stop), length > goal ? 1.0 : 0.0) + slide, stop + std::max(along - length, 0.0) * (1 - bend));
    const double funnel = bend * smooth(along / goal);     // an S-curve: straight at the window, straight at the icon
    const double low = mix(0, mouth, funnel), high = mix(breadth, mouthEnd, funnel), to = low + (high - low) * across / breadth;
    along = flipped ? length - along : along;
    return upright ? Spot{w.x + to, w.y + along} : Spot{w.x + along, w.y + to};
}

// The same for a point counted from the window's corner, which can lie outside of it: the shadow goes with the nearest edge
inline Spot carry(const Flight &f, Spot at, const Stage &s)
{
    if (f.style == Style::Genie) return genie(f, at, s);
    const double x = std::clamp(at.x, 0.0, s.window.w), y = std::clamp(at.y, 0.0, s.window.h), size = std::clamp(f.open(), 0.0, 1.0);
    const Spot p = place(f, x / s.window.w, y / s.window.h, s);
    return {p.x + (at.x - x) * size, p.y + (at.y - y) * size};
}

// Does the window bend, so that it has to be drawn as a net of small pieces?
inline bool bends(Style s) { return s == Style::Genie || s == Style::Unroll || s == Style::Stretch || s == Style::Tilt || s == Style::Drop; }

}
