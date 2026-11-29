// ExplainerController.h
// The C++ side of the 3D narrated explainer, exposed to QML as `controller`:
//   - the two scene layers (the automaton of the stage, and the input NFA during the subset
//     construction), the particles and boxes, and the StepAnimator that fills them;
//   - the camera targets: the whole stage, and the focus box of the current step or move
//     (while playing, the camera zooms onto it);
//   - the subtitle, the speech engine and the playback speed;
//   - the test-word run (Stage 3): a token travelling the path, the word strip, the verdict.
// Everything is driven in "beats" (one algorithm step, one move of the word, the verdict).
// A beat is over when its animation AND its narration are over; then beatFinished() lets the
// page move on, so voice and picture stay in sync.
#pragma once

#include "Effects.h"
#include "SceneModel.h"
#include "StepAnimator.h"

#include "../core/automata/AlgorithmStep.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector3D>
#include <QtQml/qqmlregistration.h>
#include <vector>

class ISpeechEngine;

// One arrow of the replayed path of a test word (ε or one character).
struct TraceMove {
    int from = 0;
    std::string symbol;
    int to = 0;
};

class ExplainerController : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Created in C++ by Explainer3DView")
    Q_PROPERTY(SceneModel* primary READ primaryLayer CONSTANT)
    Q_PROPERTY(SceneModel* secondary READ secondaryLayer CONSTANT)
    Q_PROPERTY(ParticleModel* particles READ particleList CONSTANT)
    Q_PROPERTY(BoxModel* boxes READ boxList CONSTANT)
    Q_PROPERTY(double speed READ speed NOTIFY speedChanged)
    Q_PROPERTY(bool playing READ isPlaying NOTIFY playingChanged)
    // Why playback is paused in the full view ("" = not paused by the user or the camera).
    Q_PROPERTY(QString pauseNote READ pauseNote NOTIFY pauseNoteChanged)
    // The 3D view fills the window (Play / Run / cinematic): QML shows its own controls.
    Q_PROPERTY(bool immersive READ isImmersive NOTIFY immersiveChanged)
    Q_PROPERTY(bool fullScreen READ isFullScreen NOTIFY immersiveChanged)
    Q_PROPERTY(int cameraResetSerial READ cameraResetSerial NOTIFY immersiveChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    // Camera: the whole stage, and what the current beat is about.
    Q_PROPERTY(QVector3D sceneCenter READ sceneCenter NOTIFY boundsChanged)
    Q_PROPERTY(QVector3D sceneExtent READ sceneExtent NOTIFY boundsChanged)
    Q_PROPERTY(bool hasFocus READ hasFocusBox NOTIFY focusChanged)
    Q_PROPERTY(QVector3D focusCenter READ focusCenter NOTIFY focusChanged)
    Q_PROPERTY(QVector3D focusExtent READ focusExtent NOTIFY focusChanged)
    // Narration.
    Q_PROPERTY(QString subtitle READ subtitle NOTIFY subtitleChanged)
    // Test-word run: the word strip and the token.
    Q_PROPERTY(QString word READ word NOTIFY wordChanged)
    Q_PROPERTY(bool wordVisible READ isWordVisible NOTIFY wordChanged)
    Q_PROPERTY(int wordIndex READ wordIndex NOTIFY wordChanged)          // characters read
    Q_PROPERTY(int wordFailedIndex READ wordFailedIndex NOTIFY wordChanged)
    Q_PROPERTY(int verdict READ verdict NOTIFY wordChanged)              // 0 running, 3 accept, 4 reject
    Q_PROPERTY(bool tokenVisible READ isTokenVisible NOTIFY tokenChanged)
    Q_PROPERTY(QVector3D tokenP0 READ tokenP0 NOTIFY tokenChanged)
    Q_PROPERTY(QVector3D tokenP1 READ tokenP1 NOTIFY tokenChanged)
    Q_PROPERTY(QVector3D tokenP2 READ tokenP2 NOTIFY tokenChanged)
    Q_PROPERTY(QVector3D tokenP3 READ tokenP3 NOTIFY tokenChanged)
    Q_PROPERTY(int tokenDuration READ tokenDuration NOTIFY tokenChanged)
    Q_PROPERTY(int tokenSerial READ tokenSerial NOTIFY tokenChanged)
    Q_PROPERTY(int tokenTone READ tokenTone NOTIFY tokenChanged)
    Q_PROPERTY(bool tokenFading READ isTokenFading NOTIFY tokenChanged)
public:
    explicit ExplainerController(QObject* parent = nullptr);

    // --- algorithm steps ---
    void setStage(StepAnimator::Stage stage, const AlgorithmResult& result, const Automaton& input);
    // Shows step `index`. animate = play its animation and narrate it as one beat (Play, Next);
    // otherwise jump there silently (scrubbing).
    void showStep(int index, bool animate, const QString& narration);
    void showAutomaton(const Automaton& automaton);   // a finished automaton (word test)
    void clear();
    void showMessage(const QString& text);

    // --- test word ---
    void startTrace(const Automaton& automaton, const QString& word, const std::vector<TraceMove>& moves,
                    const SimulationResult& result);
    // The replay reached `shown` moves of the path (0 = at the start). Starts that beat.
    void traceReached(int shown);
    void stopTrace();

    // --- playback and narration ---
    void setPlaying(bool on);
    void setPauseNote(const QString& note);
    void setSpeed(double factor);
    void setSpeechEngine(ISpeechEngine* engine);     // not owned; nullptr = silent
    void setVoiceOn(bool on);
    void stopNarration();                             // silence now (scrubbing, stop)
    void setSubtitle(const QString& text);
    void setImmersive(bool on, bool fullScreen);
    bool isImmersive() const { return immersive; }
    bool isFullScreen() const { return fullScreenOn; }
    int cameraResetSerial() const { return cameraResets; }

    // From the on-screen controls of the full-window view: "prev", "toggle", "next", "exit",
    // "fullscreen", and "pause" when the camera is moved during Play. The page performs them.
    Q_INVOKABLE void command(const QString& name) { emit commandRequested(name); }

    SceneModel* primaryLayer() { return &primary; }
    SceneModel* secondaryLayer() { return &secondary; }
    ParticleModel* particleList() { return &particles; }
    BoxModel* boxList() { return &boxes; }
    double speed() const { return animator.speed(); }
    bool isPlaying() const { return playing; }
    QString pauseNote() const { return pauseText; }
    QString message() const { return messageText; }
    QVector3D sceneCenter() const { return (sceneMin + sceneMax) / 2; }
    QVector3D sceneExtent() const { return sceneMax - sceneMin; }
    bool hasFocusBox() const { return focusMax.x() >= focusMin.x(); }
    QVector3D focusCenter() const { return (focusMin + focusMax) / 2; }
    QVector3D focusExtent() const { return focusMax - focusMin; }
    QString subtitle() const { return subtitleText; }
    QString word() const { return wordText; }
    bool isWordVisible() const { return wordShown; }
    int wordIndex() const { return wordRead; }
    int wordFailedIndex() const { return wordFailed; }
    int verdict() const { return verdictTone; }
    bool isTokenVisible() const { return tokenShown; }
    QVector3D tokenP0() const { return token[0]; }
    QVector3D tokenP1() const { return token[1]; }
    QVector3D tokenP2() const { return token[2]; }
    QVector3D tokenP3() const { return token[3]; }
    int tokenDuration() const { return tokenMs; }
    int tokenSerial() const { return tokenRun; }
    int tokenTone() const { return tokenColour; }
    bool isTokenFading() const { return tokenFade; }

signals:
    void beatFinished();        // the current step / move: animation and narration both over
    void traceFinished();       // the verdict of the word has been shown and said
    void speedChanged();
    void playingChanged();
    void pauseNoteChanged();
    void messageChanged();
    void boundsChanged();
    void focusChanged();
    void subtitleChanged();
    void wordChanged();
    void tokenChanged();
    void immersiveChanged();
    void commandRequested(const QString& name);

private:
    enum class Beat { None, Step, TraceMove, TraceVerdict };
    void beginBeat(Beat kind, const QString& narration, int animationMs);   // -1: wait for the animator
    void animationDone();
    void speechDone();
    void checkBeat();
    void updateBounds();
    void updateFocus();
    void setFocusStates(const std::vector<int>& states);
    void moveToken(const QVector3D& p0, const QVector3D& p1, const QVector3D& p2, const QVector3D& p3,
                   int durationMs, int tone);
    void verdictBeat();

    SceneModel primary;
    SceneModel secondary;
    ParticleModel particles;
    BoxModel boxes;
    StepAnimator animator;

    bool playing = false;
    bool immersive = false;
    bool fullScreenOn = false;
    int cameraResets = 0;
    QString messageText;
    QVector3D sceneMin, sceneMax;
    QVector3D focusMin{1, 1, 1}, focusMax{-1, -1, -1};
    QString subtitleText;
    QString pauseText;

    ISpeechEngine* speech = nullptr;
    bool voiceOn = true;
    Beat beat = Beat::None;
    bool waitingAnimation = false;
    bool waitingSpeech = false;
    QTimer animationTimer;     // beats whose length the controller knows (trace moves)
    QTimer readingTimer;       // voice off: time to read the subtitle

    // Test word.
    Automaton traceAutomaton;
    QString wordText;
    std::vector<TraceMove> traceMoves;
    SimulationResult traceResult;
    bool wordShown = false;
    int wordRead = 0;
    int wordFailed = -1;
    int verdictTone = 0;
    bool tokenShown = false;
    QVector3D token[4];
    int tokenMs = 0;
    int tokenRun = 0;
    int tokenColour = 1;
    bool tokenFade = false;
    int traceShown = 0;
};
