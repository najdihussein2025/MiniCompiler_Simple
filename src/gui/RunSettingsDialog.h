// RunSettingsDialog.h
// Settings of the Run feature: the path of each tool (empty = find it automatically) and the
// timeout. Saved with QSettings by saveToolOverrides(), so minicc uses the same values.
#pragma once

#include "../runner/Toolchain.h"

#include <QDialog>

class QFormLayout;
class QLineEdit;
class QSpinBox;

class RunSettingsDialog : public QDialog {
    Q_OBJECT
public:
    // `detected` fills the placeholders, so an empty field shows what "automatic" found.
    RunSettingsDialog(const ToolOverrides& overrides, const Toolchain& detected, QWidget* parent = nullptr);

    ToolOverrides overrides() const;

private:
    QLineEdit* addToolRow(QFormLayout* form, const QString& label, const QString& value,
                          const Tool& detected, const QString& exampleName);

    QLineEdit* gxxEdit = nullptr;
    QLineEdit* javacEdit = nullptr;
    QLineEdit* javaEdit = nullptr;
    QLineEdit* dotnetEdit = nullptr;
    QLineEdit* pythonEdit = nullptr;
    QSpinBox* timeoutBox = nullptr;
};
