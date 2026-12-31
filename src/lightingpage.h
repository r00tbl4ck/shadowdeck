#pragma once
#include "razerclient.h"

#include <QTimer>
#include <QWidget>

class Card;
class DevicePreview;
class EffectTile;
class QButtonGroup;
class QCheckBox;
class QGridLayout;
class QLabel;
class QPushButton;
class QSlider;
class QSpinBox;
class SwatchRow;

// Lighting + sensor controls for one device. Changes are applied live (debounced).
class LightingPage : public QWidget {
    Q_OBJECT
public:
    explicit LightingPage(RazerClient &client, QWidget *parent = nullptr);

    void setDevice(const RazerDevice &dev, const LightSettings &s);

    void setDriverMode(bool on);

signals:
    void driverModeToggled(bool on);
    void applied(const QString &serial, const LightSettings &s);
    void status(const QString &text);
    void ambient(const QColor &c);

private:
    LightSettings gather() const;
    void scheduleApply();
    void apply();
    void updateColorEnabled();
    void updateHero();
    QString currentEffect() const;
    ZoneLight controlsZone() const;
    void loadZoneControls(const ZoneLight &z);
    void switchZone(const QString &sel);

    RazerClient &m_client;
    RazerDevice m_dev;
    LightSettings m_loaded;
    bool m_loading = false;
    QTimer m_timer;

    DevicePreview *m_hero;
    QGridLayout *m_tileGrid;
    QList<EffectTile *> m_tiles;
    QButtonGroup *m_tileGroup;
    Card *m_zoneCard;
    QButtonGroup *m_zoneGroup;
    QString m_zoneSel;                     // "" = all zones, "Logo", "Scroll"
    QMap<QString, ZoneLight> m_zones;
    Card *m_color2Card;
    SwatchRow *m_swatches2;
    Card *m_speedCard;
    QButtonGroup *m_speedGroup;
    Card *m_colorCard;
    SwatchRow *m_swatches;
    QLabel *m_hex;
    Card *m_brightCard;
    QSlider *m_brightness;
    QLabel *m_brightLabel;
    Card *m_sensorCard;
    QSlider *m_dpiSlider;
    QSpinBox *m_dpiSpin;
    QList<QPushButton *> m_dpiChips;
    QButtonGroup *m_pollGroup;
    QWidget *m_pollRow;
    QCheckBox *m_driverBox;
};
