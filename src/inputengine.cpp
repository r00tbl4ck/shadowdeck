#include "inputengine.h"
#include <QRandomGenerator>
#include <QStandardPaths>
#include "keymap.h"

#include <QDir>
#include <QFile>
#include <QSet>

#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <linux/input.h>
#include <linux/uinput.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace {

constexpr int kRazerVendor = 0x1532;
thread_local int g_cloneErr = 0;  // errno of the last failed createClone()
// Clones carry the real device's name and USB ids so desktop per-device settings (flat acceleration, speed)
// still apply to them; they are recognised by this phys string instead.
const char *kClonePhys = "shadowdeck-clone";

bool testBit(const unsigned char *a, int bit) { return a[bit / 8] & (1 << (bit % 8)); }

struct Node {
    int fd = -1;
    int ufd = -1;  // uinput clone (Remap mode)
    QString name;
};

// Create a uinput device mirroring the capabilities of `fd`.
int createClone(int fd, const QString &name) {
    const int u = ::open("/dev/uinput", O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (u < 0) {
        g_cloneErr = errno;
        return -1;
    }

    unsigned char evbits[(EV_MAX + 8) / 8] = {};
    ioctl(fd, EVIOCGBIT(0, sizeof evbits), evbits);

    struct Cap { int ev; int max; unsigned long setIoctl; };
    const Cap caps[] = {
        {EV_KEY, KEY_MAX, UI_SET_KEYBIT}, {EV_REL, REL_MAX, UI_SET_RELBIT},
        {EV_ABS, ABS_MAX, UI_SET_ABSBIT}, {EV_MSC, MSC_MAX, UI_SET_MSCBIT},
        {EV_SW, SW_MAX, UI_SET_SWBIT},    {EV_LED, LED_MAX, UI_SET_LEDBIT},
    };
    for (const Cap &c : caps) {
        if (!testBit(evbits, c.ev))
            continue;
        ioctl(u, UI_SET_EVBIT, c.ev);
        unsigned char bits[(KEY_MAX + 8) / 8] = {};
        ioctl(fd, EVIOCGBIT(c.ev, sizeof bits), bits);
        for (int i = 0; i <= c.max; ++i) {
            if (!testBit(bits, i))
                continue;
            ioctl(u, c.setIoctl, i);
            if (c.ev == EV_ABS) {
                uinput_abs_setup as{};
                as.code = i;
                ioctl(fd, EVIOCGABS(i), &as.absinfo);
                ioctl(u, UI_ABS_SETUP, &as);
            }
        }
    }
    unsigned char props[(INPUT_PROP_MAX + 8) / 8] = {};
    if (ioctl(fd, EVIOCGPROP(sizeof props), props) >= 0)
        for (int i = 0; i <= INPUT_PROP_MAX; ++i)
            if (testBit(props, i))
                ioctl(u, UI_SET_PROPBIT, i);

    uinput_setup us{};
    ioctl(fd, EVIOCGID, &us.id);
    const QByteArray n = name.toUtf8();
    std::strncpy(us.name, n.constData(), UINPUT_MAX_NAME_SIZE - 1);
    ioctl(u, UI_SET_PHYS, kClonePhys);
    if (ioctl(u, UI_DEV_SETUP, &us) < 0 || ioctl(u, UI_DEV_CREATE) < 0) {
        g_cloneErr = errno;
        ::close(u);
        return -1;
    }
    return u;
}

// Virtual keyboard+mouse used to inject macro output.
int createOutputDevice() {
    const int u = ::open("/dev/uinput", O_WRONLY | O_NONBLOCK | O_CLOEXEC);
    if (u < 0)
        return -1;
    ioctl(u, UI_SET_EVBIT, EV_KEY);
    for (int c = 1; c <= 0x2ff; ++c)
        ioctl(u, UI_SET_KEYBIT, c);
    ioctl(u, UI_SET_EVBIT, EV_REL);
    for (int r : {REL_X, REL_Y, REL_WHEEL})
        ioctl(u, UI_SET_RELBIT, r);
    uinput_setup us{};
    us.id.bustype = BUS_VIRTUAL;
    us.id.vendor = 0x1d6b;  // not Razer, so the engine never re-grabs it
    us.id.product = 0xc0de;
    std::strncpy(us.name, "ShadowDeck virtual output", UINPUT_MAX_NAME_SIZE - 1);
    if (ioctl(u, UI_DEV_SETUP, &us) < 0 || ioctl(u, UI_DEV_CREATE) < 0) {
        ::close(u);
        return -1;
    }
    return u;
}

} // namespace

InputEngine::InputEngine(QObject *parent) : QThread(parent) {}

InputEngine::~InputEngine() { stop(); }

void InputEngine::setBindings(const QList<Binding> &b) {
    QMutexLocker l(&m_mutex);
    m_bindings = b;
}

void InputEngine::stop() {
    if (!isRunning())
        return;
    m_stop = true;
    if (m_wakeFd >= 0) {
        const uint64_t one = 1;
        [[maybe_unused]] auto r = ::write(m_wakeFd, &one, sizeof one);
    }
    wait();
}

QStringList InputEngine::razerInputDevices() {
    QStringList out;
    QFile f("/proc/bus/input/devices");
    if (!f.open(QIODevice::ReadOnly))
        return out;
    const QString all = QString::fromUtf8(f.readAll());
    for (const QString &block : all.split("\n\n", Qt::SkipEmptyParts)) {
        if (!block.contains("Vendor=1532") || block.contains(QString("Phys=") + kClonePhys))
            continue;
        for (const QString &line : block.split('\n')) {
            if (line.startsWith("N: Name=\"")) {
                const QString n = line.mid(9, line.size() - 10);
                if (!out.contains(n))
                    out << n;
            }
        }
    }
    return out;
}

void InputEngine::send(int code, int value) {
    if (m_outFd < 0)
        return;
    QMutexLocker l(&m_outMutex);
    input_event ev[2] = {};
    ev[0].type = EV_KEY;
    ev[0].code = code;
    ev[0].value = value;
    ev[1].type = EV_SYN;
    ev[1].code = SYN_REPORT;
    [[maybe_unused]] auto r = ::write(m_outFd, ev, sizeof ev);
}

void InputEngine::sendRel(int code, int value) {
    if (m_outFd < 0)
        return;
    QMutexLocker l(&m_outMutex);
    input_event ev[2] = {};
    ev[0].type = EV_REL;
    ev[0].code = code;
    ev[0].value = value;
    ev[1].type = EV_SYN;
    ev[1].code = SYN_REPORT;
    [[maybe_unused]] auto r = ::write(m_outFd, ev, sizeof ev);
}

bool InputEngine::sleepMs(int ms, const std::shared_ptr<Runner> &r) {
    using namespace std::chrono;
    auto end = steady_clock::now() + milliseconds(ms);
    while (steady_clock::now() < end) {
        if (m_stop || (r && r->done))
            return false;
        std::this_thread::sleep_for(milliseconds(std::min<long long>(
            10, duration_cast<milliseconds>(end - steady_clock::now()).count() + 1)));
    }
    return !m_stop;
}

void InputEngine::tapCombo(const QList<int> &codes) {
    for (int c : codes) send(c, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
    for (int i = codes.size() - 1; i >= 0; --i) send(codes[i], 0);
}

void InputEngine::typeText(const QString &text, const std::shared_ptr<Runner> &r) {
    for (const QChar ch : text) {
        if (m_stop || r->done)
            return;
        int code = 0;
        bool shift = false;
        if (!Keymap::fromChar(ch, code, shift))
            continue;
        if (shift) send(KEY_LEFTSHIFT, 1);
        send(code, 1);
        std::this_thread::sleep_for(std::chrono::milliseconds(6));
        send(code, 0);
        if (shift) send(KEY_LEFTSHIFT, 0);
        std::this_thread::sleep_for(std::chrono::milliseconds(6));
    }
}

// Script grammar (one step per line):
//   tap ctrl+c | down shift | up shift | wait 120 | text hello world | # comment
//   a bare "ctrl+c" line is a tap.
void InputEngine::runScript(const QString &script, const std::shared_ptr<Runner> &r) {
    for (QString line : script.split('\n')) {
        if (m_stop || r->done)
            return;
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const int sp = line.indexOf(' ');
        const QString verb = (sp < 0 ? line : line.left(sp)).toLower();
        const QString arg = sp < 0 ? QString() : line.mid(sp + 1).trimmed();

        if (verb == "wait" || verb == "sleep" || verb == "delay") {
            if (!sleepMs(qBound(0, arg.toInt(), 600000), r))
                return;
        } else if (verb == "wait_random" || verb == "randwait") {
            const QStringList p = arg.split(' ', Qt::SkipEmptyParts);
            const int lo = p.value(0).toInt(), hi = qMax(lo, p.value(1, p.value(0)).toInt());
            if (!sleepMs(qBound(0, lo + int(QRandomGenerator::global()->bounded(hi - lo + 1)), 600000), r))
                return;
        } else if (verb == "mouse") {  // mouse left|right|middle|back|forward  (a click)
            const QList<int> c = Keymap::parseCombo("mouse_" + arg.toLower());
            tapCombo(c);
        } else if (verb == "scroll") {  // scroll up|down [notches]
            const QStringList p = arg.split(' ', Qt::SkipEmptyParts);
            const int n = qBound(1, p.value(1, "1").toInt(), 50);
            for (int i = 0; i < n; ++i) {
                sendRel(REL_WHEEL, p.value(0).toLower() == "down" ? -1 : 1);
                std::this_thread::sleep_for(std::chrono::milliseconds(12));
            }
        } else if (verb == "move") {  // move dx dy   (relative, pixels)
            const QStringList p = arg.split(' ', Qt::SkipEmptyParts);
            sendRel(REL_X, p.value(0).toInt());
            sendRel(REL_Y, p.value(1).toInt());
        } else if (verb == "run") {
            emit runCommand(arg);
        } else if (verb == "text") {
            typeText(line.mid(sp + 1), r);  // keep inner spacing
        } else if (verb == "down" || verb == "up") {
            for (int c : Keymap::parseCombo(arg))
                send(c, verb == "down" ? 1 : 0);
        } else if (verb == "tap" || verb == "click" || verb == "press") {
            tapCombo(Keymap::parseCombo(arg));
        } else {
            bool ok = false;
            const QList<int> combo = Keymap::parseCombo(line, &ok);
            if (ok)
                tapCombo(combo);
        }
    }
}

void InputEngine::joinAll() {
    std::vector<std::pair<std::shared_ptr<Runner>, std::thread>> threads;
    {
        QMutexLocker l(&m_runMutex);
        for (auto &p : m_threads)
            p.first->done = true;
        threads.swap(m_threads);
        m_runners.clear();
    }
    for (auto &p : threads)
        if (p.second.joinable())
            p.second.join();
}

void InputEngine::spawn(const QString &key, const Binding &b) {
    QMutexLocker l(&m_runMutex);
    auto it = m_runners.find(key);
    if (it != m_runners.end() && !(*it)->done)
        return;  // already running for this button

    // reap finished threads
    for (auto t = m_threads.begin(); t != m_threads.end();) {
        if (t->first->done && t->second.joinable()) {
            t->second.join();
            t = m_threads.erase(t);
        } else {
            ++t;
        }
    }

    auto runner = std::make_shared<Runner>();
    m_runners.insert(key, runner);
    m_threads.emplace_back(runner, std::thread([this, b, runner]() {
        if (b.type == "text") {
            typeText(b.data, runner);
        } else {
            do {
                runScript(b.data, runner);
                if (b.repeat && !sleepMs(8, runner))
                    break;
            } while (b.repeat && runner->held && !m_stop && !runner->done);
        }
        runner->done = true;
    }));
}

void InputEngine::trigger(const Binding &b, bool pressed) {
    if (b.type == "none")
        return;  // button disabled
    if (b.type == "media") {
        // Talk to the player / sound server directly (MPRIS via playerctl, WirePlumber/PulseAudio), because desktops
        // often leave the media-key shortcuts unassigned. Fall back to the key if playerctl is missing.
        if (!pressed)
            return;
        static const QMap<QString, QString> player = {{"playpause", "play-pause"}, {"nextsong", "next"},
                                                      {"previoussong", "previous"}, {"stop", "stop"}};
        static const QMap<QString, QString> sound = {
            {"volumeup", "wpctl set-volume -l 1.5 @DEFAULT_AUDIO_SINK@ 5%+ || pactl set-sink-volume @DEFAULT_SINK@ +5%"},
            {"volumedown", "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%- || pactl set-sink-volume @DEFAULT_SINK@ -5%"},
            {"mute", "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle || pactl set-sink-mute @DEFAULT_SINK@ toggle"}};
        if (player.contains(b.data) && !QStandardPaths::findExecutable("playerctl").isEmpty()) {
            emit runCommand("playerctl " + player.value(b.data));
            return;
        }
        if (sound.contains(b.data)) {
            emit runCommand(sound.value(b.data));
            return;
        }
        const QList<int> codes = Keymap::parseCombo(b.data);  // fallback: the plain media key
        for (int c : codes) send(c, 1);
        for (int i = codes.size() - 1; i >= 0; --i) send(codes[i], 0);
        return;
    }
    if (b.type == "combo" || (b.type == "mouse" && !b.data.startsWith("scroll"))) {
        const QString d = b.type == "mouse" ? "mouse_" + b.data : b.data;
        const QList<int> codes = Keymap::parseCombo(d);
        if (pressed) {
            for (int c : codes) send(c, 1);
        } else {
            for (int i = codes.size() - 1; i >= 0; --i) send(codes[i], 0);
        }
        return;
    }

    const QString key = b.device + "#" + QString::number(b.code);
    if (b.type == "macro" && b.toggle) {  // press = start / stop, release ignored
        if (!pressed)
            return;
        {
            QMutexLocker l(&m_runMutex);
            auto it = m_runners.find(key);
            if (it != m_runners.end() && !(*it)->done) {
                (*it)->done = true;
                return;
            }
        }
        Binding t = b;
        t.repeat = true;
        spawn(key, t);
        return;
    }
    if (!pressed) {
        QMutexLocker l(&m_runMutex);
        if (auto it = m_runners.find(key); it != m_runners.end())
            (*it)->held = false;  // ends a repeating macro; a one-shot finishes by itself
        return;
    }
    if (b.type == "command") {
        emit runCommand(b.data);
    } else if (b.type == "open") {
        const QString d = b.data.trimmed();
        const bool target = d.contains("://") || d.startsWith('/') || d.startsWith('~');
        emit runCommand(target ? "xdg-open '" + QString(d).replace("'", "'\\''") + "'" : d);
    } else if (b.type == "mouse") {  // scrollup / scrolldown
        sendRel(REL_WHEEL, b.data == "scrolldown" ? -1 : 1);
    } else if (b.type == "dpi" || b.type == "light" || b.type == "profile") {
        emit action(b.type, b.data);
    } else if (b.type == "macro" || b.type == "text") {
        spawn(key, b);
    }
}

void InputEngine::run() {
    m_stop = false;
    m_wakeFd = ::eventfd(0, EFD_CLOEXEC);
    const bool remap = (m_mode == Remap);

    QList<Binding> bindings;
    {
        QMutexLocker l(&m_mutex);
        bindings = m_bindings;
    }
    QSet<QString> bound;
    for (const Binding &b : bindings)
        bound.insert(b.device);
    emit message(QString("Engine starting: %1 binding(s) on %2 device(s)").arg(bindings.size()).arg(bound.size()));

    if (remap) {
        m_outFd = createOutputDevice();
        if (m_outFd < 0) {
            emit message(QString("Cannot create virtual output device: %1. /dev/uinput needs write access.")
                             .arg(std::strerror(errno)));
            ::close(m_wakeFd);
            m_wakeFd = -1;
            return;
        }
    }

    std::vector<Node> nodes;
    int denied = 0;
    const QStringList files = QDir("/dev/input").entryList({"event*"}, QDir::System);
    for (const QString &f : files) {
        const QByteArray path = ("/dev/input/" + f).toLocal8Bit();
        const int fd = ::open(path.constData(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) {
            if (errno == EACCES)
                ++denied;
            continue;
        }
        input_id id{};
        char nm[256] = {};
        ioctl(fd, EVIOCGID, &id);
        ioctl(fd, EVIOCGNAME(sizeof nm), nm);
        const QString name = QString::fromUtf8(nm);
        // Monitor mode (Learn) also listens to the daemon's forwarded clones, because the
        // background daemon grabs the real node while it is running.
        char phys[256] = {};
        ioctl(fd, EVIOCGPHYS(sizeof phys), phys);
        const bool isClone = QString::fromUtf8(phys).startsWith(kClonePhys);
        const bool wanted = remap ? (id.vendor == kRazerVendor && !isClone && bound.contains(name))
                                  : (isClone || id.vendor == kRazerVendor);
        if (!wanted) {
            ::close(fd);
            continue;
        }
        Node n;
        n.fd = fd;
        n.name = name;
        if (remap) {
            if (ioctl(fd, EVIOCGRAB, 1) < 0) {
                emit message(QString("Could not grab %1 (%2): %3").arg(name, f, std::strerror(errno)));
                ::close(fd);
                continue;
            }
            g_cloneErr = 0;
            if ((n.ufd = createClone(fd, name)) < 0) {
                emit message(QString("Could not create virtual copy of %1 (%2): %3")
                                 .arg(name, f, std::strerror(g_cloneErr)));
                ioctl(fd, EVIOCGRAB, 0);
                ::close(fd);
                continue;
            }
            emit message(QString("Grabbed %1 (%2)").arg(name, f));
        }
        nodes.push_back(n);
    }

    if (nodes.empty() && !(remap && denied == 0)) {
        emit message(denied ? "No permission to read /dev/input/event* — add yourself to the 'input' group "
                              "and log in again."
                            : (remap ? "No bound Razer input devices found." : "No Razer input devices found."));
    } else {
        emit message(QString("%1: %2 input node(s)").arg(remap ? "Engine running" : "Listening").arg(nodes.size()));
        if (remap)
            std::this_thread::sleep_for(std::chrono::milliseconds(150));  // let udev settle
    }

    // In Remap mode with nothing to grab (no bindings yet / device absent) stay alive and idle,
    // so the engine is "always on" and picks up bindings as soon as they are added.
    // A permission problem is a real error: exit so the UI shows it.
    const bool idle = remap && denied == 0;
    if (idle && nodes.empty())
        emit message(bound.isEmpty() ? "Engine on · waiting for bindings" : "Engine on · bound devices not found");

    // poll set: [wake][node.fd...][node.ufd...]
    while (!m_stop && (!nodes.empty() || idle)) {
        std::vector<pollfd> pf;
        pf.push_back({m_wakeFd, POLLIN, 0});
        for (const Node &n : nodes) {
            pf.push_back({n.fd, POLLIN, 0});
            pf.push_back({n.ufd, short(n.ufd >= 0 ? POLLIN : 0), 0});
        }
        if (::poll(pf.data(), pf.size(), -1) < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (pf[0].revents)
            break;

        for (size_t i = 0; i < nodes.size(); ++i) {
            Node &n = nodes[i];
            const short re = pf[1 + 2 * i].revents;
            const short ure = pf[2 + 2 * i].revents;

            if (ure & POLLIN) {  // LED state written to the clone -> real device
                input_event ev[16];
                ssize_t r;
                while ((r = ::read(n.ufd, ev, sizeof ev)) > 0)
                    for (ssize_t k = 0; k < r / ssize_t(sizeof(input_event)); ++k)
                        if (ev[k].type == EV_LED)
                            [[maybe_unused]] auto w = ::write(n.fd, &ev[k], sizeof(input_event));
            }

            if (re & POLLIN) {
                input_event ev[64];
                ssize_t r;
                while ((r = ::read(n.fd, ev, sizeof ev)) > 0) {
                    for (ssize_t k = 0; k < r / ssize_t(sizeof(input_event)); ++k) {
                        const input_event &e = ev[k];
                        if (e.type == EV_KEY && e.value == 1)
                            emit keyPressed(n.name, e.code);
                        if (!remap)
                            continue;
                        if (e.type == EV_KEY) {
                            const Binding *hit = nullptr;
                            Binding copy;
                            for (const Binding &b : bindings)
                                if (b.device == n.name && b.code == e.code) { copy = b; hit = &copy; break; }
                            if (hit) {
                                if (e.value != 2)
                                    trigger(*hit, e.value == 1);
                                continue;  // swallow original event
                            }
                        }
                        [[maybe_unused]] auto w = ::write(n.ufd, &e, sizeof e);
                    }
                }
            }

            if (re & (POLLERR | POLLHUP | POLLNVAL)) {
                // device unplugged: drop it
                const QString gone = n.name;
                if (remap) { ioctl(n.ufd, UI_DEV_DESTROY); ::close(n.ufd); }
                ::close(n.fd);
                nodes.erase(nodes.begin() + i);
                emit message("A device was disconnected: " + gone);
                break;  // poll set is stale
            }
        }

        // pick up live binding edits (grabbed set is fixed until restart)
        QMutexLocker l(&m_mutex);
        bindings = m_bindings;
    }

    joinAll();
    for (Node &n : nodes) {
        if (remap) {
            ioctl(n.fd, EVIOCGRAB, 0);
            ioctl(n.ufd, UI_DEV_DESTROY);
            ::close(n.ufd);
        }
        ::close(n.fd);
    }
    if (m_outFd >= 0) {
        ioctl(m_outFd, UI_DEV_DESTROY);
        ::close(m_outFd);
        m_outFd = -1;
    }
    ::close(m_wakeFd);
    m_wakeFd = -1;
    emit message("Engine stopped");
}
