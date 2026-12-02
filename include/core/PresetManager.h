// PresetManager.h - Hot-loadable disk presets & 10 quick preset slots (F1..F10)

#pragma once

#include <nlohmann/json_fwd.hpp>
#include <array>
#include <string>
#include <vector>

namespace Fractal {

struct QuickPresetSlot {
    std::string name;
    std::string snapshotJson; // embedded scene/project snapshot
    std::string filePath;     // optional disk preset file
    int midiType = 0;         // 0=None, 1=Note, 2=CC
    int midiChannel = 0;
    int midiNumber = -1;
    bool occupied() const { return !snapshotJson.empty() || !filePath.empty(); }
};

struct DiskPresetEntry {
    std::string name;
    std::string path;
    long long mtime = 0;
};

class PresetManager {
public:
    static constexpr int kSlotCount = 10;

    PresetManager();

    void rescanDiskPresets();
    const std::vector<DiskPresetEntry>& getDiskPresets() const { return m_diskPresets; }

    // Call periodically (~0.5s); returns true if watched active file changed on disk
    bool pollAutoReload(float dt, const std::string& activePath);
    void setAutoReload(bool on) { m_autoReload = on; }
    bool isAutoReload() const { return m_autoReload; }
    void setActiveTimestamp(const std::string& path);

    std::string getPresetsDir() const;
    bool saveDiskPreset(const std::string& name, const std::string& jsonContent, std::string& outPath);

    QuickPresetSlot& slot(int index) { return m_slots[index]; }
    const QuickPresetSlot& slot(int index) const { return m_slots[index]; }

    nlohmann::json toJSON() const;
    void fromJSON(const nlohmann::json& j);

private:
    std::array<QuickPresetSlot, kSlotCount> m_slots{};
    std::vector<DiskPresetEntry> m_diskPresets;
    bool m_autoReload = false;
    std::string m_watchedPath;
    long long m_watchedMtime = 0;
    float m_watchTimer = 0.0f;
};

} // namespace Fractal
