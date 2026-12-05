// PresetManager.cpp - Disk preset scanning, hot-reload watcher & quick preset slots

#include "core/PresetManager.h"
#include "core/Platform.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace Fractal {

PresetManager::PresetManager() {
    for (int i = 0; i < kSlotCount; i++) {
        m_slots[i].name = "Slot " + std::to_string(i + 1);
    }
    rescanDiskPresets();
}

static long long fileMtime(const std::string& path) {
    if (path.empty()) return 0;
    std::error_code ec;
    auto t = fs::last_write_time(fs::u8path(path), ec);
    return ec ? 0 : static_cast<long long>(t.time_since_epoch().count());
}

std::string PresetManager::getPresetsDir() const {
    fs::path cwd = fs::current_path() / "Presets";
    std::error_code ec;
    if (fs::is_directory(cwd, ec)) return cwd.u8string();
    fs::path exe = fs::u8path(Platform::executableDir()) / "Presets";
    if (fs::is_directory(exe, ec)) return exe.u8string();
    return cwd.u8string();
}

void PresetManager::rescanDiskPresets() {
    m_diskPresets.clear();
    std::vector<std::string> dirs = {
        (fs::current_path() / "Presets").u8string(),
        (fs::u8path(Platform::executableDir()) / "Presets").u8string()
    };
    std::vector<std::string> seen;
    for (const auto& d : dirs) {
        std::error_code ec;
        fs::path dp = fs::u8path(d);
        if (!fs::is_directory(dp, ec)) continue;
        std::string canon = fs::weakly_canonical(dp, ec).u8string();
        if (std::find(seen.begin(), seen.end(), canon) != seen.end()) continue;
        seen.push_back(canon);

        for (auto it = fs::recursive_directory_iterator(dp, fs::directory_options::skip_permission_denied, ec);
             !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            std::string ext = it->path().extension().u8string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
            if (ext == ".fractal" || ext == ".json") {
                DiskPresetEntry e;
                std::error_code relEc;
                fs::path rel = fs::relative(it->path(), dp, relEc);
                if (!relEc && !rel.empty()) {
                    rel.replace_extension("");
                    e.name = rel.generic_u8string();
                } else {
                    e.name = it->path().stem().u8string();
                }
                e.path = it->path().u8string();
                e.mtime = fileMtime(e.path);
                m_diskPresets.push_back(std::move(e));
            }
        }
    }
    std::sort(m_diskPresets.begin(), m_diskPresets.end(),
              [](const DiskPresetEntry& a, const DiskPresetEntry& b) { return a.name < b.name; });
}

bool PresetManager::saveDiskPreset(const std::string& name, const std::string& jsonContent, std::string& outPath) {
    if (name.empty()) return false;
    std::string clean = name;
    for (char& c : clean) {
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = '_';
    }
    fs::path dir = fs::u8path(getPresetsDir());
    std::error_code ec;
    fs::create_directories(dir, ec);
    fs::path target = dir / (clean + ".fractal");
    std::ofstream f(target, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f << jsonContent;
    if (!f.good()) return false;
    outPath = target.u8string();
    rescanDiskPresets();
    return true;
}

void PresetManager::setActiveTimestamp(const std::string& path) {
    m_watchedPath = path;
    m_watchedMtime = fileMtime(path);
}

bool PresetManager::pollAutoReload(float dt, const std::string& activePath) {
    m_watchTimer += dt;
    if (m_watchTimer < 0.75f) return false;
    m_watchTimer = 0.0f;

    if (!m_autoReload || activePath.empty()) return false;
    long long mt = fileMtime(activePath);
    if (activePath != m_watchedPath) {
        m_watchedPath = activePath;
        m_watchedMtime = mt;
        return false;
    }
    if (mt != 0 && m_watchedMtime != 0 && mt != m_watchedMtime) {
        m_watchedMtime = mt;
        return true;
    }
    return false;
}

json PresetManager::toJSON() const {
    json arr = json::array();
    for (int i = 0; i < kSlotCount; i++) {
        const auto& s = m_slots[i];
        arr.push_back({
            {"name", s.name},
            {"snapshot", s.snapshotJson},
            {"filePath", s.filePath},
            {"midiType", s.midiType},
            {"midiChannel", s.midiChannel},
            {"midiNumber", s.midiNumber}
        });
    }
    return json{{"autoReload", m_autoReload}, {"slots", arr}};
}

void PresetManager::fromJSON(const json& j) {
    if (!j.is_object()) return;
    m_autoReload = j.value("autoReload", false);
    if (j.contains("slots") && j["slots"].is_array()) {
        for (size_t i = 0; i < kSlotCount && i < j["slots"].size(); i++) {
            const auto& js = j["slots"][i];
            m_slots[i].name = js.value("name", "Slot " + std::to_string(i + 1));
            m_slots[i].snapshotJson = js.value("snapshot", "");
            m_slots[i].filePath = js.value("filePath", "");
            m_slots[i].midiType = js.value("midiType", 0);
            m_slots[i].midiChannel = js.value("midiChannel", 0);
            m_slots[i].midiNumber = js.value("midiNumber", -1);
        }
    }
}

} // namespace Fractal
