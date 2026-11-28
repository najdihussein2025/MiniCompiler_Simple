// MainWindow.cpp
// Creates the two pages and keeps the automaton lists in sync when the store changes.
#include "MainWindow.h"

#include "AutomataLabPage.h"
#include "CompilerPage.h"

#include <QTabWidget>

MainWindow::MainWindow(Compiler& compiler, QWidget* parent)
    : QMainWindow(parent)
{
    setWindowTitle("Compiler Studio — Theory of Computation");
    resize(1400, 880);

    compilerPage = new CompilerPage(compiler, this);
    labPage = new AutomataLabPage(compiler, this);

    auto* pages = new QTabWidget(this);
    pages->setDocumentMode(true);
    pages->addTab(compilerPage, tr("Compiler"));
    pages->addTab(labPage, tr("Automata Lab"));
    setCentralWidget(pages);

    // A DFA saved in the Automata Lab appears in the store and in the lexer choice.
    connect(labPage, &AutomataLabPage::automatonSaved, compilerPage,
            &CompilerPage::refreshLexerChoices);
}
