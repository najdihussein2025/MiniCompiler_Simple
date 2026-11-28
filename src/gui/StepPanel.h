// StepPanel.h
// "ALGORITHM STEPS" card of the Automata Lab: title and explanation of one recorded step, with
// a slider and Reset / Prev / Next / Play. It only knows step numbers; the page draws each step.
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

    int currentStep() const { return current; }
    int stepCount() const { return int(titles.size()); }

signals:
    void stepChanged(int index);

private:
    void togglePlaying();
    void updateControls();

    QStringList titles;
    QStringList explanations;
    int current = -1;

    QLabel* titleLabel;
    QLabel* counterLabel;
    QLabel* explanationLabel;
    QSlider* slider;
    QPushButton* resetButton;
    QPushButton* previousButton;
    QPushButton* nextButton;
    QPushButton* playButton;
    QTimer* playTimer;
};
