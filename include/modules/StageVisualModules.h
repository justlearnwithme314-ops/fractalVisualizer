// StageVisualModules.h - Stage visualizers & MilkDrop-inspired feedback modules

#pragma once

#include "modules/Module.h"

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace Fractal {

/**
 * MilkWarpModule - MilkDrop-compatible feedback warp synthesizer
 * with .milk [preset00] scalar + EEL2 per_frame script execution, folder auto-cycle,
 * video echo, symmetry, chromatic split, optional video input, and 7 audio wave modes.
 */
class MilkWarpModule : public Module {
public:
    MilkWarpModule();

    bool initialize(int width, int height) override;
    void render(Renderer* renderer, float time) override;
    void shutdown() override;

    /** Parse a MilkDrop [preset00] .milk file, compile per_frame scripts, and apply scalars. */
    bool loadMilkPreset(const std::string& path);

    /** Scan a folder recursively for .milk presets and populate the playlist. */
    void scanMilkFolder(const std::string& folderPath);

    /** Step through the folder playlist by delta or pick a random preset. */
    bool stepMilkPreset(int delta, bool randomPick = false);

private:
    struct MilkScriptStmt {
        std::string lhs;
        std::string rhs;
    };

    std::unique_ptr<RenderTarget> m_ping[2];
    std::unique_ptr<ShaderProgram> m_compShader;
    int m_writeIdx = 0;
    std::string m_loadedPresetPath;
    std::string m_loadedFolderPath;
    std::vector<std::string> m_playlist;
    int m_playlistIndex = -1;
    float m_cycleTimer = 0.0f;
    uint64_t m_frameCount = 0;

    float m_bassAtt = 1.0f;
    float m_midAtt = 1.0f;
    float m_trebAtt = 1.0f;

    bool m_hasMilkPreset = false;
    bool m_hasMilkRgb = false;
    std::vector<MilkScriptStmt> m_initStmts;
    std::vector<MilkScriptStmt> m_perFrameStmts;
    std::unordered_map<std::string, double> m_milkVars;

    float m_milkZoomExp = 1.0f;
    float m_milkSx = 1.0f;
    float m_milkSy = 1.0f;
    float m_milkWaveR = 1.0f;
    float m_milkWaveG = 1.0f;
    float m_milkWaveB = 1.0f;
    float m_milkWaveA = 0.9f;
    float m_milkWaveX = 0.5f;
    float m_milkWaveY = 0.5f;
    float m_milkWaveMystery = 0.0f;
    int m_milkEchoOrient = 0;
    bool m_milkInvert = false;
    bool m_milkSolarize = false;
    bool m_milkBrighten = false;
    bool m_milkDarken = false;
    float m_milkObSize = 0.0f;
    float m_milkObR = 0.0f;
    float m_milkObG = 0.0f;
    float m_milkObB = 0.0f;
    float m_milkObA = 0.0f;
    float m_milkIbSize = 0.0f;
    float m_milkIbR = 0.0f;
    float m_milkIbG = 0.0f;
    float m_milkIbB = 0.0f;
    float m_milkIbA = 0.0f;

    unsigned m_rngState = 2463534242u;
};

} // namespace Fractal
