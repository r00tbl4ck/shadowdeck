#include "keymap.h"

#include <linux/input-event-codes.h>
#include <QHash>
#include <QMap>

namespace {

struct Tables {
    QHash<QString, int> byName;
    QMap<int, QString> byCode;

    void add(const char *n, int c) {
        const QString s = QString::fromLatin1(n);
        byName.insert(s, c);
        if (!byCode.contains(c))
            byCode.insert(c, s);
    }

    Tables() {
        static const struct { const char *n; int c; } t[] = {
            {"a",KEY_A},{"b",KEY_B},{"c",KEY_C},{"d",KEY_D},{"e",KEY_E},{"f",KEY_F},{"g",KEY_G},
            {"h",KEY_H},{"i",KEY_I},{"j",KEY_J},{"k",KEY_K},{"l",KEY_L},{"m",KEY_M},{"n",KEY_N},
            {"o",KEY_O},{"p",KEY_P},{"q",KEY_Q},{"r",KEY_R},{"s",KEY_S},{"t",KEY_T},{"u",KEY_U},
            {"v",KEY_V},{"w",KEY_W},{"x",KEY_X},{"y",KEY_Y},{"z",KEY_Z},
            {"1",KEY_1},{"2",KEY_2},{"3",KEY_3},{"4",KEY_4},{"5",KEY_5},
            {"6",KEY_6},{"7",KEY_7},{"8",KEY_8},{"9",KEY_9},{"0",KEY_0},
            {"f1",KEY_F1},{"f2",KEY_F2},{"f3",KEY_F3},{"f4",KEY_F4},{"f5",KEY_F5},{"f6",KEY_F6},
            {"f7",KEY_F7},{"f8",KEY_F8},{"f9",KEY_F9},{"f10",KEY_F10},{"f11",KEY_F11},{"f12",KEY_F12},
            {"f13",KEY_F13},{"f14",KEY_F14},{"f15",KEY_F15},{"f16",KEY_F16},{"f17",KEY_F17},{"f18",KEY_F18},
            {"f19",KEY_F19},{"f20",KEY_F20},{"f21",KEY_F21},{"f22",KEY_F22},{"f23",KEY_F23},{"f24",KEY_F24},
            {"ctrl",KEY_LEFTCTRL},{"lctrl",KEY_LEFTCTRL},{"rctrl",KEY_RIGHTCTRL},
            {"shift",KEY_LEFTSHIFT},{"lshift",KEY_LEFTSHIFT},{"rshift",KEY_RIGHTSHIFT},
            {"alt",KEY_LEFTALT},{"lalt",KEY_LEFTALT},{"ralt",KEY_RIGHTALT},{"altgr",KEY_RIGHTALT},
            {"super",KEY_LEFTMETA},{"meta",KEY_LEFTMETA},{"win",KEY_LEFTMETA},{"lsuper",KEY_LEFTMETA},{"rsuper",KEY_RIGHTMETA},
            {"esc",KEY_ESC},{"escape",KEY_ESC},{"enter",KEY_ENTER},{"return",KEY_ENTER},
            {"space",KEY_SPACE},{"tab",KEY_TAB},{"backspace",KEY_BACKSPACE},
            {"delete",KEY_DELETE},{"del",KEY_DELETE},{"insert",KEY_INSERT},{"ins",KEY_INSERT},
            {"home",KEY_HOME},{"end",KEY_END},{"pageup",KEY_PAGEUP},{"pagedown",KEY_PAGEDOWN},
            {"up",KEY_UP},{"down",KEY_DOWN},{"left",KEY_LEFT},{"right",KEY_RIGHT},
            {"capslock",KEY_CAPSLOCK},{"numlock",KEY_NUMLOCK},{"scrolllock",KEY_SCROLLLOCK},
            {"minus",KEY_MINUS},{"equal",KEY_EQUAL},{"leftbrace",KEY_LEFTBRACE},{"rightbrace",KEY_RIGHTBRACE},
            {"semicolon",KEY_SEMICOLON},{"apostrophe",KEY_APOSTROPHE},{"grave",KEY_GRAVE},
            {"backslash",KEY_BACKSLASH},{"comma",KEY_COMMA},{"dot",KEY_DOT},{"period",KEY_DOT},{"slash",KEY_SLASH},
            {"printscreen",KEY_SYSRQ},{"pause",KEY_PAUSE},{"menu",KEY_COMPOSE},
            {"kp0",KEY_KP0},{"kp1",KEY_KP1},{"kp2",KEY_KP2},{"kp3",KEY_KP3},{"kp4",KEY_KP4},
            {"kp5",KEY_KP5},{"kp6",KEY_KP6},{"kp7",KEY_KP7},{"kp8",KEY_KP8},{"kp9",KEY_KP9},
            {"kpenter",KEY_KPENTER},{"kpplus",KEY_KPPLUS},{"kpminus",KEY_KPMINUS},
            {"kpasterisk",KEY_KPASTERISK},{"kpslash",KEY_KPSLASH},{"kpdot",KEY_KPDOT},
            {"mute",KEY_MUTE},{"volumeup",KEY_VOLUMEUP},{"volumedown",KEY_VOLUMEDOWN},
            {"playpause",KEY_PLAYPAUSE},{"nextsong",KEY_NEXTSONG},{"previoussong",KEY_PREVIOUSSONG},
            {"stop",KEY_STOPCD},
            {"mouse_left",BTN_LEFT},{"mouse_right",BTN_RIGHT},{"mouse_middle",BTN_MIDDLE},
            {"mouse_side",BTN_SIDE},{"mouse_extra",BTN_EXTRA},
            {"mouse_forward",BTN_FORWARD},{"mouse_back",BTN_BACK},{"mouse_task",BTN_TASK},
        };
        for (const auto &e : t)
            add(e.n, e.c);
    }
};

const Tables &tables() {
    static const Tables t;
    return t;
}

} // namespace

namespace Keymap {

int code(const QString &nameIn) {
    QString n = nameIn.trimmed().toLower();
    if (n.isEmpty())
        return -1;
    if (n.startsWith("key_"))
        n = n.mid(4);
    const auto it = tables().byName.constFind(n);
    if (it != tables().byName.constEnd())
        return it.value();
    bool ok = false;
    const int v = n.toInt(&ok);
    if (ok && v > 0 && v <= 0x2ff)
        return v;
    return -1;
}

QString name(int c) {
    const auto it = tables().byCode.constFind(c);
    return it != tables().byCode.constEnd() ? it.value() : QStringLiteral("key_%1").arg(c);
}

bool fromChar(QChar ch, int &outCode, bool &shift) {
    shift = false;
    const ushort u = ch.unicode();
    if (u >= 'a' && u <= 'z') { outCode = code(QString(ch)); return true; }
    if (u >= 'A' && u <= 'Z') { outCode = code(QString(ch.toLower())); shift = true; return true; }
    if (u >= '0' && u <= '9') { outCode = code(QString(ch)); return true; }
    static const struct { char c; const char *n; bool s; } m[] = {
        {' ',"space",false},{'\n',"enter",false},{'\t',"tab",false},
        {'-',"minus",false},{'_',"minus",true},{'=',"equal",false},{'+',"equal",true},
        {'[',"leftbrace",false},{'{',"leftbrace",true},{']',"rightbrace",false},{'}',"rightbrace",true},
        {';',"semicolon",false},{':',"semicolon",true},{'\'',"apostrophe",false},{'"',"apostrophe",true},
        {'`',"grave",false},{'~',"grave",true},{'\\',"backslash",false},{'|',"backslash",true},
        {',',"comma",false},{'<',"comma",true},{'.',"dot",false},{'>',"dot",true},
        {'/',"slash",false},{'?',"slash",true},
        {'!',"1",true},{'@',"2",true},{'#',"3",true},{'$',"4",true},{'%',"5",true},
        {'^',"6",true},{'&',"7",true},{'*',"8",true},{'(',"9",true},{')',"0",true},
    };
    for (const auto &e : m) {
        if (u == static_cast<ushort>(e.c)) {
            outCode = code(QString::fromLatin1(e.n));
            shift = e.s;
            return true;
        }
    }
    return false;
}

QString pretty(int c) {
    switch (c) {
    case BTN_LEFT: return "Left click";
    case BTN_RIGHT: return "Right click";
    case BTN_MIDDLE: return "Middle click";
    case BTN_SIDE: return "Side button (back)";
    case BTN_EXTRA: return "Side button (forward)";
    case BTN_FORWARD: return "Forward button";
    case BTN_BACK: return "Back button";
    case BTN_TASK: return "Task button";
    case KEY_COMPOSE: return "Menu";
    case KEY_SYSRQ: return "Print Screen";
    default: break;
    }
    if (c >= 0x290 && c <= 0x29f)
        return QStringLiteral("Macro key M%1").arg(c - 0x290 + 1);
    const QString n = name(c);
    if (n.startsWith("key_"))
        return QStringLiteral("Key %1").arg(c);
    if (n.size() <= 3)
        return n.toUpper();
    return n.left(1).toUpper() + n.mid(1);
}

QString prettyDevice(const QString &name) {
    QString n = name;
    n.replace("Razer Razer", "Razer");
    return n;
}

QList<int> parseCombo(const QString &s, bool *ok) {
    QList<int> out;
    bool good = true;
    const QStringList parts = s.split('+', Qt::SkipEmptyParts);
    for (const QString &p : parts) {
        const int c = code(p);
        if (c < 0) { good = false; continue; }
        out.append(c);
    }
    if (out.isEmpty())
        good = false;
    if (ok)
        *ok = good;
    return out;
}

} // namespace Keymap
