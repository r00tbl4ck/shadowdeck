#include "lightingpage.h"
#include "preview.h"
#include "widgets.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {
QString shortLabel(const QString &id) {
    static const QMap<QString, QString> m = {
        {"static", "Static"},    {"breath", "Breathing"},    {"breath_random", "Random breath"},
        {"spectrum", "Spectrum"}, {"wave_right", "Wave right"}, {"wave_left", "Wave left"},
        {"reactive", "Reactive"}, {"none", "Off"},            {"custom", "Per-key"},
        {"breath_dual", "Dual breath"}, {"ripple", "Ripple"}, {"ripple_random", "Random ripple"},
    };
    return m.value(id, id);
}

QPushButton *chip(const QString &text) {
    auto *b = new QPushButton(text);
    b->setProperty("chip", true);
    b->setCheckable(true);
    b->setCursor(Qt::PointingHandCursor);
    return b;
}
}

LightingPage::LightingPage(RazerClient &client, QWidget *parent) : QWidget(parent), m_client(client) {
    m_timer.setSingleShot(true);
    m_timer.setInterval(180);
    connect(&m_timer, &QTimer::timeout, this, &LightingPage::apply);

    // ---- effect tiles
    auto *effectCard = new Card("Effect");
    m_tileGrid = new QGridLayout;
    m_tileGrid->setSpacing(10);
    effectCard->body()->addLayout(m_tileGrid);
    m_tileGroup = new QButtonGroup(this);
    m_tileGroup->setExclusive(true);

    // ---- colour
    m_colorCard = new Card("Colour");
    m_swatches = new SwatchRow;
    m_hex = new QLabel;
    m_hex->setObjectName("muted");
    auto *crow = new QHBoxLayout;
    crow->addWidget(m_swatches);
    crow->addStretch(1);
    crow->addWidget(m_hex);
    m_colorCard->body()->addLayout(crow);

    // ---- second colour (dual breathing)
    m_color2Card = new Card("Second colour");
    m_swatches2 = new SwatchRow;
    m_color2Card->body()->addWidget(m_swatches2);

    // ---- reactive speed
    m_speedCard = new Card("Reaction speed");
    m_speedGroup = new QButtonGroup(this);
    m_speedGroup->setExclusive(true);
    auto *srow = new QHBoxLayout;
    srow->setSpacing(8);
    const char *speedNames[] = {"Slow", "Medium", "Fast"};
    for (int i = 1; i <= 3; ++i) {
        QPushButton *b = chip(speedNames[i - 1]);
        m_speedGroup->addButton(b, i);
        srow->addWidget(b);
    }
    srow->addStretch(1);
    m_speedCard->body()->addLayout(srow);

    // ---- zones (mice with separate logo / scroll-wheel lighting)
    m_zoneCard = new Card("Zone");
    m_zoneGroup = new QButtonGroup(this);
    m_zoneGroup->setExclusive(true);
    auto *zrow = new QHBoxLayout;
    zrow->setSpacing(8);
    const char *zoneNames[] = {"All zones", "Logo", "Scroll wheel"};
    for (int i = 0; i < 3; ++i) {
        QPushButton *b = chip(zoneNames[i]);
        m_zoneGroup->addButton(b, i);
        zrow->addWidget(b);
    }
    zrow->addStretch(1);
    m_zoneCard->body()->addLayout(zrow);
    m_zoneGroup->button(0)->setChecked(true);

    // ---- brightness
    m_brightCard = new Card("Brightness");
    m_brightness = new QSlider(Qt::Horizontal);
    m_brightness->setRange(0, 100);
    m_brightLabel = new QLabel("100%");
    m_brightLabel->setMinimumWidth(48);
    m_brightLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    auto *brow = new QHBoxLayout;
    brow->addWidget(m_brightness, 1);
    brow->addSpacing(8);
    brow->addWidget(m_brightLabel);
    m_brightCard->body()->addLayout(brow);

    // ---- sensor
    m_sensorCard = new Card("Sensor");
    m_dpiSlider = new QSlider(Qt::Horizontal);
    m_dpiSlider->setRange(100, 20000);
    m_dpiSlider->setSingleStep(50);
    m_dpiSlider->setPageStep(100);
    m_dpiSpin = new QSpinBox;
    m_dpiSpin->setRange(100, 20000);
    m_dpiSpin->setSingleStep(50);
    m_dpiSpin->setSuffix(" DPI");
    m_dpiSpin->setFixedWidth(110);
    m_dpiSpin->setAlignment(Qt::AlignCenter);
    auto *drow = new QHBoxLayout;
    drow->addWidget(m_dpiSlider, 1);
    drow->addSpacing(8);
    drow->addWidget(m_dpiSpin);
    m_sensorCard->body()->addLayout(drow);

    auto *chips = new QHBoxLayout;
    chips->setSpacing(8);
    for (int v : {400, 800, 1200, 1600, 3200}) {
        QPushButton *c = chip(QString::number(v));
        m_dpiChips << c;
        chips->addWidget(c);
        connect(c, &QPushButton::clicked, this, [this, v] { m_dpiSpin->setValue(v); });
    }
    chips->addStretch(1);
    m_sensorCard->body()->addLayout(chips);

    m_pollRow = new QWidget;
    auto *prow = new QHBoxLayout(m_pollRow);
    prow->setContentsMargins(0, 4, 0, 0);
    prow->setSpacing(8);
    auto *plabel = new QLabel("Polling rate");
    plabel->setObjectName("muted");
    prow->addWidget(plabel);
    m_pollGroup = new QButtonGroup(this);
    m_pollGroup->setExclusive(true);
    for (int v : {125, 500, 1000}) {
        QPushButton *c = chip(QString("%1 Hz").arg(v));
        m_pollGroup->addButton(c, v);
        prow->addWidget(c);
    }
    prow->addStretch(1);
    m_sensorCard->body()->addWidget(m_pollRow);

    m_driverBox = new QCheckBox("Side-button support (driver mode)");
    m_driverBox->setToolTip("ON: every button reports to Linux, so macros can use the side buttons.\n"
                            "OFF: the mouse keeps its factory behaviour; side buttons send nothing and DPI feels like it did before.");
    connect(m_driverBox, &QCheckBox::toggled, this, &LightingPage::driverModeToggled);
    m_sensorCard->body()->addWidget(m_driverBox);

    m_hero = new DevicePreview;
    m_hero->setFixedHeight(220);
    connect(m_hero, &DevicePreview::ambient, this, &LightingPage::ambient);

    // ---- layout (scrollable)
    auto *content = new QWidget;
    auto *cl = new QVBoxLayout(content);
    cl->setContentsMargins(0, 0, 6, 0);
    cl->setSpacing(14);
    cl->addWidget(m_zoneCard);
    cl->addWidget(effectCard);
    cl->addWidget(m_colorCard);
    cl->addWidget(m_color2Card);
    cl->addWidget(m_speedCard);
    cl->addWidget(m_brightCard);
    cl->addWidget(m_sensorCard);
    cl->addStretch(1);
    auto *scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(content);
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(14);
    lay->addWidget(m_hero);
    lay->addWidget(scroll, 1);

    // ---- wiring
    connect(m_swatches, &SwatchRow::colorChanged, this, [this](const QColor &c) {
        m_hex->setText(c.name().toUpper());
        for (EffectTile *t : m_tiles)
            t->setPreviewColor(c);
        updateHero();
        scheduleApply();
    });
    connect(m_swatches2, &SwatchRow::colorChanged, this, [this](const QColor &c) {
        for (EffectTile *t : m_tiles)
            t->setPreviewColor2(c);
        updateHero();
        scheduleApply();
    });
    connect(m_speedGroup, &QButtonGroup::idClicked, this, [this] {
        updateHero();
        scheduleApply();
    });
    connect(m_zoneGroup, &QButtonGroup::idClicked, this, [this](int id) {
        switchZone(id == 0 ? QString() : id == 1 ? "Logo" : "Scroll");
    });
    connect(m_brightness, &QSlider::valueChanged, this, [this](int v) {
        m_brightLabel->setText(QString("%1%").arg(v));
        updateHero();
        scheduleApply();
    });
    connect(m_dpiSlider, &QSlider::valueChanged, this, [this](int v) {
        v = qMax(100, (v + 25) / 50 * 50);
        QSignalBlocker b(m_dpiSpin);
        m_dpiSpin->setValue(v);
        for (QPushButton *c : m_dpiChips)
            c->setChecked(c->text().toInt() == v);
        scheduleApply();
    });
    connect(m_dpiSpin, &QSpinBox::valueChanged, this, [this](int v) {
        {
            QSignalBlocker b(m_dpiSlider);
            m_dpiSlider->setValue(v);
        }
        for (QPushButton *c : m_dpiChips)
            c->setChecked(c->text().toInt() == v);
        scheduleApply();
    });
    connect(m_pollGroup, &QButtonGroup::idClicked, this, [this] { scheduleApply(); });
    setEnabled(false);
}

QString LightingPage::currentEffect() const {
    if (auto *t = qobject_cast<EffectTile *>(m_tileGroup->checkedButton()))
        return t->id();
    return "static";
}

ZoneLight LightingPage::controlsZone() const { return {currentEffect(), m_swatches->color(), m_swatches2->color()}; }

void LightingPage::updateColorEnabled() {
    bool uses = false;
    const QString eff = currentEffect();
    for (const EffectInfo &e : effectList())
        if (e.id == eff)
            uses = e.usesColor;
    m_swatches->setEnabled(uses);
    m_colorCard->setToolTip(uses ? QString() : "This effect doesn't use a single colour");
    m_color2Card->setVisible(eff == "breath_dual");
    m_speedCard->setVisible(eff == "reactive");
}

void LightingPage::loadZoneControls(const ZoneLight &z) {
    for (EffectTile *t : m_tiles) {
        t->setPreviewColor(z.color);
        t->setPreviewColor2(z.color2);
    }
    m_tileGroup->setExclusive(true);
    bool found = false;
    for (EffectTile *t : m_tiles)
        if (t->id() == z.effect) {
            t->setChecked(true);
            found = true;
        }
    if (!found && !m_tiles.isEmpty())
        m_tiles.first()->setChecked(true);
    m_swatches->setColor(z.color);
    m_swatches2->setColor(z.color2);
    m_hex->setText(z.color.name().toUpper());
}

void LightingPage::switchZone(const QString &sel) {
    if (sel == m_zoneSel)
        return;
    const ZoneLight cur = controlsZone();  // commit the zone we are leaving
    if (m_zoneSel.isEmpty()) {
        m_loaded.effect = cur.effect;
        m_loaded.color = cur.color;
        m_loaded.color2 = cur.color2;
    } else {
        m_zones[m_zoneSel] = cur;
    }
    m_zoneSel = sel;
    const ZoneLight mainZ{m_loaded.effect, m_loaded.color, m_loaded.color2};
    if (!sel.isEmpty() && m_zones.isEmpty()) {
        m_zones["Logo"] = mainZ;
        m_zones["Scroll"] = mainZ;
    }
    m_loading = true;
    loadZoneControls(sel.isEmpty() ? mainZ : m_zones.value(sel, mainZ));
    m_loading = false;
    updateColorEnabled();
    updateHero();
}

void LightingPage::setDevice(const RazerDevice &dev, const LightSettings &s) {
    m_loading = true;
    m_timer.stop();
    m_dev = dev;
    m_loaded = s;
    m_zones = s.zones;
    m_zoneSel = s.zones.isEmpty() ? QString() : "Logo";
    const bool hasZones = dev.has("setLogoStatic") || dev.has("setScrollStatic");
    m_zoneCard->setVisible(hasZones);
    if (!hasZones) {
        m_zoneSel.clear();
        m_zones.clear();
    }
    m_zoneGroup->button(m_zoneSel.isEmpty() ? 0 : 1)->setChecked(true);
    setEnabled(true);

    // effect tiles for what this device can do
    for (EffectTile *t : m_tiles) {
        m_tileGroup->removeButton(t);
        delete t;
    }
    m_tiles.clear();
    int n = 0;
    for (const EffectInfo &e : effectList()) {
        if (!dev.supportsEffect(e.method))
            continue;
        if (e.id == "custom" && !dev.hasMatrix())
            continue;
        auto *t = new EffectTile(e.id, shortLabel(e.id));
        t->setPreviewColor(s.color);
        t->setPreviewColor2(s.color2);
        m_tileGroup->addButton(t);
        m_tileGrid->addWidget(t, n / 4, n % 4);
        m_tiles << t;
        connect(t, &QAbstractButton::clicked, this, [this] {
            updateColorEnabled();
            updateHero();
            scheduleApply();
        });
        ++n;
    }
    const ZoneLight start = m_zoneSel.isEmpty() ? ZoneLight{s.effect, s.color, s.color2} : m_zones.value(m_zoneSel);
    loadZoneControls(start);
    if (auto *sb = m_speedGroup->button(qBound(1, s.speed, 3)))
        sb->setChecked(true);
    updateColorEnabled();

    m_brightCard->setVisible(dev.supportsBrightness());
    const int bright = dev.supportsBrightness() ? m_client.brightness(dev) : s.brightness;
    m_brightness->setValue(bright);
    m_brightLabel->setText(QString("%1%").arg(bright));

    const bool hasDpi = dev.has("setDPI");
    const bool hasPoll = dev.has("setPollRate");
    m_sensorCard->setVisible(hasDpi || hasPoll);
    m_dpiSlider->setVisible(hasDpi);
    m_dpiSpin->setVisible(hasDpi);
    for (QPushButton *c : m_dpiChips)
        c->setVisible(hasDpi);
    m_pollRow->setVisible(hasPoll);
    m_driverBox->setVisible(dev.type == "mouse" && dev.has("setDeviceMode"));
    if (hasDpi) {
        const int max = m_client.maxDpi(dev);
        if (max > 0) {
            m_dpiSlider->setMaximum(max);
            m_dpiSpin->setMaximum(max);
        }
        const int cur = s.dpi > 0 ? s.dpi : m_client.dpi(dev).first;
        if (cur > 0) {
            m_dpiSlider->setValue(cur);
            m_dpiSpin->setValue(cur);
            for (QPushButton *c : m_dpiChips)
                c->setChecked(c->text().toInt() == cur);
        }
    }
    if (hasPoll) {
        const int pr = s.pollRate > 0 ? s.pollRate : m_client.pollRate(dev);
        if (auto *b = m_pollGroup->button(pr))
            b->setChecked(true);
        else if (auto *c = m_pollGroup->checkedButton()) {
            m_pollGroup->setExclusive(false);
            c->setChecked(false);
            m_pollGroup->setExclusive(true);
        }
    }
    m_loading = false;
    m_hero->setDevice(dev.type, dev.rows, dev.cols);
    updateHero();
}

void LightingPage::updateHero() {
    m_hero->setState(gather());
}

LightSettings LightingPage::gather() const {
    LightSettings s = m_loaded;  // keeps per-key data
    const ZoneLight cur = controlsZone();
    if (m_zoneSel.isEmpty()) {
        const bool same = cur.effect == m_loaded.effect && cur.color == m_loaded.color && cur.color2 == m_loaded.color2;
        s.effect = cur.effect;
        s.color = cur.color;
        s.color2 = cur.color2;
        s.zones = same ? m_zones : QMap<QString, ZoneLight>();  // editing "All zones" links them again
    } else {
        s.zones = m_zones;
        s.zones[m_zoneSel] = cur;
    }
    s.speed = qMax(1, m_speedGroup->checkedId());
    s.brightness = m_brightness->value();
    s.dpi = m_dpiSpin->isVisible() ? m_dpiSpin->value() : 0;
    s.pollRate = m_pollRow->isVisible() ? qMax(0, m_pollGroup->checkedId()) : 0;
    return s;
}

void LightingPage::scheduleApply() {
    if (!m_loading && m_dev.serial.size())
        m_timer.start();
}

void LightingPage::apply() {
    const LightSettings s = gather();
    if (m_client.applySettings(m_dev, s)) {
        m_loaded = s;
        m_zones = s.zones;
        if (s.zones.isEmpty() && !m_zoneSel.isEmpty()) {
            m_zoneSel.clear();
            m_zoneGroup->button(0)->setChecked(true);
        }
        emit applied(m_dev.serial, s);
        emit status("Saved to profile · " + m_dev.name);
    } else {
        emit status("Failed: " + m_client.lastError());
    }
}

void LightingPage::setDriverMode(bool on) {
    QSignalBlocker b(m_driverBox);
    m_driverBox->setChecked(on);
}
