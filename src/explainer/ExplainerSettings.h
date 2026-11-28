// ExplainerSettings.h
// The user's choices for the 3D narrated explainer: the voice (on/off, which one, its rate and
// the playback speed), the optional "Ask why" AI layer (a local Ollama server) and the optional
// Piper voice. Plain data, kept in QSettings under the "explainer" group.
// Everything here is optional: with the defaults the explainer works with no AI and no network.
#pragma once

#include <QString>

struct ExplainerSettings {
    bool voiceOn = true;
    QString voice;                  // voice name, "" = engine default
    double rate = 0.0;              // -1..1
    double speed = 1.0;             // 0.5, 1 or 2
    bool aiEnabled = true;
    QString ollamaUrl = "http://localhost:11434";
    QString ollamaModel = "qwen-automata";
    QString piperExe;               // empty = not used
    QString piperModel;

    // Reads the saved settings; missing or invalid values fall back to the defaults above.
    static ExplainerSettings load();
    void save() const;
};
