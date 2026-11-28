// OutputCompare.h
// The small text helpers of the run feature, kept free of processes so they are easy to test:
// comparing what two programs printed, finding the line an error message points at, and the
// class name a Java file must be saved under.
#pragma once

#include <QString>
#include <QStringList>

// The lines of a program's output as they are compared: CRLF and CR become LF, the trailing
// whitespace of every line is dropped, and so are the empty lines at the end.
QStringList comparableLines(const QString& output);

struct OutputComparison {
    bool match = false;
    int firstDifference = -1;   // 0-based line index, -1 when the outputs match
    QStringList left;           // comparableLines() of each side
    QStringList right;
};

OutputComparison compareOutputs(const QString& left, const QString& right);

// A position in a compiler or runtime message, e.g.
//   main.cpp:12:5: error: ...             (g++)
//   Main.java:12: error: ...               (javac)
//   at Main.main(Main.java:12)             (a Java stack trace)
//   Program.cs(12,5): error CS0103: ...    (dotnet build)
//   File "main.py", line 12, in <module>   (Python)
struct ErrorLocation {
    QString file;
    int line = 0;      // 1-based
    int column = 0;    // 1-based, 0 when the message has none
};

// True when `messageLine` names a source file of one of the four languages and a line in it.
bool parseErrorLocation(const QString& messageLine, ErrorLocation& location);

// The class a Java program must be saved under: the public class if there is one (javac needs
// "public class X" in X.java), otherwise the first class, otherwise "Main".
QString javaMainClass(const QString& code);
