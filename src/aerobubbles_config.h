#pragma once

#include <KCModule>
#include <QColor>

#include <array>
#include <KPluginMetaData>
#include <QString>

class QCheckBox;
class QComboBox;
class QSlider;
class QLabel;
class QPushButton;

class AeroBubblesConfig final : public KCModule
{
    Q_OBJECT

public:
    explicit AeroBubblesConfig(QObject *parent, const KPluginMetaData &metadata);

    void load() override;
    void save() override;
    void defaults() override;

private:
    QSlider *m_bubbleSpeed = nullptr;
    QSlider *m_pointerStrength = nullptr;
    QSlider *m_canvasWindStrength = nullptr;
    QSlider *m_particleCount = nullptr;
    QSlider *m_particleSize = nullptr;
    QSlider *m_particleOpacity = nullptr;
    QColor m_blueParticleColor = QColor(QStringLiteral("#83d8ff"));
    QColor m_redParticleColor = QColor(QStringLiteral("#ff9db9"));
    QColor m_purpleParticleColor = QColor(QStringLiteral("#c5a4ff"));
    QPushButton *m_blueParticleColorButton = nullptr;
    QPushButton *m_redParticleColorButton = nullptr;
    QPushButton *m_purpleParticleColorButton = nullptr;
    QSlider *m_fastPopSpeed = nullptr;
    QComboBox *m_particleType = nullptr;
    QCheckBox *m_invertCanvasWind = nullptr;
    QCheckBox *m_poppingEnabled = nullptr;
    QCheckBox *m_popSoundEnabled = nullptr;
    QCheckBox *m_fastCursorPopEnabled = nullptr;
    QCheckBox *m_blueBubblesEnabled = nullptr;
    QCheckBox *m_redBubblesEnabled = nullptr;
    QCheckBox *m_purpleBubblesEnabled = nullptr;
    std::array<QCheckBox *, 5> m_popSoundSelections{};
};
