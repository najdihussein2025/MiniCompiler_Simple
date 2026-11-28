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
    layout->addWidget(explanationLabel);
    layout->addWidget(slider);
    layout->addLayout(buttons);

    connect(slider, &QSlider::valueChanged, this, &StepPanel::showStep);
    connect(resetButton, &QPushButton::clicked, this, [this] { stopPlaying(); showStep(0); });
    connect(previousButton, &QPushButton::clicked, this, [this] { stopPlaying(); showStep(current - 1); });
    connect(nextButton, &QPushButton::clicked, this, [this] { stopPlaying(); showStep(current + 1); });
    connect(playButton, &QPushButton::clicked, this, &StepPanel::togglePlaying);
    playTimer->setInterval(PLAY_INTERVAL_MS);
    connect(playTimer, &QTimer::timeout, this, [this] {
        showStep(current + 1);
        if (current >= stepCount() - 1)
            stopPlaying();
    });
    clearSteps();
}

void StepPanel::setSteps(const std::vector<AlgorithmStep>& steps)
{
    stopPlaying();
    titles.clear();
    explanations.clear();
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
    current = -1;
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
    updateControls();
    emit stepChanged(index);
}

// Play at the last step starts again from the first one.
void StepPanel::togglePlaying()
{
    if (playTimer->isActive()) {
        stopPlaying();
        return;
    }
    if (current >= stepCount() - 1)
        showStep(0);
    playTimer->start();
    updateControls();
}

void StepPanel::stopPlaying()
{
    playTimer->stop();
    updateControls();
}

void StepPanel::updateControls()
{
    const bool hasSteps = stepCount() > 0;
    counterLabel->setText(hasSteps ? tr("Step %1 / %2").arg(current + 1).arg(stepCount()) : QString());
    resetButton->setEnabled(hasSteps && current > 0);
    previousButton->setEnabled(hasSteps && current > 0);
    nextButton->setEnabled(hasSteps && current < stepCount() - 1);
    playButton->setEnabled(stepCount() > 1);
    playButton->setText(playTimer->isActive() ? tr("Pause") : tr("Play"));
    slider->setEnabled(hasSteps);
    const QSignalBlocker blocker(slider);
    slider->setValue(qMax(0, current));
}
