// ExplainerPanel.cpp
// Builds the Speed segmented control and the voice toggle + voice menu, and the speech engine.
#include "ExplainerPanel.h"

#include "ExplainerController.h"
#include "SpeechEngine.h"

#include <QAction>
#include <QActionGroup>
#include <QButtonGroup>
#include <QHBoxLayout>
#include <QMenu>
#include <QPushButton>
#include <QToolButton>

namespace {

const double SPEEDS[] = {0.5, 1.0, 2.0};
const char* const SEGMENT_POSITIONS[] = {"first", "middle", "last"};

}   // namespace

ExplainerPanel::ExplainerPanel(ExplainerController* explainer, QWidget* parent)
    : QWidget(parent),
      controller(explainer),
      settings(ExplainerSettings::load()),
      voiceButton(new QToolButton),
      voiceMenu(new QMenu(this)),
      speedButtons(new QButtonGroup(this))
{
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // Speed: three joined buttons.
    speedButtons->setExclusive(true);
    for (int i = 0; i < 3; ++i) {
        auto* button = new QPushButton(QStringLiteral("%1×").arg(SPEEDS[i]));
        button->setCheckable(true);
        button->setProperty("segment", SEGMENT_POSITIONS[i]);
        button->setMinimumWidth(44);
        button->setCursor(Qt::PointingHandCursor);
        button->setToolTip(tr("Playback speed %1×").arg(SPEEDS[i]));
        button->setChecked(qFuzzyCompare(SPEEDS[i], settings.speed));
        speedButtons->addButton(button, i);
        layout->addWidget(button);
    }
    connect(speedButtons, &QButtonGroup::idClicked, this, [this](int id) {
        settings.speed = SPEEDS[id];
        settings.save();
        controller->setSpeed(settings.speed);
        emit speedChanged(settings.speed);
    });

    // Voice: click toggles it; right-click or a long press opens the voice menu.
    voiceButton->setProperty("iconButton", true);
    voiceButton->setFixedSize(32, 32);
    voiceButton->setCheckable(true);
    voiceButton->setChecked(settings.voiceOn);
    voiceButton->setCursor(Qt::PointingHandCursor);
    voiceButton->setMenu(voiceMenu);
    voiceButton->setPopupMode(QToolButton::DelayedPopup);   // long press opens the menu
    voiceButton->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(voiceButton, &QToolButton::customContextMenuRequested, this, [this](const QPoint& at) {
        voiceMenu->exec(voiceButton->mapToGlobal(at));
    });
    connect(voiceButton, &QToolButton::toggled, this, [this](bool on) {
        settings.voiceOn = on;
        settings.save();
        controller->setVoiceOn(on);
        updateVoiceButton();
    });
    layout->addSpacing(8);
    layout->addWidget(voiceButton);

    applySpeechEngine();
    controller->setSpeed(settings.speed);
    controller->setVoiceOn(settings.voiceOn);
}

// Piper when both its saved files are set and exist, else the Windows voices.
void ExplainerPanel::applySpeechEngine()
{
    if (engine)
        engine->deleteLater();
    engine = createSpeechEngine(settings.piperExe, settings.piperModel, this);
    controller->setSpeechEngine(engine);

    voiceMenu->clear();
    delete voiceActions;
    voiceActions = new QActionGroup(this);
    voiceActions->setExclusive(true);
    voiceMenu->addSection(engine->name());
    const QStringList voices = engine->voices();
    for (const QString& name : voices) {
        QAction* action = voiceMenu->addAction(name);
        action->setCheckable(true);
        action->setChecked(name == settings.voice);
        voiceActions->addAction(action);
        connect(action, &QAction::triggered, this, [this, name] {
            if (!engine)
                return;
            settings.voice = name;
            settings.save();
            engine->setVoice(name);
            updateVoiceButton();
        });
    }
    if (voices.isEmpty())
        voiceMenu->addAction(tr("No voices installed"))->setEnabled(false);
    if (voices.contains(settings.voice))
        engine->setVoice(settings.voice);
    updateVoiceButton();
}

void ExplainerPanel::updateVoiceButton()
{
    voiceButton->setText(settings.voiceOn ? QStringLiteral("\U0001F50A") : QStringLiteral("\U0001F507"));
    const QString voice = settings.voice.isEmpty() ? tr("default voice") : settings.voice;
    voiceButton->setToolTip(settings.voiceOn
                                ? tr("Voice on (%1). Click to mute; right-click to pick a voice").arg(voice)
                                : tr("Voice off. Click to read every step aloud; right-click to pick a voice"));
}
