// StepAnimator.cpp
#include "StepAnimator.h"

#include "Effects.h"
#include "SceneModel.h"

#include <algorithm>
#include <map>
#include <queue>

namespace {

const float R = SceneLayout::STATE_RADIUS;
const int SPREAD_STEP_MS = 350;      // ε-closure: time for the light to cross one ε-arrow
const float GROUP_DEPTH = 90.0f;     // Moore: distance between groups in depth
const float LAYER_GAP = 140.0f;      // between the input NFA (above) and the DFA being built

bool contains(const std::vector<int>& list, int value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

// ε-closure spreading out from `seeds`: how many ε-arrows away each state of `closure` is,
// and the ε-arrows used (each with the depth of its source).
struct Spread {
    std::map<int, int> depthOf;
    std::vector<std::pair<Transition, int>> arrows;
    int maxDepth = 0;
};

Spread closureSpread(const Automaton& nfa, const std::vector<int>& seeds, const std::vector<int>& closure)
{
    Spread spread;
    std::queue<int> toVisit;
    for (int s : seeds) {
        spread.depthOf[s] = 0;
        toVisit.push(s);
    }
    while (!toVisit.empty()) {
        const int current = toVisit.front();
        toVisit.pop();
        for (const Transition& t : nfa.transitions) {
            if (t.from != current || t.symbol != EPSILON || !contains(closure, t.to))
                continue;
            spread.arrows.push_back({t, spread.depthOf[current]});
            if (spread.depthOf.count(t.to) == 0) {
                spread.depthOf[t.to] = spread.depthOf[current] + 1;
                spread.maxDepth = std::max(spread.maxDepth, spread.depthOf[t.to]);
                toVisit.push(t.to);
            }
        }
    }
    return spread;
}

// The arrows of `automaton` leaving `from` states that can read `symbol`.
std::vector<Transition> symbolArrows(const Automaton& automaton, const std::vector<int>& from,
                                     const std::string& symbol)
{
    std::vector<Transition> arrows;
    if (symbol.size() != 1)
        return arrows;
    for (const Transition& t : automaton.transitions) {
        if (t.symbol != EPSILON && contains(from, t.from) && symbolMatches(t.symbol, symbol[0]))
            arrows.push_back(t);
    }
    return arrows;
}

// Offset of a Moore group: the groups fan out in depth, centred on the picture.
QVector3D groupOffset(int group, int groupCount)
{
    return QVector3D(0, 0, (float(group) - float(groupCount - 1) / 2.0f) * GROUP_DEPTH);
}

int countGroups(const std::vector<int>& groupOf)
{
    int count = 0;
    for (int g : groupOf)
        count = std::max(count, g + 1);
    return count;
}

// A gentle arc from `from` to `to` (particles condensing into a DFA state).
Particle arcParticle(const QVector3D& from, const QVector3D& to, int delay, int duration, int tone)
{
    Particle p;
    p.p0 = from;
    p.p3 = to;
    const QVector3D lift(0, 0, 70);
    p.p1 = from + (to - from) * 0.25f + lift;
    p.p2 = from + (to - from) * 0.75f + lift;
    p.delay = delay;
    p.duration = duration;
    p.tone = tone;
    return p;
}

}   // namespace

StepAnimator::StepAnimator(SceneModel* primaryLayer, SceneModel* secondaryLayer, ParticleModel* particleList,
                           BoxModel* boxList, QObject* parent)
    : QObject(parent), primary(primaryLayer), secondary(secondaryLayer), particles(particleList), boxes(boxList)
{
    finishTimer.setSingleShot(true);
    connect(&finishTimer, &QTimer::timeout, this, &StepAnimator::finished);
}

int StepAnimator::ms(int baseMs) const
{
    return int(baseMs / speedFactor);
}

void StepAnimator::setSpeed(double factor)
{
    speedFactor = std::clamp(factor, 0.25, 4.0);
}

void StepAnimator::finishAfter(int baseMs)
{
    finishTimer.start(ms(baseMs));
}

void StepAnimator::later(int baseMs, std::function<void()> action)
{
    auto* timer = new QTimer(this);
    timer->setSingleShot(true);
    connect(timer, &QTimer::timeout, this, [this, timer, action] {
        pending.erase(std::remove_if(pending.begin(), pending.end(),
                                     [timer](const auto& entry) { return entry.first == timer; }),
                      pending.end());
        timer->deleteLater();
        action();
    });
    pending.push_back({timer, action});
    timer->start(ms(baseMs));
}

void StepAnimator::stop()
{
    finishTimer.stop();
    const auto unfinished = std::move(pending);
    pending.clear();
    if (!unfinished.empty()) {
        primary->setAnimate(false);
        secondary->setAnimate(false);
    }
    for (const auto& entry : unfinished) {
        entry.first->stop();
        entry.first->deleteLater();
        entry.second();   // jump to how the phase ends
    }
    particles->clear();
    boxes->clear();
}

void StepAnimator::clear()
{
    stop();
    result = AlgorithmResult();
    input = Automaton();
    primary->clear();
    secondary->clear();
    clearFocus();
    emit boundsChanged();
}

void StepAnimator::setStage(Stage newStage, const AlgorithmResult& newResult, const Automaton& newInput)
{
    stop();
    stage = newStage;
    result = newResult;
    input = newInput;
    const SceneLayout finalLayout = SceneLayout::compute(result.automaton);
    finalMin = finalLayout.boundsMin;
    finalMax = finalLayout.boundsMax;

    // The subset construction reads the NFA: it is drawn above the DFA, dimmer.
    if (stage == Stage::Dfa) {
        secondary->setAnimate(false);
        secondary->setDimmed(true);   // before the states exist, so they start dimmed
        secondary->showAutomaton(input);
        const SceneLayout& nfa = secondary->currentLayout();
        secondary->setOrigin(QVector3D(0, finalMax.y() + LAYER_GAP - nfa.boundsMin.y(), 0));
        secondary->setDimmed(true);
    } else {
        secondary->clear();
    }
    emit boundsChanged();
}

void StepAnimator::showAutomaton(const Automaton& automaton)
{
    stop();
    primary->setAnimate(false);
    primary->showAutomaton(automaton);
    primary->clearEffects();
    secondary->clear();
    const SceneLayout& layout = primary->currentLayout();
    finalMin = layout.boundsMin;
    finalMax = layout.boundsMax;
    clearFocus();
    emit boundsChanged();
}

void StepAnimator::sceneBounds(QVector3D& min, QVector3D& max) const
{
    min = finalMin;
    max = finalMax;
    const auto grow = [&](const QVector3D& lo, const QVector3D& hi) {
        min = QVector3D(std::min(min.x(), lo.x()), std::min(min.y(), lo.y()), std::min(min.z(), lo.z()));
        max = QVector3D(std::max(max.x(), hi.x()), std::max(max.y(), hi.y()), std::max(max.z(), hi.z()));
    };
    if (!primary->isEmpty())
        grow(primary->boundsMin(), primary->boundsMax());
    if (!secondary->isEmpty())
        grow(secondary->boundsMin(), secondary->boundsMax());
}

void StepAnimator::focusBounds(QVector3D& min, QVector3D& max) const
{
    min = focusMin;
    max = focusMax;
}

void StepAnimator::clearFocus()
{
    focusMin = QVector3D(1, 1, 1);
    focusMax = QVector3D(-1, -1, -1);
    emit focusChanged();
}

// The box around the given states (with room for their labels and loops).
void StepAnimator::setFocus(SceneModel* layer, const std::vector<int>& states, SceneModel* other,
                            const std::vector<int>& otherStates)
{
    bool first = true;
    const auto add = [&](const QVector3D& p) {
        const QVector3D pad(3.2f * R, 3.4f * R, R);
        if (first) {
            focusMin = p - pad;
            focusMax = p + pad;
            first = false;
            return;
        }
        focusMin = QVector3D(std::min(focusMin.x(), p.x() - pad.x()), std::min(focusMin.y(), p.y() - pad.y()),
                             std::min(focusMin.z(), p.z() - pad.z()));
        focusMax = QVector3D(std::max(focusMax.x(), p.x() + pad.x()), std::max(focusMax.y(), p.y() + pad.y()),
                             std::max(focusMax.z(), p.z() + pad.z()));
    };
    for (int s : states) {
        if (s >= 0)
            add(layer->nodePosition(s));
    }
    if (other) {
        for (int s : otherStates) {
            if (s >= 0)
                add(other->nodePosition(s));
        }
    }
    if (first)
        clearFocus();
    else
        emit focusChanged();
}

void StepAnimator::showStep(int index, bool animate)
{
    stop();
    if (index < 0 || index >= int(result.steps.size()))
        return;
    const AlgorithmStep& step = result.steps[index];
    const bool last = index == int(result.steps.size()) - 1;

    primary->setAnimate(animate);
    secondary->setAnimate(animate);
    if (stage == Stage::Minimal && step.detail.kind == StepKind::MooreResult && animate && index > 0) {
        mooreMerge(index);
        emit boundsChanged();
        return;
    }
    primary->showAutomaton(last ? result.automaton : step.snapshot);
    primary->clearEffects();
    secondary->clearEffects();
    emit boundsChanged();

    switch (stage) {
    case Stage::Nfa: thompson(step, animate); break;
    case Stage::Dfa: subset(step, animate); break;
    case Stage::Minimal: moore(index, animate); break;
    }
}

// ---- Thompson ---------------------------------------------------------------------------

void StepAnimator::thompson(const AlgorithmStep& step, bool animate)
{
    const StepDetail& d = step.detail;
    for (int s : step.highlighted)
        primary->setTone(s, Tone::Active);

    if (d.kind == StepKind::ThompsonResult) {
        primary->setTone(d.fragmentAccept, Tone::Accept);
        if (animate) {
            primary->flash(d.fragmentStart, Tone::Active, 0);
            primary->flash(d.fragmentAccept, Tone::Accept, ms(350));
        }
        clearFocus();
        if (animate)
            finishAfter(1100);
        return;
    }
    if (d.kind != StepKind::ThompsonFragment && d.kind != StepKind::ThompsonCombine) {
        clearFocus();
        if (animate)
            finishAfter(900);
        return;
    }

    std::vector<int> involved = d.newStates;
    for (const std::vector<int>& operand : d.operands)
        involved.insert(involved.end(), operand.begin(), operand.end());
    setFocus(primary, involved);
    if (!animate)
        return;

    // The machines being combined: boxes that snap together (their states ride with them).
    int newPartsAt = 0;
    if (!d.operands.empty()) {
        std::vector<SnapBox> list;
        for (size_t i = 0; i < d.operands.size(); ++i) {
            QVector3D lo, hi;
            for (size_t k = 0; k < d.operands[i].size(); ++k) {
                const QVector3D p = primary->nodePosition(d.operands[i][k]);
                lo = k == 0 ? p : QVector3D(std::min(lo.x(), p.x()), std::min(lo.y(), p.y()), std::min(lo.z(), p.z()));
                hi = k == 0 ? p : QVector3D(std::max(hi.x(), p.x()), std::max(hi.y(), p.y()), std::max(hi.z(), p.z()));
            }
            SnapBox box;
            box.center = (lo + hi) / 2;
            box.size = hi - lo + QVector3D(3.2f * R, 3.2f * R, 2.4f * R);
            if (d.operands.size() == 1)
                box.from = QVector3D(0, 0, -160);                    // star, plus, optional
            else if (d.operation == "union")
                box.from = QVector3D(0, i == 0 ? 120.0f : -120.0f, 0);
            else
                box.from = QVector3D(i == 0 ? -140.0f : 140.0f, 0, 0);
            box.delay = 0;
            box.duration = ms(750);
            list.push_back(box);
            for (int s : d.operands[i])
                primary->snap(s, box.from, box.duration);   // the states ride with their box
        }
        boxes->show(list);
        newPartsAt = 650;
    }
    int delay = newPartsAt;
    for (int s : d.newStates) {
        primary->appear(s, ms(delay));
        delay += 150;
    }
    const int arrowsAt = newPartsAt + (d.newStates.empty() ? 0 : 450);
    for (const Transition& t : d.newTransitions)
        primary->drawEdge(t, ms(arrowsAt));
    finishAfter(arrowsAt + 900);
}

// ---- subset construction ----------------------------------------------------------------

void StepAnimator::subset(const AlgorithmStep& step, bool animate)
{
    const StepDetail& d = step.detail;
    const Automaton& nfa = input;

    if (d.kind == StepKind::SubsetResult) {
        int delay = 0;
        for (const State& state : result.automaton.states) {
            primary->setTone(state.id, state.isAccepting ? Tone::Accept : Tone::Idle);
            if (animate)
                primary->flash(state.id, state.isAccepting ? Tone::Accept : Tone::Active, ms(delay));
            delay += 120;
        }
        clearFocus();
        if (animate)
            finishAfter(delay + 900);
        return;
    }

    if (d.kind == StepKind::SubsetNoMove) {
        for (int s : d.sourceSet)
            secondary->setTone(s, Tone::Active);
        primary->setTone(d.fromState, Tone::Active);
        setFocus(secondary, d.sourceSet, primary, {d.fromState});
        if (animate) {
            for (int s : d.sourceSet)
                secondary->flash(s, Tone::Reject, ms(700));
            primary->flash(d.fromState, Tone::Reject, ms(700));
            finishAfter(1600);
        }
        return;
    }

    // SubsetStart (the closure of the NFA start) or SubsetMove.
    const bool start = d.kind == StepKind::SubsetStart;
    const std::vector<Transition> readArrows = start ? std::vector<Transition>()
                                                     : symbolArrows(nfa, d.sourceSet, d.symbol);
    const Spread spread = closureSpread(nfa, d.moveSet, d.closureSet);
    std::vector<int> focusStates = d.closureSet;
    focusStates.insert(focusStates.end(), d.sourceSet.begin(), d.sourceSet.end());
    setFocus(secondary, focusStates, primary, {d.fromState, d.toState});

    // Timeline (ms at 1×): the cluster T, then move(T, a), then the ε-closure, then condense.
    const int clusterAt = 0;
    const int moveAt = start ? 0 : 500;
    const int movedAt = start ? 200 : 1400;
    const int spreadAt = movedAt + 100;
    const int condenseAt = spreadAt + spread.maxDepth * SPREAD_STEP_MS + 450;
    const int landAt = condenseAt + 700;

    for (int s : d.sourceSet)
        secondary->setTone(s, Tone::Active, animate ? ms(clusterAt) : 0);
    if (d.fromState >= 0)
        primary->setTone(d.fromState, Tone::Active);

    std::vector<Particle> list;
    for (const Transition& t : readArrows) {
        secondary->setEdgeTone(t, Tone::Symbol, animate ? ms(moveAt) : 0, animate);
        Particle p;
        if (animate && secondary->edgeCurve(t, p.p0, p.p1, p.p2, p.p3)) {
            p.delay = ms(moveAt);
            p.duration = ms(900);
            p.tone = Tone::Symbol;
            list.push_back(p);
        }
    }
    for (int s : d.moveSet)
        secondary->setTone(s, start ? Tone::Active : Tone::Symbol, animate ? ms(movedAt) : 0);
    for (const auto& arrow : spread.arrows)
        secondary->setEdgeTone(arrow.first, Tone::Active,
                               animate ? ms(spreadAt + arrow.second * SPREAD_STEP_MS) : 0, animate);
    for (const auto& entry : spread.depthOf) {
        if (entry.second > 0)
            secondary->setTone(entry.first, Tone::Active,
                               animate ? ms(spreadAt + entry.second * SPREAD_STEP_MS - 50) : 0);
    }

    // The set condenses into one DFA state: new ones pop in, known ones flash.
    const int target = d.toState;
    const QVector3D targetAt = primary->nodePosition(target);
    if (animate) {
        for (int s : d.closureSet)
            list.push_back(arcParticle(secondary->nodePosition(s), targetAt, ms(condenseAt), ms(750),
                                       Tone::Active));
        particles->launch(list);
        if (d.createdState)
            primary->appear(target, ms(landAt - 150));
        else
            primary->flash(target, Tone::Active, ms(landAt));
    }
    primary->setTone(target, Tone::Active, animate ? ms(landAt) : 0);

    if (!start && d.fromState >= 0) {
        const Transition dfaArrow{d.fromState, d.symbol, target};
        // A new arrow (none between these two states in the previous step) draws in; an
        // existing one ("a" becoming "a, b") only lights up.
        bool existed = false;
        const std::ptrdiff_t index = &step - result.steps.data();
        if (index > 0) {
            for (const Transition& t : result.steps[size_t(index) - 1].snapshot.transitions)
                existed = existed || (t.from == d.fromState && t.to == target);
        }
        if (animate && !existed)
            primary->drawEdge(dfaArrow, ms(landAt));
        primary->setEdgeTone(dfaArrow, Tone::Symbol, animate ? ms(landAt) : 0);
    }
    if (animate)
        finishAfter(landAt + 900);
}

// ---- minimisation -------------------------------------------------------------------------

void StepAnimator::mooreGroups(const std::vector<int>& groupOf)
{
    const int count = countGroups(groupOf);
    for (size_t s = 0; s < groupOf.size(); ++s) {
        primary->setGroup(int(s), groupOf[s]);
        primary->setOffset(int(s), groupOffset(groupOf[s], count));
    }
}

void StepAnimator::moore(int index, bool animate)
{
    const AlgorithmStep& step = result.steps[index];
    const StepDetail& d = step.detail;
    clearFocus();

    switch (d.kind) {
    case StepKind::MooreDeadState:
        primary->setTone(d.deadState, Tone::Reject);
        setFocus(primary, {d.deadState});
        if (animate) {
            primary->appear(d.deadState, 0);
            for (const Transition& t : step.snapshot.transitions) {
                if (t.to == d.deadState)
                    primary->drawEdge(t, ms(500));
            }
            finishAfter(1500);
        }
        return;
    case StepKind::MooreRound:
    case StepKind::MooreStable:
        if (d.kind == StepKind::MooreRound && d.round > 0 && !d.splits.empty()) {
            const GroupSplit& split = d.splits.front();
            setFocus(primary, split.group);
            if (!animate) {
                mooreGroups(step.groupOf);
                primary->setTone(split.witnessA, Tone::Symbol);
                primary->setTone(split.witnessB, Tone::Symbol);
                return;
            }
            // Start from the old partition, show the two states that differ, then split.
            primary->setAnimate(false);
            mooreGroups(d.previousGroupOf);
            primary->setAnimate(true);
            primary->setTone(split.witnessA, Tone::Symbol, ms(100));
            primary->setTone(split.witnessB, Tone::Symbol, ms(100));
            for (const Transition& t : step.snapshot.transitions) {
                if ((t.from == split.witnessA || t.from == split.witnessB) && t.symbol == split.symbol)
                    primary->setEdgeTone(t, Tone::Symbol, ms(300), true);
            }
            const std::vector<int> groupOf = step.groupOf;
            later(1300, [this, groupOf] { mooreGroups(groupOf); });
            finishAfter(2400);
            return;
        }
        mooreGroups(step.groupOf);
        if (animate) {
            int delay = 0;
            for (size_t s = 0; s < step.groupOf.size(); ++s) {
                primary->flash(int(s), Tone::Active, ms(delay));
                delay += 90;
            }
            finishAfter(std::max(1300, delay + 800));
        }
        return;
    case StepKind::MooreResult:
        for (int id : d.mergedInto)
            primary->setTone(id, Tone::Accept);
        if (animate)
            finishAfter(900);
        return;
    default:   // unreachable states removed
        if (animate) {
            int delay = 0;
            for (const State& state : step.snapshot.states) {
                primary->flash(state.id, Tone::Active, ms(delay));
                delay += 90;
            }
            finishAfter(std::max(1000, delay + 700));
        }
        return;
    }
}

// The result: the equivalent states slide together, then the minimal DFA replaces the
// picture and each merged state pops in.
void StepAnimator::mooreMerge(int index)
{
    const AlgorithmStep& step = result.steps[index];
    const AlgorithmStep& before = result.steps[index - 1];
    primary->setAnimate(false);
    primary->showAutomaton(before.snapshot);
    primary->clearEffects();
    mooreGroups(before.groupOf);
    primary->setAnimate(true);

    std::vector<int> focus;
    for (const std::vector<int>& group : step.detail.mergedGroups) {
        QVector3D centre;
        for (int s : group)
            centre += primary->nodePosition(s);
        centre /= float(group.size());
        for (int s : group) {
            primary->setOffset(s, centre - primary->nodePosition(s));
            primary->setTone(s, Tone::Accept, ms(200));
            focus.push_back(s);
        }
    }
    setFocus(primary, focus);

    const StepDetail detail = step.detail;
    const Automaton minimal = result.automaton;
    later(1300, [this, detail, minimal] {
        primary->showAutomaton(minimal);
        primary->clearEffects();
        for (int id : detail.mergedInto) {
            primary->appear(id, 0);
            primary->setTone(id, Tone::Accept);
            primary->flash(id, Tone::Accept, ms(250));
        }
        setFocus(primary, detail.mergedInto);
        emit boundsChanged();
    });
    finishAfter(2500);
}
