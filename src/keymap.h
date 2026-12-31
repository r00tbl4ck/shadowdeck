#pragma once
#include <QChar>
#include <QList>
#include <QString>

// Friendly key names <-> Linux input event codes.
namespace Keymap {

int code(const QString &name);                 // -1 if unknown. Accepts "ctrl", "KEY_A", "key_30", "mouse_left"
QString name(int code);                        // friendly name, or "key_<n>"
bool fromChar(QChar c, int &code, bool &shift); // US layout
QString pretty(int code);                      // human label, e.g. "Side button (back)"
QString prettyDevice(const QString &name);     // "Razer Razer DeathAdder V2" -> "Razer DeathAdder V2"
QList<int> parseCombo(const QString &s, bool *ok = nullptr); // "ctrl+shift+a"

}
