// SPDX-License-Identifier: GPL-2.0-or-later
#include "effect.h"
#include "lucemotion.h"
#include "opengl/eglcontext.h"
#include "opengl/glplatform.h"
#include "scene/scene.h"
#include <QTimer>

namespace KWin
{

using moves::Style;
static moves::Box box(const QRectF &r) { return {r.x(), r.y(), r.width(), r.height()}; }

static Style style(const QString &name, Style fallback)
{
    static const QHash<QString, Style> names{{"none", Style::None}, {"zoom", Style::Zoom}, {"point", Style::Point}, {"genie", Style::Genie}, {"rise", Style::Rise}, {"fade", Style::Fade},
                                             {"unroll", Style::Unroll}, {"stretch", Style::Stretch}, {"tilt", Style::Tilt}, {"drop", Style::Drop}};
    return names.value(name.toLower(), fallback);
}

LucemotionEffect::LucemotionEffect()
{
    LucemotionConfig::instance(effects->config());
    m_slow = effects->openglContext() && effects->openglContext()->glPlatform()->driver() == Driver_Llvmpipe;
    reconfigure(ReconfigureAll);
    connect(effects, &EffectsHandler::windowAdded, this, [this](EffectWindow *w) { watch(w); opened(w); });
    connect(effects, &EffectsHandler::windowClosed, this, &LucemotionEffect::closed);
    connect(effects, &EffectsHandler::windowDeleted, this, [this](EffectWindow *w) { m_motions.extract(w); });
    for (EffectWindow *w : effects->stackingOrder()) {
        watch(w);
    }
    setVertexSnappingMode(RenderGeometry::VertexSnappingMode::None);
}

bool LucemotionEffect::supported() { return OffscreenEffect::supported(); }

void LucemotionEffect::reconfigure(ReconfigureFlags)
{
    LucemotionConfig::self()->read();
    m_open = style(LucemotionConfig::open(), Style::Genie);
    m_close = style(LucemotionConfig::close(), Style::Genie);
    m_minimize = style(LucemotionConfig::minimize(), Style::Genie);
    m_resize = LucemotionConfig::resize();
    const auto seconds = [](int ms) { return ms / 1000.0 * effects->animationTimeFactor(); };     // with the speed set in KDE
    m_openTime = seconds(LucemotionConfig::openTime());
    m_closeTime = seconds(LucemotionConfig::closeTime());
    m_minimizeTime = seconds(LucemotionConfig::minimizeTime());
    m_resizeTime = seconds(LucemotionConfig::resizeTime());
    m_bounce = LucemotionConfig::bounce() / 100.0;
    const QString light = LucemotionConfig::light().toLower();
    QTimer::singleShot(400, this, &LucemotionEffect::makeRoom);     // KWin loads its effects one after another
    m_light = light == "on" ? Light::On : light == "off" ? Light::Off : Light::Auto;
}

// KDE's own effects for the same moments step aside while this one runs. Nothing is written to anybody's settings: when this one goes, they come back
static void bringBack(const QString &name)
{
    if (!effects->config()->group(QStringLiteral("Plugins")).readEntry(name + QStringLiteral("Enabled"), true)) {
        return;     // switched off in the meantime
    }
    QMetaObject::invokeMethod(effects, "loadEffect", Qt::QueuedConnection, Q_ARG(QString, name));     // later, and without a line of ours: this effect may be gone by then
}

LucemotionEffect::~LucemotionEffect()
{
    // Letting go of the last hold on a closed window makes KWin report it as deleted at once, and that must not find this map half gone. Hence also "extract" elsewhere
    const auto last = std::exchange(m_motions, {});
    for (const QString &name : std::as_const(m_aside)) {
        bringBack(name);
    }
}

void LucemotionEffect::makeRoom()
{
    QStringList names;
    if (m_open != Style::None || m_close != Style::None) names << "scale" << "fade" << "glide";
    if (m_minimize != Style::None) names << "squash" << "magiclamp";
    if (m_resize) names << "maximize" << "fullscreen";
    for (const QString &name : std::as_const(names)) {
        if (effects->isEffectLoaded(name)) {
            effects->unloadEffect(name);
            if (!m_aside.contains(name)) {
                m_aside << name;
            }
        }
    }
    m_aside.removeIf([&](const QString &name) {
        if (names.contains(name)) {
            return false;
        }
        bringBack(name);     // no longer wanted from us
        return true;
    });
}

// Light: one flat movement instead of a net, and only the part of the screen that moves is drawn again
Style LucemotionEffect::fitting(Style s) const { return light() && moves::bends(s) ? Style::Zoom : s; }

void LucemotionEffect::watch(EffectWindow *w)
{
    connect(w, &EffectWindow::minimizedChanged, this, [this, w] { minimized(w); });
    connect(w, &EffectWindow::windowFrameGeometryChanged, this, [this](EffectWindow *w, const QRectF &before) { resized(w, before); });
}

bool LucemotionEffect::ours(const EffectWindow *w) const
{
    return !effects->activeFullScreenEffect() && (w->isNormalWindow() || w->isDialog()) && !w->isPopupWindow() && !w->isLockScreen() && !w->isOutline() && !w->isSkipSwitcher() && w->width() > 60
        && w->height() > 40;
}

// A new flight, or the one that is under way, turned round: that one keeps its style, its place and its speed
Motion &LucemotionEffect::fly(EffectWindow *w, Style style, bool opening, qreal length, bool toIcon)
{
    Motion &m = m_motions[w];
    if (m.flight) {
        m.flight->turn(opening, length, m_bounce);
    } else {
        m.leap.reset();
        m.flight.emplace(fitting(style), opening, length, m_bounce);
        m.icon = toIcon || style == Style::Genie ? iconOf(w) : QRectF();
        m.point = m.icon.isEmpty() ? cursorPos() : m.icon.center();
        m.last.reset();
        m.frames = 0;
        m.shown = 0;
    }
    return m;
}

void LucemotionEffect::start(EffectWindow *w)
{
    redirect(w);
    effects->addRepaintFull();
    QTimer::singleShot(0, this, &LucemotionEffect::makeRoom);     // if one of KDE's came later than expected
}

void LucemotionEffect::finish(EffectWindow *w)
{
    if (const auto motion = m_motions.extract(w)) {     // lives until the end of this block, and with it the window
        unredirect(w);
        effects->addRepaintFull();
    }
}

void LucemotionEffect::opened(EffectWindow *w)
{
    if (m_open == Style::None || m_openTime < 0.01 || !ours(w) || w->isMinimized() || !w->isOnCurrentDesktop()) {
        return;
    }
    w->setData(WindowAddedGrabRole, QVariant::fromValue(static_cast<void *>(this)));
    fly(w, m_open, true, m_openTime, false);
    start(w);
}

void LucemotionEffect::closed(EffectWindow *w)
{
    if (m_close == Style::None || m_closeTime < 0.01 || !ours(w) || w->isMinimized() || !w->isOnCurrentDesktop() || w->skipsCloseAnimation()) {
        finish(w);
        return;
    }
    w->setData(WindowClosedGrabRole, QVariant::fromValue(static_cast<void *>(this)));
    fly(w, m_close, false, m_closeTime, false).deleted = EffectWindowDeletedRef(w);
    start(w);
}

void LucemotionEffect::minimized(EffectWindow *w)
{
    if (m_minimize == Style::None || m_minimizeTime < 0.01 || !ours(w)) {
        finish(w);
        return;
    }
    fly(w, m_minimize, !w->isMinimized(), m_minimizeTime, true).visible = EffectWindowVisibleRef(w, EffectWindow::PAINT_DISABLED_BY_MINIMIZE);
    start(w);
}

void LucemotionEffect::resized(EffectWindow *w, const QRectF &before)
{
    const QRectF now = w->frameGeometry();
    const auto it = m_motions.find(w);
    const bool leaping = it != m_motions.end() && it->second.leap;
    // Only leaps: maximize, tile, full screen. Not a hand on the edge, and not an app growing by a line of text
    if (!m_resize || m_resizeTime < 0.01 || !ours(w) || w->isDeleted() || w->isMinimized() || !w->isOnCurrentDesktop() || w->isUserMove() || w->isUserResize() || before.isEmpty()
        || std::max(std::abs(now.width() - before.width()), std::abs(now.height() - before.height())) < 90 || (it != m_motions.end() && !leaping)) {
        return;
    }
    Motion &m = m_motions[w];
    const moves::Box seen = leaping ? m.leap->at(box(before)) : box(before);
    if (!leaping) {
        m.leap.emplace();
    }
    m.leap->length = m_resizeTime;
    m.leap->bounce = m_bounce * 0.6;
    m.leap->begin(seen, box(now));
    start(w);
}

// The window's icon in the taskbar. A window that has just come has none yet: then it is where the pointer is, if that is at a taskbar, or else the middle of the lower edge
QRectF LucemotionEffect::iconOf(const EffectWindow *w) const
{
    if (const QRectF icon = w->iconGeometry(); icon.isValid()) {
        return icon;
    }
    const QRectF all = effects->clientArea(ScreenArea, w), real = w->frameGeometry();
    const QPointF pointer = cursorPos(), low(all.center().x(), all.bottom() - 24);
    const bool taskbar = all.contains(pointer) && !all.adjusted(80, 80, -80, -80).contains(pointer) && !real.contains(pointer);
    return QRectF((taskbar ? pointer : low) - QPointF(24, 24), QSizeF(48, 48));
}

moves::Stage LucemotionEffect::stage(const EffectWindow *w, const Motion &m) const
{
    return {box(w->frameGeometry()), {m.point.x(), m.point.y()}, m.icon.isEmpty() ? moves::Box{} : box(m.icon), box(effects->clientArea(ScreenArea, w))};
}

// Handed on in the way this version of KWin wants it. One that wants it in a third way is not known here: then this must not build, and KDE uses its own animations
using Time = std::chrono::milliseconds;
constexpr bool known = std::is_same_v<decltype(&Effect::prePaintScreen), void (Effect::*)(ScreenPrePaintData &, Time)> && std::is_same_v<decltype(&Effect::prePaintWindow), void (Effect::*)(RenderView *, EffectWindow *, WindowPrePaintData &, Time)>;
constexpr bool knownToo = std::is_same_v<decltype(&Effect::prePaintScreen), void (Effect::*)(ScreenPrePaintData &)> && std::is_same_v<decltype(&Effect::prePaintWindow), void (Effect::*)(RenderView *, EffectWindow *, WindowPrePaintData &)>;
template<typename View> constexpr bool tellsTime = requires(const View *view) { std::chrono::duration_cast<Time>(view->nextPresentationTimestamp()); };
static_assert(known || (knownToo && tellsTime<RenderView>), "This version of KWin paints in a way that Lucemotion does not know yet");

template<typename Handler, typename... Known> static void passOn(Handler *to, ScreenPrePaintData &data, Known... time)
{
    if constexpr (requires { to->prePaintScreen(data, time...); }) to->prePaintScreen(data, time...);
}
template<typename Handler, typename... Known> static void passOn(Handler *to, RenderView *view, EffectWindow *w, WindowPrePaintData &data, Known... time)
{
    if constexpr (requires { to->prePaintWindow(view, w, data, time...); }) to->prePaintWindow(view, w, data, time...);
}
template<typename View> static std::chrono::milliseconds timeOf(const View *view)
{
    if constexpr (requires { view->nextPresentationTimestamp(); }) return std::chrono::duration_cast<std::chrono::milliseconds>(view->nextPresentationTimestamp());
    else return {};
}

void LucemotionEffect::prePaintScreen(ScreenPrePaintData &data, std::chrono::milliseconds presentTime)
{
    data.mask |= light() ? 0 : PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS;
    passOn(effects, data, presentTime);
}

void LucemotionEffect::prePaintScreen(ScreenPrePaintData &data)
{
    data.mask |= light() ? 0 : PAINT_SCREEN_WITH_TRANSFORMED_WINDOWS;
    passOn(effects, data);
}

void LucemotionEffect::prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data, std::chrono::milliseconds presentTime)
{
    move(w, data, presentTime);
    passOn(effects, view, w, data, presentTime);
}

void LucemotionEffect::prePaintWindow(RenderView *view, EffectWindow *w, WindowPrePaintData &data)
{
    move(w, data, timeOf(view));
    passOn(effects, view, w, data);
}

void LucemotionEffect::move(EffectWindow *w, WindowPrePaintData &data, std::chrono::milliseconds presentTime)
{
    const auto it = m_motions.find(w);
    if (it == m_motions.end()) {
        return;
    }
    Motion &m = it->second;
    if (m.last && presentTime > *m.last) {
        // A window is often busy in its first frames; never skip more than three frames of motion
        const qreal gap = (presentTime - *m.last).count() / 1000.0, step = std::min(gap, 0.05);
        m.flight ? m.flight->step(step) : m.leap->step(step);
        if (++m.frames > 2) {     // the first pictures of a window say more about the app than about the graphics
            m.shown += gap;
        }
    }
    m.last = presentTime;
    m.seen = std::chrono::steady_clock::now();
    data.setTransformed();
}

void LucemotionEffect::apply(EffectWindow *w, int, WindowPaintData &data, WindowQuadList &quads)
{
    const auto it = m_motions.find(w);
    if (it == m_motions.end()) {
        return;
    }
    const Motion &m = it->second;
    const QRectF real = w->frameGeometry();
    if (m.leap) {
        const moves::Box seen = m.leap->at(box(real));
        for (WindowQuad &quad : quads) {
            for (int i = 0; i < 4; ++i) {
                quad[i].move(seen.x - real.x() + quad[i].x() * seen.w / real.width(), seen.y - real.y() + quad[i].y() * seen.h / real.height());
            }
        }
        return;
    }
    data.multiplyOpacity(m.flight->solid());
    if (moves::bends(m.flight->style)) {
        quads = quads.makeGrid(20);
    }
    const moves::Stage s = stage(w, m);
    for (WindowQuad &quad : quads) {
        for (int i = 0; i < 4; ++i) {
            const moves::Spot p = moves::carry(*m.flight, {quad[i].x(), quad[i].y()}, s);
            quad[i].move(p.x - real.x(), p.y - real.y());
        }
    }
}

// Everything a motion can touch
QRectF LucemotionEffect::reach(const EffectWindow *w, const Motion &m) const
{
    QRectF all = w->expandedGeometry();
    if (m.leap) {
        const moves::Box b = m.leap->at(box(w->frameGeometry()));
        return all.united(QRectF(b.x, b.y, b.w, b.h)).adjusted(-90, -90, 90, 90);
    }
    const moves::Stage s = stage(w, m);
    if (!m.icon.isEmpty() || m.flight->style == Style::Point || m.flight->style == Style::Drop) {
        all = all.united(QRectF(s.point.x - 40, s.point.y - 40, 80, 80));
    }
    return all.adjusted(-90, -90, 90, 90);
}

// A graphics card can be too weak as well. When twelve motions in a row stayed below 30 pictures a second (or half of what the screen shows), it goes on in the light way
void LucemotionEffect::judge(const EffectWindow *w, const Motion &m)
{
    if (m_light != Light::Auto || m_slow || m.frames < 5) {
        return;
    }
    m_gaps.append(m.shown / (m.frames - 2));
    if (m_gaps.size() < 12) {
        return;
    }
    std::ranges::sort(m_gaps);
    const qreal middle = m_gaps[m_gaps.size() / 2], screen = w->screen() ? 1000.0 / std::max<qreal>(w->screen()->refreshRate(), 20000) : 0.0167;
    m_gaps.clear();
    m_slow = middle > std::max(0.034, screen * 2.2);
}

void LucemotionEffect::postPaintScreen()
{
    std::vector<EffectWindow *> done;
    for (const auto &[w, m] : m_motions) {
        if (light()) {
            effects->addRepaint(reach(w, m));
        }
        // Not drawn any more, because the desktop has changed or the screen is locked: it would never end, and the screen would be drawn again and again
        const bool lost = std::chrono::steady_clock::now() - m.seen > std::chrono::milliseconds(300);
        if (lost || (m.flight ? m.flight->done() : m.leap->done())) {
            done.push_back(w);
        }
    }
    for (EffectWindow *w : done) {
        w->setData(WindowAddedGrabRole, QVariant());
        judge(w, m_motions.find(w)->second);
        finish(w);
    }
    if (!light() && !m_motions.empty()) {
        effects->addRepaintFull();
    }
    effects->postPaintScreen();
}

}

#include "moc_effect.cpp"
