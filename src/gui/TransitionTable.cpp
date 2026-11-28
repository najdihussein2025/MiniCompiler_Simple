// TransitionTable.cpp
// Fills the δ table of the Automata Lab from an Automaton and tints the rows of active states.
#include "TransitionTable.h"

#include "Theme.h"

#include <QHeaderView>

namespace {

QTableWidgetItem* makeItem(const QString& text, const QFont& font)
{
    auto* item = new QTableWidgetItem(text);
    item->setFont(font);
    item->setTextAlignment(Qt::AlignCenter);
    item->setFlags(Qt::ItemIsEnabled);   // read-only, no selection colour
    return item;
}

}   // namespace

TransitionTable::TransitionTable(QWidget* parent) : QTableWidget(parent)
{
    verticalHeader()->hide();
    verticalHeader()->setDefaultSectionSize(28);
    horizontalHeader()->setHighlightSections(false);
    horizontalHeader()->setMinimumSectionSize(36);
    setSelectionMode(QAbstractItemView::NoSelection);
    setEditTriggers(QAbstractItemView::NoEditTriggers);
    setFocusPolicy(Qt::NoFocus);
    setWordWrap(false);
}

void TransitionTable::clearTable()
{
    automaton = Automaton();
    clear();
    setRowCount(0);
    setColumnCount(0);
}

// δ(state, symbol): one state for a DFA, a set "{q1, q4}" for an NFA, "—" when undefined.
QString TransitionTable::targetsOf(int stateId, const std::string& symbol) const
{
    QStringList targets;
    for (const Transition& t : automaton.transitionsFrom(stateId)) {
        if (t.symbol == symbol)
            targets.append(QString::fromStdString(automaton.states[t.to].label));
    }
    if (targets.isEmpty())
        return QStringLiteral("—");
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

    QStringList headers{QString(), tr("State")};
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
        QString marker;
        if (state.id == automaton.startState)
            marker += QStringLiteral("→");
        if (state.isAccepting)
            marker += QStringLiteral("*");
        QTableWidgetItem* markerItem = makeItem(marker, Theme::uiFont(10, QFont::DemiBold));
        markerItem->setForeground(Theme::accent);
        setItem(row, 0, markerItem);

        QFont nameFont = Theme::codeFont(10);
        nameFont.setBold(state.isAccepting);
        setItem(row, 1, makeItem(QString::fromStdString(state.label), nameFont));
        if (hasNotes) {
            QTableWidgetItem* note = makeItem(QString::fromStdString(state.note), Theme::codeFont(9));
            note->setForeground(Theme::textSecondary);
            setItem(row, 2, note);
        }
        for (int i = 0; i < symbols.size(); ++i) {
            const QString targets = targetsOf(state.id, symbols[i].toStdString());
            QTableWidgetItem* cell = makeItem(targets, Theme::codeFont(10));
            if (targets == QStringLiteral("—"))
                cell->setForeground(Theme::textMuted);
            setItem(row, firstSymbolColumn + i, cell);
        }
    }
    // Name columns take what they need; the symbol columns share the rest.
    for (int column = 0; column < columnCount(); ++column)
        horizontalHeader()->setSectionResizeMode(
            column, column >= firstSymbolColumn ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
}

void TransitionTable::highlightStates(const std::set<int>& stateIds)
{
    for (int row = 0; row < rowCount(); ++row) {
        const bool on = stateIds.count(row) > 0;
        for (int column = 0; column < columnCount(); ++column) {
            if (QTableWidgetItem* cell = item(row, column))
                cell->setBackground(on ? QBrush(Theme::accentSoft) : QBrush());
        }
    }
    if (!stateIds.empty() && *stateIds.begin() < rowCount())
        scrollToItem(item(*stateIds.begin(), 1));
}
