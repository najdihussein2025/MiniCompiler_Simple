// ExplainerSettings.h
// The user's choices for the 3D narrated explainer: the voice (on/off and which one), the
// playback speed and the optional Piper voice (paths only read from the saved settings). Plain
// data, kept in QSettings under the "explainer" group. The defaults work as they are.
#pragma once

#include <QString>

struct ExplainerSettings {
    bool voiceOn = true;
    QString voice;                  // voice name, "" = engine default
    double speed = 1.0;             // 0.5, 1 or 2
    QString piperExe;               // empty = not used
    QString piperModel;

    // Reads the saved settings; missing or invalid values fall back to the defaults above.
    static ExplainerSettings load();
    void save() const;
};
