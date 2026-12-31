#pragma once
#include <QHash>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QWidget>

// ---------------------------------------------------------------- V4L2 backend

struct CamControl {
    quint32 id = 0;
    QString name;
    int type = 0;  // V4L2_CTRL_TYPE_*
    int min = 0, max = 0, step = 1, def = 0, value = 0;
    bool inactive = false;
    bool readOnly = false;
    QList<QPair<int, QString>> menu;
};

struct CamDevice {
    QString path;  // /dev/videoN (capture node)
    QString name;  // card name, e.g. "Razer Kiyo"
};

namespace Camera {
QList<CamDevice> listRazer();  // capture nodes whose card name contains "Razer"
QList<CamControl> controls(const QString &path);
bool setControl(const QString &path, quint32 id, int value);
}

// ---------------------------------------------------------------- UI

class QCamera;
class QMediaCaptureSession;
class QVideoWidget;
class QVBoxLayout;
class QPushButton;
class QLabel;

class CameraPage : public QWidget {
    Q_OBJECT
public:
    explicit CameraPage(QWidget *parent = nullptr);
    void setDevice(const CamDevice &dev, const QMap<quint32, int> &saved);
    void setActive(bool active);  // live preview only while the page is visible

signals:
    void controlChanged(const QString &deviceName, quint32 id, int value);
    void resetRequested(const QString &deviceName);

private:
    void rebuild();
    void refreshValues();
    void startPreview();
    void stopPreview();

    CamDevice m_dev;
    QMap<quint32, int> m_saved;
    QList<CamControl> m_controls;
    QWidget *m_panel;
    QVBoxLayout *m_panelLayout;
    QVideoWidget *m_video;
    QLabel *m_previewNote;
    QPushButton *m_previewBtn;
    QCamera *m_cam = nullptr;
    QMediaCaptureSession *m_session = nullptr;
    bool m_active = false;
    bool m_refreshing = false;
    QHash<quint32, QWidget *> m_widgets;
};
