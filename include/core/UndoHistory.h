// UndoHistory.h - Snapshot-based undo/redo history for scenes and parameters

#pragma once

#include <string>
#include <vector>

namespace Fractal {

struct UndoEntry {
    std::string label;
    std::string snapshotJson;
};

class UndoHistory {
public:
    static constexpr int kMaxEntries = 50;

    void clear();
    void push(const std::string& label, std::string snapshotJson);

    bool canUndo() const { return m_cursor > 0; }
    bool canRedo() const { return m_cursor >= 0 && m_cursor + 1 < static_cast<int>(m_entries.size()); }

    const UndoEntry* undo();
    const UndoEntry* redo();
    const UndoEntry* jumpTo(int index);

    const std::vector<UndoEntry>& getEntries() const { return m_entries; }
    int getCursor() const { return m_cursor; }

private:
    std::vector<UndoEntry> m_entries;
    int m_cursor = -1;
};

} // namespace Fractal
