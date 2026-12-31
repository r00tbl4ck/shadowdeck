#include "razerclient.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QRegularExpression>

namespace {
const char *kService = "org.razer";
const char *kChroma = "razer.device.lighting.chroma";
const char *kBrightness = "razer.device.lighting.brightness";
const char *kDpi = "razer.device.dpi";
const char *kMisc = "razer.device.misc";

QVariant u8(int v) { return QVariant::fromValue<uchar>(static_cast<uchar>(qBound(0, v, 255))); }
}

const QList<EffectInfo> &effectList() {
    static const QList<EffectInfo> l = {
        {"static", "Static colour", "Static", true},
        {"breath", "Breathing (one colour)", "BreathSingle", true},
        {"breath_random", "Breathing (random)", "BreathRandom", false},
        {"spectrum", "Spectrum cycling", "Spectrum", false},
        {"wave_right", "Wave  →", "Wave", false},
        {"wave_left", "Wave  ←", "Wave", false},
        {"breath_dual", "Breathing (two colours)", "BreathDual", true},
        {"reactive", "Reactive (lights on press)", "Reactive", true},
        {"ripple", "Ripple (one colour)", "Ripple", true},
        {"ripple_random", "Ripple (random colours)", "RippleRandomColour", false},
        {"none", "Off", "None", false},
        {"custom", "Per-key (from Per-key tab)", "KeyRow", false},
    };
    return l;
}

QDBusMessage RazerClient::call(const QString &path, const QString &iface, const QString &method,
                               const QVariantList &args) {
    QDBusMessage msg = QDBusMessage::createMethodCall(kService, path, iface, method);
    if (!args.isEmpty())
        msg.setArguments(args);
    return QDBusConnection::sessionBus().call(msg, QDBus::Block, 3000);
}

bool RazerClient::ok(const QDBusMessage &m) {
    if (m.type() == QDBusMessage::ErrorMessage) {
        m_error = m.errorName() + ": " + m.errorMessage();
        return false;
    }
    return true;
}

QVariant RazerClient::get(const QString &path, const QString &iface, const QString &method) {
    const QDBusMessage r = call(path, iface, method);
    if (!ok(r) || r.arguments().isEmpty())
        return {};
    return r.arguments().first();
}

bool RazerClient::connectDaemon() {
    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        m_error = "No D-Bus session bus";
        return false;
    }
    if (bus.interface()->isServiceRegistered(kService)) {
        // ShadowDeck drives each device on its own; the daemon's "sync effects" would mirror
        // every change onto all other devices.
        call("/org/razer", "razer.devices", "syncEffects", {false});
        return true;
    }
    // The openrazer package ships a D-Bus activation file; this starts the daemon.
    const auto r = bus.interface()->startService(kService);
    if (!r.isValid()) {
        m_error = "OpenRazer daemon not running (" + r.error().message() + ")";
        return false;
    }
    call("/org/razer", "razer.devices", "syncEffects", {false});
    return true;
}

QString RazerClient::daemonVersion() {
    return get("/org/razer", "razer.daemon", "version").toString();
}

QList<RazerDevice> RazerClient::devices() {
    QList<RazerDevice> out;
    const QVariant v = get("/org/razer", "razer.devices", "getDevices");
    // QtDBus demarshals "as" straight into a QStringList; other arrays stay QDBusArgument.
    QStringList serials;
    if (v.metaType().id() == QMetaType::QStringList)
        serials = v.toStringList();
    else if (v.canConvert<QDBusArgument>())
        serials = qdbus_cast<QStringList>(v.value<QDBusArgument>());
    if (serials.isEmpty())
        return out;
    static const QRegularExpression re("<method name=\"([^\"]+)\"");
    for (const QString &s : serials) {
        RazerDevice d;
        d.serial = s;
        d.name = get(d.path(), kMisc, "getDeviceName").toString();
        d.type = get(d.path(), kMisc, "getDeviceType").toString();
        if (d.name.isEmpty())
            d.name = s;

        const QDBusMessage xml = call(d.path(), "org.freedesktop.DBus.Introspectable", "Introspect");
        if (ok(xml) && !xml.arguments().isEmpty()) {
            auto it = re.globalMatch(xml.arguments().first().toString());
            while (it.hasNext())
                d.methods.insert(it.next().captured(1));
        }
        if (d.has("getMatrixDimensions")) {
            const QVariant dim = get(d.path(), kMisc, "getMatrixDimensions");
            if (dim.canConvert<QDBusArgument>()) {
                const QList<int> rc = qdbus_cast<QList<int>>(dim.value<QDBusArgument>());
                if (rc.size() == 2) {
                    d.rows = rc[0];
                    d.cols = rc[1];
                }
            }
        }
        out << d;
    }
    return out;
}

bool RazerClient::applySettings(const RazerDevice &d, const LightSettings &s) {
    m_error.clear();
    bool good = true;
    const QString p = d.path();
    struct Zone { QString name; const char *iface; };
    const Zone zones[] = {{"", kChroma}, {"Logo", "razer.device.lighting.logo"},
                          {"Scroll", "razer.device.lighting.scroll"}};

    const bool rippleMain = s.effect == "ripple" || s.effect == "ripple_random";
    for (const Zone &z : zones) {
        ZoneLight zl{s.effect, s.color, s.color2};
        if (!z.name.isEmpty() && s.zones.contains(z.name))
            zl = s.zones.value(z.name);
        const int r = zl.color.red(), g = zl.color.green(), b = zl.color.blue();
        auto run = [&](const QString &stem, const QVariantList &a = {}) {
            const QString m = "set" + z.name + stem;
            if (d.has(m))
                good &= ok(call(p, z.iface, m, a));
        };
        if (d.has("set" + z.name + "Brightness")) {
            const char *bi = z.name.isEmpty() ? kBrightness : z.iface;
            good &= ok(call(p, bi, "set" + z.name + "Brightness", {double(s.brightness)}));
        }
        const QString &e = zl.effect;
        if (e == "static")
            run("Static", {u8(r), u8(g), u8(b)});
        else if (e == "breath")
            run("BreathSingle", {u8(r), u8(g), u8(b)});
        else if (e == "breath_dual")
            run("BreathDual", {u8(r), u8(g), u8(b), u8(zl.color2.red()), u8(zl.color2.green()), u8(zl.color2.blue())});
        else if (e == "breath_random")
            run("BreathRandom");
        else if (e == "spectrum")
            run("Spectrum");
        else if (e == "wave_right")
            run("Wave", {1});
        else if (e == "wave_left")
            run("Wave", {2});
        else if (e == "reactive")
            run("Reactive", {u8(r), u8(g), u8(b), u8(qBound(1, s.speed, 3))});
        else if (e == "none")
            run("None");
    }
    if (rippleMain && d.has("setRipple")) {
        if (s.effect == "ripple")
            good &= ok(call(p, "razer.device.lighting.custom", "setRipple",
                            {u8(s.color.red()), u8(s.color.green()), u8(s.color.blue()), 0.05}));
        else
            good &= ok(call(p, "razer.device.lighting.custom", "setRippleRandomColour", {0.05}));
    }
    if (s.effect == "custom" && d.hasMatrix() && s.keys.size() == d.rows * d.cols) {
        QVector<QColor> cells;
        for (const QString &k : s.keys)
            cells << QColor(k);
        good &= setMatrix(d, cells);
    }

    if (s.dpi > 0 && d.has("setDPI"))
        good &= ok(call(p, kDpi, "setDPI", {QVariant::fromValue<quint16>(s.dpi), QVariant::fromValue<quint16>(s.dpi)}));
    if (s.pollRate > 0 && d.has("setPollRate"))
        good &= ok(call(p, kMisc, "setPollRate", {QVariant::fromValue<quint16>(s.pollRate)}));
    return good;
}

bool RazerClient::setMatrix(const RazerDevice &d, const QVector<QColor> &cells) {
    if (!d.hasMatrix() || cells.size() != d.rows * d.cols) {
        m_error = "Device has no per-key matrix";
        return false;
    }
    bool good = true;
    for (int row = 0; row < d.rows; ++row) {
        QByteArray data;
        data.append(char(row));
        data.append(char(0));
        data.append(char(d.cols - 1));
        for (int c = 0; c < d.cols; ++c) {
            const QColor &col = cells[row * d.cols + c];
            data.append(char(col.red()));
            data.append(char(col.green()));
            data.append(char(col.blue()));
        }
        good &= ok(call(d.path(), kChroma, "setKeyRow", {QVariant(data)}));
    }
    good &= ok(call(d.path(), kChroma, "setCustom"));
    return good;
}

QPair<int, int> RazerClient::dpi(const RazerDevice &d) {
    if (!d.has("getDPI"))
        return {0, 0};
    const QVariant v = get(d.path(), kDpi, "getDPI");
    if (v.canConvert<QDBusArgument>()) {
        const QList<int> l = qdbus_cast<QList<int>>(v.value<QDBusArgument>());
        if (l.size() == 2)
            return {l[0], l[1]};
    }
    return {0, 0};
}

int RazerClient::maxDpi(const RazerDevice &d) {
    return d.has("maxDPI") ? get(d.path(), kDpi, "maxDPI").toInt() : 0;
}

int RazerClient::brightness(const RazerDevice &d) {
    if (d.has("getBrightness"))
        return qRound(get(d.path(), kBrightness, "getBrightness").toDouble());
    if (d.has("getLogoBrightness"))
        return qRound(get(d.path(), "razer.device.lighting.logo", "getLogoBrightness").toDouble());
    if (d.has("getScrollBrightness"))
        return qRound(get(d.path(), "razer.device.lighting.scroll", "getScrollBrightness").toDouble());
    return 100;
}

int RazerClient::pollRate(const RazerDevice &d) {
    return d.has("getPollRate") ? get(d.path(), kMisc, "getPollRate").toInt() : 0;
}

bool RazerClient::setBrightness(const RazerDevice &d, int percent) {
    bool good = true, any = false;
    const double v = qBound(0, percent, 100);
    if (d.has("setBrightness")) {
        good &= ok(call(d.path(), kBrightness, "setBrightness", {v}));
        any = true;
    }
    if (d.has("setLogoBrightness")) {
        good &= ok(call(d.path(), "razer.device.lighting.logo", "setLogoBrightness", {v}));
        any = true;
    }
    if (d.has("setScrollBrightness")) {
        good &= ok(call(d.path(), "razer.device.lighting.scroll", "setScrollBrightness", {v}));
        any = true;
    }
    return any && good;
}

bool RazerClient::setDpi(const RazerDevice &d, int dpi) {
    if (!d.has("setDPI"))
        return false;
    return ok(call(d.path(), kDpi, "setDPI", {QVariant::fromValue<quint16>(dpi), QVariant::fromValue<quint16>(dpi)}));
}

bool RazerClient::ensureDriverMode(const RazerDevice &d, bool driver) {
    if (d.type != "mouse" || !d.has("setDeviceMode") || !d.has("getDeviceMode"))
        return false;
    const QString want = driver ? "3:0" : "0:0";
    if (get(d.path(), kMisc, "getDeviceMode").toString() == want)
        return false;
    return ok(call(d.path(), kMisc, "setDeviceMode", {u8(driver ? 3 : 0), u8(0)}));
}
