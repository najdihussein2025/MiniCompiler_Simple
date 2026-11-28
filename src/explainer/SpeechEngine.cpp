// SpeechEngine.cpp
// The Windows voices (QTextToSpeech + SAPI) and the Piper voice (piper.exe -> WAV -> QSoundEffect).
// Both keep a generation counter: say() and stop() bump it, and every callback that belongs to
// an older sentence (a late state change, a killed process, a queued timer) is ignored, so
// finished() is emitted once per sentence and never for one that was stopped.
#include "SpeechEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSoundEffect>
#include <QStandardPaths>
#include <QTextToSpeech>
#include <QTimer>
#include <QUrl>
#include <QVoice>
#include <QtGlobal>

#include <algorithm>

namespace {

const int PIPER_TIMEOUT_MS = 20000;

// SAPI reports the end of a sentence through its state. If that report ever goes missing
// (a purged stream that never says "ended"), this generous watchdog still ends the sentence.
const int TTS_WATCHDOG_BASE_MS = 8000;
const int TTS_WATCHDOG_PER_CHAR_MS = 150;

// rate -1 / 0 / 1 -> piper --length_scale 1.6 / 1.0 / 0.6 (bigger = slower), linear in between.
double lengthScaleForRate(double rate)
{
    rate = std::clamp(rate, -1.0, 1.0);
    return rate >= 0.0 ? 1.0 - 0.4 * rate : 1.0 - 0.6 * rate;
}

}   // namespace

// ---------------------------------------------------------------- QtSpeechEngine

QtSpeechEngine::QtSpeechEngine(QObject* parent)
    : ISpeechEngine(parent),
      tts(new QTextToSpeech(QStringLiteral("sapi"), this)),
      watchdog(new QTimer(this))
{
    if (tts->state() == QTextToSpeech::Error)
        qWarning("QtSpeechEngine: the SAPI engine failed: %s", qPrintable(tts->errorString()));
    else if (tts->availableVoices().isEmpty())
        qWarning("QtSpeechEngine: SAPI reports no voices; the narration will be silent");

    connect(tts, &QTextToSpeech::stateChanged, this,
            [this](QTextToSpeech::State state) { onStateChanged(state); });

    watchdog->setSingleShot(true);
    connect(watchdog, &QTimer::timeout, this, [this]() {
        if (!speaking)
            return;
        qWarning("QtSpeechEngine: no end-of-sentence report from SAPI, moving on");
        speaking = false;
        silence();
        emit finished();
    });
}

QString QtSpeechEngine::name() const
{
    return tr("Windows voices");
}

QStringList QtSpeechEngine::voices() const
{
    QStringList names;
    for (const QVoice& voice : tts->availableVoices())
        names << voice.name();
    return names;
}

void QtSpeechEngine::setVoice(const QString& voiceName)
{
    for (const QVoice& voice : tts->availableVoices()) {
        if (voice.name() == voiceName) {
            tts->setVoice(voice);
            return;
        }
    }
}

void QtSpeechEngine::setRate(double rate)
{
    tts->setRate(std::clamp(rate, -1.0, 1.0));
}

void QtSpeechEngine::say(const QString& text)
{
    ++generation;
    speaking = true;
    sawSpeaking = false;
    watchdog->stop();

    // Nothing to say or nobody to say it: still end the sentence, but asynchronously, so the
    // caller sees the same order of events as with a real voice (say() returns first).
    if (text.trimmed().isEmpty() || tts->state() == QTextToSpeech::Error
        || tts->availableVoices().isEmpty()) {
        silence();
        finishLater();
        return;
    }

    // No stop() first: QTextToSpeech::say() already purges the sentence being spoken (see
    // silence() for why stop() is avoided). The purged sentence still reports Ready, before this
    // one reports Speaking, which is why onStateChanged() waits for Speaking first.
    tts->say(text);
    watchdog->start(TTS_WATCHDOG_BASE_MS + TTS_WATCHDOG_PER_CHAR_MS * int(text.size()));
}

void QtSpeechEngine::stop()
{
    // Clear the flag first: the Ready that silencing causes (now or later) must not count as
    // the natural end of the sentence.
    ++generation;
    speaking = false;
    sawSpeaking = false;
    watchdog->stop();
    silence();
}

void QtSpeechEngine::silence()
{
    // Qt 6.8's SAPI plugin crashes (in its word-boundary callback, reading the text it has just
    // dropped) when QTextToSpeech::stop() interrupts a sentence. Saying a single space instead
    // purges the sentence just the same and is safe.
    const QTextToSpeech::State state = tts->state();
    if (state == QTextToSpeech::Speaking || state == QTextToSpeech::Paused
        || state == QTextToSpeech::Synthesizing)
        tts->say(QStringLiteral(" "));
}

bool QtSpeechEngine::isSpeaking() const
{
    return speaking;
}

void QtSpeechEngine::onStateChanged(int state)
{
    if (!speaking)
        return;
    switch (state) {
    case QTextToSpeech::Speaking:
        sawSpeaking = true;
        break;
    case QTextToSpeech::Ready:
        // A Ready before this sentence started speaking is the tail of the one we stopped.
        if (!sawSpeaking)
            break;
        speaking = false;
        watchdog->stop();
        emit finished();
        break;
    case QTextToSpeech::Error:
        qWarning("QtSpeechEngine: %s", qPrintable(tts->errorString()));
        speaking = false;
        watchdog->stop();
        emit finished();
        break;
    default:
        break;
    }
}

void QtSpeechEngine::finishLater()
{
    const int mine = generation;
    QTimer::singleShot(0, this, [this, mine]() {
        if (mine != generation || !speaking)
            return;
        speaking = false;
        emit finished();
    });
}

// ---------------------------------------------------------------- PiperSpeechEngine

PiperSpeechEngine::PiperSpeechEngine(const QString& piperExe, const QString& modelPath, QObject* parent)
    : ISpeechEngine(parent),
      piperExe(piperExe),
      modelPath(modelPath),
      timeout(new QTimer(this)),
      sound(new QSoundEffect(this))
{
    timeout->setSingleShot(true);
    timeout->setInterval(PIPER_TIMEOUT_MS);
    connect(timeout, &QTimer::timeout, this, &PiperSpeechEngine::onTimeout);
    connect(sound, &QSoundEffect::statusChanged, this, &PiperSpeechEngine::onSoundStatusChanged);
    connect(sound, &QSoundEffect::playingChanged, this, &PiperSpeechEngine::onPlayingChanged);
}

PiperSpeechEngine::~PiperSpeechEngine()
{
    discardProcess();
    sound->stop();
    if (!wavPath.isEmpty())
        QFile::remove(wavPath);
}

bool PiperSpeechEngine::isUsable(const QString& piperExe, const QString& modelPath)
{
    return !piperExe.isEmpty() && !modelPath.isEmpty() && QFileInfo(piperExe).isFile()
           && QFileInfo(modelPath).isFile();
}

QString PiperSpeechEngine::name() const
{
    return QStringLiteral("Piper");
}

QStringList PiperSpeechEngine::voices() const
{
    // One model = one voice; "en_US-lessac-medium.onnx" -> "en_US-lessac-medium".
    return {QFileInfo(modelPath).completeBaseName()};
}

void PiperSpeechEngine::setVoice(const QString& /*voiceName*/)
{
    // The voice is the model file chosen at construction; nothing to switch.
}

void PiperSpeechEngine::setRate(double rate)
{
    lengthScale = lengthScaleForRate(rate);   // used from the next sentence on
}

void PiperSpeechEngine::say(const QString& text)
{
    stop();
    speaking = true;
    sawPlaying = false;

    const QString oneLine = text.simplified();   // piper reads one utterance per line
    if (oneLine.isEmpty()) {
        QTimer::singleShot(0, this, [this, mine = generation]() {
            if (mine == generation)
                finish();
        });
        return;
    }

    // A new file name per sentence: QSoundEffect does not reload a source URL it already
    // has, so reusing one name would replay the previous sentence.
    if (!wavPath.isEmpty())
        QFile::remove(wavPath);
    wavPath = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                  .filePath(QStringLiteral("minicompiler_piper_%1.wav").arg(++wavSerial));
    QFile::remove(wavPath);

    process = new QProcess(this);
    connect(process, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus status) { onProcessFinished(exitCode, status); });
    // Queued: FailedToStart is reported from inside start(), and finished() must not be
    // emitted from inside say() (a caller that says the next sentence from its finished()
    // handler would recurse).
    connect(process, &QProcess::errorOccurred, this,
            [this, mine = generation](QProcess::ProcessError error) {
                if (mine == generation)   // a queued report may outlive a stop()
                    onProcessError(error);
            }, Qt::QueuedConnection);
    process->setProcessChannelMode(QProcess::ForwardedErrorChannel);   // piper logs to stderr
    process->setWorkingDirectory(QFileInfo(piperExe).absolutePath());  // next to its DLLs / espeak data
    process->start(piperExe, {QStringLiteral("--model"), modelPath,
                              QStringLiteral("--output_file"), QDir::toNativeSeparators(wavPath),
                              QStringLiteral("--length_scale"), QString::number(lengthScale, 'f', 2)});
    if (process->state() == QProcess::NotRunning)
        return;   // the queued FailedToStart ends the sentence
    process->write(oneLine.toUtf8() + '\n');
    process->closeWriteChannel();
    timeout->start();
}

void PiperSpeechEngine::stop()
{
    ++generation;
    speaking = false;
    sawPlaying = false;
    timeout->stop();
    discardProcess();
    sound->stop();
}

bool PiperSpeechEngine::isSpeaking() const
{
    return speaking;
}

void PiperSpeechEngine::onProcessFinished(int exitCode, int exitStatus)
{
    if (!speaking || !process)
        return;
    timeout->stop();
    process->deleteLater();
    process = nullptr;

    if (exitStatus != QProcess::NormalExit || exitCode != 0) {
        fail(QStringLiteral("piper exited with code %1").arg(exitCode));
        return;
    }
    if (!QFileInfo(wavPath).isFile() || QFileInfo(wavPath).size() == 0) {
        fail(QStringLiteral("piper wrote no audio to %1").arg(wavPath));
        return;
    }
    sound->setSource(QUrl::fromLocalFile(wavPath));
    sound->play();   // starts as soon as the file is loaded
}

void PiperSpeechEngine::onProcessError(int error)
{
    // Only FailedToStart comes without a finished() afterwards; the rest end in onProcessFinished.
    if (!speaking || !process || error != QProcess::FailedToStart)
        return;
    const QString why = process->errorString();
    timeout->stop();
    process->deleteLater();
    process = nullptr;
    fail(QStringLiteral("piper failed to start (%1): %2").arg(piperExe, why));
}

void PiperSpeechEngine::onTimeout()
{
    if (!speaking || !process)
        return;
    discardProcess();
    fail(QStringLiteral("piper took longer than %1 s").arg(PIPER_TIMEOUT_MS / 1000));
}

void PiperSpeechEngine::onSoundStatusChanged()
{
    if (speaking && !process && sound->status() == QSoundEffect::Error)
        fail(QStringLiteral("cannot play %1").arg(wavPath));
}

void PiperSpeechEngine::onPlayingChanged()
{
    if (!speaking || process)
        return;
    if (sound->isPlaying())
        sawPlaying = true;
    else if (sawPlaying)
        finish();
}

void PiperSpeechEngine::fail(const QString& why)
{
    qWarning("PiperSpeechEngine: %s", qPrintable(why));
    sound->stop();
    finish();
}

void PiperSpeechEngine::finish()
{
    if (!speaking)
        return;
    speaking = false;
    sawPlaying = false;
    emit finished();
}

void PiperSpeechEngine::discardProcess()
{
    if (!process)
        return;
    // Disconnect first: the kill would otherwise come back as finished() / errorOccurred().
    process->disconnect(this);
    if (process->state() != QProcess::NotRunning) {
        process->kill();
        process->waitForFinished(1000);   // a killed process ends at once; reap it before deleting
    }
    process->deleteLater();
    process = nullptr;
}

// ---------------------------------------------------------------- factory

ISpeechEngine* createSpeechEngine(const QString& piperExe, const QString& modelPath, QObject* parent)
{
    if (PiperSpeechEngine::isUsable(piperExe, modelPath))
        return new PiperSpeechEngine(piperExe, modelPath, parent);
    return new QtSpeechEngine(parent);
}
