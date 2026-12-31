#pragma once
#include "inputengine.h"
#include "profiles.h"
#include "camera.h"
#include "razerclient.h"

#include <QMainWindow>

class AmbientFrame;
class BindingsPage;
class CameraPage;
class DeviceCard;
class EngineSwitch;
class KeyColorPage;
class LightingPage;
class QButtonGroup;
class QFrame;
class QComboBox;
class QLabel;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    ~MainWindow() override;

    void bringUp();  // show + raise (also used when a second instance is launched)

    // used by the screenshot helper
    void showDevice(int row, int page);

private:
    int daemonCmd(const QStringList &args, bool detached = false);
    void writeServiceUnit();
    QString askDaemon(const QString &cmd);
    void pollDaemon();
    void refreshDevices();
    void selectDevice(int row);
    void showPage(int page);
    void loadProfile(const QString &name);
    void applyProfile();
    void fillProfileBox();
    void toggleEngine(bool on);
    void syncEngine();
    void updateCardColor(int row);
    void applyCameras();
    void selectCamera(int idx);
    void selectMacros();
    void updateMacroCard();
    LightSettings settingsFor(const RazerDevice &d);

    RazerClient m_client;
    Store m_store;
    InputEngine m_engine;
    QList<RazerDevice> m_devices;
    QList<CamDevice> m_cams;

    QVBoxLayout *m_cards;
    QList<DeviceCard *> m_deviceCards;
    QButtonGroup *m_deviceGroup;
    QLabel *m_daemon;
    QLabel *m_title;
    QLabel *m_subtitle;
    QStackedWidget *m_pages;
    QButtonGroup *m_nav;
    DeviceCard *m_macroCard;
    QWidget *m_navBar;
    QFrame *m_navLine;
    QList<QPushButton *> m_navBtns;
    QPushButton *m_navKeys;
    CameraPage *m_camera;
    AmbientFrame *m_ambient;
    LightingPage *m_lighting;
    KeyColorPage *m_keys;
    BindingsPage *m_bindings;
    QComboBox *m_profileBox;
    EngineSwitch *m_engineSwitch;
    QLabel *m_engineStatus;
    bool m_loading = false;
    int m_current = -1;
};
