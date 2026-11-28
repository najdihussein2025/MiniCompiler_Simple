// main.cpp
// Starts CompilerStudio: builds the compiler (which fills the automaton store with the four
// lexer DFAs), then opens the main window.

#include "../core/Compiler.h"
#include "MainWindow.h"
#include "Theme.h"

#include <QApplication>

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("Compiler Studio");
    Theme::apply(app);

    // Built before the window and destroyed after it: every page keeps a reference to it.
    Compiler compiler;
    MainWindow window(compiler);
    window.show();
    return app.exec();
}
