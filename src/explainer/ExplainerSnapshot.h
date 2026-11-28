// ExplainerSnapshot.h
// Renders the 3D explainer scene of one regular expression to a PNG, without opening the app:
//   CompilerStudio.exe --explainer-snapshot "(a|b)*abb" nfa|dfa|min out.png [WIDTHxHEIGHT]
// Used to check the scene and to make report screenshots.
#pragma once

#include <QStringList>

// Returns -1 when the arguments do not ask for a snapshot; otherwise the process exit code.
int runExplainerSnapshot(const QStringList& arguments);
