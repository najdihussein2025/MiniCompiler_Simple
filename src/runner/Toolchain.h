// Toolchain.h
// Finds the real compilers and interpreters that run the programs of the four languages:
//   C++ → g++ · Java → javac + java · C# → the dotnet SDK · Python → python (or py -3).
// The search looks at the paths typed in Settings first, then the PATH, then (on Windows) the
// usual install folders. Each candidate is started once with --version, so a broken shim (the
// Microsoft Store "python" stub, a dotnet without an SDK) is not reported as installed.
#pragma once

#include "../core/Language.h"

#include <QString>
#include <QStringList>

// What the user typed in Settings. An empty path means "find it automatically".
struct ToolOverrides {
    QString gxx;
    QString javac;
    QString java;
    QString dotnet;
    QString python;
    int timeoutSeconds = 10;   // how long a program may run before it is killed
};

// Read and written with QSettings, so the GUI and minicc share them. QCoreApplication's
// organization and application names must be set before calling these.
ToolOverrides loadToolOverrides();
void saveToolOverrides(const ToolOverrides& overrides);

struct Tool {
    QString program;      // absolute path of the executable; empty when it was not found
    QString version;      // first line of its --version output
    QString problem;      // why it is missing, when the reason is known (bad Settings path, ...)
    bool found() const { return !program.isEmpty(); }
};

struct Toolchain {
    Tool gxx;
    Tool javac;
    Tool java;
    Tool dotnet;
    Tool python;
    QString dotnetFramework;   // the target framework of the newest SDK, e.g. "net10.0"
    bool detected = false;     // false until detectToolchain() has filled it

    // Every tool the language needs was found.
    bool available(Language language) const;
    // For a tooltip: the paths and versions used, or what to install.
    QString describe(Language language) const;
};

// "g++", "Java", ".NET", "Python": the short name in the toolchain status line.
QString toolchainLabel(Language language);

// What to install when the language cannot be run.
QString installHint(Language language);

// Blocking: starts each candidate with --version (up to a few seconds in total). The GUI calls
// it on a worker thread.
Toolchain detectToolchain(const ToolOverrides& overrides);
