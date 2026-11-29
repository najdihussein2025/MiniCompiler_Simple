// ExplainerSettings.cpp
// Loads and saves ExplainerSettings with QSettings. The organisation and application names are
// given explicitly so the same place is used whatever names QApplication was given.
#include "ExplainerSettings.h"

#include <QSettings>
#include <QtGlobal>

namespace {

const char* const ORGANISATION = "CompilerStudio";
const char* const APPLICATION = "Compiler Studio";
const char* const GROUP = "explainer";

// Only the three playback speeds the explainer offers.
double validSpeed(double speed)
{
    if (qFuzzyCompare(speed, 0.5) || qFuzzyCompare(speed, 2.0))
        return speed;
    return 1.0;
}

}   // namespace

ExplainerSettings ExplainerSettings::load()
{
    const ExplainerSettings defaults;
    ExplainerSettings result;

    QSettings settings(ORGANISATION, APPLICATION);
    settings.beginGroup(GROUP);
    result.voiceOn = settings.value("voiceOn", defaults.voiceOn).toBool();
    result.voice = settings.value("voice", defaults.voice).toString();
    result.speed = validSpeed(settings.value("speed", defaults.speed).toDouble());
    result.piperExe = settings.value("piperExe", defaults.piperExe).toString();
    result.piperModel = settings.value("piperModel", defaults.piperModel).toString();
    settings.endGroup();
    return result;
}

void ExplainerSettings::save() const
{
    QSettings settings(ORGANISATION, APPLICATION);
    settings.beginGroup(GROUP);
    settings.setValue("voiceOn", voiceOn);
    settings.setValue("voice", voice);
    settings.setValue("speed", speed);
    settings.setValue("piperExe", piperExe);
    settings.setValue("piperModel", piperModel);
    settings.endGroup();
}
