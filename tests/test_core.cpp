#include "keymap.h"
#include "profiles.h"

#include <QCoreApplication>
#include <QTemporaryDir>
#include <cstdio>
#include <linux/input-event-codes.h>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);

    // keymap
    CHECK(Keymap::code("a") == KEY_A);
    CHECK(Keymap::code("KEY_F13") == KEY_F13);
    CHECK(Keymap::code("Ctrl") == KEY_LEFTCTRL);
    CHECK(Keymap::code("30") == 30);
    CHECK(Keymap::code("nonsense") == -1);
    CHECK(Keymap::name(KEY_A) == "a");
    CHECK(Keymap::name(0x290) == "key_656");
    bool ok = false;
    const QList<int> c = Keymap::parseCombo("ctrl+shift+t", &ok);
    CHECK(ok && c == QList<int>({KEY_LEFTCTRL, KEY_LEFTSHIFT, KEY_T}));
    Keymap::parseCombo("ctrl+bogus", &ok);
    CHECK(!ok);
    int code = 0;
    bool shift = false;
    CHECK(Keymap::fromChar('A', code, shift) && code == KEY_A && shift);
    CHECK(Keymap::fromChar('!', code, shift) && code == KEY_1 && shift);
    CHECK(Keymap::fromChar(' ', code, shift) && code == KEY_SPACE && !shift);
    CHECK(!Keymap::fromChar(QChar(0x20ac), code, shift));

    // profiles round trip
    QTemporaryDir dir;
    const QString path = dir.filePath("p.json");
    {
        Store s(path);
        CHECK(!s.load());  // nothing yet -> Default created
        CHECK(s.names() == QStringList{"Default"});
        Binding b;
        b.device = "Razer Mouse";
        b.code = BTN_SIDE;
        b.type = "macro";
        b.data = "tap ctrl+c\nwait 50";
        b.repeat = true;
        s.current().bindings << b;
        LightSettings l;
        l.effect = "breath";
        l.color = QColor("#123456");
        l.dpi = 1600;
        l.keys = {"#000000", "#ffffff"};
        s.current().light["XYZ"] = l;
        CHECK(s.create("Gaming"));
        CHECK(s.current().bindings.size() == 1);  // copied from current
        CHECK(!s.create("Gaming"));
        s.autoStartEngine = true;
        CHECK(s.save());
    }
    {
        Store s(path);
        CHECK(s.load());
        CHECK(s.names() == QStringList({"Default", "Gaming"}));
        CHECK(s.current().name == "Gaming");
        CHECK(s.autoStartEngine);
        const Binding &b = s.current().bindings.first();
        CHECK(b.code == BTN_SIDE && b.repeat && b.data == "tap ctrl+c\nwait 50");
        const LightSettings &l = s.current().light["XYZ"];
        CHECK(l.effect == "breath" && l.color == QColor("#123456") && l.dpi == 1600 && l.keys.size() == 2);
        CHECK(s.remove("Gaming"));
        CHECK(!s.remove("Default"));  // last one is protected
    }

    std::printf(failures ? "%d failure(s)\n" : "all tests passed\n", failures);
    return failures ? 1 : 0;
}
