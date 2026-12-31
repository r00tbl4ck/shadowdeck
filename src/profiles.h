#pragma once
#include <QColor>
#include <QJsonObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

// One button/key -> action assignment.
struct Binding {
    QString device;          // input device name, e.g. "Razer Razer DeathAdder V2"
    int code = 0;            // Linux input code (KEY_* / BTN_*)
    QString type = "combo";  // combo | macro | text | command
    QString data;            // combo "ctrl+c", macro script, text, or shell command
    bool repeat = false;     // macro: repeat while the button is held
    bool toggle = false;     // macro: press once to start repeating, press again to stop

    QJsonObject toJson() const;
    static Binding fromJson(const QJsonObject &o);
    bool operator==(const Binding &o) const {
        return device == o.device && code == o.code && type == o.type && data == o.data && repeat == o.repeat && toggle == o.toggle;
    }
};

// Effect + colours for one lighting zone (mouse logo / scroll wheel can differ from each other).
struct ZoneLight {
    QString effect = "static";
    QColor color = QColor(0, 255, 0);
    QColor color2 = QColor(0, 120, 255);
};

// Lighting / sensor state for one Razer device.
struct LightSettings {
    QString effect = "static";  // none static breath breath_random wave_left wave_right spectrum reactive custom
    QColor color = QColor(0, 255, 0);
    QColor color2 = QColor(0, 120, 255);  // second colour (dual breathing)
    int speed = 2;                        // reactive speed 1 (slow) .. 3 (fast)
    QMap<QString, ZoneLight> zones;       // "Logo" / "Scroll" overrides; empty = all zones follow the main effect
    int brightness = 100;
    int dpi = 0;       // 0 = leave unchanged
    int pollRate = 0;  // 0 = leave unchanged
    QStringList keys;  // per-key colours "#rrggbb", row-major (effect == custom)

    QJsonObject toJson() const;
    static LightSettings fromJson(const QJsonObject &o);
};

struct Profile {
    QString name;
    QMap<QString, LightSettings> light;  // by device serial
    QList<Binding> bindings;
    QMap<QString, QMap<quint32, int>> camera;  // device name -> V4L2 control id -> value

    QJsonObject toJson() const;
    static Profile fromJson(const QJsonObject &o);
};

class Store {
public:
    explicit Store(const QString &path = QString());
    QString path() const { return m_path; }

    bool load();
    bool save() const;

    Profile &current();
    QStringList names() const;
    bool select(const QString &name);
    bool create(const QString &name);
    bool remove(const QString &name);

    bool autoStartEngine = false;
    bool driverMode = true;  // mice in OpenRazer driver mode: side buttons work, DPI feels different

private:
    QString m_path;
    QMap<QString, Profile> m_profiles;
    QString m_current;
};
