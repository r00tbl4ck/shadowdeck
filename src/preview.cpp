#include "preview.h"
#include "theme.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QtMath>

// ---------------------------------------------------------------- AccentStrip

AccentStrip::AccentStrip(QWidget *parent) : QWidget(parent) {
    setFixedHeight(3);
    m_clock.start();
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, [this] { update(); });
}

void AccentStrip::paintEvent(QPaintEvent *) {
    QPainter pr(this);
    QLinearGradient g(0, 0, width(), 0);
    g.setColorAt(0, QColor("#22e07a"));
    g.setColorAt(0.35, QColor(34, 224, 122, 90));
    g.setColorAt(1, QColor(34, 224, 122, 0));
    pr.fillRect(rect(), g);
}

// ---------------------------------------------------------------- AmbientFrame

AmbientFrame::AmbientFrame(QWidget *parent) : QWidget(parent) {}

void AmbientFrame::setGlow(const QColor &c) {
    Q_UNUSED(c)  // calm theme: the background no longer follows the device colour
}

void AmbientFrame::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(), QColor("#0a0a0b"));  // flat: nothing behind the text
}

// ---------------------------------------------------------------- DevicePreview

DevicePreview::DevicePreview(QWidget *parent) : QWidget(parent) {
    m_clock.start();
    m_timer.setInterval(33);
    connect(&m_timer, &QTimer::timeout, this, &DevicePreview::tick);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    setFixedHeight(250);
}

void DevicePreview::showEvent(QShowEvent *) { m_timer.start(); }

void DevicePreview::setDevice(const QString &type, int rows, int cols) {
    m_type = type;
    m_rows = rows;
    m_cols = cols;
    m_keys.clear();
    if (type == "keyboard" && rows > 0)
        m_keys = (rows == 6 && cols == 22) ? blackWidowLayout() : gridLayoutFor(rows, cols);
    m_totalW = m_totalH = 1;
    for (const KeyDef &k : m_keys) {
        m_totalW = qMax(m_totalW, k.x + k.w);
        m_totalH = qMax(m_totalH, k.y + k.h);
    }
    m_ripples.clear();
    update();
}

void DevicePreview::setState(const LightSettings &s) {
    m_zone = {s.effect, s.color, s.color2};
    m_zones = s.zones;
    m_speed = s.speed;
    m_brightness = s.brightness;
    m_custom = s.keys;
    update();
}

void DevicePreview::tick() {
    const qreal t = m_clock.elapsed() / 1000.0;
    const QString &e = m_zone.effect;
    const bool rip = e == "ripple" || e == "ripple_random";
    if ((e == "reactive" || rip) && t > m_nextRipple) {
        const qreal hue = QRandomGenerator::global()->generateDouble();
        if (!m_keys.isEmpty()) {
            const KeyDef &k = m_keys[QRandomGenerator::global()->bounded(m_keys.size())];
            m_ripples.append({k.row, k.col, t, hue});
        } else {
            m_ripples.append({0, 0, t, hue});
        }
        const qreal gap = e == "reactive" ? 0.25 + 0.5 * QRandomGenerator::global()->generateDouble() : 0.9 + 0.6 * QRandomGenerator::global()->generateDouble();
        m_nextRipple = t + gap;
    }
    while (!m_ripples.isEmpty() && t - m_ripples.first().t0 > 1.8)
        m_ripples.removeFirst();
    if (++m_frame % 3 == 0)
        emit ambient(colorAt(m_totalW * 0.5, m_totalH * 0.5, m_rows / 2, m_cols / 2));
    update();
}

QColor DevicePreview::colorFor(const ZoneLight &z, qreal x, qreal y, int row, int col) const {
    const QString &m_effect = z.effect;
    const QColor &m_color = z.color;
    Q_UNUSED(y)
    const qreal t = m_clock.elapsed() / 1000.0;
    QColor c;
    if (m_effect == "static") {
        c = m_color;
    } else if (m_effect == "breath") {
        const qreal k = 0.5 + 0.5 * std::sin(t * 2.4);
        c = QColor::fromRgbF(m_color.redF() * k, m_color.greenF() * k, m_color.blueF() * k);
    } else if (m_effect == "breath_random") {
        const qreal ph = t * 2.4;
        const qreal k = 0.5 + 0.5 * std::sin(ph);
        const int cycle = int(std::floor((ph - M_PI / 2) / (2 * M_PI)));
        const qreal hue = std::fmod(std::abs(std::sin(cycle * 12.9898) * 43758.5453), 1.0);
        c = QColor::fromHsvF(hue, 0.9, k);
    } else if (m_effect == "breath_dual") {
        const qreal k = 0.5 + 0.5 * std::sin(t * 1.5);
        c = QColor::fromRgbF(m_color.redF() * (1 - k) + z.color2.redF() * k, m_color.greenF() * (1 - k) + z.color2.greenF() * k,
                             m_color.blueF() * (1 - k) + z.color2.blueF() * k);
    } else if (m_effect == "ripple" || m_effect == "ripple_random") {
        qreal best = 0;
        QColor rc = m_color;
        for (const Ripple &r : m_ripples) {
            const qreal age = t - r.t0;
            const qreal dist = m_keys.isEmpty() ? 0 : std::hypot(row - r.row, (col - r.col) * 0.55);
            const qreal front = age * 9.0;
            const qreal v = std::exp(-std::pow(dist - front, 2) / 2.2) * qMax(0.0, 1.0 - age / 1.7);
            if (v > best) {
                best = v;
                if (m_effect == "ripple_random")
                    rc = QColor::fromHsvF(r.hue, 0.9, 1.0);
            }
        }
        c = QColor::fromRgbF(rc.redF() * best, rc.greenF() * best, rc.blueF() * best);
    } else if (m_effect == "spectrum") {
        c = QColor::fromHsvF(std::fmod(t / 6.0, 1.0), 1.0, 1.0);
    } else if (m_effect == "wave_right" || m_effect == "wave_left") {
        const qreal dir = m_effect == "wave_right" ? 1 : -1;
        const qreal h = std::fmod(x * 0.045 * dir * -1 + t / 3.0 + 10.0, 1.0);
        c = QColor::fromHsvF(h < 0 ? h + 1 : h, 1.0, 1.0);
    } else if (m_effect == "reactive") {
        qreal best = 0;
        for (const Ripple &r : m_ripples) {
            const bool hit = m_keys.isEmpty() || (r.row == row && std::abs(r.col - col) <= 0);
            if (hit)
                best = qMax(best, std::exp(-(t - r.t0) * (1.6 + m_speed * 1.2)));
        }
        c = QColor::fromRgbF(m_color.redF() * best, m_color.greenF() * best, m_color.blueF() * best);
    } else if (m_effect == "custom") {
        const int idx = row * m_cols + col;
        c = (idx >= 0 && idx < m_custom.size()) ? QColor(m_custom[idx]) : QColor(Qt::black);
    } else {
        c = Qt::black;
    }
    const qreal b = qBound(0, m_brightness, 100) / 100.0;
    return QColor::fromRgbF(c.redF() * b, c.greenF() * b, c.blueF() * b);
}

void DevicePreview::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    // panel
    const QRectF panel = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setPen(QPen(QColor("#232726"), 1));
    p.setBrush(QColor(7, 9, 8, 240));
    p.drawRoundedRect(panel, 5, 5);

    const QColor mid = colorAt(m_totalW * 0.5, m_totalH * 0.5, m_rows / 2, m_cols / 2);
    if (!m_keys.isEmpty()) {
        const qreal pad = 22;
        const qreal s = qMin((panel.width() - 2 * pad) / m_totalW, (panel.height() - 2 * pad) / m_totalH);
        const QPointF origin(panel.center().x() - m_totalW * s / 2, panel.center().y() - m_totalH * s / 2);

        // soft underglow from the keyboard's average colour
        QColor glow = mid;
        glow.setAlpha(60);
        QRadialGradient rg(panel.center(), panel.width() * 0.45);
        rg.setColorAt(0, glow);
        glow.setAlpha(0);
        rg.setColorAt(1, glow);
        p.setPen(Qt::NoPen);
        p.setBrush(rg);
        p.drawRoundedRect(panel, 5, 5);

        // deck plate
        p.setBrush(QColor("#0b0c0f"));
        p.setPen(QPen(QColor("#1d2025"), 1));
        p.drawRoundedRect(QRectF(origin.x() - 10, origin.y() - 10, m_totalW * s + 20, m_totalH * s + 20), 12, 12);

        for (const KeyDef &k : m_keys) {
            QColor c = colorAt(k.x + k.w / 2, k.y, k.row, k.col);
            const QRectF r(origin.x() + k.x * s + 1.5, origin.y() + k.y * s + 1.5, k.w * s - 3, k.h * s - 3);
            const bool lit = c.value() > 14;
            if (lit) {
                QColor g = c;
                g.setAlpha(70);
                p.setPen(Qt::NoPen);
                p.setBrush(g);
                p.drawRoundedRect(r.adjusted(-3, -3, 3, 3), 6, 6);
            }
            p.setBrush(lit ? c : QColor("#17191d"));
            p.setPen(QPen(lit ? c.lighter(130) : QColor("#232726"), 1));
            p.drawRoundedRect(r, 4, 4);
        }
    } else if (m_type == "mouse") {
        const QPointF cpt = panel.center();
        const qreal h = panel.height() - 40;
        const qreal w = h * 0.56;
        // glow behind
        QColor glow = mid;
        glow.setAlpha(80);
        QRadialGradient rg(cpt, h * 0.9);
        rg.setColorAt(0, glow);
        glow.setAlpha(0);
        rg.setColorAt(1, glow);
        p.setPen(Qt::NoPen);
        p.setBrush(rg);
        p.drawRoundedRect(panel, 5, 5);

        QPainterPath body;
        const QRectF b(cpt.x() - w / 2, cpt.y() - h / 2, w, h);
        body.moveTo(b.left() + w * 0.12, b.bottom() - h * 0.12);
        body.cubicTo(b.left() - w * 0.05, b.top() + h * 0.55, b.left() + w * 0.02, b.top() + h * 0.05,
                     b.center().x(), b.top());
        body.cubicTo(b.right() - w * 0.02, b.top() + h * 0.05, b.right() + w * 0.05, b.top() + h * 0.55,
                     b.right() - w * 0.12, b.bottom() - h * 0.12);
        body.quadTo(b.center().x(), b.bottom() + h * 0.04, b.left() + w * 0.12, b.bottom() - h * 0.12);
        p.setBrush(QColor("#15171b"));
        p.setPen(QPen(QColor("#232726"), 1.5));
        p.drawPath(body);
        p.setPen(QPen(QColor("#232726"), 1.5));
        p.drawLine(QPointF(b.center().x(), b.top() + h * 0.02), QPointF(b.center().x(), b.top() + h * 0.34));
        p.drawLine(QPointF(b.left() + w * 0.04, b.top() + h * 0.34), QPointF(b.right() - w * 0.04, b.top() + h * 0.34));

        auto zone = [&](const QRectF &r, qreal xx, qreal yy, bool round) {
            const QColor c = colorFor(m_zones.value(round ? "Logo" : "Scroll", m_zone), xx, yy, 0, 0);
            QColor g = c;
            g.setAlpha(90);
            p.setPen(Qt::NoPen);
            p.setBrush(g);
            if (round) p.drawEllipse(r.adjusted(-6, -6, 6, 6)); else p.drawRoundedRect(r.adjusted(-5, -5, 5, 5), 8, 8);
            p.setBrush(c.value() > 14 ? c : QColor("#1d2025"));
            p.setPen(QPen(c.value() > 14 ? c.lighter(130) : QColor("#232726"), 1));
            if (round) p.drawEllipse(r); else p.drawRoundedRect(r, 6, 6);
        };
        zone(QRectF(b.center().x() - w * 0.05, b.top() + h * 0.12, w * 0.10, h * 0.17), 0, 0, false);  // scroll wheel
        zone(QRectF(b.center().x() - w * 0.10, b.top() + h * 0.64, w * 0.20, w * 0.20), 5, 5, true);     // logo
    } else {
        p.setPen(QColor("#5a645f"));
        p.drawText(panel, Qt::AlignCenter, "No preview for this device");
    }
}
