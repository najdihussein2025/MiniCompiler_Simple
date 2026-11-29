// ExplainerPanel.h
// The narration controls of the 3D explainer, docked at the right end of the Lab's playback
// bar: a Speed segmented control (0.5× / 1× / 2×) and a voice toggle (🔊 / 🔇) whose
// right-click (or long press) menu picks the voice.
// It owns the settings and the speech engine (Windows voices, or Piper when its saved paths
// exist), and hands the engine and the speed to the ExplainerController.
#pragma once

#include "ExplainerSettings.h"

#include <QWidget>

class ExplainerController;
class ISpeechEngine;
class QActionGroup;
class QButtonGroup;
class QMenu;
class QToolButton;

class ExplainerPanel : public QWidget {
    Q_OBJECT
public:
    ExplainerPanel(ExplainerController* controller, QWidget* parent = nullptr);

    double speed() const { return settings.speed; }

signals:
    void cinematicRequested();   // kept for callers; the page's ⛶ button now starts it
    void speedChanged(double factor);

private:
    void applySpeechEngine();
    void updateVoiceButton();

    ExplainerController* controller;
    ExplainerSettings settings;
    ISpeechEngine* engine = nullptr;

    QToolButton* voiceButton;
    QMenu* voiceMenu;
    QActionGroup* voiceActions = nullptr;
    QButtonGroup* speedButtons;
};
