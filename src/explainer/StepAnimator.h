// StepAnimator.h
// Turns one recorded algorithm step (AlgorithmStep + its StepDetail) into what the 3D scene
// shows: which states and arrows light up in which colour, what pops in or draws in, which
// particles fly where, which boxes snap together. It only sets data on the scene models (with
// delays); QML performs the motion. Only the current step animates: showStep(i, false) jumps
// straight to how step i looks once its animation is over (scrubbing).
//
//   Thompson      new machines fly in from depth, new arrows draw along the tube, the
//                 machines an operator combines are boxes that snap together.
//   Subsets       the current DFA state is its cluster of NFA states (cyan); move(T, a) sends
//                 amber particles along the a-arrows; the ε-closure spreads light along the
//                 ε-arrows; the set condenses into the DFA state (new: pops in; known: flashes).
//   Moore         states are coloured and pushed apart in depth by group; a round shows the
//                 two states that tell a group apart, then the groups split; at the end the
//                 equivalent states slide together and merge.
#pragma once

#include "../core/automata/AlgorithmStep.h"

#include <QObject>
#include <QTimer>
#include <QVector3D>
#include <functional>
#include <set>

class BoxModel;
class ParticleModel;
class SceneModel;

class StepAnimator : public QObject {
    Q_OBJECT
public:
    enum class Stage { Nfa, Dfa, Minimal };

    StepAnimator(SceneModel* primary, SceneModel* secondary, ParticleModel* particles, BoxModel* boxes,
                 QObject* parent = nullptr);

    // The algorithm being replayed. `input` is the automaton it read (the NFA for the subset
    // construction: drawn above the DFA, dimmed).
    void setStage(Stage stage, const AlgorithmResult& result, const Automaton& input);
    // Shows a finished automaton without steps (also used for the test-word run).
    void showAutomaton(const Automaton& automaton);
    void clear();

    void showStep(int index, bool animate);
    void stop();                       // ends a running animation where it is
    void setSpeed(double factor);      // 0.5 = half speed, 2 = twice as fast
    double speed() const { return speedFactor; }

    // Box around everything the camera should frame for this stage.
    void sceneBounds(QVector3D& min, QVector3D& max) const;
    // Box around what the current step is about (the states it involves): while playing, the
    // camera zooms onto it. Empty (min > max) for steps about the whole automaton.
    void focusBounds(QVector3D& min, QVector3D& max) const;

signals:
    void finished();                   // the animation of the current step is over
    void boundsChanged();
    void focusChanged();

private:
    int ms(int baseMs) const;          // a duration at the current speed
    void finishAfter(int baseMs);
    void later(int baseMs, std::function<void()> action);

    void thompson(const AlgorithmStep& step, bool animate);
    void subset(const AlgorithmStep& step, bool animate);
    void moore(int index, bool animate);
    void mooreGroups(const std::vector<int>& groupOf);
    void mooreMerge(int index);
    void setFocus(SceneModel* layer, const std::vector<int>& states, SceneModel* other = nullptr,
                  const std::vector<int>& otherStates = {});
    void clearFocus();

    SceneModel* primary;
    SceneModel* secondary;
    ParticleModel* particles;
    BoxModel* boxes;

    Stage stage = Stage::Nfa;
    AlgorithmResult result;
    Automaton input;
    QVector3D finalMin, finalMax;      // bounds of the finished automaton of the stage
    QVector3D focusMin{1, 1, 1}, focusMax{-1, -1, -1};
    double speedFactor = 1.0;
    QTimer finishTimer;
    // Delayed phases of the current animation. stop() applies them at once, so the scene never
    // stays half-way (e.g. paused during the Moore merge).
    std::vector<std::pair<QTimer*, std::function<void()>>> pending;
};
