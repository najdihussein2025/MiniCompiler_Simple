// Toolchain.cpp
#include "Toolchain.h"

#include <QDir>
#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QRegularExpression>
#include <QSettings>
#include <QStandardPaths>

namespace {

const int PROBE_TIMEOUT_MS = 15000;

struct Probe {
    bool ok = false;
    QString output;   // stdout and stderr together, trimmed
};

// Starts `program args` and waits for it. Only used for the short --version probes.
Probe probe(const QString& program, const QStringList& args)
{
    QProcess process;
    process.setProcessChannelMode(QProcess::MergedChannels);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert("DOTNET_CLI_TELEMETRY_OPTOUT", "1");
    env.insert("DOTNET_NOLOGO", "1");
    process.setProcessEnvironment(env);
    process.start(program, args);
    Probe result;
    if (!process.waitForStarted(PROBE_TIMEOUT_MS))
        return result;
    if (!process.waitForFinished(PROBE_TIMEOUT_MS)) {
        process.kill();
        process.waitForFinished(1000);
        return result;
    }
    result.ok = process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
    result.output = QString::fromLocal8Bit(process.readAll()).trimmed();
    return result;
}

QString firstLine(const QString& text)
{
    return text.section('\n', 0, 0).trimmed();
}

// The path with symbolic links resolved.
QString canonical(const QString& path)
{
    const QString resolved = QFileInfo(path).canonicalFilePath();
    return QDir::toNativeSeparators(resolved.isEmpty() ? path : resolved);
}

QString exeName(const QString& name)
{
#ifdef Q_OS_WIN
    return name + ".exe";
#else
    return name;
#endif
}

// Folders matching `pattern` under `root`, newest name first, each followed by `sub`.
QStringList globDirs(const QString& root, const QString& pattern, const QString& sub = QString())
{
    QStringList dirs;
    const QDir dir(root);
    if (!dir.exists())
        return dirs;
    const QStringList names = dir.entryList({pattern}, QDir::Dirs | QDir::NoDotAndDotDot,
                                            QDir::Name | QDir::Reversed);
    for (const QString& name : names)
        dirs << QDir(dir.filePath(name)).filePath(sub);
    return dirs;
}

// PATH first, then the extra folders, without duplicates. Paths that do not exist are dropped.
QStringList candidates(const QString& name, const QStringList& extraDirs)
{
    QStringList found;
    auto add = [&](const QString& path) {
        if (path.isEmpty() || !QFileInfo(path).isFile())
            return;
        const QString clean = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
        if (!found.contains(clean, Qt::CaseInsensitive))
            found << clean;
    };
    add(QStandardPaths::findExecutable(name));
    for (const QString& dir : extraDirs)
        add(QDir(dir).filePath(exeName(name)));
    return found;
}

QString env(const char* name)
{
    return QProcessEnvironment::systemEnvironment().value(name);
}

QStringList gxxDirs()
{
    QStringList dirs;
#ifdef Q_OS_WIN
    for (const QString& qt : {QString("C:/Qt/Tools"), env("USERPROFILE") + "/Qt/Tools", QString("D:/Qt/Tools")})
        dirs << globDirs(qt, "mingw*", "bin");
    dirs << "C:/msys64/ucrt64/bin" << "C:/msys64/mingw64/bin" << "C:/msys64/clang64/bin"
         << "C:/mingw64/bin" << "C:/MinGW/bin" << "C:/TDM-GCC-64/bin"
         << "C:/ProgramData/mingw64/mingw64/bin";
#endif
    return dirs;
}

QStringList jdkDirs()
{
    QStringList dirs;
    if (!env("JAVA_HOME").isEmpty())
        dirs << env("JAVA_HOME") + "/bin";
#ifdef Q_OS_WIN
    for (const QString& vendor : {QString("Java"), QString("Eclipse Adoptium"), QString("Microsoft"),
                                  QString("Zulu"), QString("Amazon Corretto"), QString("BellSoft")})
        dirs << globDirs("C:/Program Files/" + vendor, "*jdk*", "bin")
             << globDirs("C:/Program Files/" + vendor, "zulu*", "bin");
#endif
    return dirs;
}

QStringList dotnetDirs()
{
    QStringList dirs;
    if (!env("DOTNET_ROOT").isEmpty())
        dirs << env("DOTNET_ROOT");
#ifdef Q_OS_WIN
    dirs << "C:/Program Files/dotnet" << env("USERPROFILE") + "/.dotnet";
#else
    dirs << QDir::homePath() + "/.dotnet" << "/usr/share/dotnet" << "/usr/local/share/dotnet";
#endif
    return dirs;
}

QStringList pythonDirs()
{
    QStringList dirs;
#ifdef Q_OS_WIN
    dirs << globDirs(env("LOCALAPPDATA") + "/Programs/Python", "Python3*")
         << globDirs("C:/Program Files", "Python3*") << globDirs("C:/", "Python3*")
         << env("USERPROFILE") + "/anaconda3" << env("USERPROFILE") + "/miniconda3";
#endif
    return dirs;
}

// The first candidate whose probe succeeds. `versionArgs` is how to ask its version.
Tool firstWorking(const QStringList& paths, const QStringList& versionArgs)
{
    for (const QString& path : paths) {
        const Probe result = probe(path, versionArgs);
        if (result.ok)
            return {canonical(path), firstLine(result.output), QString()};
    }
    return {};
}

// A path typed in Settings: used as it is when it works, otherwise reported as the problem.
bool useOverride(const QString& path, const QStringList& versionArgs, Tool& tool)
{
    if (path.trimmed().isEmpty())
        return false;
    const Probe result = probe(path.trimmed(), versionArgs);
    if (result.ok)
        tool = {canonical(path.trimmed()), firstLine(result.output), QString()};
    else
        tool.problem = QObject::tr("The path set in Settings does not work: %1").arg(path);
    return true;
}

Tool findGxx(const ToolOverrides& overrides)
{
    Tool tool;
    if (useOverride(overrides.gxx, {"--version"}, tool))
        return tool;
    return firstWorking(candidates("g++", gxxDirs()), {"--version"});
}

Tool findJavac(const ToolOverrides& overrides)
{
    Tool tool;
    if (useOverride(overrides.javac, {"-version"}, tool))
        return tool;
    return firstWorking(candidates("javac", jdkDirs()), {"-version"});
}

// The java next to javac comes first: a JRE 8 earlier on the PATH could not run classes
// compiled by a newer javac.
Tool findJava(const ToolOverrides& overrides, const Tool& javac)
{
    Tool tool;
    if (useOverride(overrides.java, {"-version"}, tool))
        return tool;
    QStringList paths;
    if (javac.found()) {
        const QString sibling = QFileInfo(javac.program).dir().filePath(exeName("java"));
        if (QFileInfo(sibling).isFile())
            paths << sibling;
    }
    paths << candidates("java", jdkDirs());
    return firstWorking(paths, {"-version"});
}

// The JDK a java executable belongs to, from its java.home property. Oracle's installer puts
// small forwarding launchers in "Common Files\Oracle\Java\javapath" on the PATH; they start the
// real java.exe as a child process, so the runner uses the real one (a timeout must be able to
// kill the program, not only the launcher).
QString javaHome(const QString& java)
{
    const Probe result = probe(java, {"-XshowSettings:properties", "-version"});
    static const QRegularExpression home(R"re(^\s*java\.home\s*=\s*(.+?)\s*$)re",
                                         QRegularExpression::MultilineOption);
    const QRegularExpressionMatch match = home.match(result.output);
    return match.hasMatch() ? match.captured(1) : QString();
}

// Replaces java (and javac, unless Settings name it) by the executables of the JDK they belong to.
void useRealJdk(Tool& javac, Tool& java, const ToolOverrides& overrides)
{
    if (!java.found())
        return;
    const QString home = javaHome(java.program);
    if (home.isEmpty())
        return;
    const QString realJava = QDir(home).filePath("bin/" + exeName("java"));
    if (QFileInfo(realJava).isFile())
        java.program = canonical(realJava);
    const QString realJavac = QDir(home).filePath("bin/" + exeName("javac"));
    if (overrides.javac.trimmed().isEmpty() && QFileInfo(realJavac).isFile())
        javac.program = canonical(realJavac);
}

// `dotnet --version` fails when only the runtime is installed, which is what we want: building
// Program.cs needs the SDK.
Tool findDotnet(const ToolOverrides& overrides)
{
    Tool tool;
    if (useOverride(overrides.dotnet, {"--version"}, tool))
        return tool;
    return firstWorking(candidates("dotnet", dotnetDirs()), {"--version"});
}

// python, python3, or the py launcher. Each is asked for sys.executable, so the runner always
// starts the real interpreter (killing py.exe on a timeout could leave its child running).
Tool findPython(const ToolOverrides& overrides)
{
    const QStringList ask = {"-c", "import sys; assert sys.version_info[0] >= 3; "
                                   "print(sys.executable); print(sys.version.split()[0])"};
    auto tryPython = [&](const QString& program, const QStringList& prefix) -> Tool {
        if (program.contains("WindowsApps", Qt::CaseInsensitive))
            return {};   // the Microsoft Store stub opens the Store instead of running code
        const Probe result = probe(program, prefix + ask);
        if (!result.ok)
            return {};
        const QStringList lines = result.output.split('\n');
        const QString executable = lines.value(0).trimmed();
        if (executable.isEmpty() || !QFileInfo(executable).isFile())
            return {};
        return {canonical(executable), "Python " + lines.value(1).trimmed(), QString()};
    };

    if (!overrides.python.trimmed().isEmpty()) {
        const QString path = overrides.python.trimmed();
        const bool launcher = QFileInfo(path).baseName().compare("py", Qt::CaseInsensitive) == 0;
        Tool tool = tryPython(path, launcher ? QStringList{"-3"} : QStringList{});
        if (!tool.found())
            tool.problem = QObject::tr("The path set in Settings does not work: %1").arg(path);
        return tool;
    }
    QStringList paths = candidates("python", pythonDirs());
    paths << candidates("python3", {});
    for (const QString& path : paths) {
        Tool tool = tryPython(path, {});
        if (tool.found())
            return tool;
    }
    // Windows: the py launcher, when python itself is not on the PATH.
    const QStringList launchers = candidates("py", {"C:/Windows"});
    for (const QString& launcher : launchers) {
        Tool tool = tryPython(launcher, {"-3"});
        if (tool.found())
            return tool;
    }
    return {};
}

}   // namespace

ToolOverrides loadToolOverrides()
{
    QSettings settings;
    ToolOverrides overrides;
    overrides.gxx = settings.value("toolchain/gxx").toString();
    overrides.javac = settings.value("toolchain/javac").toString();
    overrides.java = settings.value("toolchain/java").toString();
    overrides.dotnet = settings.value("toolchain/dotnet").toString();
    overrides.python = settings.value("toolchain/python").toString();
    overrides.timeoutSeconds = qBound(1, settings.value("run/timeoutSeconds", 10).toInt(), 600);
    return overrides;
}

void saveToolOverrides(const ToolOverrides& overrides)
{
    QSettings settings;
    settings.setValue("toolchain/gxx", overrides.gxx.trimmed());
    settings.setValue("toolchain/javac", overrides.javac.trimmed());
    settings.setValue("toolchain/java", overrides.java.trimmed());
    settings.setValue("toolchain/dotnet", overrides.dotnet.trimmed());
    settings.setValue("toolchain/python", overrides.python.trimmed());
    settings.setValue("run/timeoutSeconds", overrides.timeoutSeconds);
}

bool Toolchain::available(Language language) const
{
    switch (language) {
    case Language::Cpp:    return gxx.found();
    case Language::Java:   return javac.found() && java.found();
    case Language::CSharp: return dotnet.found() && !dotnetFramework.isEmpty();
    case Language::Python: return python.found();
    }
    return false;
}

QString Toolchain::describe(Language language) const
{
    if (!detected)
        return QObject::tr("Looking for the %1 toolchain…").arg(toolchainLabel(language));
    auto line = [](const QString& name, const Tool& tool) {
        if (tool.found())
            return QString("%1: %2  (%3)").arg(name, tool.program, tool.version);
        return QString("%1: %2").arg(name, tool.problem.isEmpty() ? QObject::tr("not found")
                                                                  : tool.problem);
    };
    QStringList lines;
    switch (language) {
    case Language::Cpp:    lines << line("g++", gxx); break;
    case Language::Java:   lines << line("javac", javac) << line("java", java); break;
    case Language::CSharp: lines << line("dotnet", dotnet); break;
    case Language::Python: lines << line("python", python); break;
    }
    if (!available(language))
        lines << QString() << installHint(language);
    return lines.join('\n');
}

QString toolchainLabel(Language language)
{
    switch (language) {
    case Language::Cpp:    return "g++";
    case Language::Java:   return "Java";
    case Language::CSharp: return ".NET";
    case Language::Python: return "Python";
    }
    return "?";
}

QString installHint(Language language)
{
    switch (language) {
    case Language::Cpp:
        return QObject::tr("Install a g++ (MinGW-w64, e.g. the one in Qt's Tools folder or "
                           "MSYS2), or set its path in Settings.");
    case Language::Java:
        return QObject::tr("Install a JDK 17 or newer (javac and java, e.g. Eclipse Temurin), "
                           "or set their paths in Settings.");
    case Language::CSharp:
        return QObject::tr("Install the .NET SDK 6 or newer (not only the runtime), or set the "
                           "path of dotnet in Settings.");
    case Language::Python:
        return QObject::tr("Install Python 3 from python.org (the Store stub does not work), "
                           "or set its path in Settings.");
    }
    return QString();
}

Toolchain detectToolchain(const ToolOverrides& overrides)
{
    Toolchain toolchain;
    toolchain.gxx = findGxx(overrides);
    toolchain.javac = findJavac(overrides);
    toolchain.java = findJava(overrides, toolchain.javac);
    useRealJdk(toolchain.javac, toolchain.java, overrides);
    toolchain.dotnet = findDotnet(overrides);
    toolchain.python = findPython(overrides);

    // "10.0.300" → "net10.0": the project in the .NET cache targets the newest SDK.
    if (toolchain.dotnet.found()) {
        const int major = toolchain.dotnet.version.section('.', 0, 0).toInt();
        if (major >= 5)
            toolchain.dotnetFramework = QString("net%1.0").arg(major);
        else
            toolchain.dotnet.problem = QObject::tr("dotnet %1 is too old").arg(toolchain.dotnet.version);
    }
    toolchain.detected = true;
    return toolchain;
}
