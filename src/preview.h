#pragma once
#include "profiles.h"
#include "keycolorpage.h"

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

// Thin animated rainbow line under the header.
class AccentStrip : public QWidget {
    Q_OBJECT
public:
    explicit AccentStrip(QWidget *parent = nullptr);
    QSize sizeHint() const override { return {100, 3}; }

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override { m_timer.start(); }
    void hideEvent(QHideEvent *) override { m_timer.stop(); }

private:
    QTimer m_timer;
    QElapsedTimer m_clock;
};

// Background that glows in the colour of the selected device's current lighting.
class AmbientFrame : public QWidget {
    Q_OBJECT
public:
    explicit AmbientFrame(QWidget *parent = nullptr);
    void setGlow(const QColor &c);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    QColor m_glow = QColor("#44d62c");
    QColor m_shown = QColor("#44d62c");
};

// Animated picture of the device playing its current lighting effect.
class DevicePreview : public QWidget {
    Q_OBJECT
public:
    explicit DevicePreview(QWidget *parent = nullptr);

    void setDevice(const QString &type, int rows, int cols);
    void setState(const LightSettings &s);
    QSize sizeHint() const override { return {700, 250}; }
    QSize minimumSizeHint() const override { return {400, 200}; }

signals:
    void ambient(const QColor &c);  // representative colour, ~12 times a second

protected:
    void paintEvent(QPaintEvent *) override;
    void showEvent(QShowEvent *) override;
    void hideEvent(QHideEvent *) override { m_timer.stop(); }

private:
    QColor colorAt(qreal x, qreal y, int row, int col) const { return colorFor(m_zone, x, y, row, col); }
    QColor colorFor(const ZoneLight &z, qreal x, qreal y, int row, int col) const;
    void tick();

    QString m_type = "keyboard";
    int m_rows = 0, m_cols = 0;
    QList<KeyDef> m_keys;
    qreal m_totalW = 1, m_totalH = 1;

    ZoneLight m_zone;                    // main effect
    QMap<QString, ZoneLight> m_zones;    // mouse logo / scroll overrides
    int m_speed = 2;
    int m_brightness = 100;
    QStringList m_custom;

    struct Ripple { int row, col; qreal t0, hue; };
    QList<Ripple> m_ripples;
    qreal m_nextRipple = 0;
    qreal m_randomHue = 0;
    int m_lastBreath = -1;
    QTimer m_timer;
    QElapsedTimer m_clock;
    int m_frame = 0;
};
