// StepPanel.h
// "ALGORITHM STEPS" card of the Automata Lab: title and explanation of one recorded step, with
// a slider and Reset / Prev / Next / Play. It only knows step numbers; the page draws each step.
// With external pacing (the 3D narrated explainer), Play does not use a fixed timer: the page
// calls continuePlaying() when the current step's animation and narration are over.
#pragma once

#include "../core/automata/AlgorithmStep.h"

#include <QFrame>
#include <QStringList>
#include <vector>

class QLabel;
class QPushButton;
class QSlider;
class QTimer;

class StepPanel : public QFrame {
    Q_OBJECT
public:
    explicit StepPanel(QWidget* parent = nullptr);

    void setSteps(const std::vector<AlgorithmStep>& steps);   // shows the last step
    void clearSteps();
    void showStep(int index);          // emits stepChanged when the index really changes
    void stopPlaying();
    void togglePlaying();              // Play / Pause (also Space in cinematic mode)

    // The narration of every step (one or two sentences), shown above the explanation.
    void setNarrations(const QStringList& sentences);
    void setNarration(int index, const QString& sentence);
    void setExternalPacing(bool on);
    void continuePlaying();            // external pacing: go to the next step (or stop at the end)
    void setSpeed(double factor);      // fixed-timer playback: 0.5×, 1×, 2×

    int currentStep() const { return current; }
    int stepCount() const { return int(titles.size()); }
    bool isPlaying() const { return playing; }
    // True while the slider is being dragged: the step is shown at once, without animation.
    bool isScrubbing() const { return scrubbing; }

signals:
    void stepChanged(int index);
    void playingChanged(bool playing);

private:
    void updateControls();

    QStringList titles;
    QStringList explanations;
    QStringList narrations;
    int current = -1;
    bool playing = false;
    bool externalPacing = false;
    bool scrubbing = false;
    double speed = 1.0;

    QLabel* titleLabel;
    QLabel* counterLabel;
    QLabel* explanationLabel;
    QLabel* narrationLabel;
    QSlider* slider;
    QPushButton* resetButton;
    QPushButton* previousButton;
    QPushButton* nextButton;
    QPushButton* playButton;
    QTimer* playTimer;
};
