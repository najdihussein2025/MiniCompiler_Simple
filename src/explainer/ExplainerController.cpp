// ExplainerController.cpp
#include "ExplainerController.h"

#include "SpeechEngine.h"

#include "../core/automata/ExplanationBuilder.h"

#include <algorithm>

namespace {

const int TRACE_MOVE_MS = 1000;     // the token crossing one arrow, at 1×
const int TRACE_START_MS = 700;
const int VERDICT_MS = 1500;
// Where the token waits on a state: just above it, so the state's label stays readable.
const QVector3D TOKEN_REST(0, 1.45f * SceneLayout::STATE_RADIUS, 0);

// Voice off: long enough to read the subtitle.
int readingTimeMs(const QString& text)
{
    return 700 + 35 * int(text.size());
}

}   // namespace

ExplainerController::ExplainerController(QObject* parent)
    : QObject(parent), animator(&primary, &secondary, &particles, &boxes)
{
    animationTimer.setSingleShot(true);
    readingTimer.setSingleShot(true);
    connect(&animationTimer, &QTimer::timeout, this, &ExplainerController::animationDone);
    connect(&readingTimer, &QTimer::timeout, this, &ExplainerController::speechDone);
    connect(&animator, &StepAnimator::finished, this, [this] {
        if (beat == Beat::Step)
            animationDone();
    });
    connect(&animator, &StepAnimator::boundsChanged, this, &ExplainerController::updateBounds);
    connect(&animator, &StepAnimator::focusChanged, this, &ExplainerController::updateFocus);
}

// ---- algorithm steps ---------------------------------------------------------------------

void ExplainerController::setStage(StepAnimator::Stage stage, const AlgorithmResult& result,
                                   const Automaton& input)
{
    stopTrace();
    stopNarration();
    messageText.clear();
    emit messageChanged();
    animator.setStage(stage, result, input);
}

void ExplainerController::showStep(int index, bool animate, const QString& narration)
{
    stopTrace();
    animator.showStep(index, animate);
    if (animate) {
        beginBeat(Beat::Step, narration, -1);
    } else {
        stopNarration();
        setSubtitle(narration);
    }
}

void ExplainerController::showAutomaton(const Automaton& automaton)
{
    stopNarration();
    animator.showAutomaton(automaton);
}

void ExplainerController::clear()
{
    stopTrace();
    stopNarration();
    setSubtitle(QString());
    animator.clear();
}

void ExplainerController::showMessage(const QString& text)
{
    clear();
    messageText = text;
    emit messageChanged();
}

// ---- beats -------------------------------------------------------------------------------

void ExplainerController::beginBeat(Beat kind, const QString& narration, int animationMs)
{
    if (speech)
        speech->stop();
    readingTimer.stop();
    animationTimer.stop();
    beat = kind;
    setSubtitle(narration);

    waitingAnimation = true;
    if (animationMs >= 0)
        animationTimer.start(int(animationMs / speed()));

    waitingSpeech = !narration.isEmpty();
    if (waitingSpeech) {
        if (voiceOn && speech)
            speech->say(narration);
        else
            readingTimer.start(int(readingTimeMs(narration) / speed()));
    }
}

void ExplainerController::animationDone()
{
    waitingAnimation = false;
    checkBeat();
}

void ExplainerController::speechDone()
{
    waitingSpeech = false;
    checkBeat();
}

void ExplainerController::checkBeat()
{
    if (beat == Beat::None || waitingAnimation || waitingSpeech)
        return;
    const Beat over = beat;
    beat = Beat::None;
    switch (over) {
    case Beat::TraceMove:
        if (traceShown >= int(traceMoves.size()))
            verdictBeat();
        else
            emit beatFinished();
        break;
    case Beat::TraceVerdict:
        emit traceFinished();
        break;
    default:
        emit beatFinished();
        break;
    }
}

void ExplainerController::stopNarration()
{
    if (speech)
        speech->stop();
    readingTimer.stop();
    animationTimer.stop();
    animator.stop();
    beat = Beat::None;
    waitingAnimation = waitingSpeech = false;
}

void ExplainerController::setSubtitle(const QString& text)
{
    if (text == subtitleText)
        return;
    subtitleText = text;
    emit subtitleChanged();
}

void ExplainerController::setPlaying(bool on)
{
    if (on == playing)
        return;
    playing = on;
    emit playingChanged();
}

void ExplainerController::setPauseNote(const QString& note)
{
    if (note == pauseText)
        return;
    pauseText = note;
    emit pauseNoteChanged();
}

void ExplainerController::setImmersive(bool on, bool fullScreen)
{
    if (on == immersive && fullScreen == fullScreenOn)
        return;
    if (on && !immersive)
        ++cameraResets;   // entering the full view: zoom and orbit back to automatic
    immersive = on;
    fullScreenOn = on && fullScreen;
    emit immersiveChanged();
    if (!on)
        setPauseNote(QString());
}

void ExplainerController::setSpeed(double factor)
{
    animator.setSpeed(factor);
    emit speedChanged();
}

void ExplainerController::setSpeechEngine(ISpeechEngine* engine)
{
    if (speech) {
        speech->stop();
        disconnect(speech, nullptr, this, nullptr);
    }
    speech = engine;
    if (speech)
        connect(speech, &ISpeechEngine::finished, this, &ExplainerController::speechDone);
    // A stopped engine never reports its sentence as finished: do not wait for it.
    if (waitingSpeech && !readingTimer.isActive())
        speechDone();
}

void ExplainerController::setVoiceOn(bool on)
{
    voiceOn = on;
    if (!on && speech && speech->isSpeaking()) {
        speech->stop();
        speechDone();
    }
}

// ---- camera ------------------------------------------------------------------------------

void ExplainerController::updateBounds()
{
    animator.sceneBounds(sceneMin, sceneMax);
    emit boundsChanged();
}

void ExplainerController::updateFocus()
{
    animator.focusBounds(focusMin, focusMax);
    emit focusChanged();
}

void ExplainerController::setFocusStates(const std::vector<int>& states)
{
    const float pad = 3.4f * SceneLayout::STATE_RADIUS;
    bool first = true;
    for (int s : states) {
        const QVector3D p = primary.nodePosition(s);
        const QVector3D lo = p - QVector3D(pad, pad, pad);
        const QVector3D hi = p + QVector3D(pad, pad, pad);
        focusMin = first ? lo : QVector3D(std::min(focusMin.x(), lo.x()), std::min(focusMin.y(), lo.y()),
                                         std::min(focusMin.z(), lo.z()));
        focusMax = first ? hi : QVector3D(std::max(focusMax.x(), hi.x()), std::max(focusMax.y(), hi.y()),
                                         std::max(focusMax.z(), hi.z()));
        first = false;
    }
    emit focusChanged();
}

// ---- test word ---------------------------------------------------------------------------

void ExplainerController::startTrace(const Automaton& automaton, const QString& wordToRun,
                                     const std::vector<TraceMove>& moves, const SimulationResult& result)
{
    stopNarration();
    traceAutomaton = automaton;
    wordText = wordToRun;
    traceMoves = moves;
    traceResult = result;
    traceShown = 0;
    wordShown = true;
    wordRead = 0;
    wordFailed = -1;
    verdictTone = 0;
    emit wordChanged();
    primary.setAnimate(true);
    primary.clearEffects();
}

void ExplainerController::moveToken(const QVector3D& p0, const QVector3D& p1, const QVector3D& p2,
                                    const QVector3D& p3, int durationMs, int tone)
{
    token[0] = p0;
    token[1] = p1;
    token[2] = p2;
    token[3] = p3;
    tokenMs = durationMs;
    tokenColour = tone;
    tokenShown = true;
    tokenFade = false;
    ++tokenRun;
    emit tokenChanged();
}

void ExplainerController::traceReached(int shown)
{
    if (!wordShown)
        return;
    traceShown = std::clamp(shown, 0, int(traceMoves.size()));
    primary.setAnimate(true);

    if (traceShown == 0) {
        const int start = traceAutomaton.startState;
        const QVector3D at = primary.nodePosition(start) + TOKEN_REST;
        moveToken(at, at, at, at, 1, Tone::Active);
        primary.setTone(start, Tone::Active);
        setFocusStates({start});
        beginBeat(Beat::TraceMove, QString::fromStdString(ExplanationBuilder::forTraceEntry(
                                       traceAutomaton, wordText.toStdString(), traceResult, 0)),
                  TRACE_START_MS);
        return;
    }

    const TraceMove& move = traceMoves[traceShown - 1];
    const Transition arrow{move.from, move.symbol, move.to};
    QVector3D p0, p1, p2, p3;
    if (!primary.edgeCurve(arrow, p0, p1, p2, p3)) {
        p0 = p1 = primary.nodePosition(move.from);
        p2 = p3 = primary.nodePosition(move.to);
    }
    const int travel = int(TRACE_MOVE_MS * 0.85 / speed());
    moveToken(p0, p1, p2, p3, travel, Tone::Symbol);
    primary.setTone(move.from, Tone::Idle);
    primary.setEdgeTone(arrow, Tone::Symbol, 0, true);
    primary.setTone(move.to, Tone::Active, travel);
    setFocusStates({move.from, move.to});

    int read = 0;
    for (int i = 0; i < traceShown; ++i)
        read += traceMoves[i].symbol == EPSILON ? 0 : 1;
    wordRead = read;
    emit wordChanged();

    // ε-moves are shown quietly; each character read gets its sentence.
    QString narration;
    if (move.symbol != EPSILON && size_t(read) < traceResult.trace.size())
        narration = QString::fromStdString(ExplanationBuilder::forTraceEntry(
            traceAutomaton, wordText.toStdString(), traceResult, size_t(read)));
    beginBeat(Beat::TraceMove, narration, move.symbol == EPSILON ? TRACE_MOVE_MS * 7 / 10 : TRACE_MOVE_MS);
}

// Accepted: green pulse on the final state. Rejected: the token turns red where the run
// stopped and fades; the character it could not read turns red in the word strip.
void ExplainerController::verdictBeat()
{
    const int last = traceMoves.empty() ? traceAutomaton.startState : traceMoves.back().to;
    const bool accepted = traceResult.accepted;
    verdictTone = accepted ? Tone::Accept : Tone::Reject;
    wordFailed = traceResult.stuckAt;
    emit wordChanged();

    const QVector3D at = primary.nodePosition(last) + TOKEN_REST;
    moveToken(at, at, at, at, 1, verdictTone);
    tokenFade = !accepted;
    emit tokenChanged();
    primary.setTone(last, verdictTone);
    primary.flash(last, verdictTone);
    setFocusStates({last});

    beginBeat(Beat::TraceVerdict,
              QString::fromStdString(ExplanationBuilder::verdict(traceAutomaton, wordText.toStdString(),
                                                                 traceResult)),
              VERDICT_MS);
}

void ExplainerController::stopTrace()
{
    if (!wordShown && !tokenShown)
        return;
    if (beat == Beat::TraceMove || beat == Beat::TraceVerdict)
        stopNarration();
    wordShown = false;
    tokenShown = false;
    traceMoves.clear();
    emit wordChanged();
    emit tokenChanged();
}
