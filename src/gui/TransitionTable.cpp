// TransitionTable.cpp
// Fills the δ table of the Automata Lab from an Automaton and tints the rows of the current
// states light blue; the other rows alternate. Undefined moves are a light grey "–".
#include "TransitionTable.h"

#include <QHeaderView>
#include <QLabel>
#include <QResizeEvent>

namespace {

const int ROW_HEIGHT = 28;
const int HEADER_HEIGHT = 30;
const QColor TEXT_COLOUR("#0F172A");
const QColor UNDEFINED_COLOUR("#CBD5E1");
const QColor NOTE_COLOUR("#64748B");
const QColor CURRENT_ROW("#DBEAFE");

QString undefinedMark()
{
    return QStringLiteral("–");
}

QFont monoFont(qreal points, bool bold = false)
{
    QFont font(QStringLiteral("Consolas"));
    font.setStyleHint(QFont::Monospace);
    font.setPointSizeF(points);
    font.setBold(bold);
    return font;
}

QTableWidgetItem* makeItem(const QString& text, const QFont& font)
{
    auto* item = new QTableWidgetItem(text);
    item->setFont(font);
    item->setForeground(TEXT_COLOUR);
    item->setTextAlignment(Qt::AlignCenter);
    item->setFlags(Qt::ItemIsEnabled);   // read-only, no selection colour
    return item;
}

}   // namespace

TransitionTable::TransitionTable(QWidget* parent)
    : QTableWidget(parent), emptyLabel(new QLabel(tr("No states yet"), this))
{
    verticalHeader()->hide();
    verticalHeader()->setMinimumSectionSize(ROW_HEIGHT);
    verticalHeader()->setDefaultSectionSize(ROW_HEIGHT);
    verticalHeader()->setSectionResizeMode(QHeaderView::Fixed);
    horizontalHeader()->setHighlightSections(false);
    horizontalHeader()->setMinimumSectionSize(36);
    horizontalHeader()->setFixedHeight(HEADER_HEIGHT);
    horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
    QFont headerFont(QStringLiteral("Segoe UI"));
    headerFont.setPointSizeF(9.5);
    headerFont.setBold(true);
    horizontalHeader()->setFont(headerFont);
    setSelectionMode(QAbstractItemView::NoSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setFocusPolicy(Qt::NoFocus);
    setWordWrap(false);
    setAlternatingRowColors(true);
    setShowGrid(false);

    // Its own card: white, 1px border, rounded corners; the header stays on top while scrolling.
    setStyleSheet(QStringLiteral(
        "TransitionTable { background: #FFFFFF; alternate-background-color: #F8FAFC;"
        "  border: 1px solid #E5E7EB; border-radius: 10px; color: #0F172A; padding: 2px; }"
        "TransitionTable QHeaderView { background: transparent; border: none; }"
        "TransitionTable QHeaderView::section { background: #FFFFFF; color: #0F172A;"
        "  border: none; border-bottom: 1px solid #E5E7EB; padding: 0 8px; }"
        "TransitionTable QTableCornerButton::section { background: #FFFFFF; border: none; }"));

    // About four rows at least; grows with the page but never forces extra height.
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    setMinimumHeight(HEADER_HEIGHT + 4 * ROW_HEIGHT + 8);

    QFont emptyFont(QStringLiteral("Segoe UI"));
    emptyFont.setPointSize(10);
    emptyLabel->setFont(emptyFont);
    emptyLabel->setAlignment(Qt::AlignCenter);
    emptyLabel->setStyleSheet(QStringLiteral("color: #94A3B8; background: transparent; border: none;"));
    emptyLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    updateEmptyState();
}

int TransitionTable::stateCount() const
{
    return rowCount();
}

void TransitionTable::resizeEvent(QResizeEvent* event)
{
    QTableWidget::resizeEvent(event);
    emptyLabel->setGeometry(rect());
}

// An empty table shows "No states yet" in the middle instead of a blank block.
void TransitionTable::updateEmptyState()
{
    const bool empty = rowCount() == 0;
    emptyLabel->setGeometry(rect());
    emptyLabel->setVisible(empty);
    emptyLabel->raise();
    horizontalHeader()->setVisible(!empty);
}

void TransitionTable::clearTable()
{
    automaton = Automaton();
    clear();
    setRowCount(0);
    setColumnCount(0);
    updateEmptyState();
}

// δ(state, symbol): one state for a DFA, a set "{q1, q4}" for an NFA, "–" when undefined.
QString TransitionTable::targetsOf(int stateId, const std::string& symbol) const
{
    QStringList targets;
    for (const Transition& t : automaton.transitionsFrom(stateId)) {
        if (t.symbol == symbol)
            targets.append(QString::fromStdString(automaton.states[t.to].label));
    }
    if (targets.isEmpty())
        return undefinedMark();
    if (automaton.kind == AutomatonKind::NFA)
        return "{" + targets.join(", ") + "}";
    return targets.join(", ");
}

void TransitionTable::showAutomaton(const Automaton& newAutomaton, const QString& noteTitle)
{
    automaton = newAutomaton;
    bool hasNotes = false;
    for (const ::State& state : automaton.states)
        hasNotes = hasNotes || !state.note.empty();
    hasNotes = hasNotes && !noteTitle.isEmpty();

    QStringList symbols;
    for (const std::string& symbol : automaton.alphabet())
        symbols.append(QString::fromStdString(symbol));
    if (automaton.kind == AutomatonKind::NFA)
        symbols.append(QString::fromStdString(EPSILON));

    QStringList headers{tr("State")};
    if (hasNotes)
        headers.append(noteTitle);
    const int firstSymbolColumn = int(headers.size());
    headers.append(symbols);

    clear();
    setColumnCount(int(headers.size()));
    setHorizontalHeaderLabels(headers);
    setRowCount(int(automaton.states.size()));
    for (const ::State& state : automaton.states) {
        const int row = state.id;
        // "→ " for the start state, "* " (and bold) for an accepting one.
        QString label;
        if (state.id == automaton.startState)
            label += QStringLiteral("→ ");
        if (state.isAccepting)
            label += QStringLiteral("* ");
        label += QString::fromStdString(state.label);
        setItem(row, 0, makeItem(label, monoFont(10, state.isAccepting)));
        if (hasNotes) {
            QTableWidgetItem* note = makeItem(QString::fromStdString(state.note), monoFont(9));
            note->setForeground(NOTE_COLOUR);
            setItem(row, 1, note);
        }
        for (int i = 0; i < symbols.size(); ++i) {
            const QString targets = targetsOf(state.id, symbols[i].toStdString());
            QTableWidgetItem* cell = makeItem(targets, monoFont(10));
            if (targets == undefinedMark())
                cell->setForeground(UNDEFINED_COLOUR);
            setItem(row, firstSymbolColumn + i, cell);
        }
    }
    // Name columns take what they need; the symbol columns share the rest.
    for (int column = 0; column < columnCount(); ++column)
        horizontalHeader()->setSectionResizeMode(
            column, column >= firstSymbolColumn ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
    updateEmptyState();
    highlightStates({});
}

// The rows of the current states are light blue; the others keep their alternating shade.
void TransitionTable::highlightStates(const std::set<int>& stateIds)
{
    for (int row = 0; row < rowCount(); ++row) {
        const QBrush brush = stateIds.count(row) > 0 ? QBrush(CURRENT_ROW) : QBrush();
        for (int column = 0; column < columnCount(); ++column) {
            if (QTableWidgetItem* cell = item(row, column))
                cell->setBackground(brush);
        }
    }
    if (!stateIds.empty() && *stateIds.begin() < rowCount())
        scrollToItem(item(*stateIds.begin(), 0));
}
