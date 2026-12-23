#include "aerobubbles.h"

#include <core/output.h>
#include <effect/effecthandler.h>
#include <effect/effectwindow.h>
#include <effect/offscreenquickview.h>
#include <input.h>
#include <input_event_spy.h>

#include <KGlobalAccel>
#include <KConfigGroup>

#include <QAction>
#include <QColor>
#include <QDebug>
#include <QKeySequence>
#include <QSoundEffect>
#include <QRandomGenerator>
#include <QMetaObject>
#include <QQuickItem>
#include <QStandardPaths>
#include <QTimer>
#include <QVector>
#include <QVariantMap>

#include <algorithm>
#include <cmath>

namespace KWin
{

// Effect::pointerButton() is only reached through KWin's effect input-window
// path. AeroBubbles must not grab the pointer, so observe raw input through an
// InputEventSpy instead. Spies run before filters and cannot consume events.
class AeroBubblesPointerSpy final : public InputEventSpy
{
public:
    explicit AeroBubblesPointerSpy(AeroBubblesEffect *effect)
        : m_effect(effect)
    {
    }

    void pointerMotion(PointerMotionEvent *event) override
    {
        if (!m_effect || !event) {
            return;
        }
        if (event->warp) {
            m_effect->m_lastPointerTimestampUs = event->timestamp.count();
            m_effect->m_hasPointerTimestamp = true;
            return;
        }
        m_effect->handlePointerMove(event->position, event->delta, event->timestamp);
    }

    void pointerButton(PointerButtonEvent *event) override
    {
        if (!m_effect || !event || event->state != PointerButtonState::Pressed
            || event->button != Qt::LeftButton) {
            return;
        }
        m_effect->dispatchPopAtPosition(event->position);
    }

private:
    AeroBubblesEffect *m_effect = nullptr;
};

AeroBubblesEffect::AeroBubblesEffect()
{
    m_motionClock.start();

    // Passive observer restores click/motion handling without intercepting
    // the pointer, so normal window and application interactions are intact.
    m_pointerSpy = std::make_unique<AeroBubblesPointerSpy>(this);
    input()->installInputEventSpy(m_pointerSpy.get());

    const QString qmlPath = QStandardPaths::locate(
        QStandardPaths::GenericDataLocation,
        QStringLiteral("kwin/effects/aerobubbles/main.qml"));

    if (qmlPath.isEmpty()) {
        qWarning() << "AeroBubbles: main.qml was not found in the KDE data directories";
        return;
    }

    m_qmlSource = QUrl::fromLocalFile(qmlPath);

    // Five short built-in WAV effects are preloaded with QSoundEffect.
    // This avoids decoder startup and per-pop source changes on the hot path.
    const std::array<QString, 5> soundFiles = {
        QStringLiteral("pop-1.wav"), QStringLiteral("pop-2.wav"),
        QStringLiteral("pop-3.wav"), QStringLiteral("pop-4.wav"),
        QStringLiteral("pop-5.wav")
    };
    for (size_t i = 0; i < soundFiles.size(); ++i) {
        auto *sound = new QSoundEffect(this);
        sound->setVolume(0.30);
        sound->setLoopCount(1);
        const QString path = QStandardPaths::locate(
            QStandardPaths::GenericDataLocation,
            QStringLiteral("kwin/effects/aerobubbles/") + soundFiles[i]);
        if (!path.isEmpty()) {
            sound->setSource(QUrl::fromLocalFile(path));
        } else {
            qWarning() << "AeroBubbles: built-in sound is missing:" << soundFiles[i];
        }
        m_popSounds[i] = sound;
    }

    // Keep the QML simulation in sync with the sliders in the Desktop Effects
    // configuration module. KConfigWatcher receives changes written by KCM.
    m_configWatcher = KConfigWatcher::create(effects->config());
    connect(m_configWatcher.data(), &KConfigWatcher::configChanged,
            this, [this](const KConfigGroup &group, const QByteArrayList &) {
                if (group.name() == QStringLiteral("Effect-aerobubbles")) {
                    reloadSettings();
                }
            });
    reloadSettings();

    for (LogicalOutput *output : effects->screens()) {
        addOutput(output);
    }

    connect(effects, &EffectsHandler::screenAdded,
            this, &AeroBubblesEffect::addOutput);
    connect(effects, &EffectsHandler::screenRemoved,
            this, &AeroBubblesEffect::removeOutput);

    // Konveyor may move windows with paint transforms instead of changing their
    // frame geometry. Sample the final on-screen position in paintWindow() so
    // those compositor-level translations are included.
    connect(effects, &EffectsHandler::windowDeleted, this,
            [this](EffectWindow *window) { removeWindowMotionSample(window); });

    // KWin reports the progress of a virtual-desktop gesture as a normalized
    // offset. Positive X points to the right desktop; positive Y points upward.
    // The gust is directed against the visible movement of the desktop canvas.
    connect(effects, &EffectsHandler::desktopChanging, this,
            [this](VirtualDesktop *, const QPointF &offset, EffectWindow *, LogicalOutput *) {
                handleDesktopChanging(offset);
            });
    connect(effects, &EffectsHandler::desktopChanged, this,
            [this](VirtualDesktop *oldDesktop, VirtualDesktop *newDesktop,
                   EffectWindow *, LogicalOutput *) {
                handleDesktopChanged(oldDesktop, newDesktop);
            });
    connect(effects, &EffectsHandler::desktopChangingCancelled,
            this, &AeroBubblesEffect::resetDesktopMotionTracking);

    // Mouse events are observed by m_pointerSpy as a passive InputEventSpy.
    // Touch events use Effect::touchDown() below and are explicitly passed on
    // by returning false, so applications keep receiving the tap.

    // KWin 6.8 exposes pointer/axis shortcuts through EffectsHandler,
    // but keyboard shortcuts are registered through KDE's KGlobalAccel.
    // The componentName property places this action in the KWin shortcuts
    // component, so it is configurable in System Settings.
    m_toggleAction = new QAction(this);
    m_toggleAction->setProperty("componentName", QStringLiteral("kwin"));
    m_toggleAction->setProperty("componentDisplayName", QStringLiteral("KWin"));
    m_toggleAction->setObjectName(QStringLiteral("AeroBubblesToggle"));
    m_toggleAction->setText(QStringLiteral("Toggle AeroBubbles"));

    const QKeySequence defaultShortcut(Qt::META | Qt::SHIFT | Qt::Key_B);
    KGlobalAccel *globalAccel = KGlobalAccel::self();
    globalAccel->setDefaultShortcut(m_toggleAction, {defaultShortcut});
    if (!globalAccel->setShortcut(m_toggleAction, {defaultShortcut})) {
        qWarning() << "AeroBubbles: could not register the default global shortcut;"
                      " configure Toggle AeroBubbles manually in System Settings";
    }

    connect(m_toggleAction, &QAction::triggered,
            this, &AeroBubblesEffect::toggleBubbles);
}

AeroBubblesEffect::~AeroBubblesEffect() = default;

bool AeroBubblesEffect::supported()
{
    return true;
}

int AeroBubblesEffect::requestedEffectChainPosition() const
{
    // The visuals are attached to KWin's scene overlay, above normal windows.
    return 100;
}

void AeroBubblesEffect::reconfigure(ReconfigureFlags flags)
{
    Q_UNUSED(flags);
    reloadSettings();
}

bool AeroBubblesEffect::touchDown(qint32 id, const QPointF &position,
                                  std::chrono::microseconds timestamp)
{
    Q_UNUSED(id);
    Q_UNUSED(timestamp);
    // Touch input is a separate KWin event stream; it does not necessarily
    // generate a synthetic mouse button event. Run the same hit-test as a
    // left mouse click, then return false so KWin forwards the touch to the
    // application underneath instead of letting this effect consume it.
    dispatchPopAtPosition(position);
    return false;
}

void AeroBubblesEffect::dispatchPopAtPosition(const QPointF &position)
{
    const quint64 sequence = ++m_popSequence;
    for (auto &entry : m_scenes) {
        LogicalOutput *output = entry.first;
        OffscreenQuickScene *scene = entry.second.get();
        if (!output || !scene || !scene->rootItem()) {
            continue;
        }

        const auto geometry = output->geometry();
        const qreal localX = position.x() - geometry.x();
        const qreal localY = position.y() - geometry.y();
        if (localX < 0 || localY < 0
            || localX >= geometry.width() || localY >= geometry.height()) {
            continue;
        }

        QVariantMap pop;
        pop.insert(QStringLiteral("sequence"), QVariant::fromValue(sequence));
        pop.insert(QStringLiteral("x"), localX);
        pop.insert(QStringLiteral("y"), localY);
        scene->rootItem()->setProperty("incomingBubblePop", pop);
    }
}

bool AeroBubblesEffect::paintWindow(const RenderTarget &renderTarget,
                                    const RenderViewport &viewport,
                                    EffectWindow *window, int mask,
                                    const Region &region, WindowPaintData &data)
{
    if (window && window->isNormalWindow() && !window->isMinimized()) {
        // At chain position 100, data already contains translations from
        // earlier effects such as Konveyor. Combine them with frame geometry
        // to get the position that is actually being painted.
        const QPointF visualPosition = window->frameGeometry().topLeft()
            + QPointF(data.xTranslation(), data.yTranslation());
        sampleWindowMotion(window, visualPosition);
    }

    return effects->paintWindow(renderTarget, viewport, window, mask, region, data);
}

void AeroBubblesEffect::addOutput(LogicalOutput *output)
{
    if (!output || m_qmlSource.isEmpty() || m_scenes.contains(output)) {
        return;
    }

    auto scene = std::make_unique<OffscreenQuickScene>(
        OffscreenQuickView::ExportMode::Texture, true);

    scene->setGeometry(output->geometry());
    scene->setSource(m_qmlSource);

    if (!scene->rootItem()) {
        qWarning() << "AeroBubbles: could not load QML scene from" << m_qmlSource;
        return;
    }

    applySettings(scene->rootItem());
    connect(scene->rootItem(), SIGNAL(bubblePopped()), this, SLOT(playPopSound()));

    // KWin's OffscreenQuickView inserts its internal SurfaceItem into
    // WorkspaceScene::overlayItem(). This is not a window managed by KWin.
    // The scene stays transparent and is initially idle until the shortcut.
    scene->setAutomaticRepaint(true);

    connect(output, &LogicalOutput::geometryChanged,
            this, [this, output]() { updateOutput(output); });
    connect(output, &LogicalOutput::scaleChanged,
            this, [this, output]() { updateOutput(output); });

    m_scenes.emplace(output, std::move(scene));
}

void AeroBubblesEffect::removeOutput(LogicalOutput *output)
{
    m_pendingWindowMotion.remove(output);
    for (auto it = m_lastWindowSamples.begin(); it != m_lastWindowSamples.end();) {
        if (it->output == output) {
            it = m_lastWindowSamples.erase(it);
        } else {
            ++it;
        }
    }
    m_scenes.erase(output);
}

void AeroBubblesEffect::updateOutput(LogicalOutput *output)
{
    const auto it = m_scenes.find(output);
    if (it == m_scenes.end()) {
        return;
    }

    it->second->setGeometry(output->geometry());
}

void AeroBubblesEffect::toggleBubbles()
{
    for (auto &entry : m_scenes) {
        OffscreenQuickScene *scene = entry.second.get();
        if (!scene || !scene->rootItem()) {
            continue;
        }

        const bool invoked = QMetaObject::invokeMethod(
            scene->rootItem(), "toggleBubbles", Qt::DirectConnection);
        if (!invoked) {
            qWarning() << "AeroBubbles: could not invoke QML toggleBubbles()";
        }
    }
}

void AeroBubblesEffect::reloadSettings()
{
    const KConfigGroup group = effects->config()->group(QStringLiteral("Effect-aerobubbles"));
    m_bubbleSpeed = std::clamp(group.readEntry("BubbleSpeed", 100), 25, 200) / 100.0;
    m_pointerStrength = std::clamp(group.readEntry("PointerStrength", 100), 0, 200) / 100.0;
    m_canvasWindStrength = std::clamp(group.readEntry("CanvasWindStrength", 100), 0, 700) / 100.0;
    m_invertCanvasWind = group.readEntry("InvertCanvasWind", false);
    m_poppingEnabled = group.readEntry("PoppingEnabled", true);
    m_popSoundEnabled = group.readEntry("PopSoundEnabled", true);
    for (size_t i = 0; i < m_popSoundSelections.size(); ++i) {
        const QString key = QStringLiteral("PopSound%1Enabled").arg(i + 1);
        m_popSoundSelections[i] = group.readEntry(key, true);
    }
    m_fastCursorPopEnabled = group.readEntry("FastCursorPopEnabled", true);
    m_blueBubblesEnabled = group.readEntry("BlueBubblesEnabled", true);
    m_redBubblesEnabled = group.readEntry("RedBubblesEnabled", true);
    m_purpleBubblesEnabled = group.readEntry("PurpleBubblesEnabled", true);
    if (!m_blueBubblesEnabled && !m_redBubblesEnabled && !m_purpleBubblesEnabled) {
        m_blueBubblesEnabled = true;
    }
    m_particleCount = std::clamp(group.readEntry("ParticleCount", 260), 4, 600);
    m_particleSize = std::clamp(group.readEntry("ParticleSize", 100), 50, 250);
    m_particleOpacity = std::clamp(group.readEntry("ParticleOpacity", 78), 0, 100);
    const auto readColor = [&group](const QString &key, const QString &fallback) {
        const QColor color(group.readEntry(key, fallback));
        return color.isValid() ? color.name(QColor::HexRgb) : fallback;
    };
    m_particleBlueColor = readColor(QStringLiteral("ParticleColorBlue"), QStringLiteral("#83d8ff"));
    m_particleRedColor = readColor(QStringLiteral("ParticleColorRed"), QStringLiteral("#ff9db9"));
    m_particlePurpleColor = readColor(QStringLiteral("ParticleColorPurple"), QStringLiteral("#c5a4ff"));
    m_particleType = group.readEntry("ParticleType", QStringLiteral("fragment"));
    if (m_particleType != QStringLiteral("fragment")
        && m_particleType != QStringLiteral("mixed")
        && m_particleType != QStringLiteral("droplet")
        && m_particleType != QStringLiteral("film")
        && m_particleType != QStringLiteral("thread")) {
        m_particleType = QStringLiteral("fragment");
    }
    m_fastPopSpeed = std::clamp(group.readEntry("FastPopSpeed", 1150), 400, 2500);

    for (auto &entry : m_scenes) {
        if (entry.second && entry.second->rootItem()) {
            applySettings(entry.second->rootItem());
        }
    }
}

void AeroBubblesEffect::applySettings(QQuickItem *root) const
{
    if (!root) {
        return;
    }

    root->setProperty("bubbleSpeed", m_bubbleSpeed);
    root->setProperty("pointerStrength", m_pointerStrength);
    root->setProperty("canvasWindStrength", m_canvasWindStrength);
    root->setProperty("poppingEnabled", m_poppingEnabled);
    root->setProperty("soundEnabled", m_popSoundEnabled);
    root->setProperty("fastCursorPopEnabled", m_fastCursorPopEnabled);
    root->setProperty("particleCount", m_particleCount);
    root->setProperty("particleSizeScale", m_particleSize / 100.0);
    root->setProperty("particleOpacity", m_particleOpacity / 100.0);
    root->setProperty("particleBlueColor", QColor(m_particleBlueColor));
    root->setProperty("particleRedColor", QColor(m_particleRedColor));
    root->setProperty("particlePurpleColor", QColor(m_particlePurpleColor));
    root->setProperty("particleType", m_particleType);
    root->setProperty("blueBubblesEnabled", m_blueBubblesEnabled);
    root->setProperty("redBubblesEnabled", m_redBubblesEnabled);
    root->setProperty("purpleBubblesEnabled", m_purpleBubblesEnabled);
    root->setProperty("fastPopSpeed", m_fastPopSpeed);
}

void AeroBubblesEffect::playPopSound()
{
    if (!m_popSoundEnabled) {
        return;
    }

    std::array<QSoundEffect *, 5> available{};
    size_t availableCount = 0;
    for (size_t i = 0; i < m_popSounds.size(); ++i) {
        if (m_popSoundSelections[i] && m_popSounds[i]
            && !m_popSounds[i]->source().isEmpty()) {
            available[availableCount++] = m_popSounds[i];
        }
    }
    if (availableCount == 0) {
        return;
    }

    const quint32 selected = QRandomGenerator::global()->bounded(
        static_cast<quint32>(availableCount));
    available[selected]->play();
}

void AeroBubblesEffect::sampleWindowMotion(EffectWindow *window,
                                           const QPointF &visualPosition)
{
    if (!window) {
        return;
    }

    LogicalOutput *output = window->screen();
    const qint64 nowUs = m_motionClock.nsecsElapsed() / 1000;
    auto sampleIt = m_lastWindowSamples.find(window);

    if (sampleIt == m_lastWindowSamples.end() || sampleIt->output != output
        || sampleIt->timestampUs <= 0) {
        m_lastWindowSamples.insert(window, WindowMotionSample{visualPosition, nowUs, output});
        return;
    }

    const qint64 elapsedUs = nowUs - sampleIt->timestampUs;
    const QPointF delta = visualPosition - sampleIt->visualPosition;
    sampleIt->visualPosition = visualPosition;
    sampleIt->timestampUs = nowUs;

    // Ignore duplicate paints, long idle gaps, and tiny sub-pixel jitter.
    if (elapsedUs < 1'000 || elapsedUs > 250'000
        || std::hypot(delta.x(), delta.y()) < 0.10) {
        return;
    }

    if (!output || !m_scenes.contains(output)) {
        return;
    }

    // Store velocity rather than displacement: windows can be painted at
    // different points in a frame, and the sample intervals need not match.
    const QPointF velocity = delta * (1'000'000.0 / elapsedUs);
    m_pendingWindowMotion[output][window] = velocity;

    if (!m_windowMotionFlushScheduled) {
        m_windowMotionFlushScheduled = true;
        QTimer::singleShot(24, this, [this]() { flushWindowMotion(); });
    }
}

void AeroBubblesEffect::removeWindowMotionSample(EffectWindow *window)
{
    if (!window) {
        return;
    }

    m_lastWindowSamples.remove(window);
    for (auto outputIt = m_pendingWindowMotion.begin();
         outputIt != m_pendingWindowMotion.end(); ++outputIt) {
        outputIt.value().remove(window);
    }
}

void AeroBubblesEffect::flushWindowMotion()
{
    m_windowMotionFlushScheduled = false;
    if (m_pendingWindowMotion.isEmpty()) {
        return;
    }

    const auto median = [](QVector<qreal> values) -> qreal {
        if (values.isEmpty()) {
            return 0;
        }
        std::sort(values.begin(), values.end());
        const qsizetype middle = values.size() / 2;
        if (values.size() % 2 == 0) {
            return (values[middle - 1] + values[middle]) * 0.5;
        }
        return values[middle];
    };

    for (auto outputIt = m_pendingWindowMotion.cbegin();
         outputIt != m_pendingWindowMotion.cend(); ++outputIt) {
        const auto &samples = outputIt.value();
        if (samples.size() < 2) {
            continue; // One moving window is probably a normal manual move.
        }

        QVector<qreal> xVelocities;
        QVector<qreal> yVelocities;
        xVelocities.reserve(samples.size());
        yVelocities.reserve(samples.size());
        for (auto sampleIt = samples.cbegin(); sampleIt != samples.cend(); ++sampleIt) {
            xVelocities.push_back(sampleIt.value().x());
            yVelocities.push_back(sampleIt.value().y());
        }

        const QPointF commonVelocity(median(xVelocities), median(yVelocities));
        const qreal speed = std::hypot(commonVelocity.x(), commonVelocity.y());
        if (speed < 40.0) {
            continue;
        }

        // Require most changed windows to agree with the median velocity.
        // This rejects unrelated layout changes and individual window drags.
        int coherentWindows = 0;
        const qreal tolerance = std::max<qreal>(70.0, speed * 0.70);
        for (auto sampleIt = samples.cbegin(); sampleIt != samples.cend(); ++sampleIt) {
            const QPointF difference = sampleIt.value() - commonVelocity;
            if (std::hypot(difference.x(), difference.y()) <= tolerance) {
                ++coherentWindows;
            }
        }
        if (coherentWindows < 2 || coherentWindows * 2 < samples.size()) {
            continue;
        }

        // Windows move with the canvas; the bubbles receive the opposite gust.
        const QPointF oppositeDirection(-commonVelocity.x() / speed,
                                        -commonVelocity.y() / speed);
        const qreal power = std::clamp((speed - 35.0) / 2600.0, 0.10, 0.42);
        sendCanvasGust(oppositeDirection, power);
    }

    m_pendingWindowMotion.clear();
}

void AeroBubblesEffect::handleDesktopChanging(const QPointF &offset)
{
    const qint64 nowUs = m_motionClock.nsecsElapsed() / 1000;
    if (!m_hasLastDesktopOffset || nowUs - m_lastDesktopOffsetUs > 180'000) {
        m_lastDesktopOffset = offset;
        m_lastDesktopOffsetUs = nowUs;
        m_hasLastDesktopOffset = true;
        m_lastDesktopGestureUs = nowUs;
        return;
    }

    const qint64 elapsedUs = std::max<qint64>(1, nowUs - m_lastDesktopOffsetUs);
    const QPointF offsetDelta = offset - m_lastDesktopOffset;
    m_lastDesktopOffset = offset;
    m_lastDesktopOffsetUs = nowUs;
    m_lastDesktopGestureUs = nowUs;

    qreal referenceWidth = 1920;
    qreal referenceHeight = 1080;
    if (!m_scenes.empty()) {
        const QRect geometry = m_scenes.begin()->first->geometry();
        referenceWidth = std::max(1, geometry.width());
        referenceHeight = std::max(1, geometry.height());
    }

    const qreal pixelDistance = std::hypot(offsetDelta.x() * referenceWidth,
                                           offsetDelta.y() * referenceHeight);
    const qreal speed = pixelDistance * 1'000'000.0 / elapsedUs;
    if (speed < 35.0 || pixelDistance < 0.05) {
        return;
    }

    // desktopChanging's positive Y means "toward the desktop above". In screen
    // coordinates that corresponds to a downward canvas movement, so invert Y
    // to push the bubbles against it.
    const QPointF windDirection(offsetDelta.x(), -offsetDelta.y());
    const qreal power = std::clamp((speed - 30.0) / 2200.0, 0.10, 0.48);
    sendCanvasGust(windDirection, power);
}

void AeroBubblesEffect::handleDesktopChanged(VirtualDesktop *oldDesktop,
                                             VirtualDesktop *newDesktop)
{
    if (oldDesktop && newDesktop && oldDesktop != newDesktop) {
        const qint64 nowUs = m_motionClock.nsecsElapsed() / 1000;

        // A touchpad gesture already produced continuous gusts. For keyboard
        // or shortcut switches, add one small nudge based on the desktop grid.
        if (nowUs - m_lastDesktopGestureUs > 300'000) {
            const QPoint oldPosition = effects->desktopGridCoords(oldDesktop);
            const QPoint newPosition = effects->desktopGridCoords(newDesktop);
            const QPoint gridDelta = newPosition - oldPosition;
            if (!gridDelta.isNull()) {
                sendCanvasGust(QPointF(gridDelta), 0.24);
            }
        }
    }

    resetDesktopMotionTracking();
}

void AeroBubblesEffect::resetDesktopMotionTracking()
{
    m_hasLastDesktopOffset = false;
    m_lastDesktopOffsetUs = 0;
}

void AeroBubblesEffect::sendCanvasGust(const QPointF &direction, qreal power)
{
    const qreal length = std::hypot(direction.x(), direction.y());
    if (length < 0.001 || power <= 0) {
        return;
    }

    QPointF normalizedDirection = direction / length;
    if (m_invertCanvasWind) {
        normalizedDirection = -normalizedDirection;
    }
    const quint64 sequence = ++m_canvasGustSequence;

    for (auto &entry : m_scenes) {
        OffscreenQuickScene *scene = entry.second.get();
        if (!scene || !scene->rootItem()) {
            continue;
        }

        QQuickItem *root = scene->rootItem();
        const QString phase = root->property("phase").toString();
        if (phase.isEmpty() || phase == QStringLiteral("hidden")
            || phase == QStringLiteral("exiting")) {
            continue;
        }

        QVariantMap gust;
        gust.insert(QStringLiteral("sequence"), QVariant::fromValue(sequence));
        gust.insert(QStringLiteral("dirX"), normalizedDirection.x());
        gust.insert(QStringLiteral("dirY"), normalizedDirection.y());
        gust.insert(QStringLiteral("power"), std::clamp(power, 0.0, 0.55));
        root->setProperty("incomingCanvasGust", gust);
    }
}

void AeroBubblesEffect::handlePointerMove(const QPointF &position, const QPointF &delta,
                                          std::chrono::microseconds timestamp)
{
    const qint64 nowUs = timestamp.count();
    if (!m_hasPointerTimestamp) {
        m_lastPointerTimestampUs = nowUs;
        m_hasPointerTimestamp = true;
        return;
    }

    const qint64 elapsedUs = nowUs - m_lastPointerTimestampUs;
    m_lastPointerTimestampUs = nowUs;

    const qreal distance = std::hypot(delta.x(), delta.y());
    // Ignore tiny movements and stale or out-of-order input samples.
    if (distance < 1.0 || elapsedUs < 100 || elapsedUs > 250'000) {
        return;
    }

    const qreal speed = std::min(distance * 1'000'000.0 / elapsedUs, 5000.0);
    const QPointF direction = delta / distance;
    const QPointF previousPosition = position - delta;

    // A fast cursor can pop a bubble when the swept cursor path intersects it.
    // The event spy is observational: this never grabs or consumes the input.
    if (m_poppingEnabled && m_fastCursorPopEnabled && speed >= m_fastPopSpeed) {
        const quint64 sequence = ++m_fastPopSequence;
        for (auto &entry : m_scenes) {
            LogicalOutput *output = entry.first;
            OffscreenQuickScene *scene = entry.second.get();
            if (!output || !scene || !scene->rootItem()) {
                continue;
            }

            const auto outputGeometry = output->geometry();
            // KWin 6.33 returns KWin::Rect here. Build QRectF explicitly from
            // its coordinates to avoid relying on a two-step user conversion.
            const QRectF geometry(outputGeometry.x(), outputGeometry.y(),
                                  outputGeometry.width(), outputGeometry.height());
            const qreal minX = std::min(previousPosition.x(), position.x());
            const qreal maxX = std::max(previousPosition.x(), position.x());
            const qreal minY = std::min(previousPosition.y(), position.y());
            const qreal maxY = std::max(previousPosition.y(), position.y());
            if (maxX < geometry.left() || minX > geometry.right()
                || maxY < geometry.top() || minY > geometry.bottom()) {
                continue;
            }

            QQuickItem *root = scene->rootItem();
            const QString phase = root->property("phase").toString();
            if (phase.isEmpty() || phase == QStringLiteral("hidden")
                || phase == QStringLiteral("exiting")) {
                continue;
            }

            QVariantMap sweep;
            sweep.insert(QStringLiteral("sequence"), QVariant::fromValue(sequence));
            sweep.insert(QStringLiteral("fromX"), previousPosition.x() - geometry.x());
            sweep.insert(QStringLiteral("fromY"), previousPosition.y() - geometry.y());
            sweep.insert(QStringLiteral("x"), position.x() - geometry.x());
            sweep.insert(QStringLiteral("y"), position.y() - geometry.y());
            sweep.insert(QStringLiteral("speed"), speed);
            root->setProperty("incomingFastCursorMove", sweep);
        }
    }

    // Keep the pre-existing pointer-wave interaction as a separate behaviour.
    constexpr qreal minimumWaveSpeed = 900.0; // logical pixels per second
    if (speed < minimumWaveSpeed || nowUs - m_lastWaveTimestampUs < 75'000) {
        return;
    }
    m_lastWaveTimestampUs = nowUs;

    const qreal power = std::clamp((speed - 800.0) / 1400.0, 0.18, 1.0);
    const quint64 sequence = ++m_waveSequence;

    for (auto &entry : m_scenes) {
        LogicalOutput *output = entry.first;
        OffscreenQuickScene *scene = entry.second.get();
        if (!output || !scene || !scene->rootItem()) {
            continue;
        }

        QQuickItem *root = scene->rootItem();
        const QString phase = root->property("phase").toString();
        if (phase.isEmpty() || phase == QStringLiteral("hidden")
            || phase == QStringLiteral("exiting")) {
            continue;
        }

        const auto geometry = output->geometry();
        const qreal localX = position.x() - geometry.x();
        const qreal localY = position.y() - geometry.y();
        if (localX < 0 || localY < 0
            || localX >= geometry.width() || localY >= geometry.height()) {
            continue;
        }

        QVariantMap wave;
        wave.insert(QStringLiteral("sequence"), QVariant::fromValue(sequence));
        wave.insert(QStringLiteral("x"), localX);
        wave.insert(QStringLiteral("y"), localY);
        wave.insert(QStringLiteral("dirX"), direction.x());
        wave.insert(QStringLiteral("dirY"), direction.y());
        wave.insert(QStringLiteral("power"), power);
        root->setProperty("incomingPointerWave", wave);
    }
}

} // namespace KWin
