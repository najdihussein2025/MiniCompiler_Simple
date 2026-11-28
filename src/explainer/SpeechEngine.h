// SpeechEngine.h
// The voice of the narrated explainer: says one sentence at a time and tells when it is over,
// so the narration can move on to the next step. Two engines behind one interface:
//   - QtSpeechEngine: the offline Windows voices (SAPI) through QTextToSpeech. Always there.
//   - PiperSpeechEngine: piper.exe + an .onnx voice model, a far more natural voice. Optional:
//     piper writes a WAV file, QSoundEffect plays it.
// createSpeechEngine() picks Piper when it is set up and falls back to the Windows voices.
// Everything is event-driven (process / playback / state signals); nothing runs per frame.
#pragma once

#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;
class QSoundEffect;
class QTextToSpeech;
class QTimer;

// One sentence at a time. finished() is the only way the caller learns that a sentence is over,
// so every engine emits it exactly once per say() - also after an error, so callers never wait
// forever - and never for a sentence that was cut short by stop() or by the next say().
class ISpeechEngine : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual QString name() const = 0;                 // "Windows voices" / "Piper"
    virtual QStringList voices() const = 0;           // names for the voice picker (may be empty)
    virtual void setVoice(const QString& voiceName) = 0;
    virtual void setRate(double rate) = 0;            // -1.0 (slow) .. 0 (normal) .. 1.0 (fast)
    virtual void say(const QString& text) = 0;        // stops whatever was being said first
    virtual void stop() = 0;                          // must NOT emit finished()
    virtual bool isSpeaking() const = 0;
signals:
    void finished();                                  // the sentence passed to say() is over (also emitted after an error)
};

// QTextToSpeech with the "sapi" engine named explicitly: the default engine may resolve to
// "mock" (silent) on some installs, and SAPI voices work offline.
class QtSpeechEngine : public ISpeechEngine {
    Q_OBJECT
public:
    explicit QtSpeechEngine(QObject* parent = nullptr);

    QString name() const override;
    QStringList voices() const override;
    void setVoice(const QString& voiceName) override;
    void setRate(double rate) override;
    void say(const QString& text) override;
    void stop() override;
    bool isSpeaking() const override;

private:
    void onStateChanged(int state);
    void finishLater();   // finished() on the next event loop turn, for this sentence only
    void silence();       // cuts the current sentence short (without QTextToSpeech::stop(), see .cpp)

    QTextToSpeech* tts = nullptr;
    QTimer* watchdog = nullptr;  // safety net in case SAPI never reports the end of a sentence
    bool speaking = false;       // a say() is waiting for its finished()
    bool sawSpeaking = false;    // the engine reached Speaking for the current sentence
    int generation = 0;          // bumped by say() / stop(): late callbacks of old sentences are ignored
};

// piper.exe --model <model> --output_file <wav> --length_scale <s>, text on stdin; then the
// WAV is played with QSoundEffect. One process per sentence, killed by stop() / the next say().
class PiperSpeechEngine : public ISpeechEngine {
    Q_OBJECT
public:
    PiperSpeechEngine(const QString& piperExe, const QString& modelPath, QObject* parent = nullptr);
    ~PiperSpeechEngine() override;

    // Both files exist (piper itself is only started by say()).
    static bool isUsable(const QString& piperExe, const QString& modelPath);

    QString name() const override;
    QStringList voices() const override;
    void setVoice(const QString& voiceName) override;
    void setRate(double rate) override;
    void say(const QString& text) override;
    void stop() override;
    bool isSpeaking() const override;

private:
    void onProcessFinished(int exitCode, int exitStatus);
    void onProcessError(int error);
    void onTimeout();
    void onSoundStatusChanged();
    void onPlayingChanged();
    void fail(const QString& why);   // qWarning + finished() for the current sentence
    void finish();                   // finished() for the current sentence, once
    void discardProcess();           // kills the running piper (if any) without any signal

    QString piperExe;
    QString modelPath;
    double lengthScale = 1.0;
    QProcess* process = nullptr;     // the piper run of the current sentence, if any
    QTimer* timeout = nullptr;       // piper gets 20 s per sentence
    QSoundEffect* sound = nullptr;
    QString wavPath;                 // the WAV of the current sentence
    bool speaking = false;
    bool sawPlaying = false;         // playback really started, so !isPlaying() means "ended"
    int generation = 0;              // bumped by say() / stop(): queued callbacks of old sentences are ignored
    int wavSerial = 0;
};

// Picks Piper when both paths are set and usable, otherwise the Windows voices.
// Never returns null. The engine is owned by `parent` (QObject ownership); with a null parent
// the caller owns it and must delete it.
ISpeechEngine* createSpeechEngine(const QString& piperExe, const QString& modelPath, QObject* parent);
