// StepPanel.h
// The algorithm steps of the Automata Lab, in two widgets:
//   - the step card itself (this QFrame): "STEP 12 / 12", the step's title, its explanation and
//     a compact history of the steps (done ones ticked, the current one highlighted);
//   - the playback bar (playbackBar()): Reset / Prev / Play / Next, the step slider and the
//     counter. The page docks it under the drawing; more controls can be appended to it.
// It only knows step numbers; the page draws each step. With external pacing (the 3D narrated
// explainer), Play does not use a fixed timer: the page calls continuePlaying() when the
// current step's animation and narration are over.
#pragma once

#include "../core/automata/AlgorithmStep.h"

#include <QFrame>
#include <QPointer>
#include <QStringList>
#include <vector>

class QHBoxLayout;
class QLabel;
class QListWidget;
class QSlider;
class QTimer;
class QToolButton;

class StepPanel : public QFrame {
    Q_OBJECT
public:
    explicit StepPanel(QWidget* parent = nullptr);
    ~StepPanel() override;

    void setSteps(const std::vector<AlgorithmStep>& steps);   // shows the last step
    void clearSteps();
    void showStep(int index);          // emits stepChanged when the index really changes
    void stopPlaying();
    void togglePlaying();              // Play / Pause (also Space)

    // The narration of every step (one or two sentences). The page shows it as the caption
    // over the drawing; narration() reads it back.
    void setNarrations(const QStringList& sentences);
    void setNarration(int index, const QString& sentence);
    QString narration(int index) const;
    void setExternalPacing(bool on);
    void continuePlaying();            // external pacing: go to the next step (or stop at the end)
    void setSpeed(double factor);      // fixed-timer playback: 0.5×, 1×, 2×

    // The Reset / Prev / Play / Next / slider / counter bar (placed by the page).
    QWidget* playbackBar() const { return bar; }
    void addToPlaybackBar(QWidget* widget);   // appended at the right end of the bar

    int currentStep() const { return current; }
    int stepCount() const { return int(titles.size()); }
    bool isPlaying() const { return playing; }
    // True while the slider is being dragged: the step is shown at once, without animation.
    bool isScrubbing() const { return scrubbing; }

signals:
    void stepChanged(int index);
    void playingChanged(bool playing);
    void narrationChanged(int index);   // setNarration() changed the sentence of step `index`

private:
    QWidget* createPlaybackBar();
    void updateControls();
    void updateHistory();

    QStringList titles;
    QStringList explanations;
    QStringList narrations;
    int current = -1;
    bool playing = false;
    bool externalPacing = false;
    bool scrubbing = false;
    double speed = 1.0;

    // Step card.
    QLabel* headerLabel;
    QLabel* titleLabel;
    QLabel* explanationLabel;
    QListWidget* history;
    // Playback bar.
    QPointer<QWidget> bar;   // owned by the page once placed there
    QHBoxLayout* barLayout = nullptr;
    QSlider* slider = nullptr;
    QLabel* counterLabel = nullptr;
    QToolButton* resetButton = nullptr;
    QToolButton* previousButton = nullptr;
    QToolButton* nextButton = nullptr;
    QToolButton* playButton = nullptr;
    QTimer* playTimer;
};
