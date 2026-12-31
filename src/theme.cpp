#include "theme.h"

// Hacker / ninja theme: near-black, one green accent, monospace, sharp corners.
// Palette:  bg #0a0a0b  panel #101112  raised #161819  line #232726  text #e1e6e3  muted #8a9690
QString Theme::stylesheet() {
    return QStringLiteral(R"(
* { font-family: "Hack", "Noto Sans Mono", "DejaVu Sans Mono", monospace; font-size: 13px; }
QMainWindow, QDialog, QWidget#root { background: #0a0a0b; }
QWidget { color: #e1e6e3; }
QLabel { background: transparent; }

QFrame#card { background: #101112; border: 1px solid #232726; border-radius: 4px; }
QFrame#header { background: #070707; border-bottom: 1px solid #232726; }
QFrame#sidebar { background: #070707; border-right: 1px solid #232726; }
QLabel#cardTitle { font-size: 11px; font-weight: 700; color: #22e07a; }
QLabel#h1 { font-size: 22px; font-weight: 700; color: #ffffff; }
QLabel#muted { color: #8a9690; }
QLabel#logo { font-size: 17px; font-weight: 700; color: #ffffff; }
QLabel#bigValue { font-size: 24px; font-weight: 700; }

QPushButton {
    background: #161819; border: 1px solid #2d3331; border-radius: 3px;
    padding: 7px 14px; min-height: 18px; color: #e1e6e3;
}
QPushButton:hover { background: #1b1e1f; border-color: #22e07a; }
QPushButton:pressed { background: #222627; }
QPushButton:disabled { color: #5a645f; background: #0d0e0f; border-color: #1d2120; }
QPushButton#primary { background: #22e07a; color: #04100a; border: 1px solid #22e07a; font-weight: 700; }
QPushButton#primary:hover { background: #4df09a; }
QPushButton#primary:disabled { background: #14301f; color: #5a645f; border-color: #14301f; }
QPushButton#danger:hover { background: #2b1114; border-color: #e0475a; color: #ff8a98; }
QPushButton[chip="true"] { padding: 5px 12px; }
QPushButton[chip="true"]:checked { background: #0f2a1b; color: #22e07a; border-color: #22e07a; font-weight: 700; }
QPushButton[nav="true"] {
    background: transparent; border: none; border-bottom: 2px solid transparent;
    border-radius: 0; padding: 10px 16px; color: #8a9690; font-weight: 700;
}
QPushButton[nav="true"]:hover { color: #e1e6e3; background: transparent; }
QPushButton[nav="true"]:checked { color: #22e07a; border-bottom: 2px solid #22e07a; background: transparent; }

QComboBox {
    background: #161819; border: 1px solid #2d3331; border-radius: 3px;
    padding: 6px 10px; min-height: 18px;
}
QComboBox:hover { border-color: #22e07a; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background: #101112; border: 1px solid #2d3331; outline: none;
    selection-background-color: #22e07a; selection-color: #04100a;
}

QLineEdit, QPlainTextEdit, QSpinBox {
    background: #070707; border: 1px solid #2d3331; border-radius: 3px; padding: 6px 9px;
    selection-background-color: #22e07a; selection-color: #04100a;
}
QLineEdit:focus, QPlainTextEdit:focus, QSpinBox:focus { border-color: #22e07a; }
QSpinBox::up-button, QSpinBox::down-button { width: 0; }

QSlider::groove:horizontal { height: 4px; background: #232726; border-radius: 2px; }
QSlider::sub-page:horizontal { background: #22e07a; border-radius: 2px; }
QSlider::handle:horizontal { background: #e1e6e3; width: 12px; height: 18px; margin: -7px 0; border-radius: 2px; }
QSlider::handle:horizontal:hover { background: #22e07a; }
QSlider:disabled::sub-page:horizontal { background: #333937; }

QCheckBox { spacing: 8px; }
QCheckBox::indicator { width: 16px; height: 16px; border-radius: 2px; border: 1px solid #4a5450; background: #070707; }
QCheckBox::indicator:checked { background: #22e07a; border-color: #22e07a; }

QTableWidget {
    background: #101112; border: 1px solid #232726; border-radius: 4px;
    gridline-color: transparent; outline: none; alternate-background-color: #121415;
}
QTableWidget::item { padding: 6px 10px; border: none; }
QTableWidget::item:selected { background: #0f2a1b; color: #ffffff; }
QHeaderView::section {
    background: #101112; color: #22e07a; border: none; border-bottom: 1px solid #232726;
    padding: 9px; font-weight: 700; font-size: 11px;
}
QScrollArea { border: none; background: transparent; }
QScrollArea > QWidget > QWidget { background: transparent; }
QScrollBar:vertical { background: transparent; width: 8px; margin: 2px; }
QScrollBar::handle:vertical { background: #2d3331; border-radius: 2px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #22e07a; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; width: 0; }
QScrollBar:horizontal { height: 0; }

QStatusBar { background: #070707; color: #8a9690; border-top: 1px solid #232726; }
QStatusBar::item { border: none; }
QToolTip { background: #101112; color: #e1e6e3; border: 1px solid #22e07a; padding: 4px 7px; }
QMessageBox { background: #101112; }
)");
}
