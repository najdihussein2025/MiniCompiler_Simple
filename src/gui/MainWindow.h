// MainWindow.h
// The application window. It has two pages:
//   - Compiler: the translation pipeline and every result the brief asks to display
//     (brief 4.2, 4.3, 4.4 and 4.5),
//   - Automata Lab: regular expression → ε-NFA → DFA → minimal DFA, replayed step by step.
#pragma once

#include <QMainWindow>

class AutomataLabPage;
class Compiler;
class CompilerPage;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    // The compiler is owned by main(), so it is still alive while the pages are destroyed.
    explicit MainWindow(Compiler& compiler, QWidget* parent = nullptr);

private:
    CompilerPage* compilerPage = nullptr;
    AutomataLabPage* labPage = nullptr;
};
