// AiExplainer.h
// The optional "Ask why" layer of the explainer: sends the student's question, together with
// the facts of the current step and its template explanation, to a local Ollama server and
// returns a short answer grounded in those facts only.
// The app never depends on it: when AI is disabled, Ollama is not running, the request fails,
// times out or the reply is unusable, the answer is simply the template explanation.
#pragma once

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

class AiExplainer : public QObject {
    Q_OBJECT
public:
    explicit AiExplainer(QObject* parent = nullptr);

    void configure(const QString& baseUrl, const QString& model, bool enabled);
    void checkAvailable();          // async GET <baseUrl>/api/tags, 2 s timeout -> availableChanged
    bool isAvailable() const;       // enabled AND Ollama answered last check
    // Asks why. `facts` = the step data as plain lines; `templateText` = the template explanation.
    // Always ends with answered(): AI text with fromAi=true, or templateText with fromAi=false on ANY error.
    void ask(const QString& question, const QString& facts, const QString& templateText);
    void cancel();                  // drops a running request without emitting answered()

signals:
    void availableChanged(bool available);
    void answered(const QString& text, bool fromAi);

private:
    QString endpoint(const QString& path) const;
    void finishAsk(QNetworkReply* reply);
    void finishCheck(QNetworkReply* reply);
    void setAvailable(bool value);
    void drop(QPointer<QNetworkReply>& reply);

    QNetworkAccessManager* network;
    QString baseUrl;
    QString model;
    bool enabled = false;
    bool available = false;
    QPointer<QNetworkReply> chatReply;    // the running ask(), if any
    QPointer<QNetworkReply> tagsReply;    // the running checkAvailable(), if any
    QString pendingTemplate;              // fallback answer of the running ask()
    int askSerial = 0;                    // invalidates a queued fallback after cancel() / ask()
};

// Exposed for unit testing (pure functions, no network):
QByteArray buildOllamaRequest(const QString& model, const QString& question, const QString& facts, const QString& templateText);
QString cleanOllamaReply(const QByteArray& replyJson);   // "" if unusable
