#include "aerobubbles_config.h"

#include <KConfig>
#include <KConfigGroup>
#include <KSharedConfig>
#include <KPluginFactory>

#include <algorithm>

#include <QComboBox>
#include <QColorDialog>
#include <QColor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QPushButton>
#include <QStringList>
#include <QCheckBox>
#include <QFont>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QScrollArea>
#include <QSlider>
#include <QVBoxLayout>
#include <QWidget>

namespace
{
bool hasAtLeastOneBubbleType(bool blue, bool red, bool purple)
{
    return blue || red || purple;
}

void updateParticleColorButton(QPushButton *button, const QColor &color)
{
    if (!button || !color.isValid()) {
        return;
    }
    const QColor textColor = color.lightness() > 145 ? QColor(QStringLiteral("#202020"))
                                                       : QColor(QStringLiteral("#ffffff"));
    button->setText(color.name(QColor::HexRgb).toUpper());
    button->setStyleSheet(QStringLiteral(
        "QPushButton { background-color: %1; color: %2; border: 1px solid palette(mid); "
        "border-radius: 5px; padding: 5px 12px; font-weight: 600; }")
        .arg(color.name(QColor::HexRgb), textColor.name()));
}
}

AeroBubblesConfig::AeroBubblesConfig(QObject *parent, const KPluginMetaData &metadata)
    : KCModule(parent, metadata)
{
    auto *outerLayout = new QVBoxLayout(widget());
    outerLayout->setContentsMargins(0, 0, 0, 0);

    auto *scrollArea = new QScrollArea(widget());
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);
    auto *contentWidget = new QWidget(scrollArea);
    auto *mainLayout = new QVBoxLayout(contentWidget);
    mainLayout->setContentsMargins(0, 0, 8, 0);
    mainLayout->setSpacing(16);
    scrollArea->setWidget(contentWidget);
    outerLayout->addWidget(scrollArea);

    auto *intro = new QLabel(
        QStringLiteral("Настройте движение пузырьков, их лопание и внешний вид частиц."),
        contentWidget);
    intro->setWordWrap(true);
    mainLayout->addWidget(intro);

    const auto addSlider = [this, mainLayout, contentWidget](const QString &title,
                                              const QString &description,
                                              int minimum, int maximum,
                                              int initialValue,
                                              const QString &suffix,
                                              int step = 5) -> QSlider * {
        auto *section = new QWidget(contentWidget);
        auto *sectionLayout = new QVBoxLayout(section);
        sectionLayout->setContentsMargins(0, 0, 0, 0);
        sectionLayout->setSpacing(5);

        auto *heading = new QHBoxLayout;
        auto *titleLabel = new QLabel(title, section);
        QFont titleFont = titleLabel->font();
        titleFont.setBold(true);
        titleLabel->setFont(titleFont);
        auto *valueLabel = new QLabel(section);
        valueLabel->setMinimumWidth(72);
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
        slider->setSingleStep(step);
        slider->setPageStep(std::max(step, (maximum - minimum) / 10));
        slider->setTickPosition(QSlider::NoTicks);
        slider->setValue(initialValue);
        sectionLayout->addWidget(slider);

        const auto updateValue = [valueLabel, suffix](int value) {
            valueLabel->setText(QStringLiteral("%1%2").arg(value).arg(suffix));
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

    const auto addCheck = [this, mainLayout, contentWidget](const QString &title,
                                             const QString &description) -> QCheckBox * {
        auto *section = new QWidget(contentWidget);
        auto *sectionLayout = new QVBoxLayout(section);
        sectionLayout->setContentsMargins(0, 0, 0, 0);
        sectionLayout->setSpacing(4);
        auto *check = new QCheckBox(title, section);
        QFont titleFont = check->font();
        titleFont.setBold(true);
        check->setFont(titleFont);
        sectionLayout->addWidget(check);
        auto *help = new QLabel(description, section);
        help->setWordWrap(true);
        help->setStyleSheet(QStringLiteral("color: palette(mid);"));
        sectionLayout->addWidget(help);
        connect(check, &QCheckBox::toggled, this, [this](bool) { markAsChanged(); });
        mainLayout->addWidget(section);
        return check;
    };

    m_bubbleSpeed = addSlider(
        QStringLiteral("Скорость пузырьков"),
        QStringLiteral("Общий темп подъёма, бокового покачивания и затухания импульсов."),
        25, 200, 100, QStringLiteral(" %"));

    m_pointerStrength = addSlider(
        QStringLiteral("Сила реакции на курсор"),
        QStringLiteral("Сила волн, которые быстрые движения мыши создают вокруг пузырьков. 0 % отключает отталкивание волной."),
        0, 200, 100, QStringLiteral(" %"));

    m_canvasWindStrength = addSlider(
        QStringLiteral("Сила сдувания от Konveyor"),
        QStringLiteral("Сила потока при прокрутке полотна Konveyor или переключении рабочих столов."),
        0, 700, 100, QStringLiteral(" %"));

    m_invertCanvasWind = addCheck(
        QStringLiteral("Инвертировать направление сдувания"),
        QStringLiteral("По умолчанию пузырьки сдуваются против движения полотна. При включении поток будет направлен по движению полотна."));

    auto *bubbleHeading = new QLabel(QStringLiteral("Какие пузыри показывать"), contentWidget);
    QFont sectionFont = bubbleHeading->font();
    sectionFont.setBold(true);
    bubbleHeading->setFont(sectionFont);
    mainLayout->addWidget(bubbleHeading);
    auto *bubbleHint = new QLabel(
        QStringLiteral("Выберите один или несколько цветов пузырьков. Должен быть включён хотя бы один вариант."),
        contentWidget);
    bubbleHint->setWordWrap(true);
    bubbleHint->setStyleSheet(QStringLiteral("color: palette(mid);"));
    mainLayout->addWidget(bubbleHint);

    auto *bubbleRow = new QHBoxLayout;
    m_blueBubblesEnabled = new QCheckBox(QStringLiteral("Голубые"), contentWidget);
    m_redBubblesEnabled = new QCheckBox(QStringLiteral("Розовые"), contentWidget);
    m_purpleBubblesEnabled = new QCheckBox(QStringLiteral("Фиолетовые"), contentWidget);
    bubbleRow->addWidget(m_blueBubblesEnabled);
    bubbleRow->addWidget(m_redBubblesEnabled);
    bubbleRow->addWidget(m_purpleBubblesEnabled);
    mainLayout->addLayout(bubbleRow);
    const auto bubbleSelectionChanged = [this](bool) {
        if (!hasAtLeastOneBubbleType(m_blueBubblesEnabled->isChecked(),
                                    m_redBubblesEnabled->isChecked(),
                                    m_purpleBubblesEnabled->isChecked())) {
            auto *changed = qobject_cast<QCheckBox *>(sender());
            if (changed) {
                changed->blockSignals(true);
                changed->setChecked(true);
                changed->blockSignals(false);
            }
        }
        markAsChanged();
    };
    connect(m_blueBubblesEnabled, &QCheckBox::toggled, this, bubbleSelectionChanged);
    connect(m_redBubblesEnabled, &QCheckBox::toggled, this, bubbleSelectionChanged);
    connect(m_purpleBubblesEnabled, &QCheckBox::toggled, this, bubbleSelectionChanged);

    auto *poppingHeading = new QLabel(QStringLiteral("Лопание пузырей"), contentWidget);
    poppingHeading->setFont(sectionFont);
    mainLayout->addWidget(poppingHeading);

    m_poppingEnabled = addCheck(
        QStringLiteral("Включить лопание пузырей"),
        QStringLiteral("Если отключить, клики и быстрые пролёты курсора не будут лопать пузыри. Остальные анимации продолжат работать."));

    m_particleCount = addSlider(
        QStringLiteral("Количество частиц"),
        QStringLiteral("Сколько мелких фрагментов отделяется от всей поверхности пузыря."),
        4, 600, 260, QStringLiteral(" шт."), 1);

    m_particleSize = addSlider(
        QStringLiteral("Размер частиц"),
        QStringLiteral("Масштаб всех частиц: от мелких капель до более крупных фрагментов плёнки."),
        50, 250, 100, QStringLiteral(" %"));

    auto *typeSection = new QWidget(contentWidget);
    auto *typeLayout = new QVBoxLayout(typeSection);
    typeLayout->setContentsMargins(0, 0, 0, 0);
    typeLayout->setSpacing(5);
    auto *typeLabel = new QLabel(QStringLiteral("Тип частиц"), typeSection);
    QFont typeFont = typeLabel->font();
    typeFont.setBold(true);
    typeLabel->setFont(typeFont);
    typeLayout->addWidget(typeLabel);
    auto *typeHelp = new QLabel(
        QStringLiteral("По умолчанию оболочка целиком распадается на неровные микрофрагменты. Можно выбрать и другие формы."), typeSection);
    typeHelp->setWordWrap(true);
    typeHelp->setStyleSheet(QStringLiteral("color: palette(mid);"));
    typeLayout->addWidget(typeHelp);
    m_particleType = new QComboBox(typeSection);
    m_particleType->addItem(QStringLiteral("Микрофрагменты оболочки"), QStringLiteral("fragment"));
    m_particleType->addItem(QStringLiteral("Смешанные"), QStringLiteral("mixed"));
    m_particleType->addItem(QStringLiteral("Капли жидкости"), QStringLiteral("droplet"));
    m_particleType->addItem(QStringLiteral("Фрагменты мыльной плёнки"), QStringLiteral("film"));
    m_particleType->addItem(QStringLiteral("Тонкие нити плёнки"), QStringLiteral("thread"));
    typeLayout->addWidget(m_particleType);
    connect(m_particleType, &QComboBox::currentTextChanged, this,
            [this](const QString &) { markAsChanged(); });
    mainLayout->addWidget(typeSection);

    m_particleOpacity = addSlider(
        QStringLiteral("Прозрачность частиц"),
        QStringLiteral("Общая прозрачность частиц после лопания. 100 % — максимально заметные, 0 % — полностью прозрачные."),
        0, 100, 78, QStringLiteral(" %"), 1);

    auto *particleColorsSection = new QWidget(contentWidget);
    auto *particleColorsLayout = new QVBoxLayout(particleColorsSection);
    particleColorsLayout->setContentsMargins(0, 0, 0, 0);
    particleColorsLayout->setSpacing(6);
    auto *particleColorsTitle = new QLabel(QStringLiteral("Цвета частиц"), particleColorsSection);
    QFont particleColorsFont = particleColorsTitle->font();
    particleColorsFont.setBold(true);
    particleColorsTitle->setFont(particleColorsFont);
    particleColorsLayout->addWidget(particleColorsTitle);
    auto *particleColorsHelp = new QLabel(
        QStringLiteral("Задайте отдельный цвет фрагментов для каждого цвета пузырей. Прозрачность регулируется отдельно."),
        particleColorsSection);
    particleColorsHelp->setWordWrap(true);
    particleColorsHelp->setStyleSheet(QStringLiteral("color: palette(mid);"));
    particleColorsLayout->addWidget(particleColorsHelp);

    const auto addParticleColorPicker = [this, particleColorsSection, particleColorsLayout](
            const QString &labelText, QColor *color, QPushButton **button) {
        auto *row = new QWidget(particleColorsSection);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        auto *label = new QLabel(labelText, row);
        rowLayout->addWidget(label);
        rowLayout->addStretch(1);
        auto *picker = new QPushButton(row);
        picker->setMinimumWidth(112);
        picker->setToolTip(QStringLiteral("Выбрать цвет частиц"));
        *button = picker;
        updateParticleColorButton(picker, *color);
        rowLayout->addWidget(picker);
        particleColorsLayout->addWidget(row);
        connect(picker, &QPushButton::clicked, this, [this, picker, color, labelText, row]() {
            const QColor selected = QColorDialog::getColor(
                *color, row, QStringLiteral("Цвет частиц — %1").arg(labelText));
            if (!selected.isValid()) {
                return;
            }
            *color = selected;
            updateParticleColorButton(picker, *color);
            markAsChanged();
        });
    };
    addParticleColorPicker(QStringLiteral("Голубые пузыри"), &m_blueParticleColor, &m_blueParticleColorButton);
    addParticleColorPicker(QStringLiteral("Розовые пузыри"), &m_redParticleColor, &m_redParticleColorButton);
    addParticleColorPicker(QStringLiteral("Фиолетовые пузыри"), &m_purpleParticleColor, &m_purpleParticleColorButton);
    mainLayout->addWidget(particleColorsSection);

    m_popSoundEnabled = addCheck(
        QStringLiteral("Включить звук при лопании"),
        QStringLiteral("Если выключить, все звуки лопания будут отключены."));

    auto *soundSection = new QWidget(contentWidget);
    auto *soundLayout = new QVBoxLayout(soundSection);
    soundLayout->setContentsMargins(0, 0, 0, 0);
    soundLayout->setSpacing(5);
    auto *soundTitle = new QLabel(QStringLiteral("Доступные звуки лопания"), soundSection);
    QFont soundFont = soundTitle->font();
    soundFont.setBold(true);
    soundTitle->setFont(soundFont);
    soundLayout->addWidget(soundTitle);
    auto *soundHelp = new QLabel(
        QStringLiteral("Отметь один или несколько вариантов. При лопании случайно выбирается один из включённых звуков."),
        soundSection);
    soundHelp->setWordWrap(true);
    soundHelp->setStyleSheet(QStringLiteral("color: palette(mid);"));
    soundLayout->addWidget(soundHelp);

    const std::array<QString, 5> soundLabels = {
        QStringLiteral("Звук 1 — мягкий Plop"),
        QStringLiteral("Звук 2 — звонкая капля"),
        QStringLiteral("Звук 3 — водяной пузырёк"),
        QStringLiteral("Звук 4 — глубокий Bloop"),
        QStringLiteral("Звук 5 — короткий Pop")
    };
    for (size_t i = 0; i < m_popSoundSelections.size(); ++i) {
        auto *check = new QCheckBox(soundLabels[i], soundSection);
        check->setChecked(true);
        soundLayout->addWidget(check);
        m_popSoundSelections[i] = check;
        connect(check, &QCheckBox::toggled, this,
                [this](bool) { markAsChanged(); });
    }
    mainLayout->addWidget(soundSection);

    m_fastCursorPopEnabled = addCheck(
        QStringLiteral("Лопать пузырь при быстром пролёте курсора"),
        QStringLiteral("Пузырь лопнет, если траектория быстрого движения курсора пересечёт его. Обычное наведение не срабатывает."));

    m_fastPopSpeed = addSlider(
        QStringLiteral("Порог скорости курсора"),
        QStringLiteral("Минимальная скорость движения мыши для лопания пузыря. Меньшее значение делает срабатывание более чувствительным."),
        400, 2500, 1150, QStringLiteral(" px/s"), 50);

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

    bool blue = group.readEntry("BlueBubblesEnabled", true);
    bool red = group.readEntry("RedBubblesEnabled", true);
    bool purple = group.readEntry("PurpleBubblesEnabled", true);
    if (!hasAtLeastOneBubbleType(blue, red, purple))
        blue = true;
    m_blueBubblesEnabled->setChecked(blue);
    m_redBubblesEnabled->setChecked(red);
    m_purpleBubblesEnabled->setChecked(purple);

    m_poppingEnabled->setChecked(group.readEntry("PoppingEnabled", true));
    m_particleCount->setValue(std::clamp(group.readEntry("ParticleCount", 260), 4, 600));
    m_particleSize->setValue(std::clamp(group.readEntry("ParticleSize", 100), 50, 250));
    m_particleOpacity->setValue(std::clamp(group.readEntry("ParticleOpacity", 78), 0, 100));
    const auto readColor = [&group](const QString &key, const QColor &fallback) {
        const QColor parsed(group.readEntry(key, fallback.name(QColor::HexRgb)));
        return parsed.isValid() ? parsed : fallback;
    };
    m_blueParticleColor = readColor(QStringLiteral("ParticleColorBlue"), QColor(QStringLiteral("#83d8ff")));
    m_redParticleColor = readColor(QStringLiteral("ParticleColorRed"), QColor(QStringLiteral("#ff9db9")));
    m_purpleParticleColor = readColor(QStringLiteral("ParticleColorPurple"), QColor(QStringLiteral("#c5a4ff")));
    updateParticleColorButton(m_blueParticleColorButton, m_blueParticleColor);
    updateParticleColorButton(m_redParticleColorButton, m_redParticleColor);
    updateParticleColorButton(m_purpleParticleColorButton, m_purpleParticleColor);
    const QString particleType = group.readEntry("ParticleType", QStringLiteral("fragment"));
    const int typeIndex = m_particleType->findData(particleType);
    m_particleType->setCurrentIndex(typeIndex >= 0 ? typeIndex : 0);
    m_popSoundEnabled->setChecked(group.readEntry("PopSoundEnabled", true));
    for (size_t i = 0; i < m_popSoundSelections.size(); ++i) {
        const QString key = QStringLiteral("PopSound%1Enabled").arg(i + 1);
        m_popSoundSelections[i]->setChecked(group.readEntry(key, true));
    }
    m_fastCursorPopEnabled->setChecked(group.readEntry("FastCursorPopEnabled", true));
    m_fastPopSpeed->setValue(std::clamp(group.readEntry("FastPopSpeed", 1150), 400, 2500));

    setNeedsSave(false);
    setRepresentsDefaults(m_bubbleSpeed->value() == 100
                         && m_pointerStrength->value() == 100
                         && m_canvasWindStrength->value() == 100
                         && !m_invertCanvasWind->isChecked()
                         && m_blueBubblesEnabled->isChecked()
                         && m_redBubblesEnabled->isChecked()
                         && m_purpleBubblesEnabled->isChecked()
                         && m_poppingEnabled->isChecked()
                         && m_particleCount->value() == 260
                         && m_particleSize->value() == 100
                         && m_particleOpacity->value() == 78
                         && m_blueParticleColor == QColor(QStringLiteral("#83d8ff"))
                         && m_redParticleColor == QColor(QStringLiteral("#ff9db9"))
                         && m_purpleParticleColor == QColor(QStringLiteral("#c5a4ff"))
                         && m_particleType->currentData().toString() == QStringLiteral("fragment")
                         && m_popSoundEnabled->isChecked()
                         && std::all_of(m_popSoundSelections.begin(), m_popSoundSelections.end(), [](const QCheckBox *check) { return check->isChecked(); })
                         && m_fastCursorPopEnabled->isChecked()
                         && m_fastPopSpeed->value() == 1150);
}

void AeroBubblesConfig::save()
{
    const KSharedConfig::Ptr config = KSharedConfig::openConfig(QStringLiteral("kwinrc"));
    KConfigGroup group(config, QStringLiteral("Effect-aerobubbles"));

    group.writeEntry("BubbleSpeed", m_bubbleSpeed->value(), KConfigBase::Notify);
    group.writeEntry("PointerStrength", m_pointerStrength->value(), KConfigBase::Notify);
    group.writeEntry("CanvasWindStrength", m_canvasWindStrength->value(), KConfigBase::Notify);
    group.writeEntry("InvertCanvasWind", m_invertCanvasWind->isChecked(), KConfigBase::Notify);
    group.writeEntry("BlueBubblesEnabled", m_blueBubblesEnabled->isChecked(), KConfigBase::Notify);
    group.writeEntry("RedBubblesEnabled", m_redBubblesEnabled->isChecked(), KConfigBase::Notify);
    group.writeEntry("PurpleBubblesEnabled", m_purpleBubblesEnabled->isChecked(), KConfigBase::Notify);
    group.writeEntry("PoppingEnabled", m_poppingEnabled->isChecked(), KConfigBase::Notify);
    group.writeEntry("ParticleCount", m_particleCount->value(), KConfigBase::Notify);
    group.writeEntry("ParticleSize", m_particleSize->value(), KConfigBase::Notify);
    group.writeEntry("ParticleOpacity", m_particleOpacity->value(), KConfigBase::Notify);
    group.writeEntry("ParticleColorBlue", m_blueParticleColor.name(QColor::HexRgb), KConfigBase::Notify);
    group.writeEntry("ParticleColorRed", m_redParticleColor.name(QColor::HexRgb), KConfigBase::Notify);
    group.writeEntry("ParticleColorPurple", m_purpleParticleColor.name(QColor::HexRgb), KConfigBase::Notify);
    group.writeEntry("ParticleType", m_particleType->currentData().toString(), KConfigBase::Notify);
    group.writeEntry("PopSoundEnabled", m_popSoundEnabled->isChecked(), KConfigBase::Notify);
    for (size_t i = 0; i < m_popSoundSelections.size(); ++i) {
        const QString key = QStringLiteral("PopSound%1Enabled").arg(i + 1);
        group.writeEntry(key, m_popSoundSelections[i]->isChecked(), KConfigBase::Notify);
    }
    group.writeEntry("FastCursorPopEnabled", m_fastCursorPopEnabled->isChecked(), KConfigBase::Notify);
    group.writeEntry("FastPopSpeed", m_fastPopSpeed->value(), KConfigBase::Notify);
    config->sync();

    setNeedsSave(false);
    setRepresentsDefaults(m_bubbleSpeed->value() == 100
                         && m_pointerStrength->value() == 100
                         && m_canvasWindStrength->value() == 100
                         && !m_invertCanvasWind->isChecked()
                         && m_blueBubblesEnabled->isChecked()
                         && m_redBubblesEnabled->isChecked()
                         && m_purpleBubblesEnabled->isChecked()
                         && m_poppingEnabled->isChecked()
                         && m_particleCount->value() == 260
                         && m_particleSize->value() == 100
                         && m_particleOpacity->value() == 78
                         && m_blueParticleColor == QColor(QStringLiteral("#83d8ff"))
                         && m_redParticleColor == QColor(QStringLiteral("#ff9db9"))
                         && m_purpleParticleColor == QColor(QStringLiteral("#c5a4ff"))
                         && m_particleType->currentData().toString() == QStringLiteral("fragment")
                         && m_popSoundEnabled->isChecked()
                         && std::all_of(m_popSoundSelections.begin(), m_popSoundSelections.end(), [](const QCheckBox *check) { return check->isChecked(); })
                         && m_fastCursorPopEnabled->isChecked()
                         && m_fastPopSpeed->value() == 1150);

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
    m_blueBubblesEnabled->setChecked(true);
    m_redBubblesEnabled->setChecked(true);
    m_purpleBubblesEnabled->setChecked(true);
    m_poppingEnabled->setChecked(true);
    m_particleCount->setValue(260);
    m_particleSize->setValue(100);
    m_particleOpacity->setValue(78);
    m_blueParticleColor = QColor(QStringLiteral("#83d8ff"));
    m_redParticleColor = QColor(QStringLiteral("#ff9db9"));
    m_purpleParticleColor = QColor(QStringLiteral("#c5a4ff"));
    updateParticleColorButton(m_blueParticleColorButton, m_blueParticleColor);
    updateParticleColorButton(m_redParticleColorButton, m_redParticleColor);
    updateParticleColorButton(m_purpleParticleColorButton, m_purpleParticleColor);
    m_particleType->setCurrentIndex(0);
    m_popSoundEnabled->setChecked(true);
    for (QCheckBox *check : m_popSoundSelections) check->setChecked(true);
    m_fastCursorPopEnabled->setChecked(true);
    m_fastPopSpeed->setValue(1150);
    markAsChanged();
    setRepresentsDefaults(true);
}

K_PLUGIN_CLASS_WITH_JSON(AeroBubblesConfig, "aerobubbles_config.json")

#include "aerobubbles_config.moc"
