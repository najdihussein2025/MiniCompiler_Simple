// ExplainerSettingsDialog.h
// Edits the optional parts of the explainer settings: the "Ask why" AI layer (local Ollama URL
// and model) and the Piper voice (piper.exe and its .onnx model). The voice settings that the
// explainer shows in its own toolbar are kept unchanged from the settings given.
#pragma once

#include "ExplainerSettings.h"

#include <QDialog>

class QCheckBox;
class QLineEdit;

class ExplainerSettingsDialog : public QDialog {
    Q_OBJECT
public:
    ExplainerSettingsDialog(const ExplainerSettings& current, QWidget* parent = nullptr);

    // The settings given to the constructor with the dialog's fields applied.
    ExplainerSettings settings() const;

private:
    void browse(QLineEdit* edit, const QString& title, const QString& filter);

    ExplainerSettings initial;
    QCheckBox* aiEnabledBox;
    QLineEdit* urlEdit;
    QLineEdit* modelEdit;
    QLineEdit* piperExeEdit;
    QLineEdit* piperModelEdit;
};
