// ExplainerPanel.h
// Side-column cards of the 3D narrated explainer:
//   NARRATION — voice on/off, voice picker, rate, playback speed (0.5× / 1× / 2×), cinematic
//               mode and the settings dialog;
//   ASK WHY   — a question about the current step or verdict, answered by a local Ollama model
//               from the step's facts (shown only when Ollama answers; any error falls back to
//               the template sentence, and AI answers carry an "AI rephrased" badge).
// It owns the settings, the speech engine (Windows voices or Piper) and the AI client, and
// hands the engine and the speed to the ExplainerController.
#pragma once

#include "ExplainerSettings.h"

#include <QWidget>

class AiExplainer;
class ExplainerController;
class ISpeechEngine;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QSlider;

class ExplainerPanel : public QWidget {
    Q_OBJECT
public:
    ExplainerPanel(ExplainerController* controller, QWidget* parent = nullptr);

    // What "Ask why" is about: the facts of the current step (or word run) and its template
    // sentence. The answer replaces nothing in the data; it is only shown.
    void setContext(const QString& facts, const QString& templateText);
    double speed() const { return settings.speed; }

signals:
    void cinematicRequested();
    void speedChanged(double factor);

private:
    QFrame* createNarrationCard();
    QFrame* createAskCard();
    void applySpeechEngine();
    void openSettings();
    void ask();
    void showAnswer(const QString& text, bool fromAi);

    ExplainerController* controller;
    ExplainerSettings settings;
    ISpeechEngine* engine = nullptr;
    AiExplainer* ai;
    QString facts;
    QString templateText;

    QCheckBox* voiceBox;
    QComboBox* voiceCombo;
    QSlider* rateSlider;
    QButtonGroup* speedButtons;
    QFrame* askCard;
    QLineEdit* questionEdit;
    QPushButton* askButton;
    QLabel* answerLabel;
    QLabel* badgeLabel;
};
