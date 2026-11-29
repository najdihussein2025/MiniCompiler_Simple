// StepPanel.cpp
// Moves through the recorded steps of an algorithm by hand or with Play (one step every 1.2 s).
#include "StepPanel.h"

#include "Theme.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QSignalBlocker>
#include <QSlider>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

const int PLAY_INTERVAL_MS = 1200;

QToolButton* makeIconButton(const QString& glyph, const QString& tip)
{
    auto* button = new QToolButton;
    button->setText(glyph);
    button->setToolTip(tip);
    button->setProperty("iconButton", true);
    button->setFixedSize(32, 32);
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::TabFocus);
    return button;
}

}   // namespace

StepPanel::StepPanel(QWidget* parent)
    : QFrame(parent),
      headerLabel(new QLabel),
      titleLabel(new QLabel),
      explanationLabel(new QLabel),
      history(new QListWidget),
      playTimer(new QTimer(this))
{
    setProperty("role", "card");

    headerLabel->setProperty("role", "cardTitle");
    titleLabel->setFont(Theme::uiFont(12, QFont::DemiBold));
    titleLabel->setWordWrap(true);
    explanationLabel->setWordWrap(true);
    explanationLabel->setProperty("role", "subtitle");
    explanationLabel->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    explanationLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    // The history of the steps; the only part of the side panel that scrolls.
    history->setProperty("role", "history");
    history->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    history->setTextElideMode(Qt::ElideRight);
    history->setUniformItemSizes(true);
    history->setMinimumHeight(72);
    history->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    connect(history, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        stopPlaying();
        showStep(history->row(item));
    });

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(8);
    layout->addWidget(headerLabel);
    layout->addWidget(titleLabel);
    layout->addWidget(explanationLabel);
    layout->addSpacing(4);
    layout->addWidget(history, 1);

    bar = createPlaybackBar();
    playTimer->setInterval(PLAY_INTERVAL_MS);
    connect(playTimer, &QTimer::timeout, this, &StepPanel::continuePlaying);
    clearSteps();
}

StepPanel::~StepPanel()
{
    if (bar && !bar->parent())
        delete bar;   // never placed by the page
}

// Reset ⟲, Prev ◀, Play/Pause, Next ▶, the slider (expanding) and "12 / 12".
QWidget* StepPanel::createPlaybackBar()
{
    auto* widget = new QWidget;
    widget->setObjectName("playbackBar");
    widget->setAttribute(Qt::WA_StyledBackground, true);
    widget->setFixedHeight(48);

    resetButton = makeIconButton(QStringLiteral("⟲"), tr("Reset to the first step (Home)"));
    previousButton = makeIconButton(QStringLiteral("◀"), tr("Previous step (←)"));
    playButton = makeIconButton(QStringLiteral("▶"), tr("Play / pause (Space)"));
    playButton->setProperty("primary", true);
    nextButton = makeIconButton(QStringLiteral("▶"), tr("Next step (→)"));
    slider = new QSlider(Qt::Horizontal);
    slider->setToolTip(tr("Drag to jump to any step"));
    slider->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    slider->setMinimumWidth(80);
    counterLabel = new QLabel;
    counterLabel->setProperty("role", "status");
    counterLabel->setMinimumWidth(48);
    counterLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

    barLayout = new QHBoxLayout(widget);
    barLayout->setContentsMargins(12, 8, 12, 8);
    barLayout->setSpacing(8);
    barLayout->addWidget(resetButton);
    barLayout->addWidget(previousButton);
    barLayout->addWidget(playButton);
    barLayout->addWidget(nextButton);
    barLayout->addSpacing(4);
    barLayout->addWidget(slider, 1);
    barLayout->addWidget(counterLabel);

    connect(slider, &QSlider::valueChanged, this, [this](int index) {
        // Dragging or clicking the slider jumps: stop playing and show the step at once.
        stopPlaying();
        scrubbing = true;
        showStep(index);
        scrubbing = false;
    });
    connect(resetButton, &QToolButton::clicked, this, [this] { stopPlaying(); showStep(0); });
    connect(previousButton, &QToolButton::clicked, this, [this] { stopPlaying(); showStep(current - 1); });
    connect(nextButton, &QToolButton::clicked, this, [this] { stopPlaying(); showStep(current + 1); });
    connect(playButton, &QToolButton::clicked, this, &StepPanel::togglePlaying);
    return widget;
}

void StepPanel::addToPlaybackBar(QWidget* widget)
{
    barLayout->addSpacing(8);
    barLayout->addWidget(widget);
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
        const QSignalBlocker blocker(history);
        history->clear();
        for (const QString& title : titles)
            history->addItem(title);
    }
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
    history->clear();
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

void StepPanel::setNarrations(const QStringList& sentences)
{
    narrations = sentences;
    if (current >= 0)
        emit narrationChanged(current);
}

void StepPanel::setNarration(int index, const QString& sentence)
{
    if (index < 0 || index >= narrations.size())
        return;
    narrations[index] = sentence;
    emit narrationChanged(index);
}

QString StepPanel::narration(int index) const
{
    return index >= 0 && index < narrations.size() ? narrations[index] : QString();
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
    const bool atStep = hasSteps && current >= 0;
    headerLabel->setText(atStep ? tr("STEP %1 / %2").arg(current + 1).arg(stepCount()) : tr("STEP"));
    counterLabel->setText(atStep ? tr("%1 / %2").arg(current + 1).arg(stepCount()) : QString());
    resetButton->setEnabled(hasSteps && current > 0);
    previousButton->setEnabled(hasSteps && current > 0);
    nextButton->setEnabled(hasSteps && current < stepCount() - 1);
    playButton->setEnabled(stepCount() > 1);
    playButton->setText(playing ? QStringLiteral("❚❚") : QStringLiteral("▶"));
    playButton->setToolTip(playing ? tr("Pause (Space)") : tr("Play (Space)"));
    slider->setEnabled(hasSteps);
    {
        const QSignalBlocker blocker(slider);
        slider->setValue(qMax(0, current));
    }
    updateHistory();
}

// Done steps get a tick, the current one is selected (and bold), the next ones are muted.
void StepPanel::updateHistory()
{
    if (history->count() != stepCount())
        return;
    const QSignalBlocker blocker(history);
    for (int i = 0; i < history->count(); ++i) {
        QListWidgetItem* item = history->item(i);
        const bool done = i < current;
        const bool now = i == current;
        item->setText((done ? QStringLiteral("✓  ") : now ? QStringLiteral("▸  ")
                                                               : QStringLiteral("    ")) + titles[i]);
        QFont font = item->font();
        font.setBold(now);
        item->setFont(font);
        item->setForeground(i > current ? Theme::textMuted : (now ? Theme::textPrimary : Theme::textSecondary));
        item->setToolTip(titles[i]);
    }
    if (current >= 0 && current < history->count()) {
        history->setCurrentRow(current);
        history->scrollToItem(history->item(current));
    } else {
        history->clearSelection();
    }
}
