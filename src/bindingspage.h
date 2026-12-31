#pragma once
#include "inputengine.h"
#include "profiles.h"

#include <QDialog>
#include <QWidget>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTableWidget;
class QTimer;

class BindingDialog : public QDialog {
    Q_OBJECT
public:
    BindingDialog(InputEngine &engine, const Binding &initial, QWidget *parent = nullptr);
    Binding result() const;
    void setProfiles(const QStringList &names) { m_profiles = names; fillPreset(); }

private:
    void startLearn();
    void stopLearn();
    void onKey(const QString &device, int code);
    void showInput();
    void updateHelp();
    void fillPreset();
    QString currentType() const;

    InputEngine &m_engine;
    InputEngine *m_monitor = nullptr;
    QString m_device;
    int m_code = 0;
    QLabel *m_inputName;
    QLabel *m_inputDevice;
    QPushButton *m_learn;
    QButtonGroup *m_types;
    QPlainTextEdit *m_data;
    QLabel *m_help;
    QCheckBox *m_repeat;
    QCheckBox *m_toggle;
    QComboBox *m_preset;
    QStringList m_profiles;
    QString m_initialData;
    QPushButton *m_ok;
    QTimer *m_timeout;
};

class BindingsPage : public QWidget {
    Q_OBJECT
public:
    BindingsPage(Store &store, InputEngine &engine, QWidget *parent = nullptr);
    void reload();

signals:
    void changed();  // bindings were edited

private:
    void add();
    void edit();
    void remove();

    Store &m_store;
    InputEngine &m_engine;
    QStackedWidget *m_stack;
    QTableWidget *m_table;
    QPushButton *m_editBtn;
    QPushButton *m_removeBtn;
};
