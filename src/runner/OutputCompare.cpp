// OutputCompare.cpp
#include "OutputCompare.h"

#include <QRegularExpression>

#include <algorithm>

QStringList comparableLines(const QString& output)
{
    QString text = output;
    text.replace("\r\n", "\n");
    text.replace('\r', '\n');
    QStringList lines = text.split('\n');
    for (QString& line : lines) {
        qsizetype end = line.size();
        while (end > 0 && line.at(end - 1).isSpace())
            --end;
        line.truncate(end);
    }
    while (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    return lines;
}

OutputComparison compareOutputs(const QString& left, const QString& right)
{
    OutputComparison comparison;
    comparison.left = comparableLines(left);
    comparison.right = comparableLines(right);
    const qsizetype count = std::max(comparison.left.size(), comparison.right.size());
    for (qsizetype i = 0; i < count; ++i) {
        // A missing line differs from every line, even an empty one.
        const bool bothHave = i < comparison.left.size() && i < comparison.right.size();
        if (!bothHave || comparison.left.at(i) != comparison.right.at(i)) {
            comparison.firstDifference = int(i);
            return comparison;
        }
    }
    comparison.match = true;
    return comparison;
}

bool parseErrorLocation(const QString& messageLine, ErrorLocation& location)
{
    // Python's traceback form first: its file name is quoted.
    static const QRegularExpression python(R"re(File "([^"]+\.py)", line (\d+))re");
    // file.ext:line[:column]  or  file.ext(line[,column])
    static const QRegularExpression compiler(
        R"re(([A-Za-z0-9_.\-]+\.(?:cpp|cc|cxx|hpp|h|java|cs|py))(?::(\d+)(?::(\d+))?|\((\d+)(?:,(\d+))?\)))re");

    QRegularExpressionMatch match = python.match(messageLine);
    if (match.hasMatch()) {
        location.file = match.captured(1).section('/', -1).section('\\', -1);
        location.line = match.captured(2).toInt();
        location.column = 0;
        return location.line > 0;
    }
    match = compiler.match(messageLine);
    if (!match.hasMatch())
        return false;
    location.file = match.captured(1);
    const bool parenthesised = !match.captured(4).isEmpty();
    location.line = match.captured(parenthesised ? 4 : 2).toInt();
    location.column = match.captured(parenthesised ? 5 : 3).toInt();
    return location.line > 0;
}

QString javaMainClass(const QString& code)
{
    // Comments and strings could mention "class": strip them first, roughly.
    QString text = code;
    static const QRegularExpression comments(R"(//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*")",
                                             QRegularExpression::DotMatchesEverythingOption);
    text.replace(comments, " ");

    static const QRegularExpression publicClass(
        R"(\bpublic\s+(?:(?:final|abstract|static|strictfp)\s+)*class\s+([A-Za-z_$][A-Za-z0-9_$]*))");
    QRegularExpressionMatch match = publicClass.match(text);
    if (match.hasMatch())
        return match.captured(1);
    static const QRegularExpression anyClass(R"(\bclass\s+([A-Za-z_$][A-Za-z0-9_$]*))");
    match = anyClass.match(text);
    return match.hasMatch() ? match.captured(1) : QStringLiteral("Main");
}
