// The settings of Lucemotion. The samples move with the same maths as the windows themselves (../moves.h).
// SPDX-License-Identifier: GPL-2.0-or-later
#include "../moves.h"
#include <KConfigGroup>
#include <KSharedConfig>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QQmlApplicationEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSGGeometryNode>
#include <QSGTextureMaterial>
#include <optional>
using moves::Style;

static const QHash<QString, Style> styles{{"none", Style::None}, {"zoom", Style::Zoom}, {"point", Style::Point}, {"genie", Style::Genie}, {"rise", Style::Rise}, {"fade", Style::Fade},
                                          {"unroll", Style::Unroll}, {"stretch", Style::Stretch}, {"tilt", Style::Tilt}, {"drop", Style::Drop}};

// A small window that opens, closes, goes to the dock or leaps, again and again
class Preview : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(QString move MEMBER m_move NOTIFY changed)          // open, close, minimize, resize
    Q_PROPERTY(QString style MEMBER m_style NOTIFY changed)
    Q_PROPERTY(int length MEMBER m_length NOTIFY changed)          // milliseconds
    Q_PROPERTY(int bounce MEMBER m_bounce NOTIFY changed)          // percent
    Q_PROPERTY(qreal wait MEMBER m_wait NOTIFY changed)            // seconds before the first time, so that not all move at once
    Q_PROPERTY(bool night MEMBER m_night NOTIFY changed)
public:
    explicit Preview(QQuickItem *parent = nullptr) : QQuickItem(parent) { setFlag(ItemHasContents); connect(this, &Preview::changed, this, &Preview::again); }

    Q_INVOKABLE void again() { m_time = -m_wait; m_flight.reset(); m_leap.reset(); m_old = true; m_full = false; update(); }

    Q_INVOKABLE void advance(qreal seconds)
    {
        const double dt = std::min(seconds, 0.05), before = m_time;
        m_time += dt;
        const auto at = [&](double t) { return before < t && m_time >= t; };     // once, when that moment comes
        const double length = m_length / 1000.0, bounce = m_bounce / 100.0, stay = std::max(1.6, length * 2 + 0.9);
        const Style style = styles.value(m_style, Style::None);
        if (m_move == "resize") {
            if (at(0.3) || at(0.3 + stay)) {
                const moves::Box seen = shown(); m_full = !m_full;
                if (style != Style::None) { if (!m_leap) m_leap.emplace(); m_leap->length = length; m_leap->bounce = bounce * 0.6; m_leap->begin(seen, real()); }
            }
            if (m_leap) m_leap->step(dt);
            if (m_time > 0.3 + 2 * stay) m_time = 0.3 - 1e-6;
        } else {
            const bool opens = m_move == "open", minimizes = m_move == "minimize";
            const double first = 0.3, second = first + stay, end = second + (opens ? 0.7 : stay);
            // open: comes, then fades quietly. close: is there, leaves. minimize: leaves and comes back
            const auto go = [&](Style s, bool open, double l) { if (m_flight && minimizes) m_flight->turn(open, l, bounce); else m_flight.emplace(s, open, l, bounce); };
            if (at(first)) style == Style::None ? m_flight.reset() : go(style, opens, length);
            if (at(second)) opens ? go(Style::Fade, false, 0.2) : go(minimizes ? style : Style::Fade, true, minimizes ? length : 0.25);
            if (style == Style::None && !opens) m_gone = m_time > first && m_time < second; else if (style == Style::None) m_gone = m_time < first; else m_gone = opens && m_time < first;
            if (m_flight) m_flight->step(dt);
            if (m_time > end) { m_time = 0; m_flight.reset(); }
        }
        update();
    }

Q_SIGNALS:
    void changed();

protected:
    void geometryChange(const QRectF &now, const QRectF &before) override { QQuickItem::geometryChange(now, before); m_old = true; update(); }

    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override
    {
        constexpr int n = 24;
        auto *fade = static_cast<QSGOpacityNode *>(old);
        if (width() < 20 || height() < 20) { delete old; return nullptr; }
        if (!fade) {
            fade = new QSGOpacityNode; auto *node = new QSGGeometryNode; auto *g = new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), (n + 1) * (n + 1), n * n * 6);
            g->setDrawingMode(QSGGeometry::DrawTriangles); quint16 *i = g->indexDataAsUShort();
            for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) for (int k : {0, 1, n + 1, 1, n + 2, n + 1}) *i++ = y * (n + 1) + x + k;
            node->setGeometry(g); node->setMaterial(new QSGTextureMaterial); node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial | QSGNode::OwnedByParent); fade->appendChildNode(node); m_old = true;
        }
        auto *node = static_cast<QSGGeometryNode *>(fade->firstChild()); auto *material = static_cast<QSGTextureMaterial *>(node->material());
        if (m_old) { m_texture.reset(window()->createTextureFromImage(picture(), QQuickWindow::TextureHasAlphaChannel)); m_texture->setFiltering(QSGTexture::Linear); material->setTexture(m_texture.get()); material->setFiltering(QSGTexture::Linear); m_old = false; node->markDirty(QSGNode::DirtyMaterial); }
        const moves::Box w = real(), seen = shown(); const double pad = edge(); auto *v = node->geometry()->vertexDataAsTexturedPoint2D(); const moves::Stage s = stage();
        for (int y = 0; y <= n; ++y) for (int x = 0; x <= n; ++x, ++v) {
            const double tx = double(x) / n, ty = double(y) / n, px = tx * (w.w + 2 * pad) - pad, py = ty * (w.h + 2 * pad) - pad;
            const moves::Spot p = m_flight ? moves::carry(*m_flight, {px, py}, s) : moves::Spot{seen.x + px * seen.w / w.w, seen.y + py * seen.h / w.h};
            v->set(p.x, p.y, tx, ty);
        }
        fade->setOpacity(m_flight ? m_flight->solid() : m_gone ? 0 : 1); node->markDirty(QSGNode::DirtyGeometry); return fade;
    }

private:
    bool dock() const { return m_move == "minimize" || (m_style == "genie" && m_move != "resize"); }
    double edge() const { return width() * 0.05; }
    moves::Box real() const
    {
        if (m_full) return {0, 0, width(), height()};
        const double h = std::min(height() * 0.62, width() * 0.60 / 1.5), w = h * 1.5; const bool dock = this->dock(), small = m_move == "resize";
        return {(width() - w) / 2 - (small ? width() * 0.08 : 0), (height() - h) / 2 - (dock ? height() * 0.09 : 0), w, h};
    }
    moves::Box shown() const { return m_leap ? m_leap->at(real()) : real(); }
    moves::Stage stage() const
    {
        moves::Stage s{real(), {width() * 0.18, height() * 0.88}, {}, {0, 0, width(), height()}};
        if (dock()) { const double d = height() * 0.1; s.icon = {width() / 2 - d / 2, height() * 0.935 - d / 2, d, d}; s.point = {width() / 2, height() * 0.935}; }
        return s;
    }
    QImage picture() const
    {
        const double k = window()->effectiveDevicePixelRatio() * 1.5, pad = edge();
        const double h = std::min(height() * 0.62, width() * 0.60 / 1.5), w = h * 1.5;
        QImage image(QSizeF((w + 2 * pad) * k, (h + 2 * pad) * k).toSize(), QImage::Format_ARGB32_Premultiplied); image.fill(Qt::transparent);
        QPainter p(&image); p.setRenderHint(QPainter::Antialiasing); p.scale(k, k); p.translate(pad, pad); p.setPen(Qt::NoPen);
        const double r = h * 0.055; for (int i = 12; i > 0; --i) { p.setBrush(QColor(20, 8, 30, 7)); const double g = pad * i / 13; p.drawRoundedRect(QRectF(-g, -g + pad * 0.18, w + 2 * g, h + 2 * g - pad * 0.18), r + g, r + g); }
        QPainterPath shape; shape.addRoundedRect(QRectF(0, 0, w, h), r, r); p.setClipPath(shape);
        const QColor ground(m_night ? "#2a2130" : "#fffdfd"), side(m_night ? "#372b3f" : "#f3e9ee"), ink(m_night ? "#e9dfec" : "#4b3a54"), pale(m_night ? "#5c4c66" : "#d9c9d3"), red("#d2557c");
        p.fillRect(QRectF(0, 0, w, h), ground); p.fillRect(QRectF(0, 0, w * 0.28, h), side);
        const auto bar = [&](double x, double y, double l, double t, const QColor &c) { p.setBrush(c); p.drawRoundedRect(QRectF(w * x, h * y, w * l, h * t), h * t / 2, h * t / 2); };
        bar(0.04, 0.08, 0.12, 0.045, ink); for (int i = 0; i < 4; ++i) bar(0.04, 0.24 + i * 0.12, i % 2 ? 0.14 : 0.18, 0.035, i ? pale : red);
        bar(0.34, 0.16, 0.36, 0.07, ink); bar(0.34, 0.31, 0.56, 0.035, pale); bar(0.34, 0.39, 0.50, 0.035, pale); bar(0.34, 0.47, 0.30, 0.035, pale);
        for (int i = 0; i < 3; ++i) { p.setBrush(i < 1 ? red : pale); p.drawEllipse(QPointF(w * 0.355, h * (0.63 + i * 0.11)), h * 0.026, h * 0.026); bar(0.40, 0.612 + i * 0.11, i == 1 ? 0.34 : 0.26, 0.035, ink); }
        p.setPen(QPen(ink, h * 0.011, Qt::SolidLine, Qt::RoundCap)); const double c = h * 0.022; const QPointF m(w - h * 0.085, h * 0.085); p.drawLine(m - QPointF(c, c), m + QPointF(c, c)); p.drawLine(m + QPointF(-c, c), m + QPointF(c, -c));
        return image;
    }

    QString m_move = "open", m_style = "zoom";
    int m_length = 440, m_bounce = 18;
    qreal m_wait = 0;
    double m_time = 0;
    bool m_night = false, m_old = true, m_full = false, m_gone = false;
    std::optional<moves::Flight> m_flight;
    std::optional<moves::Leap> m_leap;
    std::unique_ptr<QSGTexture> m_texture;
};

class Settings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantMap now READ now NOTIFY changed)
public:
    static inline const QVariantMap normal{{"Open", "genie"}, {"Close", "genie"}, {"Minimize", "genie"}, {"Resize", true}, {"OpenTime", 440}, {"CloseTime", 380}, {"MinimizeTime", 460}, {"ResizeTime", 380}, {"Bounce", 18}, {"Light", "auto"}};

    QVariantMap now() const
    {
        QVariantMap m; const KConfigGroup g = config()->group(QStringLiteral("Effect-lucemotion"));
        for (auto i = normal.cbegin(); i != normal.cend(); ++i) m[i.key()] = g.readEntry(i.key(), i.value());
        m["on"] = config()->group(QStringLiteral("Plugins")).readEntry("lucemotionEnabled", false);
        QFile f("/var/lib/lucemotion/state"); m["fit"] = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readLine()).trimmed() : QString();     // written by lib/fit: working, ready 6.8.4, failed 6.8.4
        m["works"] = m_works;
        m["still"] = KSharedConfig::openConfig()->group(QStringLiteral("KDE")).readEntry("AnimationDurationFactor", 1.0) < 0.01;     // animations are off in all of KDE
        return m;
    }
    Q_INVOKABLE void set(const QString &key, const QVariant &value) { write("Effect-lucemotion", key, value); call("reconfigureEffect"); Q_EMIT changed(); }
    Q_INVOKABLE void reset() { for (auto i = normal.cbegin(); i != normal.cend(); ++i) config()->group(QStringLiteral("Effect-lucemotion")).deleteEntry(i.key()); keep(); call("reconfigureEffect"); Q_EMIT changed(); }
    // Fitted only after signing in, KWin has not found it yet. If it cannot take it, KWin itself is newer than the one that runs
    Q_INVOKABLE void look()
    {
        const QVariantMap m = now();
        if (!m_looked && m["on"].toBool() && m["fit"].toString().startsWith("ready")) { m_looked = true; m_works = call("isEffectLoaded").value(0).toBool() || call("loadEffect").value(0).toBool(); }
        Q_EMIT changed();
    }
    Q_INVOKABLE void turn(bool on)
    {
        write("Plugins", "lucemotionEnabled", on); m_works = true;
        if (on) m_works = call("loadEffect").value(0).toBool() || call("isEffectLoaded").value(0).toBool();     // no: KWin itself is newer than the one that runs. It stays switched on for the next time
        else call("unloadEffect");     // it brings KDE's own effects back
        Q_EMIT changed();
    }

Q_SIGNALS:
    void changed();

private:
    static KSharedConfig::Ptr config() { return KSharedConfig::openConfig(QStringLiteral("kwinrc")); }
    static void keep()
    {
        const auto now = [](auto *c) { if constexpr (requires { c->syncNow(); }) c->syncNow(); else c->sync(); };     // the name changed in KDE Frameworks 6.33
        now(config().data());
    }
    static void write(const char *group, const QString &key, const QVariant &value) { config()->group(QString::fromLatin1(group)).writeEntry(key, value); keep(); }
    static QVariantList call(const char *what)
    {
        auto m = QDBusMessage::createMethodCall("org.kde.KWin", "/Effects", "org.kde.kwin.Effects", QString::fromLatin1(what)); m << QStringLiteral("lucemotion");
        return QDBusConnection::sessionBus().call(m, QDBus::Block, 4000).arguments();
    }
    bool m_works = true, m_looked = false;
};

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv); app.setApplicationName("lucemotion"); app.setApplicationDisplayName("Lucemotion"); app.setDesktopFileName("lucemotion"); app.setWindowIcon(QIcon::fromTheme("preferences-desktop-effects"));
    qmlRegisterType<Preview>("Lucemotion", 1, 0, "Preview");
    Settings settings; settings.look(); QQmlApplicationEngine engine; engine.setInitialProperties({{"settings", QVariant::fromValue(&settings)}}); engine.load(QUrl("qrc:/Window.qml"));
    return engine.rootObjects().isEmpty() ? 1 : app.exec();
}

#include "main.moc"
