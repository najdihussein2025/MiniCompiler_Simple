// CompilerPage.h
// Page 1 of the studio: pick a source and a target language, write (or pick) a program, translate
// it, and look at what every stage of the pipeline produced: tokens and the lexer DFA of the
// source language (lexical analysis), the derivation (parse) tree (syntax analysis),
// the symbol table and diagnostics (semantics), and finally the program in the target language,
// shown next to the source (brief 4.5: display all results).
//
// The Run tab goes one step further than translating: it compiles and runs the source program
// and the translated one with the real toolchains (g++, javac/java, dotnet, python), shows both
// outputs side by side, and compares what they print (see src/runner/CodeRunner.h).
#pragma once

#include "../core/Compiler.h"
#include "../runner/CodeRunner.h"
#include "../runner/Toolchain.h"

#include <QStringList>
#include <QWidget>

class AutomatonView;
class CodeEditor;
class ParseTreeView;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class RunSidePanel;
class QTabWidget;
class QTableWidget;

class CompilerPage : public QWidget {
    Q_OBJECT
public:
    // The inner tabs on the right, in display order.
    enum ResultTab { CodeTab, TokensTab, LexerTab, ParseTreeTab, SymbolsTab, DiagnosticsTab,
                     RunTab, ResultTabCount };

    explicit CompilerPage(Compiler& compiler, QWidget* parent = nullptr);

    Language sourceLanguage() const;
    Language targetLanguage() const;

    // Loads one of the embedded samples of the source language (e.g. "04_types.cpp") and
    // compiles it.
    bool loadSample(const QString& fileName);
    void showResultTab(ResultTab tab);

public slots:
    void compile();
    void clear();
    void invalidateTranslation();
    // Re-reads the store into the "Lexer" choice (after an automaton was added or deleted).
    void refreshLexerChoices();

    // The Run feature: run the editor's program, the translated one, or both and compare.
    void runSource();
    void runOutput();
    void runBothAndCompare();
    void stopRun();

private:
    QWidget* createEditorPanel();
    QWidget* createToolbar();
    QWidget* createStatusRow();
    QTabWidget* createResultTabs();
    QWidget* createTokensTab();
    QWidget* createLexerTab();
    QWidget* createParseTreeTab();
    QWidget* createSymbolsTab();
    QWidget* createDiagnosticsTab();
    QWidget* createCodeTab();
    QWidget* createOutputPanel();
    QWidget* createRunTab();
    QWidget* createInputPanel();

    void fillLanguageChoices();
    void onSourceLanguageChanged();
    void onTargetLanguageChanged();
    void updateTargetChoices();   // greys out the source language in the target list
    void updateCaptions();        // texts that name the languages
    void fillSampleList();
    int selectedLexerId() const;
    const Automaton* selectedLexer() const;   // nullptr if it was removed from the store
    void showLexerAutomaton();
    void loadSelectedSample();
    void detachSample();
    void openSourceFile();
    void showResult();
    void showTokens();
    void showSymbols();
    void showDiagnostics();
    void showOutput();
    void showStatus();
    void showPipeline();
    void markDiagnosticLines();
    void updateTabTitles();

    void showTokenInLexerDfa(int row);
    void selectTokenInEditor(int row);
    void jumpToDiagnostic(int row);

    // Running programs (Run tab).
    enum class RunJob { None, Source, Output, Both };
    enum class RunState { None, Busy, Passed, Failed };   // the "Run" dot of the pipeline
    void startToolchainDetection();
    void openRunSettings();
    bool translationIsFresh() const;   // a successful translation of exactly what is shown
    void updateRunControls();
    void startJob(RunJob job);
    void runSide(bool translated);
    void onRunProgress(const QString& message);
    void onRunFinished(const RunResult& run);
    void finishJob(bool stopped);
    void showComparison();
    void clearComparison();
    void jumpToRunLine(bool translated, int line, int column);
    RunSidePanel* sidePanel(bool translated) const;

    Compiler& compiler;
    CompileResult result;
    bool hasResult = false;

    QComboBox* sourceBox = nullptr;      // the language of the program in the editor
    QComboBox* targetBox = nullptr;      // the language it is translated into
    QComboBox* sampleBox = nullptr;
    QString loadedSampleCode;
    QString sampleInput;
    QComboBox* lexerBox = nullptr;       // which stored automaton tokenises the source
    int shownLexerId = -1;               // the automaton drawn in the Lexer Automaton tab
    CodeEditor* editor = nullptr;
    QLabel* statusLabel = nullptr;
    QList<QLabel*> pipelineLabels;     // Lexer, Parser, Semantic, target language

    QTabWidget* resultTabs = nullptr;
    QTableWidget* tokenTable = nullptr;
    QLabel* tokensCaption = nullptr;
    QLabel* symbolsCaption = nullptr;
    QLabel* sourceFileLabel = nullptr;
    QLabel* outputCaption = nullptr;
    QLabel* sourceRunHint = nullptr;
    QLabel* outputRunHint = nullptr;
    AutomatonView* lexerView = nullptr;
    QLabel* lexerCaption = nullptr;
    ParseTreeView* treeView = nullptr;
    QTableWidget* symbolTable = nullptr;
    QLabel* diagnosticSummary = nullptr;
    QTableWidget* diagnosticTable = nullptr;
    CodeEditor* outputView = nullptr;

    // Run feature.
    CodeRunner* runner = nullptr;
    Toolchain toolchain;               // detected == false while the detection runs
    ToolOverrides runSettings;         // paths and timeout from Settings (QSettings)
    int detectionGeneration = 0;       // a newer detection makes an older result obsolete
    RunJob job = RunJob::None;
    QString runInput;  // captured once for all programs in the current run
    bool runningTranslated = false;    // which side the runner is busy with
    RunState runState = RunState::None;
    RunResult sourceRun;
    RunResult translatedRun;
    bool hasSourceRun = false;
    bool hasTranslatedRun = false;
    // The last successful translation: what Run Output runs, and what it was made from.
    QString translatedFromText;
    Language translatedFrom = Language::Cpp;
    Language translatedTo = Language::Java;
    QString translatedCode;
    bool hasTranslation = false;

    QPushButton* clearButton = nullptr;
    QPushButton* runSourceButton = nullptr;
    QPushButton* runBothButton = nullptr;
    QPushButton* stopButton = nullptr;
    QPushButton* openFileButton = nullptr;
    QPushButton* runOutputButton = nullptr;
    QPlainTextEdit* inputEdit = nullptr;
    RunSidePanel* sourcePanel = nullptr;
    RunSidePanel* translatedPanel = nullptr;
    QLabel* compareBanner = nullptr;
    QTableWidget* diffTable = nullptr;
};
