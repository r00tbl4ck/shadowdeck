#pragma once
#include <QAbstractButton>
#include <QColor>
#include <QFrame>
#include <QIcon>

class QVBoxLayout;

// The ShadowDeck app icon (also used for the tray).
QIcon appIcon();

// Draws a small device glyph (keyboard / mouse / generic).
void paintDeviceGlyph(QPainter &p, const QRectF &r, const QString &type, const QColor &color);

// Rounded panel with a small caps title.
class Card : public QFrame {
    Q_OBJECT
public:
    explicit Card(const QString &title, QWidget *parent = nullptr);
    QVBoxLayout *body() const { return m_body; }

private:
    QVBoxLayout *m_body;
};

// Sidebar entry: glyph, name, type and a dot showing the current lighting colour.
class DeviceCard : public QAbstractButton {
    Q_OBJECT
public:
    DeviceCard(const QString &name, const QString &type, QWidget *parent = nullptr);
    void setLightColor(const QColor &c, bool rainbow = false, bool off = false);
    void setSubtitle(const QString &s) { m_sub = s; update(); }
    QSize sizeHint() const override { return {250, 66}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override { update(); }
    void leaveEvent(QEvent *) override { update(); }

private:
    QString m_name, m_type, m_sub;
    QColor m_color = QColor("#44d62c");
    bool m_rainbow = false, m_off = false;
};

// Lighting effect tile with a miniature preview.
class EffectTile : public QAbstractButton {
    Q_OBJECT
public:
    EffectTile(const QString &id, const QString &label, QWidget *parent = nullptr);
    QString id() const { return m_id; }
    void setPreviewColor(const QColor &c) { m_color = c; update(); }
    void setPreviewColor2(const QColor &c) { m_color2 = c; update(); }
    QSize sizeHint() const override { return {116, 84}; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QString m_id, m_label;
    QColor m_color2 = QColor("#0078ff");
    QColor m_color = QColor("#44d62c");
};

// Full colour picker: saturation/value field, hue strip, 84 preset shades, hex entry, saved favourites.
class QLineEdit;
class QPushButton;
class SwatchRow : public QWidget {
    Q_OBJECT
public:
    explicit SwatchRow(QWidget *parent = nullptr);
    QColor color() const { return QColor::fromHsvF(m_h, m_s, m_v); }
    void setColor(const QColor &c);
    QSize sizeHint() const override { return {540, 200}; }

signals:
    void colorChanged(const QColor &c);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *) override { m_drag = 0; }

private:
    QRectF svRect() const { return {0, 0, 190, 150}; }
    QRectF hueRect() const { return {0, 160, 190, 16}; }
    QRectF palRect(int i) const { return {210.0 + (i % 14) * 23, double(i / 14) * 23, 20, 20}; }
    QRectF favRect(int i) const { return {210.0 + i * 23, 172, 20, 20}; }
    QColor palColor(int i) const;
    void pick(const QPointF &p, bool press);
    void setFromColor(const QColor &c, bool emitIt);
    void changed();
    void loadFavs();
    void saveFavs() const;

    qreal m_h = 0.38, m_s = 0.9, m_v = 0.88;
    int m_drag = 0;  // 1 = SV field, 2 = hue strip
    QLineEdit *m_hex;
    QPushButton *m_save;
    QList<QColor> m_favs;
};

// Big ON/OFF switch for the macro engine.
class EngineSwitch : public QAbstractButton {
    Q_OBJECT
public:
    explicit EngineSwitch(QWidget *parent = nullptr);
    QSize sizeHint() const override { return {250, 38}; }

protected:
    void paintEvent(QPaintEvent *) override;
};
