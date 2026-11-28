// ExplainerSnapshot.cpp
#include "ExplainerSnapshot.h"

#include "Explainer3DView.h"

#include "../core/automata/DfaMinimizer.h"
#include "../core/automata/NfaToDfa.h"
#include "../core/automata/RegexToNfa.h"

#include <QApplication>
#include <QImage>
#include <QTimer>
#include <cstdio>

int runExplainerSnapshot(const QStringList& arguments)
{
    const int at = int(arguments.indexOf("--explainer-snapshot"));
    if (at < 0)
        return -1;
    if (arguments.size() < at + 4) {
        std::fprintf(stderr, "usage: --explainer-snapshot REGEX nfa|dfa|min OUT.png [WIDTHxHEIGHT]\n");
        return 2;
    }
    const std::string regex = arguments[at + 1].toStdString();
    const QString stage = arguments[at + 2];
    const QString out = arguments[at + 3];
    QSize size(1280, 720);
    if (arguments.size() > at + 4) {
        const QStringList parts = arguments[at + 4].split('x');
        if (parts.size() == 2)
            size = QSize(parts[0].toInt(), parts[1].toInt());
    }

    AlgorithmResult result = RegexToNfa::build(regex);
    if (result.ok() && stage != "nfa")
        result = NfaToDfa::convert(result.automaton);
    if (result.ok() && stage == "min")
        result = DfaMinimizer::minimize(result.automaton);
    if (!result.ok()) {
        std::fprintf(stderr, "invalid regex: %s\n", result.error.c_str());
        return 2;
    }

    Explainer3DView view;
    if (!view.isReady()) {
        std::fprintf(stderr, "3D scene failed to load:\n%s\n", qPrintable(view.errorText()));
        return 3;
    }
    view.setAttribute(Qt::WA_DontShowOnScreen);
    view.resize(size);
    view.setIdleDrift(false);
    view.show();
    view.showAutomaton(result.automaton);

    int code = 0;
    // Long enough for the camera to settle (its moves take < 1 s).
    QTimer::singleShot(1600, &view, [&] {
        const QImage image = view.grabFramebuffer();
        if (image.isNull() || !image.save(out)) {
            std::fprintf(stderr, "could not render or save %s\n", qPrintable(out));
            code = 4;
        }
        QApplication::quit();
    });
    QApplication::exec();
    return code;
}
