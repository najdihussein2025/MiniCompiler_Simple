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
    result.rate = qBound(-1.0, settings.value("rate", defaults.rate).toDouble(), 1.0);
    result.speed = validSpeed(settings.value("speed", defaults.speed).toDouble());
    result.aiEnabled = settings.value("aiEnabled", defaults.aiEnabled).toBool();
    result.ollamaUrl = settings.value("ollamaUrl", defaults.ollamaUrl).toString().trimmed();
    result.ollamaModel = settings.value("ollamaModel", defaults.ollamaModel).toString().trimmed();
    result.piperExe = settings.value("piperExe", defaults.piperExe).toString();
    result.piperModel = settings.value("piperModel", defaults.piperModel).toString();
    settings.endGroup();

    if (result.ollamaUrl.isEmpty())
        result.ollamaUrl = defaults.ollamaUrl;
    if (result.ollamaModel.isEmpty())
        result.ollamaModel = defaults.ollamaModel;
    return result;
}

void ExplainerSettings::save() const
{
    QSettings settings(ORGANISATION, APPLICATION);
    settings.beginGroup(GROUP);
    settings.setValue("voiceOn", voiceOn);
    settings.setValue("voice", voice);
    settings.setValue("rate", rate);
    settings.setValue("speed", speed);
    settings.setValue("aiEnabled", aiEnabled);
    settings.setValue("ollamaUrl", ollamaUrl);
    settings.setValue("ollamaModel", ollamaModel);
    settings.setValue("piperExe", piperExe);
    settings.setValue("piperModel", piperModel);
    settings.endGroup();
}
