// ExplainerSettingsDialog.cpp
// Two groups of fields with OK / Cancel. Plain widgets only: the app's global stylesheet gives
// them their look.
#include "ExplainerSettingsDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace {

QPushButton* makeFlatButton(const QString& text)
{
    auto* button = new QPushButton(text);
    button->setProperty("flat", true);
    return button;
}

QLabel* makeNote(const QString& text)
{
    auto* note = new QLabel(text);
    note->setWordWrap(true);
    note->setProperty("role", "subtitle");
    return note;
}

}   // namespace

ExplainerSettingsDialog::ExplainerSettingsDialog(const ExplainerSettings& current, QWidget* parent)
    : QDialog(parent),
      initial(current),
      aiEnabledBox(new QCheckBox(tr("Enable \"Ask why\""))),
      urlEdit(new QLineEdit(current.ollamaUrl)),
      modelEdit(new QLineEdit(current.ollamaModel)),
      piperExeEdit(new QLineEdit(current.piperExe)),
      piperModelEdit(new QLineEdit(current.piperModel))
{
    setWindowTitle(tr("Explainer settings"));
    setMinimumWidth(460);

    // Ask why (local Ollama)
    aiEnabledBox->setChecked(current.aiEnabled);
    urlEdit->setPlaceholderText(ExplainerSettings().ollamaUrl);
    modelEdit->setPlaceholderText(ExplainerSettings().ollamaModel);

    auto* aiForm = new QFormLayout;
    aiForm->addRow(aiEnabledBox);
    aiForm->addRow(tr("Server URL"), urlEdit);
    aiForm->addRow(tr("Model"), modelEdit);
    aiForm->addRow(makeNote(tr("Needs Ollama running locally; the app works fully without it.")));
    auto* aiGroup = new QGroupBox(tr("Ask why (local Ollama)"));
    aiGroup->setLayout(aiForm);

    const auto syncAiFields = [this] {
        urlEdit->setEnabled(aiEnabledBox->isChecked());
        modelEdit->setEnabled(aiEnabledBox->isChecked());
    };
    connect(aiEnabledBox, &QCheckBox::toggled, this, syncAiFields);
    syncAiFields();

    // Piper voice (optional)
    auto* piperExeBrowse = makeFlatButton(tr("Browse..."));
    auto* piperModelBrowse = makeFlatButton(tr("Browse..."));
    piperExeEdit->setPlaceholderText(tr("piper.exe"));
    piperModelEdit->setPlaceholderText(tr("voice model (.onnx)"));
    connect(piperExeBrowse, &QPushButton::clicked, this, [this] {
        browse(piperExeEdit, tr("Choose piper.exe"), tr("Programs (*.exe);;All files (*)"));
    });
    connect(piperModelBrowse, &QPushButton::clicked, this, [this] {
        browse(piperModelEdit, tr("Choose a Piper voice model"), tr("Piper models (*.onnx);;All files (*)"));
    });

    auto* piperExeRow = new QHBoxLayout;
    piperExeRow->addWidget(piperExeEdit, 1);
    piperExeRow->addWidget(piperExeBrowse);
    auto* piperModelRow = new QHBoxLayout;
    piperModelRow->addWidget(piperModelEdit, 1);
    piperModelRow->addWidget(piperModelBrowse);

    auto* piperForm = new QFormLayout;
    piperForm->addRow(tr("Program"), piperExeRow);
    piperForm->addRow(tr("Model"), piperModelRow);
    piperForm->addRow(makeNote(tr("Used when both files exist; otherwise the Windows voices.")));
    auto* piperGroup = new QGroupBox(tr("Piper voice (optional)"));
    piperGroup->setLayout(piperForm);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(aiGroup);
    layout->addWidget(piperGroup);
    layout->addStretch();
    layout->addWidget(buttons);
}

ExplainerSettings ExplainerSettingsDialog::settings() const
{
    const ExplainerSettings defaults;
    ExplainerSettings result = initial;
    result.aiEnabled = aiEnabledBox->isChecked();
    result.ollamaUrl = urlEdit->text().trimmed();
    result.ollamaModel = modelEdit->text().trimmed();
    if (result.ollamaUrl.isEmpty())
        result.ollamaUrl = defaults.ollamaUrl;
    if (result.ollamaModel.isEmpty())
        result.ollamaModel = defaults.ollamaModel;
    result.piperExe = piperExeEdit->text().trimmed();
    result.piperModel = piperModelEdit->text().trimmed();
    return result;
}

// Opens a file chooser in the folder of the current path and puts the chosen file in `edit`.
void ExplainerSettingsDialog::browse(QLineEdit* edit, const QString& title, const QString& filter)
{
    const QString current = edit->text().trimmed();
    const QString folder = current.isEmpty() ? QString() : QFileInfo(current).absolutePath();
    const QString chosen = QFileDialog::getOpenFileName(this, title, folder, filter);
    if (!chosen.isEmpty())
        edit->setText(QDir::toNativeSeparators(chosen));
}
