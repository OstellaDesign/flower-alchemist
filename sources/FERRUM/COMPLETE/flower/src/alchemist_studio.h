/*
 * ALCHEMIST STUDIO -- Main application window.
 * Full ARMISTICE chrome, live-build tick animation, cultivar save.
 *
 * ARMISTICE Protocol // ALCHYMISTA // THE ALCHEMIST
 * AUTHOR: Star Seeker
 */

#pragma once

#include <QMainWindow>
#include <QLabel>
#include <QDoubleSpinBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QTimer>

#include "armistice/armistice_chrome.h"
#include "flower_builder.h"
#include "flower_canvas.h"
#include "flower_cultivar.h"
#include "flower_types.h"

class AlchemistStudio : public QMainWindow {
    Q_OBJECT
public:
    explicit AlchemistStudio(QWidget *parent = nullptr);

    void keyPressEvent(QKeyEvent *event) override;

#ifdef _WIN32
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#endif

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void synthesizeBloom();      /* (Re)start the live build with current seed */
    void onAgingChanged(int value);
    void onSpeedNormal();
    void onSpeedTurbo();
    void tick();                 /* Advance reveal animation */
    void exportPng();
    void saveCultivar();         /* Export recipe JSON + palette for reproducibility */

private:
    static constexpr const char *IDENTITY_LAT = "ALCHYMISTA";

    void setPhase(flower::BuildPhase phase);
    void updateMetaPanel();
    void showCultivar(const flower::CultivarSettings &settings, bool animate);
    bool openCultivar(const QString &path);

    /* Chrome */
    ArmisticeTitleBar *m_titleBar = nullptr;

    /* Sidebar controls */
    QLineEdit   *m_seedInput   = nullptr;
    QSlider     *m_agingSlider = nullptr;
    QDoubleSpinBox *m_anomalyInput = nullptr;
    QPushButton *m_clusterButton = nullptr;
    QLabel      *m_agingValue  = nullptr;
    QPushButton *m_btnNormal   = nullptr;
    QPushButton *m_btnTurbo    = nullptr;
    QLabel      *m_phaseLabel  = nullptr;
    QLabel      *m_genusLabel  = nullptr;
    QLabel      *m_metaLabel   = nullptr;
    QPushButton *m_btnSynth    = nullptr;
    QPushButton *m_btnSave     = nullptr;
    QPushButton *m_btnExport   = nullptr;

    void applySliderWilt();       /* Map slider -> wilt droop on pristine */

    /* Core */
    FlowerCanvas         *m_canvas = nullptr;
    flower::FlowerBuilder m_builder;
    flower::FlowerState   m_state;
    flower::FlowerState   m_pristineState;   /* Undamped base for live slider */
    bool                  m_pristineReady = false;

    /* Live-build timer + state */
    QTimer             m_tickTimer;
    flower::SpeedMode  m_speedMode = flower::SpeedMode::NORMAL;
    flower::BuildPhase m_phase     = flower::BuildPhase::IDLE;

    /* Esc double-tap */
    int    m_escCount    = 0;
    qint64 m_lastEscTime = 0;
};
