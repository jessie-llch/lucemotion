// Lucemotion: opening, closing, minimizing and resizing of windows.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "moves.h"
#include "effect/effecthandler.h"
#include "effect/effectwindow.h"
#include "effect/offscreeneffect.h"
#include <chrono>
#include <optional>

namespace KWin
{

struct Motion
{
    std::optional<moves::Flight> flight;     // opens, closes, comes from the icon or goes there
    std::optional<moves::Leap> leap;         // or leaps to another size
    QPointF point;                           // where it comes from or goes to: the pointer or the middle of the icon, as it was when it began
    QRectF icon;                             // empty for a movement that has nothing to do with the taskbar
    std::optional<std::chrono::milliseconds> last;
    std::chrono::steady_clock::time_point seen = std::chrono::steady_clock::now();     // when it was drawn last
    int frames = 0;                          // how many pictures were drawn, and in how many seconds
    qreal shown = 0;
    EffectWindowDeletedRef deleted;
    EffectWindowVisibleRef visible;
};

class LucemotionEffect : public OffscreenEffect
{
    Q_OBJECT
public:
    LucemotionEffect();
    ~LucemotionEffect() override;
    static bool supported();
    void reconfigure(ReconfigureFlags) override;
    // KWin 6.8 no longer hands the time over. Of each pair one overrides KWin's, and the other is never called; so there is no "override" here
    void prePaintScreen(ScreenPrePaintData &data, std::chrono::milliseconds presentTime);
    void prePaintScreen(ScreenPrePaintData &data);
    void prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data, std::chrono::milliseconds presentTime);
    void prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data);
    void postPaintScreen() override;
    bool isActive() const override { return !m_motions.empty(); }
    int requestedEffectChainPosition() const override { return 50; }

protected:
    void apply(EffectWindow *w, int mask, WindowPaintData &data, WindowQuadList &quads) override;

private:
    void move(EffectWindow *w, WindowPrePaintData &data, std::chrono::milliseconds presentTime);
    void watch(EffectWindow *w);
    void opened(EffectWindow *w);
    void closed(EffectWindow *w);
    void minimized(EffectWindow *w);
    void resized(EffectWindow *w, const QRectF &before);
    Motion &fly(EffectWindow *w, moves::Style style, bool opening, qreal length, bool toIcon);
    void start(EffectWindow *w);
    void finish(EffectWindow *w);
    void makeRoom();
    void judge(const EffectWindow *w, const Motion &m);
    bool light() const { return m_light == Light::On || (m_light == Light::Auto && m_slow); }
    moves::Style fitting(moves::Style s) const;
    QRectF iconOf(const EffectWindow *w) const;
    moves::Stage stage(const EffectWindow *w, const Motion &m) const;
    QRectF reach(const EffectWindow *w, const Motion &m) const;
    bool ours(const EffectWindow *w) const;

    enum class Light { Auto, On, Off };
    std::unordered_map<EffectWindow *, Motion> m_motions;
    moves::Style m_open, m_close, m_minimize;
    bool m_resize = true;
    qreal m_openTime, m_closeTime, m_minimizeTime, m_resizeTime, m_bounce;
    Light m_light = Light::Auto;
    bool m_slow = false;                     // seen on this computer
    QStringList m_aside;                     // effects of KDE that made room
    QList<qreal> m_gaps;
};

}
