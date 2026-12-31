#include "widgets.h"
#include <QSettings>
#include <QPushButton>
#include <QLineEdit>
#include "theme.h"

#include <QColorDialog>
#include <QConicalGradient>
#include <QFontMetrics>
#include <QLabel>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QVBoxLayout>

static const QColor kAccent(Theme::accent);

static QLinearGradient rainbow(const QPointF &a, const QPointF &b) {
    QLinearGradient g(a, b);
    for (int i = 0; i <= 6; ++i)
        g.setColorAt(i / 6.0, QColor::fromHsv(i * 60 % 360, 230, 255));
    return g;
}

void paintDeviceGlyph(QPainter &p, const QRectF &r, const QString &type, const QColor &color) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(color, 1.8);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    if (type == "keyboard") {
        const QRectF b = r.adjusted(2, r.height() * 0.22, -2, -r.height() * 0.22);
        p.drawRoundedRect(b, 4, 4);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        const int cols = 6;
        for (int row = 0; row < 3; ++row)
            for (int c = 0; c < cols; ++c) {
                const qreal w = b.width() / (cols + 1);
                const qreal h = b.height() / 4.6;
                p.drawRoundedRect(QRectF(b.left() + w * 0.5 + c * w, b.top() + h * 0.7 + row * h * 1.25, w * 0.62, h * 0.7), 1, 1);
            }
    } else if (type == "mouse") {
        const QRectF b(r.center().x() - r.width() * 0.25, r.top() + 2, r.width() * 0.5, r.height() - 4);
        p.drawRoundedRect(b, b.width() / 2, b.width() / 2);
        p.drawLine(QPointF(b.center().x(), b.top() + 2), QPointF(b.center().x(), b.top() + b.height() * 0.38));
        p.drawLine(QPointF(b.left() + 1, b.top() + b.height() * 0.38), QPointF(b.right() - 1, b.top() + b.height() * 0.38));
    } else if (type == "macro") {
        const QRectF b = r.adjusted(3, 3, -3, -3);
        p.drawRoundedRect(b, 9, 9);
        QPolygonF bolt;  // lightning bolt
        const QPointF o = b.topLeft();
        const qreal s = b.width();
        bolt << o + QPointF(s * 0.58, s * 0.14) << o + QPointF(s * 0.30, s * 0.54) << o + QPointF(s * 0.48, s * 0.54)
             << o + QPointF(s * 0.40, s * 0.86) << o + QPointF(s * 0.72, s * 0.44) << o + QPointF(s * 0.53, s * 0.44);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawPolygon(bolt);
    } else if (type == "camera") {
        const QRectF b = r.adjusted(3, r.height() * 0.2, -3, -r.height() * 0.2);
        p.drawRoundedRect(b, 7, 7);
        p.drawEllipse(b.center(), b.height() * 0.30, b.height() * 0.30);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(b.center(), b.height() * 0.11, b.height() * 0.11);
        p.drawEllipse(QPointF(b.right() - 5, b.top() + 5), 1.8, 1.8);
    } else {
        p.drawEllipse(r.adjusted(5, 5, -5, -5));
    }
    p.restore();
}

// ---------------------------------------------------------------- Card

Card::Card(const QString &title, QWidget *parent) : QFrame(parent) {
    setObjectName("card");
    auto *l = new QVBoxLayout(this);
    l->setContentsMargins(18, 14, 18, 16);
    l->setSpacing(10);
    auto *t = new QLabel("// " + title.toUpper());
    t->setObjectName("cardTitle");
    l->addWidget(t);
    m_body = new QVBoxLayout;
    m_body->setSpacing(10);
    l->addLayout(m_body);
}

// ---------------------------------------------------------------- DeviceCard

DeviceCard::DeviceCard(const QString &name, const QString &type, QWidget *parent)
    : QAbstractButton(parent), m_name(name), m_type(type) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setMinimumHeight(66);
}

void DeviceCard::setLightColor(const QColor &c, bool rainbowMode, bool off) {
    m_color = c;
    m_rainbow = rainbowMode;
    m_off = off;
    update();
}

void DeviceCard::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    const bool hot = underMouse() && !isChecked();
    p.setBrush(isChecked() ? QColor("#0f2a1b") : hot ? QColor("#161819") : QColor("#101112"));
    p.setPen(QPen(isChecked() ? kAccent : QColor("#232726"), isChecked() ? 1.6 : 1));
    p.drawRoundedRect(r, 5, 5);

    paintDeviceGlyph(p, QRectF(14, 14, 38, 38), m_type, isChecked() ? kAccent : QColor("#aab4af"));

    const QFontMetrics fm(font());
    QFont bold = font();
    bold.setBold(true);
    bold.setPointSizeF(font().pointSizeF() > 0 ? font().pointSizeF() + 0.5 : 10.5);
    p.setFont(bold);
    p.setPen(QColor("#ffffff"));
    const QRectF textRect(64, 13, r.width() - 64 - 34, 22);
    p.drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(bold).elidedText(m_name, Qt::ElideRight, int(textRect.width())));
    p.setFont(font());
    p.setPen(QColor("#8a9690"));
    p.drawText(QRectF(64, 35, r.width() - 64 - 34, 18), Qt::AlignLeft | Qt::AlignVCenter, m_sub.isEmpty() ? m_type : m_sub);

    if (m_type == "camera" || m_type == "macro")
        return;
    const QRectF dot(r.right() - 26, r.center().y() - 8, 16, 16);
    if (m_off) {
        p.setBrush(QColor("#15161a"));
        p.setPen(QPen(QColor("#4a5450"), 1.5));
    } else if (m_rainbow) {
        p.setPen(Qt::NoPen);
        p.setBrush(QConicalGradient(dot.center(), 0));
        QConicalGradient g(dot.center(), 0);
        for (int i = 0; i <= 6; ++i)
            g.setColorAt(i / 6.0, QColor::fromHsv(i * 60 % 360, 230, 255));
        p.setBrush(g);
    } else {
        p.setBrush(m_color);
        p.setPen(QPen(QColor(255, 255, 255, 60), 1));
    }
    p.drawEllipse(dot);
}

// ---------------------------------------------------------------- EffectTile

EffectTile::EffectTile(const QString &id, const QString &label, QWidget *parent)
    : QAbstractButton(parent), m_id(id), m_label(label) {
    setCheckable(true);
    setAutoExclusive(true);
    setCursor(Qt::PointingHandCursor);
}

void EffectTile::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = QRectF(rect()).adjusted(1.5, 1.5, -1.5, -1.5);
    const bool on = isChecked();
    p.setBrush(on ? QColor("#0f2a1b") : underMouse() ? QColor("#161819") : QColor("#101112"));
    p.setPen(QPen(on ? kAccent : QColor("#232726"), on ? 2 : 1));
    p.drawRoundedRect(r, 5, 5);

    const QRectF pv(r.left() + 9, r.top() + 9, r.width() - 18, r.height() - 38);
    QPainterPath clip;
    clip.addRoundedRect(pv, 3, 3);
    p.save();
    p.setClipPath(clip);
    p.setPen(Qt::NoPen);
    if (m_id == "static") {
        p.fillRect(pv, m_color);
    } else if (m_id == "breath") {
        QLinearGradient g(pv.topLeft(), pv.topRight());
        g.setColorAt(0, QColor("#101114"));
        g.setColorAt(0.5, m_color);
        g.setColorAt(1, QColor("#101114"));
        p.fillRect(pv, g);
    } else if (m_id == "breath_random") {
        QLinearGradient g(pv.topLeft(), pv.topRight());
        g.setColorAt(0, QColor("#101114"));
        g.setColorAt(0.25, QColor("#ff3fa4"));
        g.setColorAt(0.5, QColor("#101114"));
        g.setColorAt(0.75, QColor("#00b4ff"));
        g.setColorAt(1, QColor("#101114"));
        p.fillRect(pv, g);
    } else if (m_id == "breath_dual") {
        QLinearGradient g(pv.topLeft(), pv.topRight());
        g.setColorAt(0, m_color);
        g.setColorAt(0.5, m_color2);
        g.setColorAt(1, m_color);
        p.fillRect(pv, g);
    } else if (m_id == "ripple" || m_id == "ripple_random") {
        p.fillRect(pv, QColor("#101114"));
        p.setBrush(Qt::NoBrush);
        for (int i = 0; i < 4; ++i) {
            QColor c = m_id == "ripple" ? m_color : QColor::fromHsv((i * 80 + 20) % 360, 230, 255);
            c.setAlpha(240 - i * 55);
            p.setPen(QPen(c, 2));
            const qreal rr = pv.height() * (0.18 + i * 0.22);
            p.drawEllipse(pv.center(), rr * 1.5, rr);
        }
    } else if (m_id == "spectrum") {
        p.fillRect(pv, rainbow(pv.topLeft(), pv.topRight()));
    } else if (m_id == "wave_right" || m_id == "wave_left") {
        p.fillRect(pv, rainbow(m_id == "wave_right" ? pv.topLeft() : pv.topRight(),
                               m_id == "wave_right" ? pv.bottomRight() : pv.bottomLeft()));
        p.setPen(QColor(255, 255, 255, 235));
        QFont f = font();
        f.setBold(true);
        f.setPixelSize(26);
        p.setFont(f);
        p.drawText(pv, Qt::AlignCenter, m_id == "wave_right" ? "→" : "←");
    } else if (m_id == "reactive") {
        p.fillRect(pv, QColor("#101114"));
        QRadialGradient g(pv.center(), pv.height() * 0.8);
        g.setColorAt(0, m_color);
        g.setColorAt(1, QColor(0, 0, 0, 0));
        p.setBrush(g);
        p.drawEllipse(pv.center(), pv.height() * 0.8, pv.height() * 0.8);
    } else if (m_id == "none") {
        p.fillRect(pv, QColor("#0d0e11"));
        p.setPen(QColor("#4a5450"));
        p.drawText(pv, Qt::AlignCenter, "OFF");
    } else {  // custom / per-key
        p.fillRect(pv, QColor("#101114"));
        p.setPen(Qt::NoPen);
        for (int y = 0; y < 3; ++y)
            for (int x = 0; x < 8; ++x) {
                p.setBrush(QColor::fromHsv((x * 40 + y * 60) % 360, 220, 255));
                p.drawRoundedRect(QRectF(pv.left() + 4 + x * (pv.width() - 8) / 8.0, pv.top() + 4 + y * (pv.height() - 8) / 3.0,
                                         (pv.width() - 8) / 8.0 - 2, (pv.height() - 8) / 3.0 - 2), 2, 2);
            }
    }
    p.restore();

    p.setPen(on ? QColor("#ffffff") : QColor("#b3bcb7"));
    QFont f = font();
    f.setBold(on);
    p.setFont(f);
    p.drawText(QRectF(r.left(), pv.bottom() + 2, r.width(), r.bottom() - pv.bottom() - 2), Qt::AlignCenter, m_label);
}

// ---------------------------------------------------------------- SwatchRow

SwatchRow::SwatchRow(QWidget *parent) : QWidget(parent) {
    setMouseTracking(false);
    setMinimumSize(540, 200);
    m_hex = new QLineEdit(this);
    m_hex->setGeometry(210, 140, 100, 26);
    m_hex->setMaxLength(7);
    m_hex->setPlaceholderText("#rrggbb");
    connect(m_hex, &QLineEdit::editingFinished, this, [this] {
        QString t = m_hex->text().trimmed();
        if (!t.startsWith('#'))
            t.prepend('#');
        const QColor c(t);
        if (c.isValid())
            setFromColor(c, true);
        else
            m_hex->setText(color().name());
    });
    m_save = new QPushButton("+ Save colour", this);
    m_save->setGeometry(318, 140, 130, 26);
    connect(m_save, &QPushButton::clicked, this, [this] {
        const QColor c = color();
        m_favs.removeAll(c);
        m_favs.prepend(c);
        while (m_favs.size() > 14)
            m_favs.removeLast();
        saveFavs();
        update();
    });
    loadFavs();
    m_hex->setText(color().name());
}

void SwatchRow::loadFavs() {
    QSettings s("shadowdeck", "shadowdeck");
    for (const QString &c : s.value("favColors").toStringList())
        m_favs << QColor(c);
}
void SwatchRow::saveFavs() const {
    QStringList l;
    for (const QColor &c : m_favs)
        l << c.name();
    QSettings("shadowdeck", "shadowdeck").setValue("favColors", l);
}

// 14 columns: 13 hues + a grey ramp; 6 rows of lightness/saturation variants.
QColor SwatchRow::palColor(int i) const {
    const int col = i % 14, row = i / 14;
    if (col == 13) {
        const int g = 255 - row * 51;
        return QColor(g, g, g);
    }
    static const qreal S[6] = {1.0, 0.7, 0.4, 1.0, 1.0, 0.6};
    static const qreal V[6] = {1.0, 1.0, 1.0, 0.72, 0.45, 0.6};
    return QColor::fromHsvF(col / 13.0 * 0.92, S[row], V[row]);
}

void SwatchRow::setFromColor(const QColor &c, bool emitIt) {
    const QColor hsv = c.toHsv();
    if (hsv.hsvHueF() >= 0)
        m_h = hsv.hsvHueF();  // keep the old hue for greys/black
    m_s = hsv.hsvSaturationF();
    m_v = hsv.valueF();
    m_hex->setText(color().name());
    update();
    if (emitIt)
        emit colorChanged(color());
}
void SwatchRow::setColor(const QColor &c) { setFromColor(c, false); }

void SwatchRow::changed() {
    m_hex->setText(color().name());
    update();
    emit colorChanged(color());
}

void SwatchRow::pick(const QPointF &p, bool press) {
    if (press) {
        m_drag = 0;
        if (svRect().contains(p))
            m_drag = 1;
        else if (hueRect().adjusted(0, -4, 0, 4).contains(p))
            m_drag = 2;
        else {
            for (int i = 0; i < 84; ++i)
                if (palRect(i).adjusted(-1, -1, 1, 1).contains(p)) {
                    setFromColor(palColor(i), true);
                    return;
                }
            for (int i = 0; i < m_favs.size(); ++i)
                if (favRect(i).adjusted(-1, -1, 1, 1).contains(p)) {
                    setFromColor(m_favs[i], true);
                    return;
                }
            return;
        }
    }
    if (m_drag == 1) {
        m_s = qBound(0.0, (p.x() - svRect().left()) / svRect().width(), 1.0);
        m_v = 1.0 - qBound(0.0, (p.y() - svRect().top()) / svRect().height(), 1.0);
        changed();
    } else if (m_drag == 2) {
        m_h = qBound(0.0, (p.x() - hueRect().left()) / hueRect().width(), 0.999);
        changed();
    }
}

void SwatchRow::mousePressEvent(QMouseEvent *e) {
    if (!isEnabled())
        return;
    if (e->button() == Qt::RightButton) {  // right-click a favourite to remove it
        for (int i = 0; i < m_favs.size(); ++i)
            if (favRect(i).contains(e->position())) {
                m_favs.removeAt(i);
                saveFavs();
                update();
                return;
            }
        return;
    }
    pick(e->position(), true);
}
void SwatchRow::mouseMoveEvent(QMouseEvent *e) {
    if (m_drag && isEnabled())
        pick(e->position(), false);
}

void SwatchRow::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (!isEnabled())
        p.setOpacity(0.35);
    // saturation / value field
    const QRectF sv = svRect();
    QLinearGradient gx(sv.left(), 0, sv.right(), 0);
    gx.setColorAt(0, Qt::white);
    gx.setColorAt(1, QColor::fromHsvF(m_h, 1, 1));
    p.fillRect(sv, gx);
    QLinearGradient gy(0, sv.top(), 0, sv.bottom());
    gy.setColorAt(0, QColor(0, 0, 0, 0));
    gy.setColorAt(1, Qt::black);
    p.fillRect(sv, gy);
    p.setPen(QColor("#2d3331"));
    p.setBrush(Qt::NoBrush);
    p.drawRect(sv);
    const QPointF mk(sv.left() + m_s * sv.width(), sv.top() + (1 - m_v) * sv.height());
    p.setPen(QPen(Qt::black, 3));
    p.drawEllipse(mk, 6, 6);
    p.setPen(QPen(Qt::white, 1.5));
    p.drawEllipse(mk, 6, 6);
    // hue strip
    const QRectF hr = hueRect();
    QLinearGradient gh(hr.left(), 0, hr.right(), 0);
    for (int i = 0; i <= 6; ++i)
        gh.setColorAt(i / 6.0, QColor::fromHsvF(i == 6 ? 0.999 : i / 6.0, 1, 1));
    p.fillRect(hr, gh);
    p.setPen(QColor("#2d3331"));
    p.drawRect(hr);
    const qreal hx = hr.left() + m_h * hr.width();
    p.setPen(QPen(Qt::black, 3));
    p.drawLine(QPointF(hx, hr.top() - 2), QPointF(hx, hr.bottom() + 2));
    p.setPen(QPen(Qt::white, 1.5));
    p.drawLine(QPointF(hx, hr.top() - 2), QPointF(hx, hr.bottom() + 2));
    // palette
    const QColor cur = color();
    for (int i = 0; i < 84; ++i) {
        const QColor c = palColor(i);
        p.setPen(c.name() == cur.name() ? QPen(Qt::white, 2) : QPen(QColor("#2d3331"), 1));
        p.setBrush(c);
        p.drawRoundedRect(palRect(i), 3, 3);
    }
    // current colour + favourites
    p.setPen(QPen(QColor("#2d3331"), 1));
    p.setBrush(cur);
    p.drawRoundedRect(QRectF(456, 140, 74, 26), 4, 4);
    p.setPen(QColor("#8a9690"));
    QFont f = font();
    f.setPixelSize(10);
    p.setFont(f);
    if (m_favs.isEmpty())
        p.drawText(QRectF(210, 172, 320, 20), Qt::AlignVCenter, "Saved colours appear here  (right-click to remove)");
    for (int i = 0; i < m_favs.size(); ++i) {
        p.setPen(m_favs[i].name() == cur.name() ? QPen(Qt::white, 2) : QPen(QColor("#2d3331"), 1));
        p.setBrush(m_favs[i]);
        p.drawRoundedRect(favRect(i), 3, 3);
    }
}

EngineSwitch::EngineSwitch(QWidget *parent) : QAbstractButton(parent) {
    setCheckable(true);
    setCursor(Qt::PointingHandCursor);
    setToolTip("Macro engine: intercepts bound buttons and runs their actions");
}

void EngineSwitch::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool on = isChecked();
    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    p.setBrush(on ? QColor("#0f2a1b") : QColor("#101112"));
    p.setPen(QPen(on ? kAccent : QColor("#2d3331"), 1.2));
    p.drawRoundedRect(r, 4, 4);

    QFont f = font();
    f.setBold(true);
    p.setFont(f);
    p.setPen(on ? QColor("#ffffff") : QColor("#aab4af"));
    p.drawText(QRectF(14, 0, r.width() - 90, r.height()), Qt::AlignVCenter | Qt::AlignLeft, "MACRO ENGINE");
    p.setPen(on ? kAccent : QColor("#5a645f"));
    p.drawText(QRectF(r.right() - 76, 0, 66, r.height()), Qt::AlignVCenter | Qt::AlignRight, on ? "[ ON ]" : "[ OFF ]");
}

QIcon appIcon() {
    QIcon icon;
    for (int sz : {16, 24, 32, 48, 64, 128, 256}) {
        QPixmap pm(sz, sz);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        const qreal m = sz * 0.04;
        const QRectF r(m, m, sz - 2 * m, sz - 2 * m);
        p.setBrush(QColor("#070707"));
        p.setPen(QPen(QColor(Theme::accent), qMax(1.0, sz / 20.0)));
        p.drawRoundedRect(r, sz * 0.18, sz * 0.18);
        QFont f("Hack");
        f.setBold(true);
        f.setPixelSize(int(sz * 0.62));
        p.setFont(f);
        p.setPen(QColor(Theme::accent));
        p.drawText(r, Qt::AlignCenter, "S");
        icon.addPixmap(pm);
    }
    return icon;
}
