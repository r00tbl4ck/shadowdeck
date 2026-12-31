#pragma once
#include "profiles.h"

#include <QDBusMessage>
#include <QList>
#include <QSet>
#include <QString>
#include <QVector>

struct RazerDevice {
    QString serial;
    QString name;
    QString type;  // keyboard, mouse, mousemat, headphones, accessory, ...
    QSet<QString> methods;  // D-Bus methods the device actually exposes
    int rows = 0;
    int cols = 0;

    QString path() const { return "/org/razer/device/" + serial; }
    bool has(const QString &m) const { return methods.contains(m); }
    bool hasMatrix() const { return rows * cols > 1 && has("setKeyRow"); }
    // Mice light up through "Logo"/"Scroll" zones; keyboards use the main (unnamed) zone.
    bool supportsEffect(const QString &stem) const {
        return has("set" + stem) || has("setLogo" + stem) || has("setScroll" + stem);
    }
    bool supportsBrightness() const { return supportsEffect("Brightness"); }
};

struct EffectInfo {
    QString id;
    QString label;
    QString method;  // method name stem, e.g. "Static" (-> setStatic / setLogoStatic / setScrollStatic)
    bool usesColor;
};
const QList<EffectInfo> &effectList();

// Talks to the OpenRazer daemon (org.razer) on the session bus.
class RazerClient {
public:
    bool connectDaemon();  // true if the daemon is reachable (tries to start it)
    QString daemonVersion();
    QList<RazerDevice> devices();

    bool applySettings(const RazerDevice &d, const LightSettings &s);
    bool setMatrix(const RazerDevice &d, const QVector<QColor> &cells);  // rows*cols, row-major

    QPair<int, int> dpi(const RazerDevice &d);
    int maxDpi(const RazerDevice &d);
    int pollRate(const RazerDevice &d);
    int brightness(const RazerDevice &d);
    bool setBrightness(const RazerDevice &d, int percent);
    bool setDpi(const RazerDevice &d, int dpi);
    // Mice ignore their side-button settings in "normal" mode until the onboard profile is overridden; driver mode
    // (3:0) makes every button report to the OS. Returns true if the mode was changed.
    bool ensureDriverMode(const RazerDevice &d, bool driver = true);

    QString lastError() const { return m_error; }

private:
    QDBusMessage call(const QString &path, const QString &iface, const QString &method,
                      const QVariantList &args = {});
    bool ok(const QDBusMessage &m);
    QVariant get(const QString &path, const QString &iface, const QString &method);

    QString m_error;
};
