#pragma once

#include <effect/effect.h>
#include <input_event.h>

#include <KConfigWatcher>

#include <array>
#include <chrono>
#include <memory>
#include <unordered_map>

#include <QElapsedTimer>
#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QUrl>

class QAction;
class QQuickItem;
class QSoundEffect;

namespace KWin
{
class EffectWindow;
class LogicalOutput;
class OffscreenQuickScene;
class VirtualDesktop;
class AeroBubblesPointerSpy;

class AeroBubblesEffect final : public Effect
{
    Q_OBJECT

public:
    AeroBubblesEffect();
    ~AeroBubblesEffect() override;

    static bool supported();
    int requestedEffectChainPosition() const override;
    void reconfigure(ReconfigureFlags flags) override;
    bool touchDown(qint32 id, const QPointF &position, std::chrono::microseconds timestamp) override;
    bool paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport,
                     EffectWindow *window, int mask, const Region &region,
                     WindowPaintData &data) override;

private Q_SLOTS:
    void playPopSound();

private:
    friend class AeroBubblesPointerSpy;

    void addOutput(LogicalOutput *output);
    void removeOutput(LogicalOutput *output);
    void updateOutput(LogicalOutput *output);
    void toggleBubbles();
    void reloadSettings();
    void applySettings(QQuickItem *root) const;
    void dispatchPopAtPosition(const QPointF &position);
    void handlePointerMove(const QPointF &position, const QPointF &delta,
                           std::chrono::microseconds timestamp);

    void sampleWindowMotion(EffectWindow *window, const QPointF &visualPosition);
    void removeWindowMotionSample(EffectWindow *window);
    void flushWindowMotion();
    void handleDesktopChanging(const QPointF &offset);
    void handleDesktopChanged(VirtualDesktop *oldDesktop, VirtualDesktop *newDesktop);
    void resetDesktopMotionTracking();
    void sendCanvasGust(const QPointF &direction, qreal power);

    QUrl m_qmlSource;
    KConfigWatcher::Ptr m_configWatcher;
    qreal m_bubbleSpeed = 1.0;
    qreal m_pointerStrength = 1.0;
    qreal m_canvasWindStrength = 1.0;
    bool m_invertCanvasWind = false;
    bool m_poppingEnabled = true;
    bool m_popSoundEnabled = true;
    bool m_fastCursorPopEnabled = true;
    bool m_blueBubblesEnabled = true;
    bool m_redBubblesEnabled = true;
    bool m_purpleBubblesEnabled = true;
    int m_particleCount = 260;
    int m_particleSize = 100;
    int m_particleOpacity = 78;
    QString m_particleBlueColor = QStringLiteral("#83d8ff");
    QString m_particleRedColor = QStringLiteral("#ff9db9");
    QString m_particlePurpleColor = QStringLiteral("#c5a4ff");
    int m_fastPopSpeed = 1150;
    QString m_particleType = QStringLiteral("fragment");
    std::array<QSoundEffect *, 5> m_popSounds{};
    std::array<bool, 5> m_popSoundSelections{true, true, true, true, true};
    QAction *m_toggleAction = nullptr;
    std::unique_ptr<AeroBubblesPointerSpy> m_pointerSpy;
    qint64 m_lastPointerTimestampUs = 0;
    qint64 m_lastWaveTimestampUs = 0;
    quint64 m_waveSequence = 0;
    quint64 m_popSequence = 0;
    quint64 m_fastPopSequence = 0;
    quint64 m_canvasGustSequence = 0;
    bool m_hasPointerTimestamp = false;

    struct WindowMotionSample {
        QPointF visualPosition;
        qint64 timestampUs = 0;
        LogicalOutput *output = nullptr;
    };
    QHash<EffectWindow *, WindowMotionSample> m_lastWindowSamples;
    QHash<LogicalOutput *, QHash<EffectWindow *, QPointF>> m_pendingWindowMotion;
    QElapsedTimer m_motionClock;
    qint64 m_lastDesktopOffsetUs = 0;
    qint64 m_lastDesktopGestureUs = 0;
    QPointF m_lastDesktopOffset;
    bool m_windowMotionFlushScheduled = false;
    bool m_hasLastDesktopOffset = false;

    std::unordered_map<LogicalOutput *, std::unique_ptr<OffscreenQuickScene>> m_scenes;
};

} // namespace KWin
