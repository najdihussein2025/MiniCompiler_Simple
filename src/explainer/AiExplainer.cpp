// AiExplainer.cpp
// Talks to Ollama's HTTP API (/api/tags to see whether it runs, /api/chat to ask) with one
// QNetworkAccessManager. Every failure is silent and falls back to the template explanation.
#include "AiExplainer.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QTimer>
#include <QUrl>
#include <QtDebug>

namespace {

const int CHECK_TIMEOUT_MS = 2000;
const int ASK_TIMEOUT_MS = 20000;

const char* const SYSTEM_PROMPT =
    "You explain one step of an automata algorithm (such as NFA to DFA conversion or DFA "
    "minimisation) to a student. Use ONLY the facts given in the message: no outside knowledge, "
    "and never invent states, symbols or transitions that are not in the facts. If the facts do "
    "not answer the question, say so briefly. Answer in at most 2 sentences, in plain English, "
    "with no markdown, lists or headings.";

}   // namespace

QByteArray buildOllamaRequest(const QString& model, const QString& question, const QString& facts,
                              const QString& templateText)
{
    const QString user = QStringLiteral("Facts:\n%1\n\nTemplate explanation:\n%2\n\nQuestion: %3")
                             .arg(facts, templateText, question);

    QJsonObject system;
    system["role"] = "system";
    system["content"] = QString::fromLatin1(SYSTEM_PROMPT);
    QJsonObject userMessage;
    userMessage["role"] = "user";
    userMessage["content"] = user;

    QJsonObject options;
    options["temperature"] = 0.3;

    QJsonObject request;
    request["model"] = model;
    request["stream"] = false;
    request["think"] = false;
    request["options"] = options;
    request["messages"] = QJsonArray{system, userMessage};
    return QJsonDocument(request).toJson(QJsonDocument::Compact);
}

QString cleanOllamaReply(const QByteArray& replyJson)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(replyJson, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject())
        return QString();
    const QJsonValue content = document.object().value("message").toObject().value("content");
    if (!content.isString())
        return QString();
    QString text = content.toString();

    // Reasoning models may still think aloud: drop every <think>...</think> block.
    static const QRegularExpression thinkBlock(QStringLiteral("<think>.*?</think>"),
                                               QRegularExpression::DotMatchesEverythingOption
                                                   | QRegularExpression::CaseInsensitiveOption);
    text.remove(thinkBlock);
    // A close tag with no opening one: everything before it was reasoning.
    const QString closeTag = QStringLiteral("</think>");
    const qsizetype close = text.lastIndexOf(closeTag, -1, Qt::CaseInsensitive);
    if (close >= 0)
        text = text.mid(close + closeTag.size());
    // An opening tag that is never closed: the rest is unfinished reasoning.
    const qsizetype open = text.indexOf(QStringLiteral("<think>"), 0, Qt::CaseInsensitive);
    if (open >= 0)
        text.truncate(open);

    return text.simplified();   // trims and collapses whitespace; "" when nothing is left
}

AiExplainer::AiExplainer(QObject* parent)
    : QObject(parent),
      network(new QNetworkAccessManager(this))
{
}

void AiExplainer::configure(const QString& baseUrl, const QString& model, bool enabled)
{
    QString url = baseUrl.trimmed();
    while (url.endsWith('/'))
        url.chop(1);
    const bool changed = url != this->baseUrl || model.trimmed() != this->model || enabled != this->enabled;
    this->baseUrl = url;
    this->model = model.trimmed();
    this->enabled = enabled;
    if (changed) {
        drop(tagsReply);
        setAvailable(false);   // unknown until the next checkAvailable()
    }
}

void AiExplainer::checkAvailable()
{
    drop(tagsReply);
    if (!enabled || baseUrl.isEmpty()) {
        available = false;
        emit availableChanged(false);
        return;
    }

    QNetworkRequest request(QUrl(endpoint("/api/tags")));
    request.setTransferTimeout(CHECK_TIMEOUT_MS);
    QNetworkReply* reply = network->get(request);
    tagsReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { finishCheck(reply); });
}

bool AiExplainer::isAvailable() const
{
    return enabled && available;
}

void AiExplainer::ask(const QString& question, const QString& facts, const QString& templateText)
{
    cancel();
    const int serial = askSerial;

    if (!enabled || baseUrl.isEmpty() || model.isEmpty() || question.trimmed().isEmpty()) {
        // Answer on the next event loop turn, as a network answer would; cancel() still drops it.
        QTimer::singleShot(0, this, [this, serial, templateText] {
            if (serial == askSerial)
                emit answered(templateText, false);
        });
        return;
    }

    QNetworkRequest request(QUrl(endpoint("/api/chat")));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setTransferTimeout(ASK_TIMEOUT_MS);
    pendingTemplate = templateText;
    QNetworkReply* reply = network->post(request, buildOllamaRequest(model, question, facts, templateText));
    chatReply = reply;
    connect(reply, &QNetworkReply::finished, this, [this, reply] { finishAsk(reply); });
}

void AiExplainer::cancel()
{
    ++askSerial;
    drop(chatReply);
    pendingTemplate.clear();
}

QString AiExplainer::endpoint(const QString& path) const
{
    return baseUrl + path;
}

void AiExplainer::finishAsk(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply != chatReply)
        return;   // replaced or cancelled meanwhile
    chatReply = nullptr;
    const QString fallback = pendingTemplate;
    pendingTemplate.clear();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (reply->error() != QNetworkReply::NoError || status != 200) {
        qInfo() << "Ask why: Ollama request failed, using the template:" << reply->errorString();
        emit answered(fallback, false);
        return;
    }
    const QString text = cleanOllamaReply(reply->readAll());
    if (text.isEmpty()) {
        qInfo() << "Ask why: unusable Ollama reply, using the template";
        emit answered(fallback, false);
        return;
    }
    emit answered(text, true);
}

void AiExplainer::finishCheck(QNetworkReply* reply)
{
    reply->deleteLater();
    if (reply != tagsReply)
        return;
    tagsReply = nullptr;

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool ok = reply->error() == QNetworkReply::NoError && status == 200;
    available = ok && enabled;
    emit availableChanged(available);
}

void AiExplainer::setAvailable(bool value)
{
    if (available == value)
        return;
    available = value;
    emit availableChanged(available);
}

// Stops a running reply so that its finished() no longer reaches us.
void AiExplainer::drop(QPointer<QNetworkReply>& reply)
{
    if (!reply)
        return;
    QNetworkReply* running = reply;
    reply = nullptr;
    disconnect(running, nullptr, this, nullptr);   // QNAM's own connections stay intact
    running->abort();
    running->deleteLater();
}
