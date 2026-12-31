#include "bindingspage.h"
#include <QGridLayout>
#include <QComboBox>
#include "keymap.h"
#include "widgets.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

namespace {
const char *typeLabel(const QString &t) {
    if (t == "combo") return "Key / combo";
    if (t == "media") return "Media key";
    if (t == "mouse") return "Mouse button";
    if (t == "macro") return "Macro";
    if (t == "text") return "Type text";
    if (t == "open") return "Open app / link";
    if (t == "dpi") return "DPI";
    if (t == "light") return "Lighting";
    if (t == "profile") return "Switch profile";
    if (t == "none") return "Disabled";
    return "Run command";
}

struct Preset { const char *id; const char *label; };
QList<Preset> presetsFor(const QString &t) {
    if (t == "media")
        return {{"playpause", "Play / Pause"}, {"nextsong", "Next track"}, {"previoussong", "Previous track"},
                {"stop", "Stop"}, {"volumeup", "Volume up"}, {"volumedown", "Volume down"}, {"mute", "Mute"}};
    if (t == "mouse")
        return {{"left", "Left click"}, {"right", "Right click"}, {"middle", "Middle click"}, {"back", "Back button"},
                {"forward", "Forward button"}, {"scrollup", "Scroll up"}, {"scrolldown", "Scroll down"}};
    if (t == "dpi")
        return {{"up", "Next higher DPI step"}, {"down", "Next lower DPI step"}, {"cycle", "Cycle DPI steps (400 / 800 / 1200 / 1600 / 3200)"},
                {"400", "Set 400 DPI"}, {"800", "Set 800 DPI"}, {"1200", "Set 1200 DPI"}, {"1600", "Set 1600 DPI"},
                {"3200", "Set 3200 DPI"}};
    if (t == "light")
        return {{"up", "Brighter lights"}, {"down", "Dimmer lights"}, {"toggle", "Lights on / off"}};
    return {};
}
bool isPresetType(const QString &t) { return t == "media" || t == "mouse" || t == "dpi" || t == "light" || t == "profile"; }

QString describe(const Binding &b) {
    if (isPresetType(b.type) && b.type != "profile")
        for (const Preset &p : presetsFor(b.type))
            if (b.data == p.id)
                return p.label;
    if (b.type == "profile")
        return b.data == "next" ? "Next profile" : "Profile: " + b.data;
    if (b.type == "none")
        return "Button does nothing";
    return b.data;
}
}

// ---------------------------------------------------------------- dialog

BindingDialog::BindingDialog(InputEngine &engine, const Binding &b, QWidget *parent)
    : QDialog(parent), m_engine(engine), m_device(b.device), m_code(b.code) {
    setWindowTitle("Button binding");
    setMinimumWidth(680);

    // ---- step 1: which button
    auto *inCard = new Card("1 · Which button?");
    m_inputName = new QLabel;
    m_inputName->setObjectName("h1");
    m_inputDevice = new QLabel;
    m_inputDevice->setObjectName("muted");
    auto *names = new QVBoxLayout;
    names->setSpacing(2);
    names->addWidget(m_inputName);
    names->addWidget(m_inputDevice);
    m_learn = new QPushButton("Press to learn…");
    m_learn->setObjectName("primary");
    m_learn->setMinimumHeight(40);
    m_learn->setMinimumWidth(160);
    auto *inRow = new QHBoxLayout;
    inRow->addLayout(names, 1);
    inRow->addWidget(m_learn);
    inCard->body()->addLayout(inRow);

    // ---- step 2: what should it do
    auto *actCard = new Card("2 · What should it do?");
    m_types = new QButtonGroup(this);
    auto *typeRow = new QGridLayout;
    typeRow->setSpacing(8);
    int idx = 0;
    for (const char *t : {"combo", "media", "mouse", "macro", "text", "command", "open", "dpi", "light", "profile", "none"}) {
        auto *c = new QPushButton(typeLabel(t));
        c->setProperty("chip", true);
        c->setCheckable(true);
        c->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        c->setProperty("type", t);
        m_types->addButton(c, idx);
        typeRow->addWidget(c, idx / 4, idx % 4);
        ++idx;
    }
    for (int col = 0; col < 4; ++col)
        typeRow->setColumnStretch(col, 1);
    actCard->body()->addLayout(typeRow);
    for (QAbstractButton *c : m_types->buttons())
        if (c->property("type").toString() == b.type)
            c->setChecked(true);
    if (!m_types->checkedButton())
        m_types->buttons().first()->setChecked(true);

    m_data = new QPlainTextEdit(b.data);
    m_data->setMinimumHeight(120);
    m_help = new QLabel;
    m_help->setObjectName("muted");
    m_help->setWordWrap(true);
    m_repeat = new QCheckBox("Repeat while the button is held down");
    m_repeat->setChecked(b.repeat);
    m_toggle = new QCheckBox("Toggle: press once to start repeating, press again to stop");
    m_toggle->setChecked(b.toggle);
    connect(m_toggle, &QCheckBox::toggled, this, [this](bool on) {
        m_repeat->setEnabled(!on);
        if (on)
            m_repeat->setChecked(true);
    });
    m_preset = new QComboBox;
    m_initialData = b.data;
    connect(m_preset, &QComboBox::currentIndexChanged, this, [this] { m_initialData = m_preset->currentData().toString(); });
    actCard->body()->addWidget(m_preset);
    actCard->body()->addWidget(m_data);
    actCard->body()->addWidget(m_help);
    actCard->body()->addWidget(m_repeat);
    actCard->body()->addWidget(m_toggle);

    auto *cancel = new QPushButton("Cancel");
    m_ok = new QPushButton("Save binding");
    m_ok->setObjectName("primary");
    auto *btns = new QHBoxLayout;
    btns->addStretch(1);
    btns->addWidget(cancel);
    btns->addWidget(m_ok);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(20, 20, 20, 20);
    lay->setSpacing(14);
    lay->addWidget(inCard);
    lay->addWidget(actCard);
    lay->addLayout(btns);

    m_timeout = new QTimer(this);
    m_timeout->setSingleShot(true);
    m_timeout->setInterval(15000);
    connect(m_timeout, &QTimer::timeout, this, [this] {
        stopLearn();
        showInput();
    });
    connect(m_learn, &QPushButton::clicked, this, &BindingDialog::startLearn);
    connect(m_types, &QButtonGroup::idClicked, this, &BindingDialog::updateHelp);
    connect(cancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(m_ok, &QPushButton::clicked, this, [this] {
        if (m_code <= 0) {
            QMessageBox::warning(this, "Binding", "Click “Press to learn…” and then press the button you want to assign.");
            return;
        }
        if (currentType() != "none" && result().data.trimmed().isEmpty()) {
            QMessageBox::warning(this, "Binding", "Fill in what the button should do.");
            return;
        }
        accept();
    });
    connect(this, &QDialog::finished, this, &BindingDialog::stopLearn);

    showInput();
    updateHelp();
}

QString BindingDialog::currentType() const {
    return m_types->checkedButton() ? m_types->checkedButton()->property("type").toString() : "combo";
}

void BindingDialog::showInput() {
    if (m_code > 0) {
        m_inputName->setText(Keymap::pretty(m_code));
        m_inputName->setStyleSheet(QString());
        m_inputDevice->setText(Keymap::prettyDevice(m_device) + "  ·  code " + QString::number(m_code));
        m_learn->setText("Learn another…");
    } else {
        m_inputName->setText("Not set yet");
        m_inputDevice->setText("Click the green button, then press a button on your mouse or keyboard.");
        m_learn->setText("Press to learn…");
    }
}

void BindingDialog::fillPreset() {
    const QString t = currentType();
    const QString keep = m_initialData;
    QSignalBlocker block(m_preset);
    m_preset->clear();
    if (t == "profile") {
        m_preset->addItem("Next profile (cycles through all)", "next");
        for (const QString &n : m_profiles)
            m_preset->addItem("Profile: " + n, n);
    } else {
        for (const Preset &p : presetsFor(t))
            m_preset->addItem(p.label, p.id);
    }
    const int i = m_preset->findData(keep);
    if (i >= 0)
        m_preset->setCurrentIndex(i);
}

void BindingDialog::updateHelp() {
    const QString t = currentType();
    const bool preset = isPresetType(t);
    m_preset->setVisible(preset);
    m_data->setVisible(!preset && t != "none");
    m_repeat->setVisible(t == "macro");
    m_toggle->setVisible(t == "macro");
    if (preset)
        fillPreset();
    if (t == "combo") {
        m_data->setPlaceholderText("ctrl+shift+t");
        m_help->setText("Acts like holding these keys while the button is held. Names: a-z, 0-9, f1-f24, ctrl, shift, alt, "
                        "super, enter, space, tab, esc, up/down/left/right, print, home, end, pageup, pagedown…");
    } else if (t == "media") {
        m_help->setText("Sends a multimedia key: works with any player and your desktop's volume control.");
    } else if (t == "mouse") {
        m_help->setText("Turns this button into a mouse button or scroll step. Handy for moving a click onto a thumb button.");
    } else if (t == "macro") {
        m_data->setPlaceholderText("tap ctrl+c\nwait 100\ntap ctrl+v");
        m_help->setText("One step per line:  tap <combo> · down <key> · up <key> · wait <ms> · wait_random <min> <max> · "
                        "text <string> · mouse <left|right|middle|back|forward> · scroll <up|down> [n] · move <dx> <dy> · "
                        "run <command>   (lines starting with # are notes)");
    } else if (t == "text") {
        m_data->setPlaceholderText("Hello, world!");
        m_help->setText("Types this text (US layout) each time the button is pressed.");
    } else if (t == "open") {
        m_data->setPlaceholderText("https://example.com   or   firefox   or   /home/you/Documents");
        m_help->setText("Opens a website, a file or folder, or launches an app.");
    } else if (t == "dpi") {
        m_help->setText("Changes the mouse sensitivity on the fly and shows a desktop notification.");
    } else if (t == "light") {
        m_help->setText("Changes the brightness of all your Razer lights, or switches them off and on.");
    } else if (t == "profile") {
        m_help->setText("Loads another profile: its lighting and its button bindings.");
    } else if (t == "none") {
        m_help->setText("The button will do nothing at all (useful to disable a button you hit by accident).");
    } else {
        m_data->setPlaceholderText("notify-send Hello");
        m_help->setText("Runs this shell command each time the button is pressed.");
    }
}

Binding BindingDialog::result() const {
    Binding b;
    b.device = m_device;
    b.code = m_code;
    b.type = currentType();
    if (isPresetType(b.type))
        b.data = m_preset->currentData().toString();
    else if (b.type == "none")
        b.data = "none";
    else
        b.data = b.type == "text" ? m_data->toPlainText() : m_data->toPlainText().trimmed();
    b.repeat = m_repeat->isChecked() && b.type == "macro";
    b.toggle = m_toggle->isChecked() && b.type == "macro";
    return b;
}

void BindingDialog::startLearn() {
    m_learn->setEnabled(false);
    m_learn->setText("Waiting…");
    m_inputName->setText("Press a button now…");
    m_inputName->setStyleSheet("color:#22e07a");
    m_inputDevice->setText("Any button on your mouse or keyboard (15 s)");
    if (m_engine.isRunning()) {
        connect(&m_engine, &InputEngine::keyPressed, this, &BindingDialog::onKey, Qt::UniqueConnection);
    } else {
        m_monitor = new InputEngine(this);
        m_monitor->setMode(InputEngine::Monitor);
        connect(m_monitor, &InputEngine::keyPressed, this, &BindingDialog::onKey);
        connect(m_monitor, &InputEngine::message, this, [this](const QString &m) {
            if (m.startsWith("No ")) {
                stopLearn();
                showInput();
                m_inputDevice->setText(m);
            }
        });
        m_monitor->start();
    }
    m_timeout->start();
}

void BindingDialog::stopLearn() {
    m_timeout->stop();
    disconnect(&m_engine, &InputEngine::keyPressed, this, &BindingDialog::onKey);
    if (m_monitor) {
        m_monitor->stop();
        m_monitor->deleteLater();
        m_monitor = nullptr;
    }
    m_learn->setEnabled(true);
}

void BindingDialog::onKey(const QString &device, int code) {
    m_device = device;
    m_code = code;
    stopLearn();
    showInput();
}

// ---------------------------------------------------------------- page

BindingsPage::BindingsPage(Store &store, InputEngine &engine, QWidget *parent)
    : QWidget(parent), m_store(store), m_engine(engine) {
    auto *add = new QPushButton("+  Add binding");
    add->setObjectName("primary");
    m_editBtn = new QPushButton("Edit");
    m_removeBtn = new QPushButton("Remove");
    m_removeBtn->setObjectName("danger");
    auto *top = new QHBoxLayout;
    top->addWidget(add);
    top->addStretch(1);
    top->addWidget(m_editBtn);
    top->addWidget(m_removeBtn);

    m_table = new QTableWidget(0, 4);
    m_table->setHorizontalHeaderLabels({"BUTTON", "DEVICE", "ACTION", "DETAILS"});
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setHighlightSections(false);
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(46);

    // empty state
    auto *empty = new QFrame;
    empty->setObjectName("card");
    auto *el = new QVBoxLayout(empty);
    el->setAlignment(Qt::AlignCenter);
    auto *title = new QLabel("No buttons assigned yet");
    title->setObjectName("h1");
    title->setAlignment(Qt::AlignCenter);
    auto *sub = new QLabel("Turn any mouse button or key into a shortcut, a text snippet, a macro or a command.\n"
                           "Click “Add binding”, press the button you want, then choose what it should do.");
    sub->setObjectName("muted");
    sub->setAlignment(Qt::AlignCenter);
    auto *big = new QPushButton("+  Add your first binding");
    big->setObjectName("primary");
    big->setMinimumHeight(42);
    big->setMaximumWidth(260);
    el->addStretch(1);
    el->addWidget(title);
    el->addSpacing(6);
    el->addWidget(sub);
    el->addSpacing(14);
    el->addWidget(big, 0, Qt::AlignCenter);
    el->addStretch(1);

    m_stack = new QStackedWidget;
    m_stack->addWidget(empty);
    m_stack->addWidget(m_table);

    auto *note = new QLabel("Bindings are run by the background daemon (macro engine, top right) — it keeps working after you close this window. "
                            "Bound buttons are intercepted; everything else passes through unchanged.");
    note->setObjectName("muted");
    note->setWordWrap(true);

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(12);
    lay->addLayout(top);
    lay->addWidget(m_stack, 1);
    lay->addWidget(note);

    connect(add, &QPushButton::clicked, this, &BindingsPage::add);
    connect(big, &QPushButton::clicked, this, &BindingsPage::add);
    connect(m_editBtn, &QPushButton::clicked, this, &BindingsPage::edit);
    connect(m_table, &QTableWidget::cellDoubleClicked, this, &BindingsPage::edit);
    connect(m_removeBtn, &QPushButton::clicked, this, &BindingsPage::remove);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, [this] {
        const bool sel = m_table->currentRow() >= 0;
        m_editBtn->setEnabled(sel);
        m_removeBtn->setEnabled(sel);
    });
    reload();
}

void BindingsPage::reload() {
    const QList<Binding> &bs = m_store.current().bindings;
    m_stack->setCurrentIndex(bs.isEmpty() ? 0 : 1);
    m_table->setRowCount(bs.size());
    for (int i = 0; i < bs.size(); ++i) {
        const Binding &b = bs[i];
        QString val = describe(b);
        val.replace('\n', "  ⏎  ");
        if (b.toggle)
            val += "   (toggle)";
        else if (b.repeat)
            val += "   (repeats)";
        auto *btn = new QTableWidgetItem(Keymap::pretty(b.code));
        QFont f = btn->font();
        f.setBold(true);
        btn->setFont(f);
        m_table->setItem(i, 0, btn);
        auto *dev = new QTableWidgetItem(Keymap::prettyDevice(b.device));
        dev->setForeground(QColor("#8a9690"));
        m_table->setItem(i, 1, dev);
        m_table->setItem(i, 2, new QTableWidgetItem(typeLabel(b.type)));
        m_table->setItem(i, 3, new QTableWidgetItem(val));
    }
    m_table->resizeColumnsToContents();
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_editBtn->setEnabled(false);
    m_removeBtn->setEnabled(false);
}

void BindingsPage::add() {
    BindingDialog d(m_engine, Binding(), this);
    d.setProfiles(m_store.names());
    if (d.exec() != QDialog::Accepted)
        return;
    Binding nb = d.result();
    QList<Binding> &bs = m_store.current().bindings;
    bool replaced = false;
    for (Binding &b : bs)  // replace an existing binding on the same button
        if (b.device == nb.device && b.code == nb.code) {
            b = nb;
            replaced = true;
        }
    if (!replaced)
        bs << nb;
    m_store.save();
    reload();
    emit changed();
}

void BindingsPage::edit() {
    const int r = m_table->currentRow();
    QList<Binding> &bs = m_store.current().bindings;
    if (r < 0 || r >= bs.size())
        return;
    BindingDialog d(m_engine, bs[r], this);
    d.setProfiles(m_store.names());
    if (d.exec() != QDialog::Accepted)
        return;
    bs[r] = d.result();
    m_store.save();
    reload();
    emit changed();
}

void BindingsPage::remove() {
    const int r = m_table->currentRow();
    QList<Binding> &bs = m_store.current().bindings;
    if (r < 0 || r >= bs.size())
        return;
    bs.removeAt(r);
    m_store.save();
    reload();
    emit changed();
}
