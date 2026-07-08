#pragma once

#include <string>

struct GLFWwindow;
class SimulationGPU;
class WindowManager;
class PresetManager;
struct SimulationParams;

// Info hardware mostrate nel pannello CONFIGURATIONS (calcolate una volta all'avvio)
struct UiHardwareInfo {
    std::string renderer;          // GPU OpenGL attiva
    std::string preferredGpuLabel; // GPU consigliata, o "non rilevata"
    bool hasPreferredGpu = false;
    bool usingPreferredGpu = false;
};

// Tutta la UI ImGui: setup del context/stile, toolbar play/pausa/step
// (sempre visibile, tasto rapido P) e pannello impostazioni completo.
class Ui
{
public:
    explicit Ui(GLFWwindow* window);
    ~Ui();

    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    void beginFrame();
    void draw(SimulationParams& params, SimulationGPU& simulation,
              WindowManager& windowManager, PresetManager& presets,
              const UiHardwareInfo& hw);
    void endFrame();

    bool isPaused() const { return m_paused; }
    // true una sola volta dopo la pressione di "STEP" (autoconsumante)
    bool consumeStepRequest();
    bool wantCaptureMouse() const;

private:
    void applyStyle();
    void handleShortcuts(WindowManager& windowManager);
    void drawToolbar();
    void drawMenuButton();
    void drawMenu(SimulationParams& params, SimulationGPU& simulation,
                  WindowManager& windowManager, PresetManager& presets,
                  const UiHardwareInfo& hw);

    bool m_showMenu = false;
    bool m_paused = false;
    bool m_stepRequested = false;
    char m_presetNameBuf[64] = "my_preset";
};
