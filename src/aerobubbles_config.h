#pragma once

#include <KCModule>
#include <KPluginMetaData>

class QLabel;
class QCheckBox;
class QSlider;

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
    QCheckBox *m_invertCanvasWind = nullptr;
};
