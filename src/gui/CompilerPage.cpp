// CompilerPage.cpp
#include "CompilerPage.h"

#include "AutomatonView.h"
#include "CodeEditor.h"
#include "ParseTreeView.h"
#include "RunPanel.h"
#include "RunSettingsDialog.h"
#include "Theme.h"
#include "../runner/OutputCompare.h"

#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileDialog>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QThread>
#include <QStandardItemModel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>
#include <memory>

#include "../core/lexer/LexerDfa.h"

namespace {

const int ROW_HEIGHT = 28;

QString fromStd(const std::string& text)
{
    return QString::fromStdString(text);
}

// The embedded samples of each source language (resources.qrc).
QString sampleFolder(Language language)
{
    switch (language) {
    case Language::Java:   return ":/samples/java";
    case Language::CSharp: return ":/samples/csharp";
    case Language::Python: return ":/samples/python";
    default:               return ":/samples/cpp";
    }
}

// The name the translated program is usually saved under.
QString outputFileName(Language target)
{
    switch (target) {
    case Language::Java:   return "Main.java";   // the generated class is "public class Main"
    case Language::CSharp: return "Program.cs";
    case Language::Python: return "main.py";
    default:               return "main.cpp";
    }
}

QString languageText(Language language)
{
    return fromStd(languageName(language));
}

QString targetText(Language language)
{
    return fromStd(targetName(language));
}

// The stages under the editor: the four compiler stages in the order of the Stage enum
// (Diagnostic.h), the fourth named after the target language, then Run (both programs really
// compiled and run, see the Run tab).
const int COMPILER_STAGES = 4;

QStringList pipelineStageNames(Language target)
{
    return {QObject::tr("Lexer"), QObject::tr("Parser"), QObject::tr("Semantic"), targetText(target),
            QObject::tr("Run")};
}

// One sentence per stage, shown as the tooltip of its dot.
QStringList pipelineStageHelp(Language source, Language target)
{
    const QString from = languageText(source);
    QString lexer = QObject::tr("Lexical analysis: the lexer DFA of %1 cuts the text into tokens "
                                "(maximal munch, then keyword lookup).").arg(from);
    if (source == Language::Python)
        lexer += QObject::tr(" An indentation pass then adds NEWLINE, INDENT and DEDENT tokens.");
    return {lexer,
            QObject::tr("Syntax analysis: a recursive-descent parser for the %1 grammar checks the "
                        "syntax and builds the derivation (parse) tree.").arg(from),
            QObject::tr("Semantic analysis: scopes, types and the rules of %1 (conditions, "
                        "conversions, initialisation).").arg(from),
            QObject::tr("Translation: the %1 generator writes the shared syntax tree as a %1 "
                        "program with the meaning %2 gives it.").arg(targetText(target), from),
            QObject::tr("Run: the programs were compiled and run with the real toolchains. Green "
                        "when the run succeeded (after Run Both & Compare: when both outputs "
                        "match), red when a run failed or the outputs differ.")};
}

// "1 error", "2 errors"
QString countText(int count, const QString& singular)
{
    return QString("%1 %2%3").arg(count).arg(singular, count == 1 ? "" : "s");
}

// Changes a style-sheet role (see Theme.h) at run time; Qt only re-reads dynamic properties
// in the style sheet when the widget is polished again.
void setRole(QWidget* widget, const char* role)
{
    widget->setProperty("role", role);
    widget->style()->unpolish(widget);
    widget->style()->polish(widget);
}

QPushButton* makeFlatButton(const QString& text, QWidget* parent)
{
    auto* button = new QPushButton(text, parent);
    button->setProperty("flat", true);
    button->setCursor(Qt::PointingHandCursor);
    return button;
}

QLabel* makeHint(const QString& text, QWidget* parent)
{
    auto* label = new QLabel(text, parent);
    label->setProperty("role", "subtitle");
    label->setWordWrap(true);
    return label;
}

// A read-only table with the look shared by every table of the page. `stretchColumn` takes
// the free width; the other columns keep the widths set by the caller.
QTableWidget* makeTable(const QStringList& headers, int stretchColumn, QWidget* parent)
{
    auto* table = new QTableWidget(0, int(headers.size()), parent);
    table->setHorizontalHeaderLabels(headers);
    table->verticalHeader()->hide();
    table->verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    table->verticalHeader()->setDefaultSectionSize(ROW_HEIGHT);
    table->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->horizontalHeader()->setHighlightSections(false);
    table->horizontalHeader()->setSectionResizeMode(stretchColumn, QHeaderView::Stretch);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->setWordWrap(false);
    return table;
}

QTableWidgetItem* makeItem(const QString& text, const QColor& colour = Theme::textPrimary)
{
    auto* item = new QTableWidgetItem(text);
    item->setForeground(colour);
    return item;
}

QTableWidgetItem* makeNumberItem(int number)
{
    return makeItem(QString::number(number), Theme::textSecondary);
}

QTableWidgetItem* makeCodeItem(const QString& text)
{
    auto* item = makeItem(text);
    item->setFont(Theme::codeFont(10));
    return item;
}

// The input file of a sample (05_input.cpp → 05_input.stdin), or "" when it has none.
QString sampleStdinPath(Language language, const QString& sampleName)
{
    const QString path = sampleFolder(language) + "/" + QFileInfo(sampleName).completeBaseName() + ".stdin";
    return QFile::exists(path) ? path : QString();
}

// Natural order for the sample names: the valid programs (01_, 02_, ...) first, then the error
// samples by number, so "e2_" comes before "e10_".
bool sampleComesBefore(const QString& a, const QString& b)
{
    auto key = [](const QString& name) {
        const bool isError = name.startsWith('e');
        const int number = name.mid(isError ? 1 : 0).section('_', 0, 0).toInt();
        return std::make_pair(isError, number);
    };
    return key(a) < key(b);
}

// The DFA run of one lexeme, as text: "start → int → dot → float". A state repeated by a
// self-loop is written once with a count, e.g. "str (×6)".
QString describeRun(const Automaton& dfa, const SimulationResult& run)
{
    QStringList parts;
    int previous = -1;
    int repeats = 0;
    auto flush = [&]() {
        if (previous < 0)
            return;
        QString part = fromStd(dfa.states[previous].label);
        if (repeats > 1)
            part += QString(" (×%1)").arg(repeats);
        parts << part;
    };
    for (const std::set<int>& step : run.trace) {
        const int state = *step.begin();
        if (state == previous) {
            ++repeats;
            continue;
        }
        flush();
        previous = state;
        repeats = 1;
    }
    flush();
    return parts.join(" → ");
}

// Puts zoom buttons and a hint above a diagram, so the controls are visible without
// knowing about Ctrl + wheel.
QWidget* wrapDiagram(DiagramView* view, QLabel* caption, CompilerPage* parent)
{
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto* bar = new QHBoxLayout;
    auto* code = makeFlatButton(QObject::tr("Back to code"), page);
    QObject::connect(code, &QPushButton::clicked, parent,
                     [parent]() { parent->showResultTab(CompilerPage::CodeTab); });
    bar->addWidget(code);
    bar->addWidget(caption, 1);
    auto* zoomOut = makeFlatButton("−", page);
    auto* zoomIn = makeFlatButton("+", page);
    auto* fit = makeFlatButton(QObject::tr("Fit diagram"), page);
    zoomOut->setToolTip(QObject::tr("Zoom out (Ctrl + wheel)"));
    zoomIn->setToolTip(QObject::tr("Zoom in (Ctrl + wheel)"));
    fit->setToolTip(QObject::tr("Show the whole drawing"));
    zoomOut->setFixedWidth(40);
    zoomIn->setFixedWidth(40);
    for (QPushButton* button : {zoomOut, zoomIn, fit})
        bar->addWidget(button);
    QObject::connect(zoomOut, &QPushButton::clicked, view, &DiagramView::zoomOut);
    QObject::connect(zoomIn, &QPushButton::clicked, view, &DiagramView::zoomIn);
    QObject::connect(fit, &QPushButton::clicked, view, &DiagramView::fitAll);

    layout->addLayout(bar);
    layout->addWidget(view, 1);
    return page;
}

// A tab whose content is a hint line above one table.
QWidget* wrapTable(QTableWidget* table, QLabel* caption, QWidget* parent)
{
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);
    layout->addWidget(caption);
    layout->addWidget(table, 1);
    return page;
}

}   // namespace

CompilerPage::CompilerPage(Compiler& compiler, QWidget* parent)
    : QWidget(parent), compiler(compiler)
{
    auto* toolbar = createToolbar();
    auto* tabs = createResultTabs();
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->setSpacing(10);
    layout->addWidget(toolbar);
    layout->addWidget(tabs, 1);
    layout->addWidget(createStatusRow());
    showResultTab(CodeTab);

    auto* runShortcut = new QShortcut(QKeySequence(Qt::Key_F6), this);
    connect(runShortcut, &QShortcut::activated, this, &CompilerPage::runBothAndCompare);

    runner = new CodeRunner(this);
    connect(runner, &CodeRunner::progress, this, &CompilerPage::onRunProgress);
    connect(runner, &CodeRunner::finished, this, &CompilerPage::onRunFinished);
    connect(editor, &QPlainTextEdit::textChanged, this, [this]() {
        if (editor->toPlainText() != loadedSampleCode)
            detachSample();
        invalidateTranslation();
    });
    runSettings = loadToolOverrides();

    fillLanguageChoices();
    refreshLexerChoices();
    updateCaptions();
    fillSampleList();
    showResult();
    updateRunControls();
    startToolchainDetection();
}

QWidget* CompilerPage::createEditorPanel()
{
    auto* panel = new QWidget(this);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    editor = new CodeEditor(panel);

    auto* sourceActions = new QHBoxLayout;
    auto* sourceLabel = new QLabel(tr("Source code"), panel);
    sourceLabel->setFont(Theme::uiFont(10, QFont::DemiBold));
    sourceActions->addWidget(sourceLabel);
    sourceFileLabel = makeHint(QString(), panel);
    sourceFileLabel->setTextFormat(Qt::PlainText);
    sourceActions->addWidget(sourceFileLabel);
    sourceRunHint = makeHint(QString(), panel);
    sourceActions->addWidget(sourceRunHint);
    sourceActions->addStretch();
    sourceActions->addWidget(clearButton);
    sourceActions->addWidget(runSourceButton);
    layout->addLayout(sourceActions);

    auto* fileActions = new QHBoxLayout;
    openFileButton = makeFlatButton(tr("Open File…"), panel);
    connect(openFileButton, &QPushButton::clicked, this, &CompilerPage::openSourceFile);
    fileActions->addWidget(openFileButton);
    fileActions->addWidget(sampleBox);
    fileActions->addStretch();
    layout->addLayout(fileActions);
    layout->addWidget(editor, 1);
    return panel;
}

// Standard input for the selected program, or the same input for both programs in a comparison.
QWidget* CompilerPage::createInputPanel()
{
    auto* box = new QWidget(this);
    auto* layout = new QVBoxLayout(box);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    auto* label = new QLabel(tr("Program Input (stdin)"), box);
    label->setFont(Theme::uiFont(9, QFont::DemiBold));
    label->setProperty("role", "subtitle");
    inputEdit = new QPlainTextEdit(box);
    inputEdit->setFont(Theme::codeFont(10));
    inputEdit->setMinimumHeight(48);
    inputEdit->setPlaceholderText(tr("Enter the values your program reads, one per line. Leave blank if it needs no input."));
    inputEdit->setToolTip(tr("Samples that need input may fill this in automatically."));
    auto* hint = makeHint(tr("A single run uses this input for the selected program. "
                             "Run Both & Compare gives both programs the same input."), box);
    layout->addWidget(label);
    layout->addWidget(inputEdit, 1);
    layout->addWidget(hint);
    return box;
}

// Page-wide language selection and translation controls.
QWidget* CompilerPage::createToolbar()
{
    auto* bar = new QWidget(this);
    auto* rows = new QVBoxLayout(bar);
    rows->setContentsMargins(0, 0, 0, 0);
    rows->setSpacing(8);

    sourceBox = new QComboBox(bar);
    sourceBox->setToolTip(tr("The language of the program in the editor: it decides the lexer "
                             "DFA, the grammar and the semantic rules"));
    targetBox = new QComboBox(bar);
    targetBox->setToolTip(tr("The language the program is translated into (it must differ from "
                             "the source)"));

    // Brief 4.2: the tokens are produced by an automaton of the store, chosen by its ID. The
    // choice is not shown: the source language picks its own lexer DFA (C++ → ID 1, Java → 2,
    // C# → 3, Python → 4), and the hidden box only remembers that ID.
    lexerBox = new QComboBox(bar);
    lexerBox->hide();
    lexerBox->setToolTip(tr("The automaton of the store that splits the source into tokens"));
    lexerBox->setMinimumWidth(150);
    connect(lexerBox, &QComboBox::currentIndexChanged, this,
            &CompilerPage::invalidateTranslation);

    auto* languageRow = new QHBoxLayout;
    languageRow->setSpacing(8);
    languageRow->addWidget(new QLabel(tr("Source language"), bar));
    languageRow->addWidget(sourceBox);
    languageRow->addWidget(new QLabel(tr("Destination language"), bar));
    languageRow->addWidget(targetBox);


    sampleBox = new QComboBox(bar);
    sampleBox->setMinimumWidth(170);
    sampleBox->setPlaceholderText(tr("Choose a sample…"));
    sampleBox->setToolTip(tr("Example programs of the source language: the numbered ones "
                             "translate, the e… ones show one error each"));
    connect(sampleBox, &QComboBox::currentIndexChanged, this, &CompilerPage::loadSelectedSample);

    clearButton = makeFlatButton(tr("Clear"), bar);
    auto* compileButton = new QPushButton(tr("Translate"), bar);
    compileButton->setCursor(Qt::PointingHandCursor);
    compileButton->setToolTip(tr("Translate the source code into the destination language"));
    connect(clearButton, &QPushButton::clicked, this, &CompilerPage::clear);
    connect(compileButton, &QPushButton::clicked, this, &CompilerPage::compile);

    runSourceButton = makeFlatButton(tr("Run Source"), bar);
    runSourceButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    connect(runSourceButton, &QPushButton::clicked, this, &CompilerPage::runSource);
    stopButton = makeFlatButton(tr("Stop"), bar);
    stopButton->setToolTip(tr("Stop the running compiler or program"));
    stopButton->setStyleSheet(QString("QPushButton { color: %1; border-color: %1; }").arg(Theme::error.name()));
    stopButton->hide();
    connect(stopButton, &QPushButton::clicked, this, &CompilerPage::stopRun);

    languageRow->addWidget(compileButton);
    languageRow->addWidget(stopButton);
    languageRow->addStretch(1);
    auto* settings = makeFlatButton(tr("Run Settings…"), bar);
    settings->setToolTip(tr("Configure the tools used to run programs and set the run timeout."));
    connect(settings, &QPushButton::clicked, this, &CompilerPage::openRunSettings);
    languageRow->addWidget(settings);
    rows->addLayout(languageRow);
    return bar;
}

// Under the editor: the verdict on the left, and the four pipeline stages on the right
// coloured by how far the compilation got.
QWidget* CompilerPage::createStatusRow()
{
    auto* row = new QWidget(this);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(2, 0, 2, 0);
    layout->setSpacing(6);

    statusLabel = new QLabel(row);
    statusLabel->setProperty("role", "status");
    // A long verdict must not push the splitter: the label takes what width is left.
    statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    layout->addWidget(statusLabel, 1);

    const QStringList stages = pipelineStageNames(Language::Java);
    for (int i = 0; i < stages.size(); ++i) {
        if (i > 0) {
            auto* arrow = new QLabel("›", row);
            arrow->setProperty("role", "status");
            layout->addWidget(arrow);
        }
        auto* stage = new QLabel(stages[i], row);
        stage->setTextFormat(Qt::RichText);
        pipelineLabels << stage;
        layout->addWidget(stage);
    }
    return row;
}

QWidget* CompilerPage::createCodeTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);

    auto* editors = new QSplitter(Qt::Horizontal, page);
    editors->addWidget(createEditorPanel());
    editors->addWidget(createOutputPanel());
    editors->setStretchFactor(0, 1);
    editors->setStretchFactor(1, 1);
    editors->setSizes({680, 680});
    editors->setChildrenCollapsible(false);

    auto* runOptions = new QWidget(page);
    auto* optionsLayout = new QHBoxLayout(runOptions);
    optionsLayout->setContentsMargins(0, 0, 0, 0);
    optionsLayout->addWidget(createInputPanel(), 1);
    runBothButton = makeFlatButton(tr("Run Both && Compare"), runOptions);
    runBothButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    connect(runBothButton, &QPushButton::clicked, this, &CompilerPage::runBothAndCompare);
    optionsLayout->addWidget(runBothButton, 0, Qt::AlignTop);

    auto* workspace = new QSplitter(Qt::Vertical, page);
    workspace->addWidget(editors);
    workspace->addWidget(runOptions);
    workspace->setStretchFactor(0, 5);
    workspace->setStretchFactor(1, 1);
    workspace->setSizes({560, 110});
    workspace->setChildrenCollapsible(false);
    layout->addWidget(workspace);
    return page;
}

QTabWidget* CompilerPage::createResultTabs()
{
    resultTabs = new QTabWidget(this);
    resultTabs->setUsesScrollButtons(true);
    resultTabs->setStyleSheet("QTabBar::tab { padding: 8px 11px; }");

    resultTabs->addTab(createCodeTab(), tr("Code"));
    resultTabs->addTab(createTokensTab(), tr("Tokens"));
    resultTabs->addTab(createLexerTab(), tr("Lexer Automaton"));
    resultTabs->addTab(createParseTreeTab(), tr("Parse Tree"));
    resultTabs->addTab(createSymbolsTab(), tr("Symbol Table"));
    resultTabs->addTab(createDiagnosticsTab(), tr("Diagnostics"));
    resultTabs->addTab(createRunTab(), tr("Run Results"));
    return resultTabs;
}

QWidget* CompilerPage::createTokensTab()
{
    tokenTable = makeTable({tr("#"), tr("Type"), tr("Lexeme"), tr("Line")}, 2, this);
    tokenTable->setColumnWidth(0, 52);
    tokenTable->setColumnWidth(1, 120);
    tokenTable->setColumnWidth(3, 60);
    connect(tokenTable, &QTableWidget::currentCellChanged, this, [this](int row) {
        showTokenInLexerDfa(row);
        selectTokenInEditor(row);
    });
    connect(tokenTable, &QTableWidget::cellDoubleClicked, this,
            [this]() { showResultTab(LexerTab); });

    tokensCaption = makeHint(QString(), this);
    return wrapTable(tokenTable, tokensCaption, this);
}

QWidget* CompilerPage::createSymbolsTab()
{
    symbolTable = makeTable({tr("Name"), tr("Type"), tr("Line")}, 0, this);
    for (int column = 1; column <= 2; ++column)
        symbolTable->setColumnWidth(column, 100);

    symbolsCaption = makeHint(QString(), this);
    return wrapTable(symbolTable, symbolsCaption, this);
}

QWidget* CompilerPage::createLexerTab()
{
    lexerView = new AutomatonView(this);
    lexerCaption = makeHint(QString(), this);
    lexerCaption->setTextFormat(Qt::RichText);
    return wrapDiagram(lexerView, lexerCaption, this);
}

QWidget* CompilerPage::createParseTreeTab()
{
    treeView = new ParseTreeView(this);
    auto* caption = makeHint(tr("Concrete parse tree: inner boxes are non-terminals, filled "
                                "boxes are the tokens read. Drag to pan."), this);
    return wrapDiagram(treeView, caption, this);
}

QWidget* CompilerPage::createDiagnosticsTab()
{
    diagnosticTable = makeTable({tr("Severity"), tr("Stage"), tr("Line"), tr("Message")}, 3, this);
    diagnosticTable->setColumnWidth(0, 90);
    diagnosticTable->setColumnWidth(1, 90);
    diagnosticTable->setColumnWidth(2, 70);
    // Messages can be long: they wrap onto a second line instead of being cut with "...".
    diagnosticTable->setWordWrap(true);
    diagnosticTable->setStyleSheet("QTableView::item { padding: 5px 4px; }");
    diagnosticTable->verticalHeader()->setMinimumSectionSize(ROW_HEIGHT);
    diagnosticTable->verticalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    connect(diagnosticTable, &QTableWidget::cellActivated, this,
            [this](int row) { jumpToDiagnostic(row); });

    diagnosticSummary = new QLabel(this);
    return wrapTable(diagnosticTable, diagnosticSummary, this);
}

// The translated program, next to the source editor on the left: together they are the split
// source / target view.
QWidget* CompilerPage::createOutputPanel()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);

    auto* bar = new QHBoxLayout;
    auto* title = new QLabel(tr("Translated code"), page);
    title->setFont(Theme::uiFont(10, QFont::DemiBold));
    bar->addWidget(title);
    outputCaption = makeHint(QString(), page);
    bar->addWidget(outputCaption, 1);
    outputRunHint = makeHint(QString(), page);
    bar->addWidget(outputRunHint);
    runOutputButton = new QPushButton(tr("Run Output"), page);
    runOutputButton->setIcon(style()->standardIcon(QStyle::SP_MediaPlay));
    runOutputButton->setCursor(Qt::PointingHandCursor);
    connect(runOutputButton, &QPushButton::clicked, this, &CompilerPage::runOutput);
    bar->addWidget(runOutputButton, 0, Qt::AlignTop);
    outputView = new CodeEditor(page, Language::Java);
    outputView->setReadOnly(true);
    outputView->setPlaceholderText(tr("Click Translate to generate the destination code."));

    layout->addLayout(bar);
    layout->addWidget(outputView, 1);
    return page;
}

// Both runs side by side (source left, translated right), the compare banner above them and
// the line-by-line diff below them when the outputs differ.
QWidget* CompilerPage::createRunTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto* header = new QHBoxLayout;
    auto* back = makeFlatButton(tr("Back to Code"), page);
    connect(back, &QPushButton::clicked, this, [this]() { showResultTab(CodeTab); });
    header->addWidget(back);
    header->addWidget(makeHint(tr("Select an error line to go to its code."), page), 1);

    compareBanner = new QLabel(page);
    compareBanner->setWordWrap(true);
    compareBanner->setTextFormat(Qt::RichText);
    compareBanner->hide();

    sourcePanel = new RunSidePanel(tr("Source"), page);
    translatedPanel = new RunSidePanel(tr("Translated"), page);
    connect(sourcePanel, &RunSidePanel::sourceLineActivated, this,
            [this](int line, int column) { jumpToRunLine(false, line, column); });
    connect(translatedPanel, &RunSidePanel::sourceLineActivated, this,
            [this](int line, int column) { jumpToRunLine(true, line, column); });

    auto* sides = new QSplitter(Qt::Horizontal, page);
    sides->addWidget(sourcePanel);
    sides->addWidget(translatedPanel);
    sides->setChildrenCollapsible(false);

    diffTable = makeTable({tr("Line"), tr("Source output"), tr("Translated output")}, 1, page);
    diffTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    diffTable->setColumnWidth(0, 52);
    diffTable->hide();

    auto* split = new QSplitter(Qt::Vertical, page);
    split->addWidget(sides);
    split->addWidget(diffTable);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 2);
    split->setChildrenCollapsible(false);

    layout->addLayout(header);
    layout->addWidget(compareBanner);
    layout->addWidget(split, 1);

    sourcePanel->showIdle(tr("Run Source or Run Both & Compare to see the program's output."));
    translatedPanel->hide();
    return page;
}

void CompilerPage::fillLanguageChoices()
{
    const QSignalBlocker sourceBlocker(sourceBox);
    const QSignalBlocker targetBlocker(targetBox);
    for (Language language : allLanguages()) {
        sourceBox->addItem(languageText(language), int(language));
        targetBox->addItem(targetText(language), int(language));
    }
    sourceBox->setCurrentIndex(sourceBox->findData(int(Language::Cpp)));
    targetBox->setCurrentIndex(targetBox->findData(int(Language::Java)));
    updateTargetChoices();
    connect(sourceBox, &QComboBox::currentIndexChanged, this,
            &CompilerPage::onSourceLanguageChanged);
    connect(targetBox, &QComboBox::currentIndexChanged, this,
            &CompilerPage::onTargetLanguageChanged);
}

Language CompilerPage::sourceLanguage() const
{
    return Language(sourceBox->currentData().toInt());
}

Language CompilerPage::targetLanguage() const
{
    return Language(targetBox->currentData().toInt());
}

// The source language cannot be chosen as the target: its entry is greyed out, with a tooltip
// saying why. If it was the target, the target moves to another language.
void CompilerPage::updateTargetChoices()
{
    auto* model = qobject_cast<QStandardItemModel*>(targetBox->model());
    const Language source = sourceLanguage();
    for (int row = 0; row < targetBox->count(); ++row) {
        QStandardItem* item = model->item(row);
        const bool same = Language(item->data(Qt::UserRole).toInt()) == source;
        item->setEnabled(!same);
        item->setToolTip(same ? tr("The program is already written in %1: choose another target")
                                    .arg(targetText(source))
                              : QString());
    }
    if (targetLanguage() == source) {
        // The usual pair: C++ ↔ Java, everything else into C++.
        const Language other = source == Language::Cpp ? Language::Java : Language::Cpp;
        const QSignalBlocker blocker(targetBox);
        targetBox->setCurrentIndex(targetBox->findData(int(other)));
    }
}

// A new source language changes nearly everything: the samples, the colouring, the lexer DFA,
// and the target if it was the same language.
void CompilerPage::onSourceLanguageChanged()
{
    detachSample();
    updateTargetChoices();
    editor->setLanguage(sourceLanguage());
    {
        // The lexer of the new language becomes the selected automaton.
        const QSignalBlocker blocker(lexerBox);
        const int index = lexerBox->findData(lexerDfaIdFor(sourceLanguage()));
        if (index >= 0)
            lexerBox->setCurrentIndex(index);
    }
    shownLexerId = -1;
    showLexerAutomaton();
    updateCaptions();
    invalidateTranslation();
    fillSampleList();
}

void CompilerPage::onTargetLanguageChanged()
{
    updateCaptions();
    invalidateTranslation();
}

void CompilerPage::updateCaptions()
{
    const Language source = sourceLanguage();
    const Language target = targetLanguage();
    const QString from = languageText(source);
    editor->setPlaceholderText(tr("Write a %1 program here, or pick a sample above.").arg(from));

    QString tokens = tr("The source text cut into tokens by the %1 lexer DFA. Select a token to "
                        "see the state that accepted it (double-click to open the automaton).")
                         .arg(from);
    if (source == Language::Python)
        tokens += tr(" The <i>Newline</i>, <i>Indent</i> and <i>Dedent</i> rows are added after "
                     "the DFA by the indentation pass: they are how Python marks its blocks.");
    tokensCaption->setText(tokens);
    tokensCaption->setTextFormat(Qt::RichText);

    QString symbols = tr("Every variable declared, with its type and the line it is declared on.");
    if (source == Language::Python)
        symbols = tr("Python has no declarations: a variable is declared by its first "
                     "assignment and keeps that type.");
    symbolsCaption->setText(symbols);

    outputCaption->setText(outputFileName(target));
    outputView->setLanguage(target);
    updateRunControls();

    const QStringList help = pipelineStageHelp(source, target);
    for (int i = 0; i < pipelineLabels.size(); ++i)
        pipelineLabels[i]->setToolTip(help.value(i));
}

void CompilerPage::fillSampleList()
{
    const QString pattern = "*" + fromStd(fileExtension(sourceLanguage()));
    QStringList names = QDir(sampleFolder(sourceLanguage())).entryList({pattern}, QDir::Files);
    std::sort(names.begin(), names.end(), sampleComesBefore);
    const QSignalBlocker blocker(sampleBox);
    sampleBox->clear();
    for (const QString& name : names) {
        // A separator between the valid programs and the ones that demonstrate errors.
        if (name.startsWith('e') && sampleBox->count() > 0 &&
            !sampleBox->itemText(sampleBox->count() - 1).startsWith('e'))
            sampleBox->insertSeparator(sampleBox->count());
        sampleBox->addItem(name);
    }
    sampleBox->setCurrentIndex(-1);
}

void CompilerPage::refreshLexerChoices()
{
    const int ownLexerId = lexerDfaIdFor(sourceLanguage());
    const int keepId = lexerBox->count() > 0 ? selectedLexerId() : ownLexerId;
    {
        const QSignalBlocker blocker(lexerBox);
        lexerBox->clear();
        const AutomatonStore& store = compiler.store();
        for (int i = 0; i < store.size(); ++i) {
            const Automaton& automaton = store.at(i);
            // The language tag tells the four lexers apart; a user automaton has none.
            QString text = QString("%1 · %2").arg(automaton.id).arg(fromStd(automaton.name));
            if (!automaton.language.empty() && automaton.name.find(automaton.language) == std::string::npos)
                text += QString("  [%1]").arg(fromStd(automaton.language));
            lexerBox->addItem(text, automaton.id);
            lexerBox->setItemData(lexerBox->count() - 1,
                                  automaton.language.empty()
                                      ? tr("A user automaton: usable as a lexer if it is a DFA "
                                           "whose accepting states name token classes")
                                      : tr("The lexer DFA of %1").arg(fromStd(automaton.language)),
                                  Qt::ToolTipRole);
        }
        const int keepIndex = lexerBox->findData(keepId);
        lexerBox->setCurrentIndex(keepIndex >= 0 ? keepIndex : lexerBox->findData(ownLexerId));
    }
    // Redraw: the automaton under the chosen ID may be a different one now.
    shownLexerId = -1;
    showLexerAutomaton();
    // The chosen automaton was deleted: the page falls back to the lexer DFA.
    if (selectedLexerId() != keepId)
        invalidateTranslation();
}

int CompilerPage::selectedLexerId() const
{
    // The source language decides: its lexer DFA is stored under a fixed ID.
    return lexerDfaIdFor(sourceLanguage());
}

const Automaton* CompilerPage::selectedLexer() const
{
    return compiler.findLexer(selectedLexerId());
}

void CompilerPage::showLexerAutomaton()
{
    if (shownLexerId == selectedLexerId())
        return;
    shownLexerId = selectedLexerId();
    if (const Automaton* lexer = selectedLexer())
        lexerView->showAutomaton(*lexer);
    else
        lexerView->clear();
}

bool CompilerPage::loadSample(const QString& fileName)
{
    const int index = sampleBox->findText(fileName);
    if (index < 0)
        return false;
    {
        const QSignalBlocker blocker(sampleBox);
        sampleBox->setCurrentIndex(index);
    }
    loadSelectedSample();
    return true;
}

void CompilerPage::openSourceFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("Open source code"), QString(),
        tr("Supported source files (*.cpp *.java *.cs *.py);;C++ (*.cpp);;Java (*.java);;"
           "C# (*.cs);;Python (*.py)"));
    if (path.isEmpty())
        return;

    const QString extension = "." + QFileInfo(path).suffix().toLower();
    const auto& languages = allLanguages();
    const auto language = std::find_if(languages.begin(), languages.end(), [&](Language candidate) {
        return extension == fromStd(fileExtension(candidate));
    });
    if (language == languages.end()) {
        QMessageBox::warning(this, tr("Unsupported source file"),
                             tr("Choose a .cpp, .java, .cs, or .py file."));
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("Could not open source file"), file.errorString());
        return;
    }
    const QByteArray contents = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        QMessageBox::warning(this, tr("Could not read source file"), file.errorString());
        return;
    }

    if (!editor->toPlainText().isEmpty() && QMessageBox::question(
            this, tr("Replace source code?"), tr("Opening this file will replace the code in the editor."),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes)
        return;

    sourceBox->setCurrentIndex(sourceBox->findData(int(*language)));
    {
        const QSignalBlocker blocker(sampleBox);
        sampleBox->setCurrentIndex(-1);
    }
    detachSample();
    sourceFileLabel->setText(QFileInfo(path).fileName());
    editor->setPlainText(QString::fromUtf8(contents));
    inputEdit->clear();
    invalidateTranslation();
    showResultTab(CodeTab);
    editor->setFocus();
}

void CompilerPage::loadSelectedSample()
{
    if (sampleBox->currentIndex() < 0)
        return;
    QFile file(sampleFolder(sourceLanguage()) + "/" + sampleBox->currentText());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    const QString fileName = sampleBox->currentText();
    loadedSampleCode.clear();
    sampleInput.clear();
    editor->setPlainText(QString::fromUtf8(file.readAll()));
    loadedSampleCode = editor->toPlainText();
    sourceFileLabel->setText(fileName);
    // The samples that read input come with a .stdin file: it becomes the program input.
    const QString inputPath = sampleStdinPath(sourceLanguage(), fileName);
    QFile inputFile(inputPath);
    if (!inputPath.isEmpty() && inputFile.open(QIODevice::ReadOnly | QIODevice::Text))
        sampleInput = QString::fromUtf8(inputFile.readAll());
    inputEdit->setPlainText(sampleInput);
    sampleInput = inputEdit->toPlainText();
}

void CompilerPage::detachSample()
{
    if (loadedSampleCode.isEmpty())
        return;
    if (inputEdit->toPlainText() == sampleInput)
        inputEdit->clear();
    loadedSampleCode.clear();
    sampleInput.clear();
    const QSignalBlocker blocker(sampleBox);
    sampleBox->setCurrentIndex(-1);
    sourceFileLabel->clear();
}

void CompilerPage::showResultTab(ResultTab tab)
{
    resultTabs->setCurrentIndex(tab);
}

void CompilerPage::invalidateTranslation()
{
    if (hasResult) {
        result = CompileResult();
        hasResult = false;
        hasTranslation = false;
        translatedCode.clear();
        if (job == RunJob::None) {
            runState = RunState::None;
            clearComparison();
        }
        showResult();
    }
    updateRunControls();
}

// Runs the whole pipeline on the editor text, then jumps to the tab that matters most:
// the errors when there are some, the translated program when everything passed.
void CompilerPage::compile()
{
    if (job != RunJob::None)
        return;
    const QString source = editor->toPlainText();
    result = compiler.compile(source.toStdString(), sourceLanguage(), targetLanguage(), selectedLexerId());
    hasResult = true;
    hasTranslation = result.success;
    translatedFromText = source;
    translatedFrom = sourceLanguage();
    translatedTo = targetLanguage();
    translatedCode = result.success ? fromStd(result.generatedCode) : QString();
    // A new translation: the last run says nothing about it any more.
    if (job == RunJob::None) {
        runState = RunState::None;
        clearComparison();
    }
    showResult();
    showResultTab(result.success ? CodeTab : DiagnosticsTab);
    updateRunControls();
}

void CompilerPage::clear()
{
    {
        const QSignalBlocker blocker(sampleBox);
        sampleBox->setCurrentIndex(-1);
    }
    sourceFileLabel->clear();
    editor->clear();
    inputEdit->clear();
    result = CompileResult();
    hasResult = false;
    hasTranslation = false;
    runState = RunState::None;
    clearComparison();
    showResult();
    showResultTab(CodeTab);
    editor->setFocus();
}

void CompilerPage::showResult()
{
    showLexerAutomaton();
    showTokens();
    if (result.parseTree)
        treeView->showTree(*result.parseTree);
    else
        treeView->clear();
    showSymbols();
    showDiagnostics();
    showOutput();
    showStatus();
    showPipeline();
    markDiagnosticLines();
    updateTabTitles();
}

void CompilerPage::showTokens()
{
    tokenTable->setRowCount(0);
    tokenTable->setRowCount(int(result.tokens.size()));
    for (int row = 0; row < tokenTable->rowCount(); ++row) {
        const Token& token = result.tokens[row];
        const bool isError = token.type == TokenType::Error;
        const bool isEnd = token.type == TokenType::EndOfInput;
        const bool isLayout = token.type == TokenType::Newline || token.type == TokenType::Indent ||
                              token.type == TokenType::Dedent;
        tokenTable->setItem(row, 0, makeNumberItem(row));
        auto* type = makeItem(fromStd(tokenTypeToString(token.type)),
                              isError ? Theme::error : Theme::textSecondary);
        QTableWidgetItem* lexeme = nullptr;
        if (isEnd) {
            lexeme = makeItem(tr("(end of input)"), Theme::textMuted);
        } else if (isLayout) {
            // No characters of their own: they stand for the line break and the change of
            // indentation, so they are written in italics.
            QFont italic = type->font();
            italic.setItalic(true);
            type->setFont(italic);
            const QString what = token.type == TokenType::Newline  ? tr("(end of line)")
                                 : token.type == TokenType::Indent ? tr("(block opens)")
                                                                   : tr("(block closes)");
            lexeme = makeItem(what, Theme::textMuted);
            lexeme->setFont(italic);
        } else {
            lexeme = makeCodeItem(fromStd(token.lexeme));
        }
        tokenTable->setItem(row, 1, type);
        tokenTable->setItem(row, 2, lexeme);
        tokenTable->setItem(row, 3, makeNumberItem(token.line));
    }
    lexerView->highlightStates({});
    const Automaton* lexer = selectedLexer();
    if (lexer != nullptr && !lexer->language.empty() &&
        lexer->language == languageName(sourceLanguage()))
        lexerCaption->setText(tr("The hand-designed DFA of %1 that the lexer runs (maximal munch). "
                                 "Select a token in the Tokens tab to see which state accepted it.")
                                  .arg(fromStd(lexer->language)));
    else if (lexer != nullptr && !lexer->language.empty())
        lexerCaption->setText(tr("Automaton %1 is the lexer of <b>%2</b>, but the program is "
                                 "%3: the compiler refuses it (see Diagnostics). Choose ID %4.")
                                  .arg(lexer->id)
                                  .arg(fromStd(lexer->language).toHtmlEscaped(),
                                       languageText(sourceLanguage()).toHtmlEscaped())
                                  .arg(lexerDfaIdFor(sourceLanguage())));
    else if (lexer != nullptr)
        lexerCaption->setText(tr("Automaton %1 of the store, chosen as the lexer: <b>%2</b>. "
                                 "Select a token to see which state accepted it.")
                                  .arg(lexer->id)
                                  .arg(fromStd(lexer->name).toHtmlEscaped()));
}

void CompilerPage::showSymbols()
{
    symbolTable->setRowCount(0);
    symbolTable->setRowCount(int(result.symbols.size()));
    for (int row = 0; row < symbolTable->rowCount(); ++row) {
        const Symbol& symbol = result.symbols[row];
        symbolTable->setItem(row, 0, makeCodeItem(fromStd(symbol.name)));
        symbolTable->setItem(row, 1, makeItem(fromStd(symbol.type), Theme::textSecondary));
        symbolTable->setItem(row, 2, makeNumberItem(symbol.line));
    }
}

void CompilerPage::showDiagnostics()
{
    diagnosticTable->setRowCount(0);
    diagnosticTable->setRowCount(int(result.diagnostics.size()));
    for (int row = 0; row < diagnosticTable->rowCount(); ++row) {
        const Diagnostic& diagnostic = result.diagnostics[row];
        const bool isError = diagnostic.severity == Severity::Error;
        auto* severity = makeItem(fromStd(severityToString(diagnostic.severity)),
                                  isError ? Theme::error : Theme::warning);
        severity->setFont(Theme::uiFont(10, QFont::DemiBold));
        diagnosticTable->setItem(row, 0, severity);
        diagnosticTable->setItem(row, 1, makeItem(fromStd(stageToString(diagnostic.stage)),
                                                  Theme::textSecondary));
        // "line:column" when the stage knows the column, as compilers print it.
        // Line 0: the message is about the whole program (the lexer choice, a missing main).
        const QString position = diagnostic.line <= 0 ? QStringLiteral("—")
                                 : diagnostic.column > 0
                                     ? QString("%1:%2").arg(diagnostic.line).arg(diagnostic.column)
                                     : QString::number(diagnostic.line);
        diagnosticTable->setItem(row, 2, makeItem(position, Theme::textSecondary));
        auto* message = makeItem(fromStd(diagnostic.message));
        message->setToolTip(message->text());
        diagnosticTable->setItem(row, 3, message);
    }

    if (!hasResult) {
        diagnosticSummary->setText(tr("Errors and warnings of every stage appear here."));
        setRole(diagnosticSummary, "subtitle");
    } else if (result.diagnostics.empty()) {
        diagnosticSummary->setText(tr("No errors and no warnings."));
        setRole(diagnosticSummary, "success");
    } else {
        diagnosticSummary->setText(tr("%1 · %2 — click a row to jump to its line.")
                                       .arg(countText(result.errorCount(), tr("error")),
                                            countText(result.warningCount(), tr("warning"))));
        setRole(diagnosticSummary, result.errorCount() > 0 ? "error" : "subtitle");
    }
}

void CompilerPage::showOutput()
{
    const QString target = targetText(targetLanguage());
    if (result.success)
        outputView->setPlainText(fromStd(result.generatedCode));
    else if (hasResult)
        outputView->setPlainText(targetLanguage() == Language::Python
                                     ? tr("# No %1 output: the program has errors.\n"
                                          "# See the Diagnostics tab.").arg(target)
                                     : tr("// No %1 output: the program has errors.\n"
                                          "// See the Diagnostics tab.").arg(target));
    else
        outputView->setPlainText(QString());
}

void CompilerPage::showStatus()
{
    if (!hasResult) {
        statusLabel->setText(tr("Open a file, choose a sample, or write code. Then click Translate."));
        setRole(statusLabel, "status");
        return;
    }
    const QString problems = tr("%1 · %2").arg(countText(result.errorCount(), tr("error")),
                                               countText(result.warningCount(), tr("warning")));
    if (result.success) {
        const QString tokens = countText(int(result.tokens.size()), tr("token"));
        statusLabel->setText(tr("✓ Translated — %1 · %2").arg(tokens, problems));
        setRole(statusLabel, "success");
    } else {
        // Shorter on failure: the pipeline dots already say which stage stopped it.
        statusLabel->setText(tr("✗ Failed — %1").arg(problems));
        setRole(statusLabel, "error");
    }
}

// Lexer › Parser › Semantic › target, each with a coloured dot: green for stages that passed,
// red for the stage that reported the first error, grey for the stages never reached
// (the pipeline stops at the first stage with an error).
void CompilerPage::showPipeline()
{
    const QStringList names = pipelineStageNames(targetLanguage());
    int failedStage = COMPILER_STAGES;    // "none failed"
    for (const Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == Severity::Error)
            failedStage = std::min(failedStage, int(diagnostic.stage));
    }
    for (int i = 0; i < pipelineLabels.size(); ++i) {
        QColor dot = Theme::textMuted;
        if (i >= COMPILER_STAGES) {
            // Run: its own state, set by the last run (blue while running).
            dot = runState == RunState::Busy     ? Theme::accent
                  : runState == RunState::Passed ? Theme::success
                  : runState == RunState::Failed ? Theme::error
                                                 : Theme::textMuted;
        } else if (hasResult && i < failedStage) {
            dot = Theme::success;
        } else if (hasResult && i == failedStage) {
            dot = Theme::error;
        }
        pipelineLabels[i]->setText(QString("<span style='color:%1'>●</span> "
                                           "<span style='color:%2'>%3</span>")
                                       .arg(dot.name(), Theme::textSecondary.name(), names[i]));
    }
}

void CompilerPage::markDiagnosticLines()
{
    editor->clearMarks();
    for (const Diagnostic& diagnostic : result.diagnostics) {
        const bool isError = diagnostic.severity == Severity::Error;
        editor->markLine(diagnostic.line, isError ? Theme::error : Theme::warning);
    }
}

void CompilerPage::updateTabTitles()
{
    auto titled = [this](const QString& name, size_t count) {
        return hasResult ? QString("%1 (%2)").arg(name).arg(count) : name;
    };
    resultTabs->setTabText(TokensTab, titled(tr("Tokens"), result.tokens.size()));
    resultTabs->setTabText(DiagnosticsTab, titled(tr("Diagnostics"), result.diagnostics.size()));
}

// Replays the lexer DFA on the lexeme of the selected token and highlights the state where the
// run ends: that accepting state is what decided the token's class.
void CompilerPage::showTokenInLexerDfa(int row)
{
    if (row < 0 || row >= int(result.tokens.size()))
        return;
    const Token& token = result.tokens[row];
    const QString lexeme = fromStd(token.lexeme).toHtmlEscaped();
    if (token.type == TokenType::Newline || token.type == TokenType::Indent ||
        token.type == TokenType::Dedent) {
        lexerView->highlightStates({});
        lexerCaption->setText(tr("<b>%1</b> is not read by the DFA: the indentation pass adds it "
                                 "after the DFA, by comparing the indentation of each line with "
                                 "a stack of the open blocks' indentations.")
                                  .arg(fromStd(tokenTypeToString(token.type))));
        return;
    }
    if (token.type == TokenType::EndOfInput) {
        lexerView->highlightStates({});
        lexerCaption->setText(tr("<b>End of input</b> is added by the lexer when the text runs "
                                 "out; no DFA state produces it."));
        return;
    }

    const Automaton* lexer = selectedLexer();
    if (lexer == nullptr)
        return;
    const Automaton& dfa = *lexer;
    const SimulationResult run = simulate(dfa, token.lexeme);
    if (!run.accepted || run.trace.empty()) {
        lexerView->highlightStates({});
        lexerCaption->setText(tr("The DFA does not accept <b>%1</b>. %2.")
                                  .arg(lexeme, fromStd(run.message).toHtmlEscaped()));
        return;
    }

    const int finalState = *run.trace.back().begin();
    const State& accepting = dfa.states[finalState];
    QString text = tr("<b>%1</b> — path %2, accepted as <b>%3</b>.")
                       .arg(lexeme, describeRun(dfa, run).toHtmlEscaped(),
                            fromStd(accepting.acceptToken));
    if (token.type == TokenType::Keyword)
        text += tr(" It is in the keyword list, so the lexer turns it into a <b>Keyword</b>.");
    lexerView->highlightStates({finalState});
    lexerCaption->setText(text);
}

// Selects the token's characters in the editor, so the table and the source stay linked.
void CompilerPage::selectTokenInEditor(int row)
{
    if (row < 0 || row >= int(result.tokens.size()))
        return;
    const Token& token = result.tokens[row];
    editor->selectText(token.line, token.column, int(fromStd(token.lexeme).length()));
}

void CompilerPage::jumpToDiagnostic(int row)
{
    if (row < 0 || row >= int(result.diagnostics.size()))
        return;
    const Diagnostic& diagnostic = result.diagnostics[row];
    if (diagnostic.line > 0) {
        showResultTab(CodeTab);
        editor->goToLine(diagnostic.line, diagnostic.column);
    }
}

// ---------------------------------------------------------------------------------------------
// Run feature: compile and run the programs with the real toolchains (CodeRunner), show both
// outputs in the Run tab, compare them.

// Looks for g++, javac/java, dotnet and python on a worker thread (each is started once with
// --version, which takes about a second), so the window opens at once.
void CompilerPage::startToolchainDetection()
{
    const int generation = ++detectionGeneration;
    toolchain = Toolchain();
    updateRunControls();

    const ToolOverrides overrides = runSettings;
    auto found = std::make_shared<Toolchain>();
    QThread* thread = QThread::create([overrides, found]() { *found = detectToolchain(overrides); });
    connect(thread, &QThread::finished, this, [this, found, generation]() {
        if (generation != detectionGeneration)
            return;   // Settings changed meanwhile: a newer detection is running
        toolchain = *found;
        runner->setToolchain(toolchain);
        updateRunControls();
    });
    connect(thread, &QThread::finished, thread, &QObject::deleteLater);
    thread->start();
}

void CompilerPage::openRunSettings()
{
    RunSettingsDialog dialog(runSettings, toolchain, this);
    if (dialog.exec() != QDialog::Accepted)
        return;
    runSettings = dialog.overrides();
    saveToolOverrides(runSettings);
    if (job == RunJob::None)
        startToolchainDetection();
}

// The translation shown in the Output tab was made from exactly the editor's text and the
// languages now chosen. Editing the source or changing From / To makes it stale.
bool CompilerPage::translationIsFresh() const
{
    return hasTranslation && translatedFrom == sourceLanguage() && translatedTo == targetLanguage() &&
           translatedFromText == editor->toPlainText();
}

void CompilerPage::updateRunControls()
{
    if (runSourceButton == nullptr || runOutputButton == nullptr || runBothButton == nullptr)
        return;   // still building the page
    const bool busy = job != RunJob::None;
    const Language source = sourceLanguage();
    const Language target = targetLanguage();
    const bool hasCode = !editor->toPlainText().trimmed().isEmpty();

    // Why a language cannot run: still looking, or its toolchain is missing.
    auto missing = [this](Language language) -> QString {
        if (!toolchain.detected)
            return tr("Looking for the compilers…");
        if (!toolchain.available(language))
            return tr("%1 cannot be run: %2").arg(targetText(language), installHint(language));
        return QString();
    };

    auto showAvailability = [this](QLabel* label, Language language, bool visible) {
        const bool available = toolchain.available(language);
        label->setVisible(visible && !available);
        label->setText(toolchain.detected
                           ? tr("%1 tools required to run").arg(targetText(language))
                           : tr("Checking run tools…"));
        label->setToolTip(toolchain.describe(language));
    };

    showAvailability(sourceRunHint, source, true);
    QString why = missing(source);
    runSourceButton->setEnabled(!busy && hasCode && why.isEmpty());
    runSourceButton->setToolTip(why.isEmpty() ? tr("Compile and run the %1 program in the editor")
                                                    .arg(targetText(source))
                                              : why);

    why = missing(target);
    const bool fresh = translationIsFresh();
    showAvailability(outputRunHint, target, fresh);
    runOutputButton->setEnabled(!busy && fresh && why.isEmpty());
    if (!why.isEmpty())
        runOutputButton->setToolTip(why);
    else if (!fresh)
        runOutputButton->setToolTip(tr("Translate first: Run Output runs the translated program, so "
                                       "it waits for a successful translation of the current source"));
    else
        runOutputButton->setToolTip(tr("Compile and run the translated %1 program").arg(targetText(target)));

    why = missing(source);
    if (why.isEmpty())
        why = missing(target);
    runBothButton->setEnabled(!busy && fresh && why.isEmpty());
    if (!fresh)
        why = tr("Translate successfully before running both programs.");
    runBothButton->setToolTip(why.isEmpty() ? tr("Run the %1 and the %2 program with the same input "
                                                 "and compare what they print  (F6)")
                                                  .arg(targetText(source), targetText(target))
                                            : why);

    editor->setReadOnly(busy);
    inputEdit->setReadOnly(busy);
    sourceBox->setEnabled(!busy);
    targetBox->setEnabled(!busy);
    sampleBox->setEnabled(!busy);
    openFileButton->setEnabled(!busy);
    clearButton->setVisible(!busy);
    stopButton->setVisible(busy);
}

void CompilerPage::runSource()
{
    startJob(RunJob::Source);
}

void CompilerPage::runOutput()
{
    if (translationIsFresh())
        startJob(RunJob::Output);
}

void CompilerPage::runBothAndCompare()
{
    if (job != RunJob::None || !translationIsFresh() || !runBothButton->isEnabled())
        return;
    startJob(RunJob::Both);
}

void CompilerPage::stopRun()
{
    runner->stop();
}

void CompilerPage::startJob(RunJob newJob)
{
    if (job != RunJob::None || runner->isRunning())
        return;
    if (inputEdit->toPlainText().isEmpty()) {
        if (!loadedSampleCode.isEmpty()) {
            inputEdit->setPlainText(sampleInput);
        } else {
            QMessageBox dialog(QMessageBox::Question, tr("Program input is empty"),
                               tr("If your program reads a number or text, enter it before running."),
                               QMessageBox::NoButton, this);
            auto* enterInput = dialog.addButton(tr("Enter Input"), QMessageBox::RejectRole);
            auto* runWithout = dialog.addButton(tr("Run Without Input"), QMessageBox::AcceptRole);
            dialog.setDefaultButton(enterInput);
            dialog.exec();
            if (dialog.clickedButton() != runWithout) {
                showResultTab(CodeTab);
                inputEdit->setFocus();
                return;
            }
        }
    }

    job = newJob;
    runInput = inputEdit->toPlainText();
    clearComparison();
    sourcePanel->setVisible(newJob != RunJob::Output);
    translatedPanel->setVisible(newJob != RunJob::Source);
    if (newJob == RunJob::Both)
        translatedPanel->showIdle(tr("Waiting for the source program to finish…"));
    runState = RunState::Busy;
    statusLabel->setText(tr("Running…"));
    setRole(statusLabel, "status");
    showPipeline();
    updateRunControls();
    showResultTab(RunTab);
    runSide(newJob == RunJob::Output);
}

RunSidePanel* CompilerPage::sidePanel(bool translated) const
{
    return translated ? translatedPanel : sourcePanel;
}

void CompilerPage::runSide(bool translated)
{
    runningTranslated = translated;
    RunRequest request;
    request.language = translated ? translatedTo : sourceLanguage();
    request.code = translated ? translatedCode : editor->toPlainText();
    request.stdinText = runInput;
    request.timeoutMs = runSettings.timeoutSeconds * 1000;
    if (translated)
        hasTranslatedRun = false;
    else
        hasSourceRun = false;
    sidePanel(translated)->showRunning(request.language, tr("Starting…"));
    runner->start(request);
}

void CompilerPage::onRunProgress(const QString& message)
{
    const Language language = runningTranslated ? translatedTo : sourceLanguage();
    sidePanel(runningTranslated)->showRunning(language, message);
    statusLabel->setText(tr("%1 (%2): %3")
                             .arg(runningTranslated ? tr("Translated") : tr("Source"), targetText(language), message));
    setRole(statusLabel, "status");
}

void CompilerPage::onRunFinished(const RunResult& run)
{
    sidePanel(runningTranslated)->showResult(run);
    if (runningTranslated) {
        translatedRun = run;
        hasTranslatedRun = true;
    } else {
        sourceRun = run;
        hasSourceRun = true;
    }
    // Run Both: the translated program runs next, even when the source failed, so both sides
    // can be seen. Stop ends the whole job.
    if (job == RunJob::Both && !runningTranslated && run.status != RunStatus::Stopped) {
        runSide(true);
        return;
    }
    finishJob(run.status == RunStatus::Stopped);
}

void CompilerPage::finishJob(bool stopped)
{
    const RunJob finished = job;
    job = RunJob::None;
    runInput.clear();
    if (stopped) {
        runState = RunState::Failed;
        statusLabel->setText(tr("■ Stopped."));
        setRole(statusLabel, "error");
    } else if (finished == RunJob::Both) {
        showComparison();
    } else {
        const RunResult& run = finished == RunJob::Output ? translatedRun : sourceRun;
        const QString side = finished == RunJob::Output ? tr("Translated") : tr("Source");
        const bool ok = run.status == RunStatus::Ok;
        runState = ok ? RunState::Passed : RunState::Failed;
        statusLabel->setText(ok ? tr("✓ %1 ran — exit 0 · %2 ms").arg(side).arg(run.runMs)
                                : tr("✗ %1: %2 — %3").arg(side, runStatusText(run.status), run.message));
        setRole(statusLabel, ok ? "success" : "error");
    }
    showPipeline();
    updateRunControls();
}

// The banner and the diff after Run Both & Compare. Trailing whitespace and CRLF / LF do not
// count (see comparableLines).
void CompilerPage::showComparison()
{
    const QString banner = "QLabel { background: %1; color: %2; border: 1px solid %3; border-radius: 6px;"
                           " padding: 8px 12px; font-weight: 600; }";
    const QString ok = banner.arg("#DCFCE7", "#166534", "#86EFAC");
    const QString bad = banner.arg("#FEE2E2", "#991B1B", "#FCA5A5");

    if (!hasSourceRun || !hasTranslatedRun || !sourceRun.ran() || !translatedRun.ran()) {
        const RunResult& failed = (hasSourceRun && sourceRun.ran()) ? translatedRun : sourceRun;
        const QString side = &failed == &sourceRun ? tr("source") : tr("translated");
        compareBanner->setText(tr("Not compared — the %1 program did not run to its end: %2.")
                                   .arg(side, runStatusText(failed.status).toHtmlEscaped()));
        compareBanner->setStyleSheet(bad);
        compareBanner->show();
        runState = RunState::Failed;
        statusLabel->setText(tr("✗ Not compared: the %1 program did not run (%2).")
                                 .arg(side, runStatusText(failed.status)));
        setRole(statusLabel, "error");
        return;
    }

    const OutputComparison comparison = compareOutputs(sourceRun.stdoutText, translatedRun.stdoutText);
    QString extra;
    if (sourceRun.exitCode != translatedRun.exitCode)
        extra = tr(" (the exit codes differ: %1 and %2)").arg(sourceRun.exitCode).arg(translatedRun.exitCode);

    if (comparison.match) {
        compareBanner->setText(tr("Outputs match ✓ — the %1 and the %2 program printed the same %3.%4")
                                   .arg(targetText(sourceRun.language), targetText(translatedRun.language),
                                        countText(int(comparison.left.size()), tr("line")),
                                        extra.toHtmlEscaped()));
        compareBanner->setStyleSheet(ok);
        compareBanner->show();
        diffTable->hide();
        runState = sourceRun.status == RunStatus::Ok && translatedRun.status == RunStatus::Ok
                       ? RunState::Passed
                       : RunState::Failed;
        statusLabel->setText(tr("✓ Outputs match"));
        setRole(statusLabel, "success");
        return;
    }

    const int first = comparison.firstDifference;
    compareBanner->setText(tr("Outputs differ ✗ — first difference at line %1.%2")
                               .arg(first + 1)
                               .arg(extra.toHtmlEscaped()));
    compareBanner->setStyleSheet(bad);
    compareBanner->show();
    runState = RunState::Failed;
    statusLabel->setText(tr("✗ Outputs differ at line %1").arg(first + 1));
    setRole(statusLabel, "error");

    // Line by line, same line numbers on both sides; every differing row is tinted and the
    // first one is bold and scrolled into view (not selected: the selection colour would hide
    // the red).
    diffTable->setHorizontalHeaderLabels({tr("Line"),
                                          tr("Source output (%1)").arg(targetText(sourceRun.language)),
                                          tr("Translated output (%1)").arg(targetText(translatedRun.language))});
    const int rows = int(std::max(comparison.left.size(), comparison.right.size()));
    diffTable->setRowCount(0);
    diffTable->setRowCount(rows);
    const QColor differs("#FEF2F2");
    const QColor firstColour("#FECACA");
    for (int row = 0; row < rows; ++row) {
        const bool hasLeft = row < comparison.left.size();
        const bool hasRight = row < comparison.right.size();
        const bool same = hasLeft && hasRight && comparison.left.at(row) == comparison.right.at(row);
        auto* number = makeNumberItem(row + 1);
        auto* left = hasLeft ? makeCodeItem(comparison.left.at(row)) : makeItem(tr("(no line)"), Theme::textMuted);
        auto* right = hasRight ? makeCodeItem(comparison.right.at(row)) : makeItem(tr("(no line)"), Theme::textMuted);
        if (!same) {
            for (QTableWidgetItem* item : {number, left, right}) {
                item->setBackground(row == first ? firstColour : differs);
                if (row == first) {
                    QFont font = item->font();
                    font.setBold(true);
                    item->setFont(font);
                }
            }
        }
        diffTable->setItem(row, 0, number);
        diffTable->setItem(row, 1, left);
        diffTable->setItem(row, 2, right);
    }
    diffTable->show();
    diffTable->scrollToItem(diffTable->item(first, 0), QAbstractItemView::PositionAtCenter);
    sourcePanel->markDifference(first);
    translatedPanel->markDifference(first);
}

void CompilerPage::clearComparison()
{
    if (compareBanner == nullptr)
        return;
    compareBanner->hide();
    diffTable->hide();
    diffTable->setRowCount(0);
    sourcePanel->markDifference(-1);
    translatedPanel->markDifference(-1);
}

// A click on "main.cpp:12:5: error ..." (or a stack-trace line) in the Run tab: the source
// side's lines are in the left editor, the translated side's in the right editor.
void CompilerPage::jumpToRunLine(bool translated, int line, int column)
{
    showResultTab(CodeTab);
    (translated ? outputView : editor)->goToLine(line, std::max(column, 1));
}
