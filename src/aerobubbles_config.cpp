#include "aerobubbles_config.h"

#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>
#include <KPluginFactory>

#include <algorithm>

#include <QDBusConnection>
#include <QDBusPendingCall>
#include <QDBusMessage>
#include <QCheckBox>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>
#include <QSlider>
#include <QVBoxLayout>
#include <QWidget>

AeroBubblesConfig::AeroBubblesConfig(QObject *parent, const KPluginMetaData &metadata)
    : KCModule(parent, metadata)
{
    auto *mainLayout = new QVBoxLayout(widget());
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(18);

    auto *intro = new QLabel(
        QStringLiteral("Настройте движение пузырьков и реакцию на перемещение курсора и полотна Konveyor."),
        widget());
    intro->setWordWrap(true);
    mainLayout->addWidget(intro);

    const auto addSlider = [this, mainLayout](const QString &title,
                                              const QString &description,
                                              int minimum, int maximum,
                                              int initialValue) -> QSlider * {
        auto *section = new QWidget(widget());
        auto *sectionLayout = new QVBoxLayout(section);
        sectionLayout->setContentsMargins(0, 0, 0, 0);
        sectionLayout->setSpacing(5);

        auto *heading = new QHBoxLayout;
        auto *titleLabel = new QLabel(title, section);
        QFont titleFont = titleLabel->font();
        titleFont.setBold(true);
        titleLabel->setFont(titleFont);
        auto *valueLabel = new QLabel(section);
        valueLabel->setMinimumWidth(54);
        valueLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        heading->addWidget(titleLabel);
        heading->addStretch(1);
        heading->addWidget(valueLabel);
        sectionLayout->addLayout(heading);

        auto *helpLabel = new QLabel(description, section);
        helpLabel->setWordWrap(true);
        helpLabel->setStyleSheet(QStringLiteral("color: palette(mid);"));
        sectionLayout->addWidget(helpLabel);

        auto *slider = new QSlider(Qt::Horizontal, section);
        slider->setRange(minimum, maximum);
        slider->setSingleStep(5);
        slider->setPageStep(25);
        slider->setTickPosition(QSlider::NoTicks);
        slider->setValue(initialValue);
        sectionLayout->addWidget(slider);

        const auto updateValue = [valueLabel](int value) {
            valueLabel->setText(QStringLiteral("%1 %").arg(value));
        };
        updateValue(initialValue);
        connect(slider, &QSlider::valueChanged, this,
                [this, updateValue](int value) {
                    updateValue(value);
                    markAsChanged();
                });

        mainLayout->addWidget(section);
        return slider;
    };

    m_bubbleSpeed = addSlider(
        QStringLiteral("Скорость пузырьков"),
        QStringLiteral("Общий темп подъёма, бокового покачивания и затухания импульсов. 100 % — исходная скорость."),
        25, 200, 100);

    m_pointerStrength = addSlider(
        QStringLiteral("Сила курсора"),
        QStringLiteral("Насколько сильно быстрые движения мыши отталкивают пузырьки. 0 % отключает реакцию."),
        0, 200, 100);

    m_canvasWindStrength = addSlider(
        QStringLiteral("Сила сдувания от Konveyor"),
        QStringLiteral("Сила потока при прокрутке полотна Konveyor или переключении рабочих столов. 0 % отключает поток; доступны значения до 700 %."),
        0, 700, 100);

    auto *invertSection = new QWidget(widget());
    auto *invertLayout = new QVBoxLayout(invertSection);
    invertLayout->setContentsMargins(0, 0, 0, 0);
    invertLayout->setSpacing(5);

    m_invertCanvasWind = new QCheckBox(
        QStringLiteral("Инвертировать направление сдувания"), invertSection);
    invertLayout->addWidget(m_invertCanvasWind);

    auto *invertHelp = new QLabel(
        QStringLiteral("По умолчанию пузырьки сдуваются против движения полотна. При включении поток будет направлен по движению полотна."),
        invertSection);
    invertHelp->setWordWrap(true);
    invertHelp->setStyleSheet(QStringLiteral("color: palette(mid);"));
    invertLayout->addWidget(invertHelp);
    mainLayout->addWidget(invertSection);

    connect(m_invertCanvasWind, &QCheckBox::toggled, this,
            [this](bool) { markAsChanged(); });

    mainLayout->addStretch(1);
    load();
}

void AeroBubblesConfig::load()
{
    const KSharedConfig::Ptr config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    const KConfigGroup group(config, QStringLiteral("Effect-aerobubbles"));

    m_bubbleSpeed->setValue(std::clamp(group.readEntry("BubbleSpeed", 100), 25, 200));
    m_pointerStrength->setValue(std::clamp(group.readEntry("PointerStrength", 100), 0, 200));
    m_canvasWindStrength->setValue(std::clamp(group.readEntry("CanvasWindStrength", 100), 0, 700));
    m_invertCanvasWind->setChecked(group.readEntry("InvertCanvasWind", false));

    setNeedsSave(false);
    setRepresentsDefaults(m_bubbleSpeed->value() == 100
                         && m_pointerStrength->value() == 100
                         && m_canvasWindStrength->value() == 100
                         && !m_invertCanvasWind->isChecked());
}

void AeroBubblesConfig::save()
{
    const KSharedConfig::Ptr config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    KConfigGroup group(config, QStringLiteral("Effect-aerobubbles"));

    // Notify KWin's KConfigWatcher so active bubbles adopt the new values
    // immediately, without restarting the compositor or reloading the effect.
    group.writeEntry("BubbleSpeed", m_bubbleSpeed->value(), KConfigBase::Notify);
    group.writeEntry("PointerStrength", m_pointerStrength->value(), KConfigBase::Notify);
    group.writeEntry("CanvasWindStrength", m_canvasWindStrength->value(), KConfigBase::Notify);
    group.writeEntry("InvertCanvasWind", m_invertCanvasWind->isChecked(), KConfigBase::Notify);
    config->sync();

    setNeedsSave(false);
    setRepresentsDefaults(m_bubbleSpeed->value() == 100
                         && m_pointerStrength->value() == 100
                         && m_canvasWindStrength->value() == 100
                         && !m_invertCanvasWind->isChecked());

    // Also ask KWin to reconfigure this effect through its standard effects
    // D-Bus interface; the config watcher applies the saved values as well.
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.kde.KWin"),
        QStringLiteral("/Effects"),
        QStringLiteral("org.kde.kwin.Effects"),
        QStringLiteral("reconfigureEffect"));
    message << QStringLiteral("aerobubbles");
    QDBusConnection::sessionBus().asyncCall(message);
}

void AeroBubblesConfig::defaults()
{
    m_bubbleSpeed->setValue(100);
    m_pointerStrength->setValue(100);
    m_canvasWindStrength->setValue(100);
    m_invertCanvasWind->setChecked(false);
    markAsChanged();
    setRepresentsDefaults(true);
}

K_PLUGIN_CLASS_WITH_JSON(AeroBubblesConfig, "aerobubbles_config.json")

#include "aerobubbles_config.moc"
