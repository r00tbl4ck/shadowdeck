#include "mainwindow.h"
#include "bindingspage.h"
#include "keycolorpage.h"
#include "keymap.h"
#include "lightingpage.h"
#include "preview.h"
#include "theme.h"
#include "widgets.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QApplication>
#include <QTextStream>
#include <QLocalSocket>
#include <QTimer>
#include <unistd.h>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>
#include <cstdio>

namespace { constexpr int kMacroRow = 1000; }

MainWindow::MainWindow() {
    setWindowTitle("ShadowDeck");
    setWindowIcon(appIcon());
    resize(1280, 820);
    setMinimumSize(1040, 640);
    m_store.load();

    auto *root = new QWidget;
    root->setObjectName("root");
    auto *rootLay = new QVBoxLayout(root);
    rootLay->setContentsMargins(0, 0, 0, 0);
    rootLay->setSpacing(0);
    setCentralWidget(root);

    // =============================================================== header
    auto *header = new QFrame;
    header->setObjectName("header");
    header->setFixedHeight(64);
    auto *hl = new QHBoxLayout(header);
    hl->setContentsMargins(20, 0, 20, 0);
    hl->setSpacing(10);

    auto *logo = new QLabel(QString("<span style='color:%1'>&gt;</span> SHADOWDECK<span style='color:%1'>_</span>").arg(Theme::accent));
    logo->setObjectName("logo");
    logo->setTextFormat(Qt::RichText);
    hl->addWidget(logo);
    hl->addStretch(1);

    auto *plabel = new QLabel("Profile");
    plabel->setObjectName("muted");
    m_profileBox = new QComboBox;
    m_profileBox->setMinimumWidth(170);
    auto *newP = new QPushButton("+");
    newP->setToolTip("New profile (copies the current one)");
    newP->setFixedWidth(40);
    auto *delP = new QPushButton("✕");
    delP->setToolTip("Delete this profile");
    delP->setObjectName("danger");
    delP->setFixedWidth(40);
    hl->addWidget(plabel);
    hl->addWidget(m_profileBox);
    hl->addWidget(newP);
    hl->addWidget(delP);
    hl->addSpacing(18);
    m_engineSwitch = new EngineSwitch;
    hl->addWidget(m_engineSwitch);
    rootLay->addWidget(header);
    rootLay->addWidget(new AccentStrip);

    // =============================================================== body
    auto *body = new QWidget;
    auto *bl = new QHBoxLayout(body);
    bl->setContentsMargins(0, 0, 0, 0);
    bl->setSpacing(0);
    rootLay->addWidget(body, 1);

    // ---- sidebar
    auto *side = new QFrame;
    side->setObjectName("sidebar");
    side->setFixedWidth(284);
    auto *sl = new QVBoxLayout(side);
    sl->setContentsMargins(16, 18, 16, 16);
    sl->setSpacing(10);
    auto *dl = new QLabel("DEVICES");
    dl->setObjectName("cardTitle");
    sl->addWidget(dl);
    m_cards = new QVBoxLayout;
    m_cards->setSpacing(8);
    sl->addLayout(m_cards);
    sl->addSpacing(10);
    auto *autoLabel = new QLabel("AUTOMATION");
    autoLabel->setObjectName("cardTitle");
    sl->addWidget(autoLabel);
    m_macroCard = new DeviceCard("Macros", "macro");
    sl->addWidget(m_macroCard);
    sl->addStretch(1);
    m_daemon = new QLabel;
    m_daemon->setObjectName("muted");
    m_daemon->setWordWrap(true);
    m_daemon->setTextFormat(Qt::RichText);
    sl->addWidget(m_daemon);
    auto *refresh = new QPushButton("Refresh devices");
    sl->addWidget(refresh);
    auto *startup = new QCheckBox("Run in background at login");
    startup->setToolTip("Installs a systemd user service so macros work even when this window is closed");
    startup->setChecked(daemonCmd({"is-enabled"}) == 0);
    connect(startup, &QCheckBox::toggled, this, [this](bool on) {
        if (on) {
            writeServiceUnit();
            daemonCmd({"daemon-reload"}, true);
            daemonCmd({"enable", "--now"}, true);
        } else {
            daemonCmd({"disable", "--now"}, true);
        }
        QTimer::singleShot(600, this, &MainWindow::pollDaemon);
    });
    sl->addWidget(startup);
    m_deviceGroup = new QButtonGroup(this);
    m_deviceGroup->setExclusive(true);
    m_deviceGroup->addButton(m_macroCard, kMacroRow);
    connect(m_macroCard, &QAbstractButton::clicked, this, [this] { selectDevice(kMacroRow); });
    bl->addWidget(side);

    // ---- content
    m_ambient = new AmbientFrame;
    auto *content = m_ambient;
    auto *cl = new QVBoxLayout(content);
    cl->setContentsMargins(28, 20, 28, 12);
    cl->setSpacing(6);
    m_title = new QLabel("No device");
    m_title->setObjectName("h1");
    m_subtitle = new QLabel;
    m_subtitle->setObjectName("muted");
    cl->addWidget(m_title);
    cl->addWidget(m_subtitle);

    m_navBar = new QWidget;
    auto *navRow = new QHBoxLayout(m_navBar);
    navRow->setContentsMargins(0, 0, 0, 0);
    navRow->setSpacing(0);
    m_nav = new QButtonGroup(this);
    m_nav->setExclusive(true);
    const QStringList names = {"Lighting && DPI", "Per-key colours", "Macros", "Camera settings"};
    QList<QPushButton *> &navBtns = m_navBtns;
    for (int i = 0; i < 4; ++i) {
        auto *b = new QPushButton(names[i]);
        b->setProperty("nav", true);
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        m_nav->addButton(b, i);
        navRow->addWidget(b);
        navBtns << b;
    }
    m_navKeys = navBtns[1];
    navBtns[0]->setChecked(true);
    navRow->addStretch(1);
    cl->addSpacing(6);
    cl->addWidget(m_navBar);
    auto *line = new QFrame;
    m_navLine = line;
    line->setFrameShape(QFrame::HLine);
    line->setStyleSheet("color:#232726;background:#232726;max-height:1px;");
    cl->addWidget(line);
    cl->addSpacing(8);

    m_lighting = new LightingPage(m_client);
    m_keys = new KeyColorPage(m_client);
    m_bindings = new BindingsPage(m_store, m_engine);
    m_pages = new QStackedWidget;
    m_pages->addWidget(m_lighting);
    auto *keyScroll = new QScrollArea;
    keyScroll->setWidgetResizable(true);
    keyScroll->setFrameShape(QFrame::NoFrame);
    keyScroll->setWidget(m_keys);
    m_pages->addWidget(keyScroll);
    m_pages->addWidget(m_bindings);
    m_camera = new CameraPage;
    m_pages->addWidget(m_camera);
    cl->addWidget(m_pages, 1);
    bl->addWidget(content, 1);

    // ---- status bar
    m_engineStatus = new QLabel("Engine off");
    statusBar()->addPermanentWidget(m_engineStatus);
    statusBar()->setSizeGripEnabled(false);

    // =============================================================== wiring
    connect(refresh, &QPushButton::clicked, this, &MainWindow::refreshDevices);
    connect(m_nav, &QButtonGroup::idClicked, this, &MainWindow::showPage);
    connect(m_profileBox, &QComboBox::currentTextChanged, this, [this](const QString &n) {
        if (!m_loading && !n.isEmpty())
            loadProfile(n);
    });
    connect(newP, &QPushButton::clicked, this, [this] {
        bool ok = false;
        const QString n = QInputDialog::getText(this, "New profile", "Name (starts as a copy of the current profile):",
                                                QLineEdit::Normal, "", &ok);
        if (ok && m_store.create(n)) {
            m_store.save();
            fillProfileBox();
            loadProfile(n.trimmed());
        } else if (ok) {
            QMessageBox::warning(this, "New profile", "That name is empty or already used.");
        }
    });
    connect(delP, &QPushButton::clicked, this, [this] {
        const QString n = m_profileBox->currentText();
        if (QMessageBox::question(this, "Delete profile", QString("Delete profile “%1”?").arg(n)) != QMessageBox::Yes)
            return;
        if (m_store.remove(n)) {
            m_store.save();
            fillProfileBox();
            loadProfile(m_store.current().name);
        } else {
            QMessageBox::information(this, "Delete profile", "The last profile can't be deleted.");
        }
    });
    connect(m_engineSwitch, &QAbstractButton::toggled, this, &MainWindow::toggleEngine);
    connect(m_bindings, &BindingsPage::changed, this, &MainWindow::syncEngine);

    auto toStatus = [this](const QString &s) { statusBar()->showMessage(s, 6000); };
    connect(m_lighting, &LightingPage::status, this, toStatus);
    connect(m_lighting, &LightingPage::ambient, m_ambient, &AmbientFrame::setGlow);
    connect(m_lighting, &LightingPage::driverModeToggled, this, [this](bool on) {
        m_store.driverMode = on;
        m_store.save();  // the daemon picks it up and switches the mouse; it also restores the saved DPI
        statusBar()->showMessage(on ? "Side buttons enabled (driver mode)" : "Driver mode off: factory button behaviour", 5000);
    });
    connect(m_camera, &CameraPage::controlChanged, this, [this](const QString &dev, quint32 id, int v) {
        m_store.current().camera[dev][id] = v;
        m_store.save();
    });
    connect(m_camera, &CameraPage::resetRequested, this, [this](const QString &dev) {
        m_store.current().camera.remove(dev);
        m_store.save();
    });
    connect(m_keys, &KeyColorPage::status, this, toStatus);
    connect(m_lighting, &LightingPage::applied, this, [this](const QString &serial, const LightSettings &s) {
        m_store.current().light[serial] = s;
        m_store.save();
        for (int i = 0; i < m_devices.size(); ++i)
            if (m_devices[i].serial == serial)
                updateCardColor(i);
    });
    connect(m_keys, &KeyColorPage::applied, this, [this](const QString &serial, const QStringList &keys) {
        LightSettings &s = m_store.current().light[serial];
        s.effect = "custom";
        s.keys = keys;
        m_store.save();
        for (int i = 0; i < m_devices.size(); ++i)
            if (m_devices[i].serial == serial) {
                updateCardColor(i);
                m_lighting->setDevice(m_devices[i], s);  // keep the hero preview in sync
            }
    });
    fillProfileBox();
    refreshDevices();
    applyProfile();
    updateMacroCard();
    // The macro engine runs in the background daemon; this window just shows and controls it.
    auto *poll = new QTimer(this);
    connect(poll, &QTimer::timeout, this, &MainWindow::pollDaemon);
    poll->start(1500);
    pollDaemon();
}

void MainWindow::bringUp() {
    showNormal();
    raise();
    activateWindow();
}

MainWindow::~MainWindow() { m_engine.stop(); }

// systemctl --user <verb> shadowdeck. Returns the exit code (or starts it detached).
int MainWindow::daemonCmd(const QStringList &args, bool detached) {
    QStringList a{"--user"};
    a << args;
    if (args.first() != "daemon-reload")
        a << "shadowdeck";
    if (detached) {
        QProcess::startDetached("systemctl", a);
        return 0;
    }
    QProcess p;
    p.start("systemctl", a);
    if (!p.waitForFinished(1500))
        return -1;
    return p.exitCode();
}

void MainWindow::writeServiceUnit() {
    const QString dir = QDir::homePath() + "/.config/systemd/user";
    QDir().mkpath(dir);
    QFile f(dir + "/shadowdeck.service");
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
        QTextStream(&f) << "[Unit]\nDescription=ShadowDeck macro daemon\n\n[Service]\n"
                        << "ExecStart=" << QApplication::applicationFilePath() << " --daemon\n"
                        << "Restart=on-failure\nRestartSec=10\n\n[Install]\nWantedBy=default.target\n";
}

QString MainWindow::askDaemon(const QString &cmd) {
    QLocalSocket s;
    s.connectToServer(QString("shadowdeck-daemon-%1").arg(getuid()));
    if (!s.waitForConnected(150))
        return {};
    s.write((cmd + "\n").toUtf8());
    s.flush();
    if (!s.waitForReadyRead(400))
        return {};
    return QString::fromUtf8(s.readAll()).trimmed();
}

void MainWindow::pollDaemon() {
    const QString r = askDaemon("status");
    const bool on = r.startsWith("on|");
    {
        QSignalBlocker b(m_engineSwitch);
        m_engineSwitch->setChecked(on);
    }
    m_engineSwitch->update();
    m_engineStatus->setText(r.isEmpty() ? "Background daemon not running" : "Daemon: " + r.section('|', 1));
}

void MainWindow::fillProfileBox() {
    m_loading = true;
    m_profileBox->clear();
    m_profileBox->addItems(m_store.names());
    m_profileBox->setCurrentText(m_store.current().name);
    m_loading = false;
}

// Settings for the UI. Never inserts into the profile, so merely selecting a device
// cannot make applyProfile() touch hardware the user hasn't configured.
LightSettings MainWindow::settingsFor(const RazerDevice &d) {
    const auto &map = m_store.current().light;
    if (map.contains(d.serial))
        return map[d.serial];
    LightSettings s;
    s.effect = d.supportsEffect("Static") ? "static" : "none";
    return s;
}

void MainWindow::updateCardColor(int row) {
    if (row < 0 || row >= m_devices.size() || row >= m_deviceCards.size())
        return;
    const LightSettings s = settingsFor(m_devices[row]);
    const bool rainbow = s.effect == "spectrum" || s.effect.startsWith("wave") || s.effect == "custom" ||
                         s.effect == "breath_random";
    m_deviceCards[row]->setLightColor(s.color, rainbow, s.effect == "none");
}

void MainWindow::refreshDevices() {
    for (DeviceCard *c : m_deviceCards) {
        m_deviceGroup->removeButton(c);
        delete c;
    }
    m_deviceCards.clear();
    m_devices.clear();
    m_cams = Camera::listRazer();
    m_current = -1;

    if (!m_client.connectDaemon()) {
        m_daemon->setText("<span style='color:#e06c75'>OpenRazer daemon not available.</span><br>"
                          "Install <tt>openrazer-daemon</tt> and <tt>openrazer-driver-dkms</tt>, then run "
                          "<tt>systemctl --user enable --now openrazer-daemon</tt>.<br><small>" +
                          m_client.lastError().toHtmlEscaped() + "</small>");
    } else {
        m_devices = m_client.devices();
        m_daemon->setText(QString("<span style='color:%1'>●</span> OpenRazer %2 · %3 device(s)")
                              .arg(Theme::accent, m_client.daemonVersion().toHtmlEscaped())
                              .arg(m_devices.size()));
        for (int i = 0; i < m_devices.size(); ++i) {
            QString shortName = Keymap::prettyDevice(m_devices[i].name);
            if (shortName.startsWith("Razer "))
                shortName = shortName.mid(6);
            auto *card = new DeviceCard(shortName, m_devices[i].type);
            m_cards->addWidget(card);
            m_deviceGroup->addButton(card, i);
            m_deviceCards << card;
            connect(card, &QAbstractButton::clicked, this, [this, i] { selectDevice(i); });
            updateCardColor(i);
        }
    }
    for (int i = 0; i < m_cams.size(); ++i) {
        QString shortName = m_cams[i].name;
        if (shortName.startsWith("Razer "))
            shortName = shortName.mid(6);
        const int row = m_devices.size() + i;
        auto *card = new DeviceCard(shortName, "camera");
        m_cards->addWidget(card);
        m_deviceGroup->addButton(card, row);
        m_deviceCards << card;
        connect(card, &QAbstractButton::clicked, this, [this, row] { selectDevice(row); });
    }
    selectDevice(m_deviceCards.isEmpty() ? -1 : 0);
}

void MainWindow::selectCamera(int idx) {
    const CamDevice &cam = m_cams[idx];
    m_title->setText(Keymap::prettyDevice(cam.name));
    m_subtitle->setText("Webcam  ·  " + cam.path);
    m_camera->setDevice(cam, m_store.current().camera.value(cam.name));
    for (int i = 0; i < m_navBtns.size(); ++i)
        m_navBtns[i]->setVisible(i == 3);
    m_navBar->setVisible(true);
    m_navLine->setVisible(true);
    showPage(3);
    m_ambient->setGlow(QColor(Theme::accent));
}

void MainWindow::selectMacros() {
    m_current = kMacroRow;
    m_macroCard->setChecked(true);
    m_title->setText("Macros");
    m_subtitle->setText("One list for all your devices: remap any mouse button or key to a shortcut, text, macro or command");
    m_navBar->setVisible(false);
    m_navLine->setVisible(false);
    showPage(2);
    m_ambient->setGlow(QColor(Theme::accent));
}

void MainWindow::updateMacroCard() {
    const int n = m_store.current().bindings.size();
    m_macroCard->setSubtitle(n == 0 ? "No bindings yet" : QString("%1 binding%2").arg(n).arg(n == 1 ? "" : "s"));
}

void MainWindow::selectDevice(int row) {
    if (row == kMacroRow) {
        selectMacros();
        return;
    }
    m_current = row;
    if (row >= m_devices.size() && row - m_devices.size() < m_cams.size()) {
        if (row < m_deviceCards.size())
            m_deviceCards[row]->setChecked(true);
        selectCamera(row - m_devices.size());
        return;
    }
    if (row < 0 || row >= m_devices.size()) {
        m_title->setText("No device found");
        m_subtitle->setText("Plug in a Razer device and click “Refresh devices”.");
        m_lighting->setEnabled(false);
        m_navKeys->setVisible(false);
        return;
    }
    const RazerDevice &d = m_devices[row];
    if (row < m_deviceCards.size())
        m_deviceCards[row]->setChecked(true);
    m_title->setText(Keymap::prettyDevice(d.name));
    m_subtitle->setText(d.type.left(1).toUpper() + d.type.mid(1) +
                        (d.hasMatrix() ? QString("  ·  per-key RGB (%1×%2)").arg(d.rows).arg(d.cols) : QString()));
    const LightSettings s = settingsFor(d);
    m_lighting->setDevice(d, s);
    m_lighting->setDriverMode(m_store.driverMode);
    m_keys->setDevice(d, s);
    for (int i = 0; i < m_navBtns.size(); ++i)
        m_navBtns[i]->setVisible(i == 0 || (i == 1 && d.hasMatrix()));
    m_navBar->setVisible(true);
    m_navLine->setVisible(true);
    if ((!d.hasMatrix() && m_pages->currentIndex() == 1) || m_pages->currentIndex() >= 2)
        showPage(0);
}

void MainWindow::showPage(int page) {
    m_pages->setCurrentIndex(page);
    m_camera->setActive(page == 3);
    if (auto *b = m_nav->button(page))
        b->setChecked(true);
}

void MainWindow::showDevice(int row, int page) {
    selectDevice(row);
    showPage(page);
}

void MainWindow::loadProfile(const QString &name) {
    if (!m_store.select(name))
        return;
    m_store.save();
    m_loading = true;
    m_profileBox->setCurrentText(name);
    m_loading = false;
    m_bindings->reload();
    applyProfile();
    syncEngine();
}

void MainWindow::applyProfile() {
    QStringList failed;
    for (const RazerDevice &d : m_devices) {
        const auto &map = m_store.current().light;
        if (!map.contains(d.serial))
            continue;  // never configured: leave the hardware alone
        if (!m_client.applySettings(d, map[d.serial]))
            failed << d.name;
    }
    applyCameras();
    for (int i = 0; i < m_devices.size(); ++i)
        updateCardColor(i);
    selectDevice(m_current);
    if (!failed.isEmpty())
        statusBar()->showMessage("Could not apply to: " + failed.join(", ") + " — " + m_client.lastError(), 8000);
    else if (!m_devices.isEmpty())
        statusBar()->showMessage("Profile “" + m_store.current().name + "” applied", 4000);
}

void MainWindow::toggleEngine(bool on) {
    writeServiceUnit();
    daemonCmd({"daemon-reload"}, true);
    daemonCmd({on ? "start" : "stop"}, true);
    QTimer::singleShot(700, this, &MainWindow::pollDaemon);
}

// Bindings changed: the daemon watches profiles.json, but nudge it so the change is instant.
void MainWindow::syncEngine() {
    updateMacroCard();
    askDaemon("reload");
}

// Camera settings reset when the webcam is replugged, so re-apply what the profile remembers.
void MainWindow::applyCameras() {
    for (const CamDevice &cam : m_cams) {
        const QMap<quint32, int> saved = m_store.current().camera.value(cam.name);
        if (saved.isEmpty())
            continue;
        // automatic modes first (they make dependent controls writable), then the rest
        const QList<CamControl> ctrls = Camera::controls(cam.path);
        for (int pass = 0; pass < 2; ++pass)
            for (const CamControl &c : ctrls) {
                const bool isMode = c.max <= 3 && c.min >= 0 && (c.name.contains("Auto", Qt::CaseInsensitive));
                if ((pass == 0) != isMode || !saved.contains(c.id))
                    continue;
                Camera::setControl(cam.path, c.id, saved.value(c.id));
            }
    }
}
