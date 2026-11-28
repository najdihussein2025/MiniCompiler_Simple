// StepPanel.cpp
// Moves through the recorded steps of an algorithm by hand or with Play (one step every 1.2 s).
#include "StepPanel.h"

#include "Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>

namespace {

const int PLAY_INTERVAL_MS = 1200;

QPushButton* makeFlatButton(const QString& text)
{
    auto* button = new QPushButton(text);
    button->setProperty("flat", true);
    return button;
}

}   // namespace

StepPanel::StepPanel(QWidget* parent)
    : QFrame(parent),
      titleLabel(new QLabel),
      counterLabel(new QLabel),
      explanationLabel(new QLabel),
      narrationLabel(new QLabel),
      slider(new QSlider(Qt::Horizontal)),
      resetButton(makeFlatButton(tr("Reset"))),
      previousButton(makeFlatButton(tr("Prev"))),
      nextButton(makeFlatButton(tr("Next"))),
      playButton(new QPushButton(tr("Play"))),
      playTimer(new QTimer(this))
{
    setProperty("role", "card");

    auto* caption = new QLabel(tr("ALGORITHM STEPS"));
    caption->setProperty("role", "status");
    counterLabel->setProperty("role", "status");
    auto* header = new QHBoxLayout;
    header->addWidget(caption);
    header->addStretch();
    header->addWidget(counterLabel);

    titleLabel->setFont(Theme::uiFont(11, QFont::DemiBold));
    titleLabel->setWordWrap(true);
    explanationLabel->setWordWrap(true);
    explanationLabel->setProperty("role", "subtitle");
    explanationLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    explanationLabel->setMinimumHeight(96);
    // The narrated sentence (also the 3D subtitle and what the voice says).
    narrationLabel->setWordWrap(true);
    narrationLabel->setFont(Theme::uiFont(10.5, QFont::Medium));
    narrationLabel->setStyleSheet(QStringLiteral("color: %1;").arg(Theme::accentDark.name()));
    narrationLabel->hide();

    auto* buttons = new QHBoxLayout;
    buttons->setSpacing(6);
    buttons->addWidget(resetButton);
    buttons->addWidget(previousButton);
    buttons->addWidget(nextButton);
    buttons->addStretch();
    buttons->addWidget(playButton);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 16);
    layout->setSpacing(8);
    layout->addLayout(header);
    layout->addWidget(titleLabel);
    layout->addWidget(narrationLabel);
    layout->addWidget(explanationLabel);
    layout->addWidget(slider);
    layout->addLayout(buttons);

    connect(slider, &QSlider::valueChanged, this, [this](int index) {
        // Dragging or clicking the slider jumps: stop playing and show the step at once.
        stopPlaying();
        scrubbing = true;
        showStep(index);
        scrubbing = false;
    });
    connect(resetButton, &QPushButton::clicked, this, [this] { stopPlaying(); showStep(0); });
    connect(previousButton, &QPushButton::clicked, this, [this] { stopPlaying(); showStep(current - 1); });
    connect(nextButton, &QPushButton::clicked, this, [this] { stopPlaying(); showStep(current + 1); });
    connect(playButton, &QPushButton::clicked, this, &StepPanel::togglePlaying);
    playTimer->setInterval(PLAY_INTERVAL_MS);
    connect(playTimer, &QTimer::timeout, this, &StepPanel::continuePlaying);
    clearSteps();
}

void StepPanel::setSteps(const std::vector<AlgorithmStep>& steps)
{
    stopPlaying();
    titles.clear();
    explanations.clear();
    narrations.clear();
    for (const AlgorithmStep& step : steps) {
        titles.append(QString::fromStdString(step.title));
        explanations.append(QString::fromStdString(step.explanation));
    }
    current = -1;
    {
        const QSignalBlocker blocker(slider);
        slider->setRange(0, qMax(0, stepCount() - 1));
    }
    showStep(stepCount() - 1);
}

void StepPanel::clearSteps()
{
    stopPlaying();
    titles.clear();
    explanations.clear();
    narrations.clear();
    current = -1;
    narrationLabel->hide();
    titleLabel->setText(tr("Nothing built yet"));
    explanationLabel->setText(tr("Type a regular expression and press Build. Each algorithm "
                                 "records its steps, and you can replay them here."));
    updateControls();
}

void StepPanel::showStep(int index)
{
    if (stepCount() == 0)
        return;
    index = qBound(0, index, stepCount() - 1);
    if (index == current)
        return;
    current = index;
    titleLabel->setText(titles[index]);
    explanationLabel->setText(explanations[index]);
    const QString sentence = index < narrations.size() ? narrations[index] : QString();
    narrationLabel->setText(QStringLiteral("\u25B6 ") + sentence);
    narrationLabel->setVisible(!sentence.isEmpty());
    updateControls();
    emit stepChanged(index);
}

void StepPanel::setNarrations(const QStringList& sentences)
{
    narrations = sentences;
    if (current >= 0 && current < narrations.size()) {
        narrationLabel->setText(QStringLiteral("\u25B6 ") + narrations[current]);
        narrationLabel->setVisible(!narrations[current].isEmpty());
    }
}

void StepPanel::setNarration(int index, const QString& sentence)
{
    if (index < 0 || index >= narrations.size())
        return;
    narrations[index] = sentence;
    if (index == current) {
        narrationLabel->setText(QStringLiteral("\u25B6 ") + sentence);
        narrationLabel->setVisible(!sentence.isEmpty());
    }
}

void StepPanel::setExternalPacing(bool on)
{
    externalPacing = on;
    if (on)
        playTimer->stop();
    else if (playing)
        playTimer->start();
}

void StepPanel::setSpeed(double factor)
{
    speed = qBound(0.25, factor, 4.0);
    playTimer->setInterval(int(PLAY_INTERVAL_MS / speed));
}

void StepPanel::continuePlaying()
{
    if (!playing)
        return;
    if (current >= stepCount() - 1) {
        stopPlaying();
        return;
    }
    showStep(current + 1);
}

// Play at the last step starts again from the first one.
void StepPanel::togglePlaying()
{
    if (playing) {
        stopPlaying();
        return;
    }
    playing = true;
    if (!externalPacing)
        playTimer->start();
    updateControls();
    emit playingChanged(true);
    // Play at the last step starts again from the first one; otherwise the current step is
    // played (animated and narrated) first.
    const int from = current >= stepCount() - 1 ? 0 : current;
    current = -1;
    showStep(from);
}

void StepPanel::stopPlaying()
{
    playTimer->stop();
    const bool was = playing;
    playing = false;
    updateControls();
    if (was)
        emit playingChanged(false);
}

void StepPanel::updateControls()
{
    const bool hasSteps = stepCount() > 0;
    counterLabel->setText(hasSteps ? tr("Step %1 / %2").arg(current + 1).arg(stepCount()) : QString());
    resetButton->setEnabled(hasSteps && current > 0);
    previousButton->setEnabled(hasSteps && current > 0);
    nextButton->setEnabled(hasSteps && current < stepCount() - 1);
    playButton->setEnabled(stepCount() > 1);
    playButton->setText(playing ? tr("Pause") : tr("Play"));
    slider->setEnabled(hasSteps);
    const QSignalBlocker blocker(slider);
    slider->setValue(qMax(0, current));
}
