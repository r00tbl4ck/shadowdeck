#include "camera.h"
#include "widgets.h"

#include <QCamera>
#include <QCameraDevice>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QHBoxLayout>
#include <QLabel>
#include <QMediaCaptureSession>
#include <QMediaDevices>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>
#include <QVideoWidget>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <linux/videodev2.h>
#include <sys/ioctl.h>
#include <unistd.h>

// ---------------------------------------------------------------- backend

namespace Camera {

static int openDev(const QString &path) { return ::open(path.toLocal8Bit().constData(), O_RDWR | O_CLOEXEC); }

QList<CamDevice> listRazer() {
    QList<CamDevice> out;
    const QStringList nodes = QDir("/dev").entryList({"video*"}, QDir::System, QDir::Name);
    for (const QString &n : nodes) {
        const QString path = "/dev/" + n;
        const int fd = openDev(path);
        if (fd < 0)
            continue;
        v4l2_capability cap{};
        if (ioctl(fd, VIDIOC_QUERYCAP, &cap) == 0) {
            const quint32 caps = (cap.capabilities & V4L2_CAP_DEVICE_CAPS) ? cap.device_caps : cap.capabilities;
            const QString card = QString::fromUtf8(reinterpret_cast<const char *>(cap.card));
            if ((caps & V4L2_CAP_VIDEO_CAPTURE) && card.contains("Razer", Qt::CaseInsensitive))
                out.append({path, card});
        }
        ::close(fd);
    }
    return out;
}

QList<CamControl> controls(const QString &path) {
    QList<CamControl> out;
    const int fd = openDev(path);
    if (fd < 0)
        return out;
    v4l2_queryctrl q{};
    q.id = V4L2_CTRL_FLAG_NEXT_CTRL;
    while (ioctl(fd, VIDIOC_QUERYCTRL, &q) == 0) {
        const quint32 id = q.id;
        q.id |= V4L2_CTRL_FLAG_NEXT_CTRL;
        if ((q.flags & V4L2_CTRL_FLAG_DISABLED) || q.type == V4L2_CTRL_TYPE_CTRL_CLASS ||
            q.type == V4L2_CTRL_TYPE_BUTTON)
            continue;
        CamControl c;
        c.id = id;
        c.name = QString::fromUtf8(reinterpret_cast<const char *>(q.name));
        c.type = q.type;
        c.min = q.minimum;
        c.max = q.maximum;
        c.step = q.step > 0 ? q.step : 1;
        c.def = q.default_value;
        c.inactive = q.flags & V4L2_CTRL_FLAG_INACTIVE;
        c.readOnly = q.flags & V4L2_CTRL_FLAG_READ_ONLY;
        v4l2_control g{};
        g.id = id;
        if (ioctl(fd, VIDIOC_G_CTRL, &g) == 0)
            c.value = g.value;
        if (q.type == V4L2_CTRL_TYPE_MENU) {
            for (int i = q.minimum; i <= q.maximum; ++i) {
                v4l2_querymenu m{};
                m.id = id;
                m.index = i;
                if (ioctl(fd, VIDIOC_QUERYMENU, &m) == 0)
                    c.menu.append({i, QString::fromUtf8(reinterpret_cast<const char *>(m.name))});
            }
        }
        if (q.type == V4L2_CTRL_TYPE_INTEGER || q.type == V4L2_CTRL_TYPE_BOOLEAN || q.type == V4L2_CTRL_TYPE_MENU)
            out.append(c);
    }
    ::close(fd);
    return out;
}

bool setControl(const QString &path, quint32 id, int value) {
    const int fd = openDev(path);
    if (fd < 0)
        return false;
    v4l2_control c{};
    c.id = id;
    c.value = value;
    const bool ok = ioctl(fd, VIDIOC_S_CTRL, &c) == 0;
    ::close(fd);
    return ok;
}

}  // namespace Camera

// ---------------------------------------------------------------- page

namespace {
QString groupOf(const CamControl &c) {
    const QString n = c.name.toLower();
    if (n.contains("exposure") || n.contains("gain") || n.contains("iris"))
        return "Exposure";
    if (n.contains("white balance"))
        return "White balance";
    if (n.contains("focus") || n.contains("zoom") || n.contains("pan") || n.contains("tilt"))
        return "Focus & zoom";
    if (n.contains("brightness") || n.contains("contrast") || n.contains("saturation") || n.contains("sharp") ||
        n.contains("hue") || n.contains("gamma") || n.contains("backlight"))
        return "Image";
    return "Other";
}
}

CameraPage::CameraPage(QWidget *parent) : QWidget(parent) {
    // ---- left: live preview
    auto *previewCard = new Card("Live preview");
    m_video = new QVideoWidget;
    m_video->setMinimumSize(380, 214);
    m_video->setStyleSheet("background:#07080a;border-radius:10px;");
    m_previewNote = new QLabel("Preview is off");
    m_previewNote->setObjectName("muted");
    m_previewNote->setAlignment(Qt::AlignCenter);
    m_previewBtn = new QPushButton("Pause preview");
    m_previewBtn->setCheckable(true);
    m_previewBtn->setChecked(true);
    previewCard->body()->addWidget(m_video, 1);
    auto *prow = new QHBoxLayout;
    prow->addWidget(m_previewNote, 1);
    prow->addWidget(m_previewBtn);
    previewCard->body()->addLayout(prow);

    auto *reset = new QPushButton("Reset all to defaults");
    reset->setObjectName("danger");

    auto *left = new QWidget;
    auto *ll = new QVBoxLayout(left);
    ll->setContentsMargins(0, 0, 0, 0);
    ll->setSpacing(14);
    ll->addWidget(previewCard);
    ll->addWidget(reset);
    ll->addStretch(1);

    // ---- right: controls
    m_panel = new QWidget;
    m_panelLayout = new QVBoxLayout(m_panel);
    m_panelLayout->setContentsMargins(0, 0, 6, 0);
    m_panelLayout->setSpacing(14);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(m_panel);
    scroll->viewport()->setAutoFillBackground(false);

    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(18);
    left->setMaximumWidth(460);
    lay->addWidget(left, 4);
    lay->addWidget(scroll, 5);

    connect(m_previewBtn, &QPushButton::toggled, this, [this](bool on) {
        m_previewBtn->setText(on ? "Pause preview" : "Resume preview");
        if (on)
            startPreview();
        else
            stopPreview();
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        for (const CamControl &c : m_controls)
            if (!c.readOnly)
                Camera::setControl(m_dev.path, c.id, c.def);
        emit resetRequested(m_dev.name);
        refreshValues();
    });
}

void CameraPage::setDevice(const CamDevice &dev, const QMap<quint32, int> &saved) {
    const bool changed = dev.path != m_dev.path;
    m_dev = dev;
    m_saved = saved;
    if (changed)
        stopPreview();
    rebuild();
    if (m_active && m_previewBtn->isChecked())
        startPreview();
}

void CameraPage::setActive(bool active) {
    m_active = active;
    if (active && m_previewBtn->isChecked() && !m_dev.path.isEmpty())
        startPreview();
    else
        stopPreview();
}

void CameraPage::startPreview() {
    if (m_cam || m_dev.path.isEmpty())
        return;
    QCameraDevice chosen;
    for (const QCameraDevice &d : QMediaDevices::videoInputs())
        if (d.id() == m_dev.path.toUtf8() || d.description() == m_dev.name) {
            chosen = d;
            break;
        }
    if (chosen.isNull()) {
        m_previewNote->setText("Preview unavailable (device not visible to Qt Multimedia)");
        return;
    }
    m_cam = new QCamera(chosen, this);
    m_session = new QMediaCaptureSession(this);
    m_session->setCamera(m_cam);
    m_session->setVideoOutput(m_video);
    connect(m_cam, &QCamera::errorOccurred, this, [this](QCamera::Error, const QString &s) {
        m_previewNote->setText("Preview error: " + s);
    });
    m_cam->start();
    m_previewNote->setText("● Live · " + m_dev.name);
    m_previewNote->setStyleSheet("color:#22e07a");
}

void CameraPage::stopPreview() {
    if (m_cam) {
        m_cam->stop();
        m_session->setCamera(nullptr);
        delete m_cam;
        delete m_session;
        m_cam = nullptr;
        m_session = nullptr;
    }
    m_previewNote->setText("Preview is off");
    m_previewNote->setStyleSheet(QString());
}

void CameraPage::rebuild() {
    // clear panel
    while (QLayoutItem *it = m_panelLayout->takeAt(0)) {
        if (QWidget *w = it->widget())
            w->deleteLater();
        delete it;
    }
    m_widgets.clear();
    m_controls = Camera::controls(m_dev.path);

    const QStringList order = {"Image", "Exposure", "White balance", "Focus & zoom", "Other"};
    QMap<QString, Card *> cards;
    for (const QString &g : order)
        cards[g] = nullptr;

    for (const CamControl &c : m_controls) {
        const QString g = groupOf(c);
        if (!cards[g]) {
            cards[g] = new Card(g);
        }
        Card *card = cards[g];

        auto *row = new QHBoxLayout;
        auto *label = new QLabel(c.name);
        label->setMinimumWidth(120);
        label->setWordWrap(true);
        label->setMaximumWidth(170);
        row->addWidget(label);
        QWidget *w = nullptr;
        const quint32 id = c.id;

        if (c.type == V4L2_CTRL_TYPE_BOOLEAN) {
            auto *cb = new QCheckBox;
            cb->setChecked(c.value != 0);
            connect(cb, &QCheckBox::toggled, this, [this, id](bool on) {
                if (m_refreshing)
                    return;
                Camera::setControl(m_dev.path, id, on ? 1 : 0);
                emit controlChanged(m_dev.name, id, on ? 1 : 0);
                refreshValues();
            });
            row->addStretch(1);
            row->addWidget(cb);
            w = cb;
        } else if (c.type == V4L2_CTRL_TYPE_MENU) {
            auto *cb = new QComboBox;
            cb->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
            cb->setMinimumContentsLength(12);
            for (const auto &m : c.menu)
                cb->addItem(m.second, m.first);
            cb->setCurrentIndex(qMax(0, cb->findData(c.value)));
            connect(cb, &QComboBox::activated, this, [this, id, cb] {
                if (m_refreshing)
                    return;
                const int v = cb->currentData().toInt();
                Camera::setControl(m_dev.path, id, v);
                emit controlChanged(m_dev.name, id, v);
                refreshValues();
            });
            row->addWidget(cb, 1);
            w = cb;
        } else {
            auto *s = new QSlider(Qt::Horizontal);
            s->setRange(c.min, c.max);
            s->setSingleStep(c.step);
            s->setMinimumWidth(90);
            s->setValue(c.value);
            auto *val = new QLabel(QString::number(c.value));
            val->setMinimumWidth(46);
            val->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            val->setObjectName("muted");
            s->setProperty("valueLabel", QVariant::fromValue<QObject *>(val));
            connect(s, &QSlider::valueChanged, this, [this, id, s, val, c](int v) {
                v = c.min + ((v - c.min + c.step / 2) / c.step) * c.step;  // snap to step
                val->setText(QString::number(v));
                if (m_refreshing)
                    return;
                Camera::setControl(m_dev.path, id, v);
                emit controlChanged(m_dev.name, id, v);
            });
            row->addWidget(s, 1);
            row->addWidget(val);
            w = s;
        }
        w->setEnabled(!c.inactive && !c.readOnly);
        label->setEnabled(w->isEnabled());
        m_widgets[id] = w;
        card->body()->addLayout(row);
    }
    for (const QString &g : order)
        if (cards[g])
            m_panelLayout->addWidget(cards[g]);
    if (m_controls.isEmpty()) {
        auto *l = new QLabel("No adjustable controls found for this camera.\n"
                             "Check that you can read /dev/video* (video group).");
        l->setObjectName("muted");
        m_panelLayout->addWidget(l);
    }
    m_panelLayout->addStretch(1);
}

// Re-read values and enabled state (e.g. exposure time becomes editable once auto exposure is off).
void CameraPage::refreshValues() {
    m_refreshing = true;
    const QList<CamControl> now = Camera::controls(m_dev.path);
    for (const CamControl &c : now) {
        QWidget *w = m_widgets.value(c.id);
        if (!w)
            continue;
        w->setEnabled(!c.inactive && !c.readOnly);
        if (auto *cb = qobject_cast<QCheckBox *>(w))
            cb->setChecked(c.value != 0);
        else if (auto *combo = qobject_cast<QComboBox *>(w))
            combo->setCurrentIndex(qMax(0, combo->findData(c.value)));
        else if (auto *s = qobject_cast<QSlider *>(w)) {
            s->setValue(c.value);
            if (auto *val = qobject_cast<QLabel *>(s->property("valueLabel").value<QObject *>()))
                val->setText(QString::number(c.value));
        }
    }
    m_refreshing = false;
}
