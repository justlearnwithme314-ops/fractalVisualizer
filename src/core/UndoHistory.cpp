// UndoHistory.cpp - Snapshot-based undo/redo stack

#include "core/UndoHistory.h"

namespace Fractal {

void UndoHistory::clear() {
    m_entries.clear();
    m_cursor = -1;
}

void UndoHistory::push(const std::string& label, std::string snapshotJson) {
    if (m_cursor >= 0 && m_cursor < static_cast<int>(m_entries.size()) &&
        m_entries[m_cursor].snapshotJson == snapshotJson) {
        return;
    }
    if (m_cursor + 1 < static_cast<int>(m_entries.size())) {
        m_entries.erase(m_entries.begin() + m_cursor + 1, m_entries.end());
    }
    m_entries.push_back({label, std::move(snapshotJson)});
    if (static_cast<int>(m_entries.size()) > kMaxEntries) {
        m_entries.erase(m_entries.begin());
    }
    m_cursor = static_cast<int>(m_entries.size()) - 1;
}

const UndoEntry* UndoHistory::undo() {
    if (!canUndo()) return nullptr;
    m_cursor--;
    return &m_entries[m_cursor];
}

const UndoEntry* UndoHistory::redo() {
    if (!canRedo()) return nullptr;
    m_cursor++;
    return &m_entries[m_cursor];
}

const UndoEntry* UndoHistory::jumpTo(int index) {
    if (index < 0 || index >= static_cast<int>(m_entries.size())) return nullptr;
    m_cursor = index;
    return &m_entries[m_cursor];
}

} // namespace Fractal
