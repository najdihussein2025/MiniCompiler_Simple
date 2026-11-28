// RunSettingsDialog.cpp
#include "RunSettingsDialog.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

RunSettingsDialog::RunSettingsDialog(const ToolOverrides& current, const Toolchain& detected,
                                     QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Run settings"));
    setMinimumWidth(620);

    auto* layout = new QVBoxLayout(this);
    auto* intro = new QLabel(tr("Leave a path empty to find the tool automatically (PATH, then the "
                                "usual install folders). The grey text shows what was found."),
                             this);
    intro->setProperty("role", "subtitle");
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto* form = new QFormLayout;
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    gxxEdit = addToolRow(form, tr("g++ (C++)"), current.gxx, detected.gxx, "g++");
    javacEdit = addToolRow(form, tr("javac (Java)"), current.javac, detected.javac, "javac");
    javaEdit = addToolRow(form, tr("java (Java)"), current.java, detected.java, "java");
    dotnetEdit = addToolRow(form, tr("dotnet (C#)"), current.dotnet, detected.dotnet, "dotnet");
    pythonEdit = addToolRow(form, tr("python (Python)"), current.python, detected.python, "python");

    timeoutBox = new QSpinBox(this);
    timeoutBox->setRange(1, 600);
    timeoutBox->setSuffix(tr(" s"));
    timeoutBox->setValue(current.timeoutSeconds);
    timeoutBox->setToolTip(tr("A program that runs longer is stopped (infinite loops, waiting for "
                              "input that never comes)"));
    form->addRow(tr("Timeout"), timeoutBox);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    QPushButton* reset = buttons->addButton(tr("All automatic"), QDialogButtonBox::ResetRole);
    reset->setProperty("flat", true);
    connect(reset, &QPushButton::clicked, this, [this]() {
        for (QLineEdit* edit : {gxxEdit, javacEdit, javaEdit, dotnetEdit, pythonEdit})
            edit->clear();
        timeoutBox->setValue(10);
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

QLineEdit* RunSettingsDialog::addToolRow(QFormLayout* form, const QString& label, const QString& value,
                                         const Tool& detected, const QString& exampleName)
{
    auto* row = new QHBoxLayout;
    auto* edit = new QLineEdit(value, this);
    edit->setPlaceholderText(detected.found() ? detected.program : tr("not found — automatic"));
    edit->setToolTip(detected.found() ? tr("Found: %1 (%2)").arg(detected.program, detected.version)
                                      : tr("%1 was not found automatically").arg(exampleName));
    auto* browse = new QPushButton(tr("Browse…"), this);
    browse->setProperty("flat", true);
    connect(browse, &QPushButton::clicked, this, [this, edit, exampleName]() {
#ifdef Q_OS_WIN
        const QString filter = tr("Programs (*.exe);;All files (*)");
#else
        const QString filter;
#endif
        const QString path = QFileDialog::getOpenFileName(this, tr("Choose %1").arg(exampleName),
                                                          edit->text(), filter);
        if (!path.isEmpty())
            edit->setText(path);
    });
    row->addWidget(edit, 1);
    row->addWidget(browse);
    form->addRow(label, row);
    return edit;
}

ToolOverrides RunSettingsDialog::overrides() const
{
    ToolOverrides result;
    result.gxx = gxxEdit->text().trimmed();
    result.javac = javacEdit->text().trimmed();
    result.java = javaEdit->text().trimmed();
    result.dotnet = dotnetEdit->text().trimmed();
    result.python = pythonEdit->text().trimmed();
    result.timeoutSeconds = timeoutBox->value();
    return result;
}
