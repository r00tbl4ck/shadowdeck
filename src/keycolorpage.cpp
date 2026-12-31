#include "keycolorpage.h"
#include <QScrollArea>
#include "widgets.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

// ---------------------------------------------------------------- layouts

// Best-effort US layout of the 6x22 Razer matrix (BlackWidow Chroma family).
// Paint a key and watch the keyboard: if a key is off, tell me and it's a one-line fix.
QList<KeyDef> blackWidowLayout() {
    QList<KeyDef> k;
    auto add = [&](const QString &l, int row, int col, qreal x, qreal y, qreal w = 1, qreal h = 1, int span = 1) {
        k.append(KeyDef{l, row, col, span, x, y, w, h});
    };
    const qreal X = 1.5;  // main block origin (left of it: macro keys)

    for (int i = 0; i < 5; ++i)
        add(QString("M%1").arg(i + 1), i + 1, 0, 0, 1.5 + i);

    // function row
    add("Esc", 0, 1, X, 0);
    for (int i = 0; i < 4; ++i) add(QString("F%1").arg(i + 1), 0, 3 + i, X + 2 + i, 0);
    for (int i = 0; i < 4; ++i) add(QString("F%1").arg(i + 5), 0, 8 + i, X + 6.5 + i, 0);
    for (int i = 0; i < 4; ++i) add(QString("F%1").arg(i + 9), 0, 12 + i, X + 11 + i, 0);
    add("PrtSc", 0, 16, X + 15.25, 0);
    add("ScrLk", 0, 17, X + 16.25, 0);
    add("Pause", 0, 18, X + 17.25, 0);

    // number row
    const char *nums = "1234567890-=";
    add("`", 1, 1, X, 1.5);
    for (int i = 0; i < 12; ++i) add(QString(nums[i]), 1, 2 + i, X + 1 + i, 1.5);
    add("Bksp", 1, 14, X + 13, 1.5, 2);
    // top row
    add("Tab", 2, 1, X, 2.5, 1.5);
    const char *q = "QWERTYUIOP";
    for (int i = 0; i < 10; ++i) add(QString(q[i]), 2, 2 + i, X + 1.5 + i, 2.5);
    add("[", 2, 12, X + 11.5, 2.5);
    add("]", 2, 13, X + 12.5, 2.5);
    add("\\", 2, 14, X + 13.5, 2.5, 1.5);
    // home row
    add("Caps", 3, 1, X, 3.5, 1.75);
    const char *a = "ASDFGHJKL";
    for (int i = 0; i < 9; ++i) add(QString(a[i]), 3, 2 + i, X + 1.75 + i, 3.5);
    add(";", 3, 11, X + 10.75, 3.5);
    add("'", 3, 12, X + 11.75, 3.5);
    add("Enter", 3, 14, X + 12.75, 3.5, 2.25);
    // bottom letter row
    add("Shift", 4, 1, X, 4.5, 2.25);
    const char *z = "ZXCVBNM";
    for (int i = 0; i < 7; ++i) add(QString(z[i]), 4, 3 + i, X + 2.25 + i, 4.5);
    add(",", 4, 10, X + 9.25, 4.5);
    add(".", 4, 11, X + 10.25, 4.5);
    add("/", 4, 12, X + 11.25, 4.5);
    add("Shift", 4, 14, X + 12.25, 4.5, 2.75);
    // space row
    add("Ctrl", 5, 1, X, 5.5, 1.25);
    add("Win", 5, 2, X + 1.25, 5.5, 1.25);
    add("Alt", 5, 3, X + 2.5, 5.5, 1.25);
    add("Space", 5, 4, X + 3.75, 5.5, 6.25, 1, 7);
    add("Alt", 5, 11, X + 10, 5.5, 1.25);
    add("Fn", 5, 12, X + 11.25, 5.5, 1.25);
    add("Menu", 5, 13, X + 12.5, 5.5, 1.25);
    add("Ctrl", 5, 14, X + 13.75, 5.5, 1.25);

    // navigation cluster
    add("Ins", 1, 15, X + 15.25, 1.5);
    add("Home", 1, 16, X + 16.25, 1.5);
    add("PgUp", 1, 17, X + 17.25, 1.5);
    add("Del", 2, 15, X + 15.25, 2.5);
    add("End", 2, 16, X + 16.25, 2.5);
    add("PgDn", 2, 17, X + 17.25, 2.5);
    add("↑", 4, 16, X + 16.25, 4.5);
    add("←", 5, 15, X + 15.25, 5.5);
    add("↓", 5, 16, X + 16.25, 5.5);
    add("→", 5, 17, X + 17.25, 5.5);

    // numpad
    const qreal N = X + 18.5;
    add("Num", 1, 18, N, 1.5);
    add("/", 1, 19, N + 1, 1.5);
    add("*", 1, 20, N + 2, 1.5);
    add("-", 1, 21, N + 3, 1.5);
    add("7", 2, 18, N, 2.5);
    add("8", 2, 19, N + 1, 2.5);
    add("9", 2, 20, N + 2, 2.5);
    add("+", 2, 21, N + 3, 2.5, 1, 2);
    add("4", 3, 18, N, 3.5);
    add("5", 3, 19, N + 1, 3.5);
    add("6", 3, 20, N + 2, 3.5);
    add("1", 4, 18, N, 4.5);
    add("2", 4, 19, N + 1, 4.5);
    add("3", 4, 20, N + 2, 4.5);
    add("Ent", 4, 21, N + 3, 4.5, 1, 2);
    add("0", 5, 19, N, 5.5, 2);
    add(".", 5, 20, N + 2, 5.5);
    return k;
}

QList<KeyDef> gridLayoutFor(int rows, int cols) {
    QList<KeyDef> k;
    for (int r = 0; r < rows; ++r)
        for (int c = 0; c < cols; ++c)
            k.append(KeyDef{QString(), r, c, 1, qreal(c), qreal(r), 1, 1});
    return k;
}

// ---------------------------------------------------------------- KeyboardView

KeyboardView::KeyboardView(QWidget *parent) : QWidget(parent) {
    setMouseTracking(true);
    setCursor(Qt::CrossCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void KeyboardView::setLayoutDef(int rows, int cols, const QList<KeyDef> &keys) {
    m_rows = rows;
    m_cols = cols;
    m_keys = keys;
    m_cells = QVector<QColor>(rows * cols, QColor(Qt::black));
    m_totalW = m_totalH = 1;
    for (const KeyDef &k : keys) {
        m_totalW = qMax(m_totalW, k.x + k.w);
        m_totalH = qMax(m_totalH, k.y + k.h);
    }
    updateGeometry();
    update();
}

void KeyboardView::setColors(const QVector<QColor> &c) {
    if (c.size() == m_cells.size())
        m_cells = c;
    update();
}

void KeyboardView::fill(const QColor &c) {
    m_cells.fill(c);
    update();
    emit edited();
}

void KeyboardView::rainbow(bool vertical) {
    for (int r = 0; r < m_rows; ++r)
        for (int c = 0; c < m_cols; ++c) {
            const double t = vertical ? double(r) / qMax(1, m_rows) : double(c) / qMax(1, m_cols);
            m_cells[r * m_cols + c] = QColor::fromHsv(int(t * 359), 255, 255);
        }
    update();
    emit edited();
}

qreal KeyboardView::unit() const {
    const qreal pad = 14;
    return qBound<qreal>(20, (width() - 2 * pad) / m_totalW, 52);
}

QSize KeyboardView::sizeHint() const { return {int(m_totalW * 44 + 28), int(m_totalH * 44 + 28)}; }

QRectF KeyboardView::keyRect(const KeyDef &k) const {
    const qreal s = unit(), pad = 14;
    const qreal gap = 2.5;
    return QRectF(pad + k.x * s + gap, pad + k.y * s + gap, k.w * s - 2 * gap, k.h * s - 2 * gap);
}

int KeyboardView::keyAt(const QPointF &p) const {
    for (int i = m_keys.size() - 1; i >= 0; --i)
        if (keyRect(m_keys[i]).adjusted(-2, -2, 2, 2).contains(p))
            return i;
    return -1;
}

void KeyboardView::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    QFont f = font();
    f.setPixelSize(int(unit() * 0.30));
    f.setBold(true);
    p.setFont(f);
    for (int i = 0; i < m_keys.size(); ++i) {
        const KeyDef &k = m_keys[i];
        const QColor c = m_cells.value(k.row * m_cols + k.col, Qt::black);
        const bool lit = c.rgb() != QColor(Qt::black).rgb();
        const QRectF r = keyRect(k);
        p.setBrush(lit ? c : QColor("#161819"));
        p.setPen(QPen(i == m_hover ? QColor("#ffffff") : (lit ? c.darker(140) : QColor("#2d3331")), i == m_hover ? 2 : 1));
        p.drawRoundedRect(r, 6, 6);
        if (!k.label.isEmpty()) {
            p.setPen(lit ? (c.lightness() > 140 ? QColor(0, 0, 0, 200) : QColor(255, 255, 255, 230)) : QColor("#8a9690"));
            p.drawText(r, Qt::AlignCenter, k.label);
        }
    }
}

void KeyboardView::paintKey(int idx, const QColor &c) {
    if (idx < 0)
        return;
    const KeyDef &k = m_keys[idx];
    for (int i = 0; i < k.span; ++i) {
        const int cell = k.row * m_cols + k.col + i;
        if (k.col + i < m_cols && cell < m_cells.size())
            m_cells[cell] = c;
    }
    update();
}

void KeyboardView::mousePressEvent(QMouseEvent *e) {
    m_dragging = true;
    paintKey(keyAt(e->position()), (e->buttons() & Qt::RightButton) ? QColor(Qt::black) : brush);
}

void KeyboardView::mouseMoveEvent(QMouseEvent *e) {
    const int i = keyAt(e->position());
    if (i != m_hover) {
        m_hover = i;
        update();
    }
    if (m_dragging && e->buttons())
        paintKey(i, (e->buttons() & Qt::RightButton) ? QColor(Qt::black) : brush);
}

void KeyboardView::mouseReleaseEvent(QMouseEvent *) {
    if (m_dragging) {
        m_dragging = false;
        emit edited();
    }
}

void KeyboardView::leaveEvent(QEvent *) {
    m_hover = -1;
    update();
}

// ---------------------------------------------------------------- page

KeyColorPage::KeyColorPage(RazerClient &client, QWidget *parent) : QWidget(parent), m_client(client) {
    m_timer.setSingleShot(true);
    m_timer.setInterval(250);
    connect(&m_timer, &QTimer::timeout, this, &KeyColorPage::apply);

    m_view = new KeyboardView;
    m_swatches = new SwatchRow;
    m_swatches->setColor(QColor("#44d62c"));
    m_view->brush = m_swatches->color();
    connect(m_swatches, &SwatchRow::colorChanged, this, [this](const QColor &c) { m_view->brush = c; });
    connect(m_view, &KeyboardView::edited, this, [this] { m_timer.start(); });

    auto mk = [](const QString &t) { return new QPushButton(t); };
    QPushButton *fill = mk("Fill all"), *clr = mk("Clear"), *rh = mk("Rainbow →"), *rv = mk("Rainbow ↓");
    connect(fill, &QPushButton::clicked, this, [this] { m_view->fill(m_view->brush); });
    connect(clr, &QPushButton::clicked, this, [this] { m_view->fill(Qt::black); });
    connect(rh, &QPushButton::clicked, this, [this] { m_view->rainbow(false); });
    connect(rv, &QPushButton::clicked, this, [this] { m_view->rainbow(true); });

    auto *paintCard = new Card("Paint colour");
    auto *row = new QHBoxLayout;
    row->addWidget(m_swatches);
    row->addSpacing(16);
    auto *btns = new QVBoxLayout;
    btns->setSpacing(8);
    for (QPushButton *b : {fill, clr, rh, rv})
        btns->addWidget(b);
    btns->addStretch(1);
    row->addLayout(btns);
    row->addStretch(1);
    paintCard->body()->addLayout(row);

    auto *kbCard = new Card("Keyboard");
    kbCard->body()->addWidget(m_view);
    auto *hint = new QLabel("Click or drag over keys to paint them · right-drag erases · changes apply to the keyboard live");
    hint->setObjectName("muted");
    kbCard->body()->addWidget(hint);

    auto *inner = new QWidget;
    auto *lay = new QVBoxLayout(inner);
    lay->setContentsMargins(0, 0, 8, 0);
    lay->setSpacing(14);
    lay->addWidget(paintCard);
    lay->addWidget(kbCard);
    lay->addStretch(1);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setWidget(inner);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(scroll);
}

void KeyColorPage::setDevice(const RazerDevice &dev, const LightSettings &s) {
    m_dev = dev;
    if (!dev.hasMatrix())
        return;
    const bool bw = dev.rows == 6 && dev.cols == 22;
    m_view->setLayoutDef(dev.rows, dev.cols, bw ? blackWidowLayout() : gridLayoutFor(dev.rows, dev.cols));
    if (s.keys.size() == dev.rows * dev.cols) {
        QVector<QColor> c;
        for (const QString &k : s.keys)
            c << QColor(k);
        m_view->setColors(c);
    }
}

void KeyColorPage::apply() {
    if (m_client.setMatrix(m_dev, m_view->colors())) {
        QStringList keys;
        for (const QColor &c : m_view->colors())
            keys << c.name();
        emit applied(m_dev.serial, keys);
        emit status("Per-key colours saved · " + m_dev.name);
    } else {
        emit status("Failed: " + m_client.lastError());
    }
}

QSize KeyboardView::minimumSizeHint() const { return {560, int(m_totalH * 40 + 28)}; }
