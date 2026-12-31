#pragma once
#include "profiles.h"

#include <QMutex>
#include <QStringList>
#include <QThread>
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

// Userspace remapper/macro engine.
//  Remap   : grabs the Razer evdev nodes that have bindings, forwards everything else
//            through uinput clones, and runs the action for bound buttons.
//  Monitor : passive; only reports key presses (used by "Learn").
class InputEngine : public QThread {
    Q_OBJECT
public:
    enum Mode { Remap, Monitor };

    explicit InputEngine(QObject *parent = nullptr);
    ~InputEngine() override;

    void setMode(Mode m) { m_mode = m; }
    void setBindings(const QList<Binding> &b);  // safe to call while running
    void stop();                                 // blocks until the thread has ended

    // Names of Razer input devices currently present (from /proc/bus/input/devices).
    static QStringList razerInputDevices();

signals:
    void keyPressed(const QString &device, int code);
    void runCommand(const QString &command);
    void action(const QString &kind, const QString &data);  // dpi / light / profile: handled by the daemon
    void message(const QString &text);

protected:
    void run() override;

private:
    struct Runner {
        std::atomic<bool> held{true};
        std::atomic<bool> done{false};
    };

    void trigger(const Binding &b, bool pressed);
    void send(int code, int value);
    void sendRel(int code, int value);
    void tapCombo(const QList<int> &codes);
    void typeText(const QString &text, const std::shared_ptr<Runner> &r);
    void runScript(const QString &script, const std::shared_ptr<Runner> &r);
    bool sleepMs(int ms, const std::shared_ptr<Runner> &r);
    void spawn(const QString &key, const Binding &b);
    void joinAll();

    Mode m_mode = Remap;
    QMutex m_mutex;  // guards m_bindings
    QList<Binding> m_bindings;

    std::atomic<bool> m_stop{false};
    int m_wakeFd = -1;
    int m_outFd = -1;
    QMutex m_outMutex;

    QMutex m_runMutex;
    QHash<QString, std::shared_ptr<Runner>> m_runners;
    std::vector<std::pair<std::shared_ptr<Runner>, std::thread>> m_threads;
};
