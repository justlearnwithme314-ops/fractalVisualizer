// SelfTest.cpp - --test-modules: creates every module in the registry, feeds it
// a test picture, renders a few frames and reports modules that fail to build,
// raise GL errors or produce an empty image. Also writes a contact sheet.

#include "core/SelfTest.h"
#include "core/Application.h"
#include "core/GL.h"
#include "core/ModuleFactory.h"
#include "core/ModuleGraph.h"
#include "core/RenderTarget.h"
#include "core/Renderer.h"
#include "core/Scene.h"
#include "core/TextureManager.h"
#include "core/Expression.h"
#include "core/Transport.h"
#include "core/UndoHistory.h"
#include "core/MidiInput.h"
#include "core/SerialManager.h"
#include "core/ShowControl.h"
#include "core/OutputWindowManager.h"
#include "modules/NetworkModules.h"
#include "audio/AudioAnalyzer.h"
#include "modules/Module.h"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>
#include <vector>

namespace Fractal {

namespace {

struct Stats { float maxValue = 0.0f; float variance = 0.0f; };

Stats measure(uint32_t tex, int w, int h) {
    Stats st;
    if (!tex || w <= 0 || h <= 0) return st;
    std::vector<float> px(size_t(w) * h * 4);
    glBindTexture(GL_TEXTURE_2D, tex);
    glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_FLOAT, px.data());
    glBindTexture(GL_TEXTURE_2D, 0);
    double sum = 0, sum2 = 0;
    size_t n = 0;
    for (size_t i = 0; i < px.size(); i += 4 * 37) {   // sparse sample is enough
        float v = (px[i] + px[i + 1] + px[i + 2]) / 3.0f * std::min(1.0f, px[i + 3] + 0.001f);
        st.maxValue = std::max(st.maxValue, std::max(px[i], std::max(px[i + 1], px[i + 2])) * std::min(1.0f, px[i + 3]));
        sum += v; sum2 += double(v) * v; n++;
    }
    if (n) { double m = sum / n; st.variance = float(sum2 / n - m * m); }
    return st;
}

bool writeBMP(const std::string& path, const std::vector<uint8_t>& bgr, int w, int h) {
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    const int row = (w * 3 + 3) & ~3;
    const uint32_t dataSize = uint32_t(row) * h;
    uint8_t header[54] = {'B', 'M'};
    auto put32 = [&](int off, uint32_t v) { for (int i = 0; i < 4; i++) header[off + i] = (v >> (8 * i)) & 0xFF; };
    put32(2, 54 + dataSize); put32(10, 54); put32(14, 40); put32(18, uint32_t(w)); put32(22, uint32_t(h));
    header[26] = 1; header[28] = 24; put32(34, dataSize);
    f.write(reinterpret_cast<const char*>(header), 54);
    f.write(reinterpret_cast<const char*>(bgr.data()), std::streamsize(bgr.size()));
    return true;
}

// Colorful test picture with edges, gradients and transparency
class TestPatternModule : public Module {
public:
    TestPatternModule() : Module("TestPattern", ModuleCategory::Generator) {}
    void render(Renderer* renderer, float time) override {
        if (!m_outputTarget) return;
        const int w = m_outputTarget->getWidth(), h = m_outputTarget->getHeight();
        if (!m_tex) {
            const int tw = 320, th = 180;
            std::vector<uint8_t> px(size_t(tw) * th * 4);
            for (int y = 0; y < th; y++)
                for (int x = 0; x < tw; x++) {
                    uint8_t* p = &px[(size_t(y) * tw + x) * 4];
                    float u = x / float(tw), v = y / float(th);
                    int bar = int(u * 7.0f);
                    static const uint8_t bars[7][3] = {{255,255,255},{255,255,0},{0,255,255},{0,255,0},{255,0,255},{255,0,0},{0,0,255}};
                    float cx = u - 0.5f, cy = (v - 0.5f) * 0.5625f;
                    bool circle = cx * cx + cy * cy < 0.04f;
                    if (v > 0.66f) { p[0] = p[1] = p[2] = uint8_t(u * 255); }
                    else if (circle) { p[0] = 30; p[1] = 30; p[2] = 40; }
                    else { p[0] = bars[bar][0]; p[1] = bars[bar][1]; p[2] = bars[bar][2]; }
                    if (((x / 20) + (y / 20)) % 2 == 0 && v > 0.33f && v <= 0.66f && !circle) { p[0] /= 2; p[1] /= 2; p[2] /= 2; }
                    p[3] = 255;
                }
            m_tex = TextureManager::getInstance().createTexture(tw, th, px.data(), true);
        }
        m_outputTarget->bind();
        renderer->drawTexture(m_tex, 0, 0, w, h);
        (void)time;
        RenderTarget::unbind();
    }
private:
    uint32_t m_tex = 0;
};

} // namespace

int runModuleSelfTest(Application& app, const std::string& sheetPath) {
    Renderer* renderer = app.getRenderer();
    const auto& cfg = app.getConfig();
    const int W = cfg.renderWidth, H = cfg.renderHeight;
    const auto& registry = app.getModuleRegistry();

    // Test picture: a colorful moving pattern from the Color Bars + Fractal path
    Scene scene("SelfTest");
    ModuleGraph* graph = scene.getModuleGraph();
    std::unique_ptr<Module> pattern = std::make_unique<TestPatternModule>();
    pattern->initialize(W, H);
    Module* tinted = graph->addModule(std::move(pattern));
    std::unique_ptr<Module> src = ModuleFactory::create("Fractal");
    src->initialize(W, H);
    Module* source = graph->addModule(std::move(src));

    const int cols = 12, cellW = 160, cellH = 90;
    const int rows = int((registry.size() + cols - 1) / cols);
    RenderTarget sheet;
    sheet.create(cols * cellW, std::max(1, rows) * cellH);
    sheet.clear(0.1f, 0.1f, 0.12f, 1.0f);

    int failed = 0, blank = 0, glErrors = 0;
    AudioFrame audio = app.getAudioAnalyzer()->getFrame();
    RenderContext ctx;

    for (size_t idx = 0; idx < registry.size(); idx++) {
        const ModuleRegistryEntry& e = registry[idx];
        while (glGetError() != GL_NO_ERROR) {}
        std::unique_ptr<Module> mod = ModuleFactory::create(e);
        if (!mod || !mod->initialize(W, H)) {
            std::cout << "[SelfTest] FAIL (create)  " << e.category << " / " << e.name << std::endl;
            failed++;
            continue;
        }
        Module* m = graph->addModule(std::move(mod));
        const int inputs = std::min(m->getInputCount(), 4);
        for (int i = 0; i < inputs; i++) graph->connect(i == 1 ? source : tinted, m, i);

        for (int f = 0; f < 4; f++) {
            renderer->beginFrame();
            app.getAudioAnalyzer()->update(1.0f / 60.0f);
            audio = app.getAudioAnalyzer()->getFrame();
            scene.render(renderer, audio, ctx);
            renderer->endFrame();
        }
        GLenum err = glGetError();
        uint32_t out = scene.getEffectiveOutput(m);
        Stats st = measure(out, m->getOutputWidth(), m->getOutputHeight());

        // Generators that are legitimately empty without audio / triggers
        static const char* emptyOk[] = {"FFT", "Spectrum", "Waveform", "Lissajous", "Starfield", "Restart", "OSCSender",
                                        "MidiSender", "SerialSender", "ArtNetSender",
                                        "SpoutReceiver", "SpoutSender", "Video", "Image", "Jpeg", "SceneInput", "Text", "GLSLShader",
                                        "ISFShader", "Motion", "Optical Flow", "OpticalFlow", "Echo", "Trail", "Solid Color", "Freeze",
                                        "Comment", "PaintCanvas", "AudioRibbon"};
        bool allowedEmpty = false;
        for (const char* k : emptyOk) if (e.name.find(k) != std::string::npos) allowedEmpty = true;

        if (err != GL_NO_ERROR) {
            std::cout << "[SelfTest] GL ERROR 0x" << std::hex << err << std::dec << "  " << e.category << " / " << e.name << std::endl;
            glErrors++;
        } else if (st.maxValue < 0.01f && !allowedEmpty) {
            std::cout << "[SelfTest] BLANK          " << e.category << " / " << e.name << std::endl;
            blank++;
        }

        // Contact sheet cell (row 0 at the top)
        if (out) {
            int c = int(idx % cols), r = int(idx / cols);
            sheet.bind();
            renderer->drawTexture(out, c * cellW + 2, (rows - 1 - r) * cellH + 2, cellW - 4, cellH - 4);
            RenderTarget::unbind();
        }
        graph->removeModule(m);
    }

    std::cout << "[SelfTest] " << registry.size() << " modules: " << failed << " failed, " << glErrors
              << " GL errors, " << blank << " blank" << std::endl;

    // Core subsystem unit checks (Expression, Transport, UndoHistory, ParameterLink round-trip)
    int unitFails = 0;
    {
        AudioFrame af;
        af.bpm = 120.0f; af.transportTime = 1.0f; af.bass = 0.5f; af.bands[0] = 0.8f;
        ExprContext ectx{&af, 10.0f, 20.0f, 15.0f, 0.0f};
        float val = 0.0f; std::string err;
        if (!Expression::evaluate("lerp(lo, hi, bass)", ectx, val, err) || std::fabs(val - 15.0f) > 1e-3f) {
            std::cout << "[SelfTest] FAIL Expression lerp: " << err << std::endl; unitFails++;
        }
        if (!Expression::evaluate("if(b0 > 0.5, 2 ^ 3, 0)", ectx, val, err) || std::fabs(val - 8.0f) > 1e-3f) {
            std::cout << "[SelfTest] FAIL Expression if/pow: " << err << std::endl; unitFails++;
        }

        Transport tr;
        tr.setBpm(120.0f);
        tr.tick(0.5f);
        if (std::fabs(tr.getBeats() - 1.0) > 1e-4) {
            std::cout << "[SelfTest] FAIL Transport beat math" << std::endl; unitFails++;
        }
        tr.pause(); tr.tick(1.0f);
        if (std::fabs(tr.getBeats() - 1.0) > 1e-4) {
            std::cout << "[SelfTest] FAIL Transport pause freeze" << std::endl; unitFails++;
        }

        UndoHistory uh;
        uh.push("A", "{\"a\":1}");
        uh.push("B", "{\"a\":2}");
        const UndoEntry* u1 = uh.undo();
        if (!u1 || u1->label != "A") { std::cout << "[SelfTest] FAIL Undo" << std::endl; unitFails++; }
        const UndoEntry* r1 = uh.redo();
        if (!r1 || r1->label != "B") { std::cout << "[SelfTest] FAIL Redo" << std::endl; unitFails++; }

        // ParameterLink serialization round-trip
        auto fMod = ModuleFactory::create("Fractal");
        if (fMod && !fMod->getParameters().empty()) {
            auto& p = fMod->getParameters()[0];
            p.link.source = LinkSource::Expression;
            p.link.expression = "sin(t) * 0.5 + 0.5";
            p.link.curve = 2.0f;
            p.link.invert = true;
            p.link.bpmSync = true;
            p.link.midiCC = 74;
            p.link.oscAddress = "/test/x";
            nlohmann::json jm;
            Scene::moduleToJSON(*fMod, jm);
            auto loaded = Scene::moduleFromJSON(jm, W, H);
            if (!loaded || loaded->getParameters().empty() ||
                loaded->getParameters()[0].link.expression != p.link.expression ||
                std::fabs(loaded->getParameters()[0].link.curve - 2.0f) > 1e-3f ||
                !loaded->getParameters()[0].link.invert ||
                !loaded->getParameters()[0].link.bpmSync ||
                loaded->getParameters()[0].link.midiCC != 74 ||
                loaded->getParameters()[0].link.oscAddress != "/test/x") {
                std::cout << "[SelfTest] FAIL ParameterLink JSON round-trip" << std::endl; unitFails++;
            }
        }

        // MIDI Input parsing & Learn Any
        {
            MidiInput mi;
            mi.startLearnAny("t");
            mi.onShortMessage(0x90 | (60 << 8) | (100 << 16)); // Ch1 Note 60 vel 100
            MidiLearnResult lr;
            if (!mi.pollLearnedAny("t", lr) || !lr.isNote || lr.number != 60 || lr.channel != 1 || mi.getNoteGate() < 0.5f) {
                std::cout << "[SelfTest] FAIL MidiInput Note/LearnAny" << std::endl; unitFails++;
            }
            mi.onShortMessage(0x80 | (60 << 8)); // Note Off
            if (mi.getNoteGate() > 0.1f) {
                std::cout << "[SelfTest] FAIL MidiInput NoteOff gate" << std::endl; unitFails++;
            }
        }

        // SerialManager packet formatting & inbound ADC parsing
        {
            SerialLightFrame lf{1.0f, 0.5f, 0.0f, 0.0f, true, 0.5f, 1.0f, 0.0f, 0.5f};
            auto bin = SerialManager::formatPacket(SerialProtocol::BinaryFrame, lf);
            if (bin.size() != 12 || bin[0] != 0xAA || bin[1] != 0x55 || bin[2] != 255) {
                std::cout << "[SelfTest] FAIL SerialManager BinaryFrame" << std::endl; unitFails++;
            }
            auto ada = SerialManager::formatPacket(SerialProtocol::Adalight, lf);
            if (ada.size() != 9 || ada[0] != 'A' || ada[1] != 'd' || ada[2] != 'a') {
                std::cout << "[SelfTest] FAIL SerialManager Adalight" << std::endl; unitFails++;
            }
            SerialManager sm;
            sm.parseInboundText("S0:0.5,S1:1023\n");
            if (std::fabs(sm.getInboundValue(0) - 0.5f) > 1e-3f || std::fabs(sm.getInboundValue(1) - 1.0f) > 1e-3f) {
                std::cout << "[SelfTest] FAIL SerialManager inbound parse" << std::endl; unitFails++;
            }
        }

        // Art-Net DMX512 packet structure
        {
            uint8_t dmx[512] = {};
            dmx[0] = 200; dmx[1] = 100;
            auto pkt = ArtNetSenderModule::buildArtNetPacket(3, 7, dmx);
            if (pkt.size() != 530 || pkt[0] != 'A' || pkt[9] != 0x50 || pkt[14] != 3 || pkt[18] != 200) {
                std::cout << "[SelfTest] FAIL ArtNet packet" << std::endl; unitFails++;
            }
        }

        // ShowControl & OutputWindowManager round-trip
        {
            ShowControl sc;
            ControlBinding b;
            b.name = "StrobeKey"; b.action = ControlBinding::Action::HoldStrobe; b.keyCode = 32;
            sc.bindings().push_back(b);
            ShowControl sc2;
            sc2.fromJSON(sc.toJSON());
            if (sc2.bindings().size() != 1 || sc2.bindings()[0].keyCode != 32) {
                std::cout << "[SelfTest] FAIL ShowControl JSON round-trip" << std::endl; unitFails++;
            }

            OutputWindowManager om;
            if (om.enumerateMonitors().empty()) {
                std::cout << "[SelfTest] WARN: 0 monitors enumerated" << std::endl;
            }
            OutputScreenConfig cfg;
            cfg.name = "Proj1"; cfg.crop[2] = 0.55f; cfg.edgeBlend[1] = 0.15f;
            om.addOutput(cfg);
            OutputWindowManager om2;
            om2.fromJSON(om.toJSON(), nullptr);
            if (om2.getOutputCount() != 1 || std::fabs(om2.getConfig(0).crop[2] - 0.55f) > 1e-3f) {
                std::cout << "[SelfTest] FAIL OutputWindowManager JSON round-trip" << std::endl; unitFails++;
            }
        }

        std::cout << "[SelfTest] Core unit checks: " << unitFails << " failure(s)" << std::endl;
    }

    if (!sheetPath.empty()) {
        const int sw = sheet.getWidth(), sh = sheet.getHeight();
        const int row = (sw * 3 + 3) & ~3;
        std::vector<uint8_t> bgr(size_t(row) * sh);
        sheet.bind();
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        glReadPixels(0, 0, sw, sh, GL_BGR, GL_UNSIGNED_BYTE, bgr.data());
        RenderTarget::unbind();
        writeBMP(sheetPath, bgr, sw, sh);
        std::cout << "[SelfTest] Contact sheet (" << cols << " per row, registry order): " << sheetPath << std::endl;
    }
    return failed + glErrors + unitFails;
}

} // namespace Fractal
