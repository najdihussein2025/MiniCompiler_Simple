// ExplainerPanel.cpp
#include "ExplainerPanel.h"

#include "AiExplainer.h"
#include "ExplainerController.h"
#include "ExplainerSettingsDialog.h"
#include "SpeechEngine.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

namespace {

const double SPEEDS[] = {0.5, 1.0, 2.0};

QFrame* makeCard()
{
    auto* card = new QFrame;
    card->setProperty("role", "card");
    return card;
}

QLabel* caption(const QString& text)
{
    auto* label = new QLabel(text);
    label->setProperty("role", "status");
    return label;
}

}   // namespace

ExplainerPanel::ExplainerPanel(ExplainerController* explainer, QWidget* parent)
    : QWidget(parent),
      controller(explainer),
      settings(ExplainerSettings::load()),
      ai(new AiExplainer(this)),
      voiceBox(new QCheckBox(tr("Voice"))),
      voiceCombo(new QComboBox),
      rateSlider(new QSlider(Qt::Horizontal)),
      speedButtons(new QButtonGroup(this)),
      askCard(nullptr),
      questionEdit(new QLineEdit),
      askButton(new QPushButton(tr("Ask"))),
      answerLabel(new QLabel),
      badgeLabel(new QLabel(tr("AI rephrased")))
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);
    layout->addWidget(createNarrationCard());
    layout->addWidget(askCard = createAskCard());

    applySpeechEngine();
    controller->setSpeed(settings.speed);
    controller->setVoiceOn(settings.voiceOn);

    // "Ask why" exists only while a local Ollama answers.
    askCard->hide();
    connect(ai, &AiExplainer::availableChanged, askCard, &QWidget::setVisible);
    connect(ai, &AiExplainer::answered, this, &ExplainerPanel::showAnswer);
    ai->configure(settings.ollamaUrl, settings.ollamaModel, settings.aiEnabled);
    ai->checkAvailable();
}

QFrame* ExplainerPanel::createNarrationCard()
{
    QFrame* card = makeCard();
    auto* settingsButton = new QPushButton(tr("Settings"));
    settingsButton->setProperty("flat", true);
    settingsButton->setToolTip(tr("Ollama (Ask why) and the optional Piper voice"));
    connect(settingsButton, &QPushButton::clicked, this, &ExplainerPanel::openSettings);
    auto* header = new QHBoxLayout;
    header->addWidget(caption(tr("NARRATION")));
    header->addStretch();
    header->addWidget(settingsButton);

    voiceBox->setChecked(settings.voiceOn);
    voiceBox->setToolTip(tr("Read every step aloud; playback waits for the voice"));
    connect(voiceBox, &QCheckBox::toggled, this, [this](bool on) {
        settings.voiceOn = on;
        settings.save();
        controller->setVoiceOn(on);
        voiceCombo->setEnabled(on);
    });
    connect(voiceCombo, &QComboBox::currentTextChanged, this, [this](const QString& name) {
        if (name.isEmpty() || !engine)
            return;
        settings.voice = name;
        settings.save();
        engine->setVoice(name);
    });
    auto* voiceRow = new QHBoxLayout;
    voiceRow->addWidget(voiceBox);
    voiceRow->addWidget(voiceCombo, 1);

    rateSlider->setRange(-10, 10);
    rateSlider->setValue(int(settings.rate * 10));
    rateSlider->setToolTip(tr("Speaking rate"));
    connect(rateSlider, &QSlider::valueChanged, this, [this](int value) {
        settings.rate = value / 10.0;
        settings.save();
        if (engine)
            engine->setRate(settings.rate);
    });
    auto* rateRow = new QHBoxLayout;
    rateRow->addWidget(new QLabel(tr("Rate")));
    rateRow->addWidget(rateSlider, 1);

    auto* speedRow = new QHBoxLayout;
    speedRow->addWidget(new QLabel(tr("Speed")));
    speedRow->addStretch();
    speedButtons->setExclusive(true);
    for (int i = 0; i < 3; ++i) {
        auto* button = new QPushButton(QStringLiteral("%1×").arg(SPEEDS[i]));
        button->setCheckable(true);
        button->setProperty("flat", true);
        button->setChecked(qFuzzyCompare(SPEEDS[i], settings.speed));
        speedButtons->addButton(button, i);
        speedRow->addWidget(button);
    }
    connect(speedButtons, &QButtonGroup::idClicked, this, [this](int id) {
        settings.speed = SPEEDS[id];
        settings.save();
        controller->setSpeed(settings.speed);
        emit speedChanged(settings.speed);
    });

    auto* cinematic = new QPushButton(tr("Cinematic mode"));
    cinematic->setToolTip(tr("Full screen 3D with subtitles. Space: play / pause, ← →: steps, Esc: exit"));
    connect(cinematic, &QPushButton::clicked, this, &ExplainerPanel::cinematicRequested);

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(8);
    layout->addLayout(header);
    layout->addLayout(voiceRow);
    layout->addLayout(rateRow);
    layout->addLayout(speedRow);
    layout->addWidget(cinematic);
    return card;
}

QFrame* ExplainerPanel::createAskCard()
{
    QFrame* card = makeCard();
    questionEdit->setPlaceholderText(tr("Why did this happen?"));
    connect(questionEdit, &QLineEdit::returnPressed, this, &ExplainerPanel::ask);
    connect(askButton, &QPushButton::clicked, this, &ExplainerPanel::ask);
    auto* row = new QHBoxLayout;
    row->addWidget(questionEdit, 1);
    row->addWidget(askButton);

    answerLabel->setWordWrap(true);
    answerLabel->setProperty("role", "subtitle");
    badgeLabel->setStyleSheet(QStringLiteral("color: #5b3fd1; background: #ece6ff; border-radius: 8px; "
                                             "padding: 1px 8px; font-size: 8.5pt; font-weight: 600;"));
    badgeLabel->hide();
    auto* badgeRow = new QHBoxLayout;
    badgeRow->addWidget(badgeLabel);
    badgeRow->addStretch();

    auto* layout = new QVBoxLayout(card);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(8);
    layout->addWidget(caption(tr("ASK WHY")));
    layout->addLayout(row);
    layout->addWidget(answerLabel);
    layout->addLayout(badgeRow);
    return card;
}

// Piper when both its files are set and exist, else the Windows voices.
void ExplainerPanel::applySpeechEngine()
{
    if (engine)
        engine->deleteLater();
    engine = createSpeechEngine(settings.piperExe, settings.piperModel, this);
    engine->setRate(settings.rate);
    controller->setSpeechEngine(engine);

    const QSignalBlocker blocker(voiceCombo);
    voiceCombo->clear();
    voiceCombo->addItems(engine->voices());
    voiceCombo->setToolTip(engine->name());
    const int saved = voiceCombo->findText(settings.voice);
    if (saved >= 0) {
        voiceCombo->setCurrentIndex(saved);
        engine->setVoice(settings.voice);
    }
    voiceCombo->setEnabled(settings.voiceOn && voiceCombo->count() > 0);
}

void ExplainerPanel::openSettings()
{
    ExplainerSettingsDialog dialog(settings, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    settings = dialog.settings();
    settings.save();
    applySpeechEngine();
    ai->configure(settings.ollamaUrl, settings.ollamaModel, settings.aiEnabled);
    ai->checkAvailable();
}

void ExplainerPanel::setContext(const QString& stepFacts, const QString& sentence)
{
    facts = stepFacts;
    templateText = sentence;
    ai->cancel();
    answerLabel->clear();
    badgeLabel->hide();
    askButton->setEnabled(true);
}

void ExplainerPanel::ask()
{
    const QString question = questionEdit->text().trimmed();
    if (question.isEmpty() || templateText.isEmpty())
        return;
    askButton->setEnabled(false);
    answerLabel->setText(tr("Thinking…"));
    badgeLabel->hide();
    ai->ask(question, facts, templateText);
}

void ExplainerPanel::showAnswer(const QString& text, bool fromAi)
{
    askButton->setEnabled(true);
    answerLabel->setText(text);
    badgeLabel->setVisible(fromAi);
    controller->setSubtitle(text, fromAi ? tr("AI rephrased") : QString());
}
