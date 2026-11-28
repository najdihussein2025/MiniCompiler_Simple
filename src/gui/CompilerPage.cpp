// CompilerPage.cpp
#include "CompilerPage.h"

#include "AutomatonView.h"
#include "CodeEditor.h"
#include "ParseTreeView.h"
#include "Theme.h"

#include <QComboBox>
#include <QDir>
#include <QFile>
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

// The four stages under the editor, in the order of the Stage enum (Diagnostic.h); the last one
// is named after the target language.
QStringList pipelineStageNames(Language target)
{
    return {QObject::tr("Lexer"), QObject::tr("Parser"), QObject::tr("Semantic"), targetText(target)};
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
                        "program with the meaning %2 gives it.").arg(targetText(target), from)};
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
QWidget* wrapDiagram(DiagramView* view, QLabel* caption, QWidget* parent)
{
    auto* page = new QWidget(parent);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto* bar = new QHBoxLayout;
    bar->addWidget(caption, 1);
    auto* zoomOut = makeFlatButton("−", page);
    auto* zoomIn = makeFlatButton("+", page);
    auto* fit = makeFlatButton(QObject::tr("Fit"), page);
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
    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(createEditorPanel());
    splitter->addWidget(createResultTabs());
    splitter->setStretchFactor(0, 2);
    splitter->setStretchFactor(1, 3);
    splitter->setSizes({610, 770});
    splitter->setChildrenCollapsible(false);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 16, 16, 16);
    layout->addWidget(splitter);

    // Ctrl+Return is the usual "run" key of code playgrounds, F5 the one of IDEs.
    for (const QKeySequence& key : {QKeySequence(Qt::CTRL | Qt::Key_Return),
                                    QKeySequence(Qt::CTRL | Qt::Key_Enter),
                                    QKeySequence(Qt::Key_F5)}) {
        auto* shortcut = new QShortcut(key, this);
        connect(shortcut, &QShortcut::activated, this, &CompilerPage::compile);
    }

    fillLanguageChoices();
    refreshLexerChoices();
    updateCaptions();
    fillSampleList();
    loadSelectedSample();
}

QWidget* CompilerPage::createEditorPanel()
{
    auto* panel = new QWidget(this);
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(0, 0, 4, 0);
    layout->setSpacing(10);

    editor = new CodeEditor(panel);

    layout->addWidget(createToolbar());
    layout->addWidget(editor, 1);
    layout->addWidget(createStatusRow());
    return panel;
}

// Two rows above the editor: the translation (source → target, and the lexer automaton), then
// the sample programs and the actions.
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
    connect(lexerBox, &QComboBox::currentIndexChanged, this, [this]() {
        if (!editor->toPlainText().isEmpty())
            compile();
    });

    auto* languageRow = new QHBoxLayout;
    languageRow->setSpacing(8);
    languageRow->addWidget(new QLabel(tr("From"), bar));
    languageRow->addWidget(sourceBox);
    languageRow->addWidget(new QLabel(tr("To"), bar));
    languageRow->addWidget(targetBox);
    languageRow->addStretch(1);

    sampleBox = new QComboBox(bar);
    sampleBox->setMinimumWidth(220);
    sampleBox->setPlaceholderText(tr("Choose a sample…"));
    sampleBox->setToolTip(tr("Example programs of the source language: the numbered ones "
                             "translate, the e… ones show one error each"));
    connect(sampleBox, &QComboBox::currentIndexChanged, this, &CompilerPage::loadSelectedSample);

    auto* clearButton = makeFlatButton(tr("Clear"), bar);
    auto* compileButton = new QPushButton(tr("Translate"), bar);
    compileButton->setCursor(Qt::PointingHandCursor);
    compileButton->setToolTip(tr("Run every stage and translate  (Ctrl+Enter or F5)"));
    connect(clearButton, &QPushButton::clicked, this, &CompilerPage::clear);
    connect(compileButton, &QPushButton::clicked, this, &CompilerPage::compile);

    auto* actionRow = new QHBoxLayout;
    actionRow->setSpacing(8);
    actionRow->addWidget(sampleBox);
    actionRow->addStretch(1);
    actionRow->addWidget(clearButton);
    actionRow->addWidget(compileButton);

    rows->addLayout(languageRow);
    rows->addLayout(actionRow);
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

QTabWidget* CompilerPage::createResultTabs()
{
    resultTabs = new QTabWidget(this);
    resultTabs->setUsesScrollButtons(true);
    // Six tabs share the right half of the window: slightly tighter than the page tabs.
    resultTabs->setStyleSheet("QTabBar::tab { padding: 8px 11px; }");

    resultTabs->addTab(createTokensTab(), tr("Tokens"));
    resultTabs->addTab(createLexerTab(), tr("Lexer Automaton"));
    resultTabs->addTab(createParseTreeTab(), tr("Parse Tree"));
    resultTabs->addTab(createSymbolsTab(), tr("Symbol Table"));
    resultTabs->addTab(createDiagnosticsTab(), tr("Diagnostics"));
    resultTabs->addTab(createOutputTab(), tr("Output"));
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
    connect(diagnosticTable, &QTableWidget::cellClicked, this,
            [this](int row) { jumpToDiagnostic(row); });

    diagnosticSummary = new QLabel(this);
    return wrapTable(diagnosticTable, diagnosticSummary, this);
}

// The translated program, next to the source editor on the left: together they are the split
// source / target view.
QWidget* CompilerPage::createOutputTab()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto* bar = new QHBoxLayout;
    outputCaption = makeHint(QString(), page);
    bar->addWidget(outputCaption, 1);

    outputView = new CodeEditor(page, Language::Java);
    outputView->setReadOnly(true);

    layout->addLayout(bar);
    layout->addWidget(outputView, 1);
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
    fillSampleList();
    // The text in the editor belongs to the old language: show the first sample of the new one.
    loadSelectedSample();
}

void CompilerPage::onTargetLanguageChanged()
{
    updateCaptions();
    if (!editor->toPlainText().isEmpty())
        compile();
    else
        showResult();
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

    outputCaption->setText(tr("%1 — the same program in %2, next to the %3 source on the left.")
                               .arg(outputFileName(target), targetText(target), from));
    outputView->setLanguage(target);
    resultTabs->setTabText(OutputTab, tr("%1 Output").arg(targetText(target)));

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
    sampleBox->setCurrentIndex(names.isEmpty() ? -1 : 0);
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
    if (selectedLexerId() != keepId && hasResult)
        compile();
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

void CompilerPage::loadSelectedSample()
{
    if (sampleBox->currentIndex() < 0)
        return;
    QFile file(sampleFolder(sourceLanguage()) + "/" + sampleBox->currentText());
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    editor->setPlainText(QString::fromUtf8(file.readAll()));
    compile();
}

void CompilerPage::showResultTab(ResultTab tab)
{
    resultTabs->setCurrentIndex(tab);
}

// Runs the whole pipeline on the editor text, then jumps to the tab that matters most:
// the errors when there are some, the translated program when everything passed.
void CompilerPage::compile()
{
    result = compiler.compile(editor->toPlainText().toStdString(), sourceLanguage(),
                              targetLanguage(), selectedLexerId());
    hasResult = true;
    showResult();
    showResultTab(result.success ? OutputTab : DiagnosticsTab);
}

void CompilerPage::clear()
{
    {
        const QSignalBlocker blocker(sampleBox);
        sampleBox->setCurrentIndex(-1);
    }
    editor->clear();
    result = CompileResult();
    hasResult = false;
    showResult();
    showResultTab(TokensTab);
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
        statusLabel->setText(tr("Pick a sample or write a program, then press Compile."));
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
    int failedStage = int(names.size());    // "none failed"
    for (const Diagnostic& diagnostic : result.diagnostics) {
        if (diagnostic.severity == Severity::Error)
            failedStage = std::min(failedStage, int(diagnostic.stage));
    }
    for (int i = 0; i < pipelineLabels.size(); ++i) {
        QColor dot = Theme::textMuted;
        if (hasResult && i < failedStage)
            dot = Theme::success;
        else if (hasResult && i == failedStage)
            dot = Theme::error;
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
    editor->goToLine(diagnostic.line, diagnostic.column);
}
