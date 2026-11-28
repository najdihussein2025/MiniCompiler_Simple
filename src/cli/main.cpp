// minicc: the compiler on the command line.
//
//   minicc --translate <file> --from X --to Y              print the translated program
//   minicc --run <file> --lang cpp|java|cs|py [--stdin F]  compile and run a program
//   minicc --translate-run <file> --from X --to Y [--stdin F]
//          translate, run both programs, compare what they print
//
// --from / --lang default to the file's extension. Without --stdin, a file next to the program
// with the same name and the extension .stdin is used when there is one (05_input.stdin).
// --timeout S sets how long a program may run (default: the value saved in the GUI's Settings,
// 10 s). The toolchain paths saved in the GUI's Settings are used too.
//
// Exit codes: --run returns the program's exit code (3 when it could not be compiled or run);
// --translate-run returns 0 when the outputs match, 1 when they differ, 3 when a program could
// not be compiled or run; 2 means a usage, file or translation error.

#include "core/Compiler.h"
#include "runner/CodeRunner.h"
#include "runner/OutputCompare.h"
#include "runner/Toolchain.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <cstdio>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

const int EXIT_DIFFER = 1;
const int EXIT_USAGE = 2;
const int EXIT_NOT_RUN = 3;

void print(FILE* stream, const QString& text)
{
    const QByteArray bytes = text.toUtf8();
    std::fwrite(bytes.constData(), 1, size_t(bytes.size()), stream);
}

void out(const QString& text) { print(stdout, text); }
void err(const QString& text) { print(stderr, text); }

void usage()
{
    err("usage:\n"
        "  minicc --translate <file> [--from X] --to Y\n"
        "  minicc --run <file> [--lang X] [--stdin FILE] [--timeout S]\n"
        "  minicc --translate-run <file> [--from X] --to Y [--stdin FILE] [--timeout S]\n"
        "languages: cpp, java, cs, py\n");
}

bool readText(const QString& path, QString& text)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    text = QString::fromUtf8(file.readAll());
    return true;
}

// The language named by an option, or by the file's extension when the option is absent.
bool pickLanguage(const QString& name, const QString& file, Language& language)
{
    QString key = name;
    if (key.isEmpty())
        key = QFileInfo(file).suffix();
    return languageFromName(key.toStdString(), language);
}

QString headerOf(const QString& role, const RunResult& run)
{
    QString text = QString("== %1 (%2) · %3").arg(role, QString::fromStdString(targetName(run.language)),
                                                   runStatusText(run.status));
    if (run.ran())
        text += QString(" · exit %1 · %2 ms").arg(run.exitCode).arg(run.runMs);
    return text + " ==\n";
}

void printRun(const QString& role, const RunResult& run)
{
    out(headerOf(role, run));
    if (run.status == RunStatus::CompileError) {
        out("-- Compile error --\n" + run.compileOutput + "\n");
        return;
    }
    if (!run.ran() && run.stdoutText.isEmpty()) {
        out(run.message + "\n");
        return;
    }
    out(run.stdoutText);
    if (!run.stdoutText.isEmpty() && !run.stdoutText.endsWith('\n'))
        out("\n");
    if (!run.stderrText.isEmpty())
        out("-- stderr --\n" + run.stderrText + (run.stderrText.endsWith('\n') ? "" : "\n"));
    if (!run.ran())
        out(run.message + "\n");
}

}   // namespace

int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);   // the outputs are UTF-8; without this a console shows mojibake
#endif
    QCoreApplication app(argc, argv);
    // The same names as the GUI, so the toolchain paths saved in its Settings apply here too.
    QCoreApplication::setOrganizationName("CompilerStudio");
    QCoreApplication::setApplicationName("Compiler Studio");

    QString mode, file, lang, from, to, stdinFile;
    int timeoutSeconds = 0;
    const QStringList args = QCoreApplication::arguments();
    for (int i = 1; i < args.size(); ++i) {
        const QString& arg = args.at(i);
        auto value = [&](QString& target) {
            if (i + 1 >= args.size())
                return false;
            target = args.at(++i);
            return true;
        };
        bool ok = true;
        if (arg == "--run" || arg == "--translate-run" || arg == "--translate") {
            mode = arg.mid(2);
            ok = value(file);
        } else if (arg == "--lang") {
            ok = value(lang);
        } else if (arg == "--from") {
            ok = value(from);
        } else if (arg == "--to") {
            ok = value(to);
        } else if (arg == "--stdin") {
            ok = value(stdinFile);
        } else if (arg == "--timeout") {
            QString text;
            ok = value(text);
            timeoutSeconds = text.toInt();
            ok = ok && timeoutSeconds > 0;
        } else if (arg == "-h" || arg == "--help") {
            usage();
            return 0;
        } else {
            ok = false;
        }
        if (!ok) {
            err("minicc: bad argument: " + arg + "\n");
            usage();
            return EXIT_USAGE;
        }
    }
    if (mode.isEmpty()) {
        usage();
        return EXIT_USAGE;
    }

    QString source;
    if (!readText(file, source)) {
        err("minicc: cannot read " + file + "\n");
        return EXIT_USAGE;
    }

    Language sourceLanguage = Language::Cpp;
    if (!pickLanguage(mode == "run" ? lang : from, file, sourceLanguage)) {
        err("minicc: unknown source language (use --" + QString(mode == "run" ? "lang" : "from") +
            " cpp|java|cs|py)\n");
        return EXIT_USAGE;
    }

    // Translation, for --translate and --translate-run.
    QString translated;
    Language targetLanguage = Language::Java;
    if (mode != "run") {
        if (!languageFromName(to.toStdString(), targetLanguage) || targetLanguage == sourceLanguage) {
            err("minicc: --to must name another language: cpp, java, cs or py\n");
            return EXIT_USAGE;
        }
        Compiler compiler;
        const CompileResult compiled =
            compiler.compile(source.toStdString(), sourceLanguage, targetLanguage);
        for (const Diagnostic& diagnostic : compiled.diagnostics) {
            err(QString("%1:%2: %3 %4: %5\n")
                    .arg(file)
                    .arg(diagnostic.line)
                    .arg(QString::fromStdString(stageToString(diagnostic.stage)),
                         QString::fromStdString(severityToString(diagnostic.severity)).toLower(),
                         QString::fromStdString(diagnostic.message)));
        }
        if (!compiled.success) {
            err("minicc: translation failed\n");
            return EXIT_USAGE;
        }
        translated = QString::fromStdString(compiled.generatedCode);
        if (mode == "translate") {
            out(translated);
            return 0;
        }
    }

    // Input: --stdin, or <name>.stdin next to the program.
    QString input;
    if (stdinFile.isEmpty()) {
        const QFileInfo info(file);
        const QString sibling = info.dir().filePath(info.completeBaseName() + ".stdin");
        if (QFileInfo::exists(sibling))
            stdinFile = sibling;
    }
    if (!stdinFile.isEmpty() && !readText(stdinFile, input)) {
        err("minicc: cannot read " + stdinFile + "\n");
        return EXIT_USAGE;
    }

    const ToolOverrides overrides = loadToolOverrides();
    CodeRunner runner;
    runner.setToolchain(detectToolchain(overrides));

    RunRequest request;
    request.stdinText = input;
    request.timeoutMs = 1000 * (timeoutSeconds > 0 ? timeoutSeconds : overrides.timeoutSeconds);

    request.language = sourceLanguage;
    request.code = source;
    const RunResult sourceRun = runner.runAndWait(request);

    if (mode == "run") {
        printRun("Program", sourceRun);
        std::fflush(stdout);
        return sourceRun.ran() ? sourceRun.exitCode : EXIT_NOT_RUN;
    }

    request.language = targetLanguage;
    request.code = translated;
    const RunResult translatedRun = runner.runAndWait(request);

    printRun("Source", sourceRun);
    printRun("Translated", translatedRun);
    if (!sourceRun.ran() || !translatedRun.ran()) {
        out("Outputs not compared: a program did not run to its end.\n");
        return EXIT_NOT_RUN;
    }
    const OutputComparison comparison = compareOutputs(sourceRun.stdoutText, translatedRun.stdoutText);
    if (sourceRun.exitCode != translatedRun.exitCode)
        out(QString("note: exit codes differ (%1 and %2)\n").arg(sourceRun.exitCode).arg(translatedRun.exitCode));
    if (comparison.match) {
        out(QString("Outputs match ✓ (%1 lines)\n").arg(comparison.left.size()));
        return 0;
    }
    const int line = comparison.firstDifference;
    auto lineText = [line](const QStringList& lines) {
        return line < lines.size() ? "\"" + lines.at(line) + "\"" : QString("<no line>");
    };
    out(QString("Outputs differ at line %1\n  source:     %2\n  translated: %3\n")
            .arg(line + 1)
            .arg(lineText(comparison.left), lineText(comparison.right)));
    return EXIT_DIFFER;
}
