#include "profiles.h"
#include <QFileInfo>

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

QJsonObject Binding::toJson() const {
    return QJsonObject{{"device", device}, {"code", code}, {"type", type}, {"data", data}, {"repeat", repeat}, {"toggle", toggle}};
}

Binding Binding::fromJson(const QJsonObject &o) {
    Binding b;
    b.device = o["device"].toString();
    b.code = o["code"].toInt();
    b.type = o["type"].toString("combo");
    b.data = o["data"].toString();
    b.repeat = o["repeat"].toBool();
    b.toggle = o["toggle"].toBool();
    return b;
}

QJsonObject LightSettings::toJson() const {
    QJsonObject z;
    for (auto it = zones.begin(); it != zones.end(); ++it)
        z.insert(it.key(), QJsonObject{{"effect", it->effect}, {"color", it->color.name()}, {"color2", it->color2.name()}});
    return QJsonObject{{"effect", effect},
                       {"color", color.name()},
                       {"color2", color2.name()},
                       {"speed", speed},
                       {"zones", z},
                       {"brightness", brightness},
                       {"dpi", dpi},
                       {"pollRate", pollRate},
                       {"keys", QJsonArray::fromStringList(keys)}};
}

LightSettings LightSettings::fromJson(const QJsonObject &o) {
    LightSettings s;
    s.effect = o["effect"].toString("static");
    s.color = QColor(o["color"].toString("#00ff00"));
    s.color2 = QColor(o["color2"].toString("#0078ff"));
    s.speed = o["speed"].toInt(2);
    const QJsonObject zo = o["zones"].toObject();
    for (auto it = zo.begin(); it != zo.end(); ++it) {
        const QJsonObject q = it.value().toObject();
        ZoneLight zl;
        zl.effect = q["effect"].toString("static");
        zl.color = QColor(q["color"].toString("#00ff00"));
        zl.color2 = QColor(q["color2"].toString("#0078ff"));
        s.zones.insert(it.key(), zl);
    }
    s.brightness = o["brightness"].toInt(100);
    s.dpi = o["dpi"].toInt();
    s.pollRate = o["pollRate"].toInt();
    for (const QJsonValue &v : o["keys"].toArray())
        s.keys << v.toString();
    return s;
}

QJsonObject Profile::toJson() const {
    QJsonObject l;
    for (auto it = light.begin(); it != light.end(); ++it)
        l.insert(it.key(), it.value().toJson());
    QJsonArray b;
    for (const Binding &x : bindings)
        b.append(x.toJson());
    QJsonObject cam;
    for (auto it = camera.begin(); it != camera.end(); ++it) {
        QJsonObject vals;
        for (auto v = it.value().begin(); v != it.value().end(); ++v)
            vals.insert(QString::number(v.key()), v.value());
        cam.insert(it.key(), vals);
    }
    return QJsonObject{{"name", name}, {"light", l}, {"bindings", b}, {"camera", cam}};
}

Profile Profile::fromJson(const QJsonObject &o) {
    Profile p;
    p.name = o["name"].toString();
    const QJsonObject l = o["light"].toObject();
    for (auto it = l.begin(); it != l.end(); ++it)
        p.light.insert(it.key(), LightSettings::fromJson(it.value().toObject()));
    for (const QJsonValue &v : o["bindings"].toArray())
        p.bindings << Binding::fromJson(v.toObject());
    const QJsonObject cam = o["camera"].toObject();
    for (auto it = cam.begin(); it != cam.end(); ++it) {
        const QJsonObject vals = it.value().toObject();
        for (auto v = vals.begin(); v != vals.end(); ++v)
            p.camera[it.key()].insert(v.key().toUInt(), v.value().toInt());
    }
    return p;
}

Store::Store(const QString &path) : m_path(path) {
    if (m_path.isEmpty()) {
        m_path = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation) + "/profiles.json";
        // Migrate from the app's former name (ChromaDeck) once.
        const QString old = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/kage/profiles.json";
        const QString old2 = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/chromadeck/profiles.json";
        if (!QFile::exists(m_path) && (QFile::exists(old) || QFile::exists(old2))) {
            QDir().mkpath(QFileInfo(m_path).absolutePath());
            QFile::copy(QFile::exists(old) ? old : old2, m_path);
        }
    }
}

bool Store::load() {
    m_profiles.clear();
    QFile f(m_path);
    bool ok = false;
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonDocument d = QJsonDocument::fromJson(f.readAll());
        if (d.isObject()) {
            const QJsonObject o = d.object();
            for (const QJsonValue &v : o["profiles"].toArray()) {
                const Profile p = Profile::fromJson(v.toObject());
                if (!p.name.isEmpty())
                    m_profiles.insert(p.name, p);
            }
            m_current = o["current"].toString();
            autoStartEngine = o["autoStartEngine"].toBool();
            driverMode = o["driverMode"].toBool(true);
            ok = !m_profiles.isEmpty();
        }
    }
    if (!ok) {
        Profile p;
        p.name = "Default";
        m_profiles.insert(p.name, p);
    }
    if (!m_profiles.contains(m_current))
        m_current = m_profiles.firstKey();
    return ok;
}

bool Store::save() const {
    QDir().mkpath(QFileInfo(m_path).absolutePath());
    QJsonArray arr;
    for (const Profile &p : m_profiles)
        arr.append(p.toJson());
    const QJsonObject o{{"current", m_current}, {"autoStartEngine", autoStartEngine}, {"driverMode", driverMode}, {"profiles", arr}};
    QSaveFile f(m_path);
    if (!f.open(QIODevice::WriteOnly))
        return false;
    f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
    return f.commit();
}

Profile &Store::current() {
    if (!m_profiles.contains(m_current)) {
        Profile p;
        p.name = m_current.isEmpty() ? "Default" : m_current;
        m_profiles.insert(p.name, p);
        m_current = p.name;
    }
    return m_profiles[m_current];
}

QStringList Store::names() const { return m_profiles.keys(); }

bool Store::select(const QString &name) {
    if (!m_profiles.contains(name))
        return false;
    m_current = name;
    return true;
}

bool Store::create(const QString &name) {
    const QString n = name.trimmed();
    if (n.isEmpty() || m_profiles.contains(n))
        return false;
    Profile p = current();  // start from a copy of the current one
    p.name = n;
    m_profiles.insert(n, p);
    m_current = n;
    return true;
}

bool Store::remove(const QString &name) {
    if (m_profiles.size() <= 1 || !m_profiles.contains(name))
        return false;
    m_profiles.remove(name);
    if (m_current == name)
        m_current = m_profiles.firstKey();
    return true;
}
