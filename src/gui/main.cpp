// main.cpp
// Starts CompilerStudio: builds the compiler (which fills the automaton store with the four
// lexer DFAs), then opens the main window.

#include "../core/Compiler.h"
#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>

#ifdef HAS_3D_EXPLAINER
#include "../explainer/ExplainerSnapshot.h"
#endif

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("Compiler Studio");
    // QSettings key: the Run settings (toolchain paths, timeout), shared with minicc.
    QApplication::setOrganizationName("CompilerStudio");
    Theme::apply(app);
#ifdef HAS_3D_EXPLAINER
    if (const int code = runExplainerSnapshot(QApplication::arguments()); code >= 0)
        return code;   // --explainer-snapshot: render the 3D scene to a PNG and quit
#endif

    // Built before the window and destroyed after it: every page keeps a reference to it.
    Compiler compiler;
    MainWindow window(compiler);
    window.show();
    return app.exec();
}
