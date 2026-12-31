#include "mainwindow.h"
#include "bindingspage.h"
#include "theme.h"
#include "daemon.h"
#include "widgets.h"

#include <QApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <unistd.h>
#include <QPalette>
#include <QPixmap>
#include <QStyleFactory>
#include <QTimer>

int main(int argc, char *argv[]) {
    for (int i = 1; i < argc; ++i)
        if (QByteArray(argv[i]) == "--daemon")
            return runDaemon(argc, argv);
    QApplication app(argc, argv);
    app.setApplicationName("shadowdeck");
    app.setApplicationDisplayName("ShadowDeck");
    app.setDesktopFileName("shadowdeck");
    app.setWindowIcon(appIcon());

    const bool shotMode = qEnvironmentVariableIsSet("CHROMADECK_SHOT");

    // Single instance: a second launch just raises the running window.
    const QString key = QString("shadowdeck-%1").arg(getuid());
    QLocalServer server;
    if (!shotMode) {
        QLocalSocket probe;
        probe.connectToServer(key);
        if (probe.waitForConnected(300)) {
            probe.write("show");
            probe.waitForBytesWritten(300);
            return 0;
        }
        QLocalServer::removeServer(key);
        server.listen(key);
    }
    app.setStyle(QStyleFactory::create("Fusion"));

    QPalette p;
    p.setColor(QPalette::Window, QColor("#0a0a0b"));
    p.setColor(QPalette::WindowText, QColor("#e1e6e3"));
    p.setColor(QPalette::Base, QColor("#070707"));
    p.setColor(QPalette::AlternateBase, QColor("#121415"));
    p.setColor(QPalette::Text, QColor("#e1e6e3"));
    p.setColor(QPalette::Button, QColor("#161819"));
    p.setColor(QPalette::ButtonText, QColor("#e1e6e3"));
    p.setColor(QPalette::ToolTipBase, QColor("#101112"));
    p.setColor(QPalette::ToolTipText, QColor("#e1e6e3"));
    p.setColor(QPalette::Highlight, QColor(Theme::accent));
    p.setColor(QPalette::HighlightedText, QColor("#04100a"));
    p.setColor(QPalette::PlaceholderText, QColor("#5a645f"));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor("#5a645f"));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor("#5a645f"));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor("#5a645f"));
    app.setPalette(p);
    app.setStyleSheet(Theme::stylesheet());

    MainWindow w;
    QObject::connect(&server, &QLocalServer::newConnection, &w, [&] {
        while (QLocalSocket *c = server.nextPendingConnection()) {
            c->deleteLater();
            w.bringUp();
        }
    });
    w.show();

    // Developer aid: CHROMADECK_SHOT=/path.png [CHROMADECK_DEVICE=n] [CHROMADECK_PAGE=n] renders and exits.
    const QByteArray shot = qgetenv("CHROMADECK_SHOT");
    if (!shot.isEmpty()) {
        const int dev = qEnvironmentVariableIntValue("CHROMADECK_DEVICE");
        const int page = qEnvironmentVariableIntValue("CHROMADECK_PAGE");
        w.showDevice(dev, page);
        if (qEnvironmentVariableIsSet("CHROMADECK_DIALOG")) {  // render the binding dialog instead
            static InputEngine eng;
            Binding b;
            b.device = "Razer Razer DeathAdder V2";
            b.code = 275;
            b.type = "macro";
            b.data = "tap ctrl+c\nwait 100\ntap ctrl+v";
            auto *d = new BindingDialog(eng, b, &w);
            d->resize(d->sizeHint());
            d->show();
            QTimer::singleShot(900, &app, [&, d] {
                d->grab().save(QString::fromLocal8Bit(shot));
                app.quit();
            });
        } else {
            QTimer::singleShot(900, &app, [&] {
                w.grab().save(QString::fromLocal8Bit(shot));
                app.quit();
            });
        }
    }
    return app.exec();
}
