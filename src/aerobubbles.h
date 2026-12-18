#pragma once

#include <effect/effect.h>
#include <input_event.h>
#include <input_event_spy.h>

#include <KConfigWatcher>

#include <chrono>
#include <memory>
#include <unordered_map>

#include <QElapsedTimer>
#include <QHash>
#include <QPointF>
#include <QRectF>
#include <QUrl>

class QAction;
class QQuickItem;

namespace KWin
{
class EffectWindow;
class LogicalOutput;
class OffscreenQuickScene;
class VirtualDesktop;

class AeroBubblesEffect final : public Effect, public InputEventSpy
{
    Q_OBJECT

public:
    AeroBubblesEffect();
    ~AeroBubblesEffect() override;

    static bool supported();
    int requestedEffectChainPosition() const override;
    void reconfigure(ReconfigureFlags flags) override;
    void pointerMotion(PointerMotionEvent *event) override;
    bool paintWindow(const RenderTarget &renderTarget, const RenderViewport &viewport,
                     EffectWindow *window, int mask, const Region &region,
                     WindowPaintData &data) override;

private:
    void addOutput(LogicalOutput *output);
    void removeOutput(LogicalOutput *output);
    void updateOutput(LogicalOutput *output);
    void toggleBubbles();
    void reloadSettings();
    void applySettings(QQuickItem *root) const;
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
    QAction *m_toggleAction = nullptr;
    qint64 m_lastPointerTimestampUs = 0;
    qint64 m_lastWaveTimestampUs = 0;
    quint64 m_waveSequence = 0;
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
