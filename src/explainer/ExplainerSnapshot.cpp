// ExplainerSnapshot.cpp
#include "ExplainerSnapshot.h"

#include "Explainer3DView.h"
#include "ExplainerController.h"

#include "../core/automata/DfaMinimizer.h"
#include "../core/automata/ExplanationBuilder.h"
#include "../core/automata/NfaToDfa.h"
#include "../core/automata/RegexToNfa.h"

#include <QApplication>
#include <QImage>
#include <QTimer>
#include <cstdio>
#include <memory>
#include <map>
#include <queue>

namespace {

// The path the Automata Lab replays for a word (the same search as SimulationPanel): an
// accepting path if there is one, else the one that reads the most characters.
std::vector<TraceMove> replayPath(const Automaton& automaton, const std::string& word)
{
    using Config = std::pair<int, int>;
    std::map<Config, std::pair<Config, TraceMove>> cameFrom;
    std::queue<Config> queue;
    const Config start{automaton.startState, 0};
    cameFrom[start] = {start, TraceMove()};
    queue.push(start);
    Config best = start;
    Config goal{-1, -1};
    while (!queue.empty() && goal.first < 0) {
        const Config here = queue.front();
        queue.pop();
        if (here.second > best.second)
            best = here;
        if (here.second == int(word.size()) && automaton.states[here.first].isAccepting) {
            goal = here;
            break;
        }
        for (const Transition& t : automaton.transitionsFrom(here.first)) {
            Config next;
            if (t.symbol == EPSILON)
                next = {t.to, here.second};
            else if (here.second < int(word.size()) && symbolMatches(t.symbol, word[here.second]))
                next = {t.to, here.second + 1};
            else
                continue;
            if (cameFrom.count(next))
                continue;
            cameFrom[next] = {here, TraceMove{t.from, t.symbol, t.to}};
            queue.push(next);
        }
    }
    std::vector<TraceMove> path;
    for (Config at = goal.first >= 0 ? goal : best; at != start; at = cameFrom[at].first)
        path.insert(path.begin(), cameFrom[at].second);
    return path;
}

}   // namespace

int runExplainerSnapshot(const QStringList& arguments)
{
    const int at = int(arguments.indexOf("--explainer-snapshot"));
    if (at < 0)
        return -1;
    if (arguments.size() < at + 4) {
        std::fprintf(stderr, "usage: --explainer-snapshot REGEX nfa|dfa|min OUT.png [WIDTHxHEIGHT] "
                             "[step N [at MS]] [word W]\n");
        return 2;
    }
    const std::string regex = arguments[at + 1].toStdString();
    const QString stage = arguments[at + 2];
    const QString out = arguments[at + 3];
    QSize size(1280, 720);
    int stepIndex = -1;
    int atMs = 0;
    QString word;
    bool hasWord = false;
    for (int i = at + 4; i < arguments.size(); ++i) {
        const QString a = arguments[i];
        if (a == "step" && i + 1 < arguments.size()) {
            stepIndex = arguments[++i].toInt();
        } else if (a == "at" && i + 1 < arguments.size()) {
            atMs = arguments[++i].toInt();
        } else if (a == "word" && i + 1 < arguments.size()) {
            word = arguments[++i];
            hasWord = true;
        } else if (a.contains('x')) {
            const QStringList parts = a.split('x');
            if (parts.size() == 2)
                size = QSize(parts[0].toInt(), parts[1].toInt());
        }
    }

    const AlgorithmResult nfa = RegexToNfa::build(regex);
    if (!nfa.ok()) {
        std::fprintf(stderr, "invalid regex: %s\n", nfa.error.c_str());
        return 2;
    }
    const AlgorithmResult dfa = NfaToDfa::convert(nfa.automaton);
    const AlgorithmResult minimal = DfaMinimizer::minimize(dfa.automaton);
    const AlgorithmResult& shown = stage == "nfa" ? nfa : stage == "dfa" ? dfa : minimal;
    const Automaton& input = stage == "dfa" ? nfa.automaton : stage == "min" ? dfa.automaton : Automaton();
    const StepAnimator::Stage kind = stage == "nfa" ? StepAnimator::Stage::Nfa
                                     : stage == "dfa" ? StepAnimator::Stage::Dfa
                                                      : StepAnimator::Stage::Minimal;

    Explainer3DView view;
    if (!view.isReady()) {
        std::fprintf(stderr, "3D scene failed to load:\n%s\n", qPrintable(view.errorText()));
        return 3;
    }
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.resize(size);
    view.setIdleDrift(false);
    view.show();
    ExplainerController* controller = view.controller();
    controller->setVoiceOn(false);

    int code = 0;
    const auto grab = [&] {
        const QImage image = view.grabFramebuffer();
        if (image.isNull() || !image.save(out)) {
            std::fprintf(stderr, "could not render or save %s\n", qPrintable(out));
            code = 4;
        }
        QApplication::quit();
    };

    if (hasWord) {
        // Runs the whole word test (as the page does) and captures the verdict.
        controller->showAutomaton(shown.automaton);
        const std::string w = word.toStdString();
        const SimulationResult run = simulate(shown.automaton, w);
        const std::vector<TraceMove> path = replayPath(shown.automaton, w);
        auto shownMoves = std::make_shared<int>(0);
        QObject::connect(controller, &ExplainerController::beatFinished, controller, [=] {
            ++*shownMoves;
            controller->traceReached(*shownMoves);
        });
        QObject::connect(controller, &ExplainerController::traceFinished, controller,
                         [&] { QTimer::singleShot(atMs > 0 ? atMs : 300, &view, grab); });
        QTimer::singleShot(1200, &view, [=] {
            controller->startTrace(shown.automaton, word, path, run);
            controller->traceReached(0);
        });
    } else if (stepIndex >= 0) {
        controller->setStage(kind, shown, input);
        controller->setPlaying(atMs > 0);
        const int index = std::min(stepIndex, int(shown.steps.size()) - 1);
        QTimer::singleShot(1200, &view, [=, &shown] {
            controller->showStep(index, atMs > 0,
                                 QString::fromStdString(ExplanationBuilder::forStep(shown.steps[index], input)));
        });
        QTimer::singleShot(1200 + (atMs > 0 ? atMs : 600), &view, grab);
    } else {
        controller->showAutomaton(shown.automaton);
        // Long enough for the camera to settle (its moves take < 1 s).
        QTimer::singleShot(1600, &view, grab);
    }
    QApplication::exec();
    return code;
}
