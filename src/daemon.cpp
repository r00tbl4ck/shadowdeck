#include "daemon.h"
#include "inputengine.h"
#include "profiles.h"
#include "razerclient.h"
#include <QSet>

#include <QCoreApplication>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLocalServer>
#include <QLocalSocket>
#include <QProcess>
#include <QTimer>
#include <cstdio>
#include <functional>
#include <unistd.h>

// Runs the macro engine with no window. Reloads bindings whenever the GUI saves profiles.json
// and answers "status" / "reload" on a local socket.
int runDaemon(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    app.setApplicationName("shadowdeck");

    Store store;
    store.load();
    InputEngine engine;
    QString last = "starting";
    int expectedStops = 0;  // finished() is delivered queued, so count our own stops

    QSet<QString> boundDevices;
    auto devicesOf = [](const QList<Binding> &bs) {
        QSet<QString> d;
        for (const Binding &b : bs)
            d.insert(b.device);
        return d;
    };
    auto start = [&] {
        store.load();
        engine.setMode(InputEngine::Remap);
        engine.setBindings(store.current().bindings);
        boundDevices = devicesOf(store.current().bindings);
        engine.start();
    };
    std::function<void()> applyMode;
    auto reload = [&] {
        store.load();
        if (applyMode)
            applyMode();
        const QSet<QString> now = devicesOf(store.current().bindings);
        if (engine.isRunning() && now == boundDevices) {  // same devices grabbed: hot-swap only
            engine.setBindings(store.current().bindings);
            return;
        }
        if (engine.isRunning())
            ++expectedStops;
        engine.stop();
        start();
    };

    RazerClient client;
    client.connectDaemon();
    QMap<QString, int> savedBrightness;  // for the "lights on/off" toggle
    auto notify = [](const QString &text) {
        QProcess::startDetached("notify-send", {"-a", "ShadowDeck", "-t", "1800", "ShadowDeck", text});
    };
    auto onAction = [&](const QString &kind, const QString &data) {
        const QList<RazerDevice> devs = client.devices();
        if (kind == "dpi") {
            static const QList<int> stages{400, 800, 1200, 1600, 3200};
            int shown = 0;
            for (const RazerDevice &d : devs) {
                if (!d.has("setDPI"))
                    continue;
                const int cur = client.dpi(d).first;
                int next = cur;
                if (data == "up" || data == "down" || data == "cycle") {
                    int idx = 0;
                    while (idx < stages.size() - 1 && stages[idx] < cur)
                        ++idx;
                    if (data == "up")
                        next = stages[qMin(stages.size() - 1, (stages[idx] > cur ? idx : idx + 1))];
                    else if (data == "down")
                        next = stages[qMax(0, (stages[idx] < cur ? idx : idx - 1))];
                    else
                        next = stages[(idx + (stages[idx] > cur ? 0 : 1)) % stages.size()];
                } else if (data.toInt() > 0) {
                    next = data.toInt();
                }
                if (next > 0 && client.setDpi(d, next)) {
                    shown = next;
                    if (store.current().light.contains(d.serial)) {  // remember it, so the app does not revert it
                        store.current().light[d.serial].dpi = next;
                        store.save();
                    }
                }
            }
            if (shown)
                notify(QString("DPI %1").arg(shown));
        } else if (kind == "light") {
            for (const RazerDevice &d : devs) {
                if (!d.supportsBrightness())
                    continue;
                const int cur = client.brightness(d);
                int next = cur;
                if (data == "up")
                    next = qMin(100, cur + 20);
                else if (data == "down")
                    next = qMax(0, cur - 20);
                else if (data == "toggle") {
                    if (cur > 0) {
                        savedBrightness[d.serial] = cur;
                        next = 0;
                    } else {
                        next = savedBrightness.value(d.serial, 100);
                    }
                }
                client.setBrightness(d, next);
            }
        } else if (kind == "profile") {
            const QStringList names = store.names();
            QString target = data;
            if (data == "next" && !names.isEmpty())
                target = names[(names.indexOf(store.current().name) + 1) % names.size()];
            if (store.select(target)) {
                store.save();
                for (const RazerDevice &d : devs)
                    if (store.current().light.contains(d.serial))
                        client.applySettings(d, store.current().light.value(d.serial));
                notify("Profile: " + target);
            }
        }
    };
    QObject::connect(&engine, &InputEngine::action, &app, onAction);

    // Keep mice in driver mode so every button (side buttons, DPI) reports to the OS; re-check for replugged devices.
    auto driverMode = [&] {
        for (const RazerDevice &d : client.devices())
            if (client.ensureDriverMode(d, store.driverMode)) {
                std::fprintf(stderr, "[daemon] %s changed mode\n", qPrintable(d.name));
                // switching modes re-initialises the sensor: put the saved DPI / polling rate back
                const LightSettings saved = store.current().light.value(d.serial);
                if (saved.dpi > 0)
                    client.setDpi(d, saved.dpi);
            }
    };
    applyMode = driverMode;
    QTimer modeTimer;
    QObject::connect(&modeTimer, &QTimer::timeout, &app, driverMode);
    modeTimer.start(15000);
    QTimer::singleShot(500, &app, driverMode);

    QObject::connect(&engine, &InputEngine::message, &app, [&](const QString &s) {
        last = s;
        std::fprintf(stderr, "[daemon] %s\n", qPrintable(s));
    });
    QObject::connect(&engine, &InputEngine::runCommand, &app,
                     [](const QString &cmd) { QProcess::startDetached("/bin/sh", {"-c", cmd}); });
    QObject::connect(&engine, &QThread::finished, &app, [&] {
        if (expectedStops > 0) {
            --expectedStops;
        } else {
            std::fprintf(stderr, "[daemon] engine stopped: %s\n", qPrintable(last));
            QCoreApplication::exit(1);  // systemd restarts us
        }
    });

    // profiles.json is replaced atomically (QSaveFile), so watch the directory as well.
    QTimer debounce;
    debounce.setSingleShot(true);
    debounce.setInterval(400);
    QObject::connect(&debounce, &QTimer::timeout, &app, reload);
    QFileSystemWatcher watcher;
    const QString path = store.path();
    watcher.addPath(QFileInfo(path).absolutePath());
    watcher.addPath(path);
    auto poke = [&] {
        if (!watcher.files().contains(path))
            watcher.addPath(path);
        debounce.start();
    };
    QObject::connect(&watcher, &QFileSystemWatcher::fileChanged, &app, poke);
    QObject::connect(&watcher, &QFileSystemWatcher::directoryChanged, &app, poke);

    const QString key = QString("shadowdeck-daemon-%1").arg(getuid());
    QLocalServer::removeServer(key);
    QLocalServer server;
    server.listen(key);
    QObject::connect(&server, &QLocalServer::newConnection, &app, [&] {
        while (QLocalSocket *c = server.nextPendingConnection()) {
            QObject::connect(c, &QLocalSocket::readyRead, c, [&, c] {
                const QString cmd = QString::fromUtf8(c->readAll()).trimmed();
                if (cmd == "reload")
                    debounce.start();
                c->write(QString("%1|%2\n").arg(engine.isRunning() ? "on" : "off", last).toUtf8());
                c->flush();
                c->disconnectFromServer();
            });
            QObject::connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
        }
    });

    start();
    return app.exec();
}
