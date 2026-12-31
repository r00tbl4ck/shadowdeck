#pragma once
#include "razerclient.h"

#include <QTimer>
#include <QWidget>

// One drawn key: position/size in key units, and the LED matrix cell(s) it controls.
struct KeyDef {
    QString label;
    int row = 0;
    int col = 0;
    int span = 1;  // LED columns controlled, starting at `col`
    qreal x = 0, y = 0, w = 1, h = 1;
};

QList<KeyDef> blackWidowLayout();
QList<KeyDef> gridLayoutFor(int rows, int cols);

class KeyboardView : public QWidget {
    Q_OBJECT
public:
    explicit KeyboardView(QWidget *parent = nullptr);
    void setLayoutDef(int rows, int cols, const QList<KeyDef> &keys);
    void setColors(const QVector<QColor> &c);
    const QVector<QColor> &colors() const { return m_cells; }
    void fill(const QColor &c);
    void rainbow(bool vertical);
    QColor brush = Qt::white;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    void edited();

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void leaveEvent(QEvent *) override;

private:
    qreal unit() const;
    QRectF keyRect(const KeyDef &k) const;
    int keyAt(const QPointF &p) const;
    void paintKey(int idx, const QColor &c);

    int m_rows = 0, m_cols = 0;
    QList<KeyDef> m_keys;
    QVector<QColor> m_cells;
    qreal m_totalW = 1, m_totalH = 1;
    int m_hover = -1;
    bool m_dragging = false;
};

class SwatchRow;

class KeyColorPage : public QWidget {
    Q_OBJECT
public:
    explicit KeyColorPage(RazerClient &client, QWidget *parent = nullptr);
    void setDevice(const RazerDevice &dev, const LightSettings &s);

signals:
    void applied(const QString &serial, const QStringList &keys);
    void status(const QString &text);

private:
    void apply();

    RazerClient &m_client;
    RazerDevice m_dev;
    KeyboardView *m_view;
    SwatchRow *m_swatches;
    QTimer m_timer;
};
