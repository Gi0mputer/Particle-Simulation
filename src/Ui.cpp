#include "Ui.h"

#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include "PresetManager.h"
#include "SimulationGPU.h"
#include "SimulationParams.h"
#include "WindowManager.h"

Ui::Ui(GLFWwindow* window)
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // Disable imgui.ini

    // FONT SIZE - Slightly smaller to avoid clipping in narrow panels
    io.FontGlobalScale = 1.45f;

    applyStyle();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 450");
}

Ui::~Ui()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void Ui::applyStyle()
{
    // Premium Dark Style
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();

    // Window styling
    style.WindowRounding = 0.0f;
    style.WindowBorderSize = 0.0f;
    style.WindowPadding = ImVec2(20, 20);
    style.WindowMinSize = ImVec2(500, 600);

    // Frame styling
    style.FrameRounding = 6.0f;
    style.FramePadding = ImVec2(12, 8);
    style.FrameBorderSize = 0.0f;

    // Item styling
    style.ItemSpacing = ImVec2(12, 10);
    style.ItemInnerSpacing = ImVec2(8, 6);
    style.IndentSpacing = 25.0f;
    style.ScrollbarSize = 12.0f;
    style.ScrollbarRounding = 9.0f;
    style.GrabMinSize = 12.0f;
    style.GrabRounding = 6.0f;

    // Tab styling
    style.TabRounding = 6.0f;

    // Colors: Premium dark theme
    ImVec4* colors = style.Colors;
    colors[ImGuiCol_WindowBg] = ImVec4(0.10f, 0.10f, 0.12f, 0.95f);
    colors[ImGuiCol_ChildBg] = ImVec4(0.12f, 0.12f, 0.14f, 1.00f);
    colors[ImGuiCol_PopupBg] = ImVec4(0.10f, 0.10f, 0.12f, 0.95f);
    colors[ImGuiCol_Border] = ImVec4(0.25f, 0.25f, 0.28f, 0.50f);
    colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

    // Text
    colors[ImGuiCol_Text] = ImVec4(0.95f, 0.95f, 0.97f, 1.00f);
    colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.52f, 1.00f);

    // Headers (TreeNode, CollapsingHeader)
    colors[ImGuiCol_Header] = ImVec4(0.20f, 0.22f, 0.27f, 1.00f);
    colors[ImGuiCol_HeaderHovered] = ImVec4(0.26f, 0.28f, 0.35f, 1.00f);
    colors[ImGuiCol_HeaderActive] = ImVec4(0.30f, 0.32f, 0.40f, 1.00f);

    // Buttons
    colors[ImGuiCol_Button] = ImVec4(0.22f, 0.24f, 0.28f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.30f, 0.32f, 0.38f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.35f, 0.37f, 0.45f, 1.00f);

    // Frame backgrounds
    colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.20f, 0.24f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.24f, 0.26f, 0.32f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.28f, 0.30f, 0.36f, 1.00f);

    // Tabs
    colors[ImGuiCol_Tab] = ImVec4(0.18f, 0.20f, 0.24f, 1.00f);
    colors[ImGuiCol_TabHovered] = ImVec4(0.30f, 0.32f, 0.38f, 1.00f);
    colors[ImGuiCol_TabActive] = ImVec4(0.24f, 0.26f, 0.32f, 1.00f);

    // Title
    colors[ImGuiCol_TitleBg] = ImVec4(0.12f, 0.14f, 0.18f, 1.00f);
    colors[ImGuiCol_TitleBgActive] = ImVec4(0.14f, 0.16f, 0.22f, 1.00f);
    colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.12f, 0.14f, 0.18f, 0.75f);

    // Scrollbar
    colors[ImGuiCol_ScrollbarBg] = ImVec4(0.12f, 0.14f, 0.18f, 0.50f);
    colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.28f, 0.30f, 0.36f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.35f, 0.37f, 0.45f, 1.00f);
    colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.40f, 0.42f, 0.52f, 1.00f);

    // Slider/Check/Radio
    colors[ImGuiCol_CheckMark] = ImVec4(0.70f, 0.72f, 0.80f, 1.00f);
    colors[ImGuiCol_SliderGrab] = ImVec4(0.60f, 0.62f, 0.70f, 1.00f);
    colors[ImGuiCol_SliderGrabActive] = ImVec4(0.75f, 0.77f, 0.85f, 1.00f);

    // Separator
    colors[ImGuiCol_Separator] = ImVec4(0.25f, 0.25f, 0.28f, 0.50f);
    colors[ImGuiCol_SeparatorHovered] = ImVec4(0.35f, 0.35f, 0.40f, 0.75f);
    colors[ImGuiCol_SeparatorActive] = ImVec4(0.45f, 0.45f, 0.52f, 1.00f);
}

void Ui::beginFrame()
{
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
}

void Ui::endFrame()
{
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

bool Ui::consumeStepRequest()
{
    bool requested = m_stepRequested;
    m_stepRequested = false;
    return requested;
}

bool Ui::wantCaptureMouse() const
{
    return ImGui::GetIO().WantCaptureMouse;
}

void Ui::handleShortcuts(WindowManager& windowManager)
{
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return; // non rubare i tasti ai campi di testo

    if (ImGui::IsKeyPressed(ImGuiKey_P, false)) {
        m_paused = !m_paused;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_F11, false)) {
        windowManager.toggleFullscreen();
    }
}

void Ui::draw(SimulationParams& params, SimulationGPU& simulation,
              WindowManager& windowManager, PresetManager& presets,
              const UiHardwareInfo& hw)
{
    handleShortcuts(windowManager);
    drawToolbar();
    if (m_showMenu) {
        drawMenu(params, simulation, windowManager, presets, hw);
    } else {
        drawMenuButton();
    }
}

// Toolbar minimale sempre visibile in alto a sinistra: play/pausa/step.
// Vive a sinistra per non sovrapporsi al menu (ancorato a destra).
void Ui::drawToolbar()
{
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration |
                             ImGuiWindowFlags_NoMove |
                             ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoBackground;

    ImVec2 work_pos = ImGui::GetMainViewport()->WorkPos;
    ImGui::SetNextWindowPos(ImVec2(work_pos.x + 15, work_pos.y + 15), ImGuiCond_Always);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 10));
    if (ImGui::Begin("##Toolbar", nullptr, flags))
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.15f, 0.18f, 0.9f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.25f, 0.30f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.30f, 0.30f, 0.38f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.95f, 0.97f, 1.0f));

        if (ImGui::Button(m_paused ? " > " : " || ", ImVec2(50, 50))) {
            m_paused = !m_paused;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip(m_paused ? "Riprendi (P)" : "Pausa (P)");

        ImGui::SameLine();
        if (ImGui::Button(" >| ", ImVec2(50, 50))) {
            // Step singolo: mette in pausa e fa avanzare di un solo update
            m_paused = true;
            m_stepRequested = true;
        }
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("Avanza di un singolo step");

        if (m_paused) {
            ImGui::SameLine();
            ImGui::AlignTextToFramePadding();
            ImGui::TextColored(ImVec4(0.95f, 0.75f, 0.25f, 1.0f), "PAUSED");
        }

        ImGui::PopStyleColor(4);
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

// Bottone hamburger in alto a destra (solo quando il menu è chiuso)
void Ui::drawMenuButton()
{
    ImGuiWindowFlags btn_flags = ImGuiWindowFlags_NoDecoration |
                                 ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoResize |
                                 ImGuiWindowFlags_NoSavedSettings |
                                 ImGuiWindowFlags_AlwaysAutoResize |
                                 ImGuiWindowFlags_NoBackground;

    ImVec2 work_pos = ImGui::GetMainViewport()->WorkPos;
    ImVec2 work_size = ImGui::GetMainViewport()->WorkSize;
    ImVec2 btn_pos = ImVec2(work_pos.x + work_size.x - 100, work_pos.y + 15);
    ImGui::SetNextWindowPos(btn_pos, ImGuiCond_Always);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 10));
    if (ImGui::Begin("##MenuButton", nullptr, btn_flags))
    {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.15f, 0.15f, 0.18f, 0.9f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.25f, 0.25f, 0.30f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.30f, 0.30f, 0.38f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.95f, 0.95f, 0.97f, 1.0f));

        if (ImGui::Button(" MENU ", ImVec2(80, 50)))
        {
            m_showMenu = true;
        }

        ImGui::PopStyleColor(4);
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void Ui::drawMenu(SimulationParams& params, SimulationGPU& simulation,
                  WindowManager& windowManager, PresetManager& presets,
                  const UiHardwareInfo& hw)
{
    ImGuiIO& io = ImGui::GetIO();

    ImGuiWindowFlags menu_flags = ImGuiWindowFlags_NoMove |
                                  ImGuiWindowFlags_NoResize |
                                  ImGuiWindowFlags_NoCollapse |
                                  ImGuiWindowFlags_NoTitleBar |
                                  ImGuiWindowFlags_NoScrollbar;

    ImVec2 work_pos = ImGui::GetMainViewport()->WorkPos;
    ImVec2 work_size = ImGui::GetMainViewport()->WorkSize;

    // Adaptive width: at least 720px, up to 90% of viewport, scaled to 42% by default
    float menuWidth = std::min(std::max(720.0f, work_size.x * 0.42f), work_size.x * 0.90f);
    float menuHeight = work_size.y;

    ImVec2 menu_pos = ImVec2(work_pos.x + work_size.x - menuWidth, work_pos.y);
    ImGui::SetNextWindowPos(menu_pos, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(menuWidth, menuHeight), ImGuiCond_Always);
    ImGui::SetNextWindowSizeConstraints(ImVec2(720.0f, 400.0f), ImVec2(FLT_MAX, FLT_MAX));
    ImGui::SetNextWindowBgAlpha(0.96f);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(25, 25));
    if (ImGui::Begin("Settings", nullptr, menu_flags))
    {
        // Let widgets use the full available width
        ImGui::PushItemWidth(-FLT_MIN);
        // Close button (top right inside menu)
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.3f, 0.15f, 0.15f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.5f, 0.2f, 0.2f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.6f, 0.25f, 0.25f, 1.0f));

        float hideButtonWidth = 90.0f;
        float fullscreenButtonWidth = 140.0f;
        float padding = 10.0f; // Padding between buttons
        ImGui::SetCursorPosX(menuWidth - hideButtonWidth - fullscreenButtonWidth - padding - 25);
        if (ImGui::Button(" HIDE ", ImVec2(hideButtonWidth, 40)))
        {
            m_showMenu = false;
        }
        ImGui::SameLine();

        bool isFs = windowManager.getIsFullscreen();
        if (ImGui::Button(isFs ? " WINDOW " : " FULLSCREEN ", ImVec2(fullscreenButtonWidth, 40)))
        {
            windowManager.toggleFullscreen();
        }
        ImGui::PopStyleColor(3);

        ImGui::Spacing();

        // Title
        ImGui::PushFont(nullptr);
        ImGui::TextColored(ImVec4(0.85f, 0.87f, 0.92f, 1.0f), "PARTICLE SIMULATION");
        ImGui::PopFont();

        ImGui::Spacing();
        ImGui::TextColored(ImVec4(0.60f, 0.65f, 0.72f, 1.0f), "FPS: %.1f  |  %.2f ms", io.Framerate, 1000.0f / io.Framerate);
        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        // Begin scrollable child region for content
        ImGui::BeginChild("ScrollingRegion", ImVec2(0, 0), false, ImGuiWindowFlags_None);

        // ========== CONFIGURATIONS ==========
        if (ImGui::CollapsingHeader("[ CONFIGURATIONS ]"))
        {
            ImGui::Indent(10);
            // Info box
            if (ImGui::TreeNodeEx("Info"))
            {
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextColored(ImVec4(0.7f,0.8f,0.9f,1.0f), "Preset corrente:");
                ImGui::TextColored(ImVec4(0.8f,0.85f,0.9f,1.0f), "%s", presets.currentLabel().c_str());
                ImGui::TextColored(ImVec4(0.6f,0.6f,0.6f,1.0f), "%s", presets.status().c_str());

                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.6f,0.75f,0.9f,1.0f), "Profilo hardware:");
                ImGui::TextColored(ImVec4(0.7f,0.8f,0.9f,1.0f), "%s.cfg", presets.hardwarePresetName().c_str());

                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.6f,0.7f,0.8f,1.0f), "GPU in uso (OpenGL):");
                ImGui::TextWrapped("%s", hw.renderer.c_str());
                if (hw.hasPreferredGpu)
                {
                    ImGui::TextColored(ImVec4(0.55f,0.65f,0.75f,1.0f), "GPU preferita:");
                    ImGui::TextWrapped("%s", hw.preferredGpuLabel.c_str());
                    if (!hw.usingPreferredGpu)
                    {
                        ImGui::TextColored(ImVec4(0.95f,0.65f,0.25f,1.0f), "ATTENZIONE: forza GPU dedicata nelle impostazioni Windows.");
                    }
                }
                else
                {
                    ImGui::TextColored(ImVec4(0.8f,0.5f,0.5f,1.0f), "GPU preferita non rilevata");
                }
                ImGui::PopTextWrapPos();
                ImGui::Spacing();
                ImGui::TreePop();
            }

            // Preset management
            if (ImGui::TreeNodeEx("Presets"))
            {
                ImGui::Spacing();
                ImGui::InputText("Nome preset", m_presetNameBuf, IM_ARRAYSIZE(m_presetNameBuf));
                ImGui::Spacing();
                if (ImGui::Button("Carica preset", ImVec2(170, 40))) {
                    presets.load(params, m_presetNameBuf);
                }
                ImGui::SameLine();
                if (ImGui::Button("Salva preset", ImVec2(180, 40))) {
                    presets.save(params, m_presetNameBuf);
                }
                ImGui::Spacing();
                if (ImGui::Button("Salva come default", ImVec2(200, 40))) {
                    presets.saveDefault(params);
                }
                ImGui::SameLine();
                if (ImGui::Button("Carica default", ImVec2(200, 40))) {
                    presets.loadDefault(params);
                }

                ImGui::Spacing();
                if (ImGui::TreeNode("Preset salvati"))
                {
                    std::vector<std::string> presetList = presets.list();
                    ImGui::BeginChild("PresetList", ImVec2(0, 150), true);
                    for (const auto& name : presetList) {
                        bool isCurrent = presets.isCurrent(name);
                        float availWidth = ImGui::GetContentRegionAvail().x;
                        float btnWidth = 30.0f;
                        if (ImGui::Selectable(name.c_str(), isCurrent, ImGuiSelectableFlags_None, ImVec2(availWidth - btnWidth - 5, 0))) { // Leave space for delete button
                            std::string stem = std::filesystem::path(name).stem().string();
                            std::snprintf(m_presetNameBuf, IM_ARRAYSIZE(m_presetNameBuf), "%s", stem.c_str());
                        }

                        // Handle Double Click to Load
                        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(0)) {
                            presets.load(params, std::filesystem::path(name).stem().string());
                        }

                        // Delete Button
                        ImGui::SameLine();
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.4f, 0.1f, 0.1f, 1.0f));
                        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.6f, 0.2f, 0.2f, 1.0f));
                        if (ImGui::Button((" X ##" + name).c_str())) {
                            presets.remove(name);
                        }
                        ImGui::PopStyleColor(2);
                    }
                    ImGui::EndChild();
                    ImGui::TreePop();
                }
                ImGui::TreePop();
            }

            ImGui::Spacing();
            ImGui::Unindent(10);
        }

        // ========== SIMULATIONS ==========
        ImGui::PushStyleColor(ImGuiCol_Header, ImVec4(0.22f, 0.24f, 0.30f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_HeaderHovered, ImVec4(0.28f, 0.30f, 0.38f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_HeaderActive, ImVec4(0.32f, 0.34f, 0.42f, 1.0f));

        if (ImGui::CollapsingHeader("[ SIMULATIONS ]"))
        {
            ImGui::Indent(10);

            // Particles count (direct)
            int maxCount = simulation.getMaxParticleCount();
            params.targetParticleCount = std::clamp(params.targetParticleCount, 10000, maxCount);
            ImGui::TextColored(ImVec4(0.7f, 0.8f, 0.7f, 1.0f), "Particles");
            ImGui::SliderInt("##ParticleCount", &params.targetParticleCount, 10000, maxCount, "%d", ImGuiSliderFlags_AlwaysClamp);

            ImGui::Spacing();
            // --- Boundary ---
            static const char* boundaryOptions[] = {
                "Toroidal wrap",
                "Rigid bounce (reflect)",
                "Klein bottle (full twist)"
            };
            ImGui::TextColored(ImVec4(0.6f,0.7f,0.8f,1.0f), "Boundary");
            ImGui::Combo("##BoundaryMode", &params.boundaryMode, boundaryOptions, IM_ARRAYSIZE(boundaryOptions));

            ImGui::Spacing();
            ImGui::Separator();

            // --- Physarum ---
            ImGui::Checkbox("Physarum", &params.physarumEnabled);
            ImGui::SameLine();
            if (ImGui::TreeNode("Settings##Physarum"))
            {
                ImGui::Spacing();
                if (params.physarumEnabled) {
                    ImGui::Spacing();
                    ImGui::SliderFloat("Force Intensity", &params.physarumIntensity, 0.0f, 5.0f, "%.2f");
                    ImGui::SliderFloat("Sensor Distance", &params.sensorDistance, 5.0f, 50.0f, "%.1f px");

                    float sensorDeg = params.sensorAngle * 57.2958f;
                    if (ImGui::SliderFloat("Sensor Angle", &sensorDeg, 5.0f, 90.0f, "%.1f deg")) {
                        params.sensorAngle = sensorDeg / 57.2958f;
                    }

                    float turnDeg = params.turnAngle * 57.2958f;
                    if (ImGui::SliderFloat("Turn Angle", &turnDeg, 5.0f, 90.0f, "%.1f deg")) {
                        params.turnAngle = turnDeg / 57.2958f;
                    }

                    ImGui::SliderFloat("Speed", &params.speed, 10.0f, 300.0f, "%.0f");

                    ImGui::Spacing();
                    ImGui::Spacing();
                }
                ImGui::Spacing();
                ImGui::TreePop();
            }

            ImGui::Spacing();

            // --- Boids ---
            ImGui::Checkbox("Boids", &params.boidsEnabled);
            ImGui::SameLine();
            if (ImGui::TreeNode("Settings##Boids"))
            {
                ImGui::Spacing();
                if (params.boidsEnabled) {
                    ImGui::SliderFloat("Alignment", &params.alignment, 0.0f, 2.0f);
                    ImGui::SliderFloat("Separation", &params.separation, 0.0f, 2.0f);
                    ImGui::SliderFloat("Cohesion", &params.cohesion, 0.0f, 2.0f);
                    ImGui::SliderFloat("Radius", &params.radius, 10.0f, 100.0f);
                } else {
                    ImGui::TextColored(ImVec4(0.6f,0.6f,0.6f,1.0f), "Abilita Boids per modificare i parametri");
                }
                ImGui::Spacing();
                ImGui::TreePop();
            }

            ImGui::Spacing();

            // --- Physics ---
            if (ImGui::TreeNodeEx("Physics"))
            {
                ImGui::Spacing();
                ImGui::SliderFloat("Inertia", &params.inertia, 0.0f, 0.99f, "%.2f");
                ImGui::DragFloat("Speed min", &params.speedMin, 1.0f, 0.0f, params.speedMax - 1.0f, "%.0f", ImGuiSliderFlags_AlwaysClamp);
                ImGui::DragFloat("Speed max", &params.speedMax, 5.0f, params.speedMin + 1.0f, 1e9f, "%.0f", ImGuiSliderFlags_AlwaysClamp);
                ImGui::DragFloat("Base speed", &params.speed, 5.0f, params.speedMin, params.speedMax, "%.0f", ImGuiSliderFlags_AlwaysClamp);
                ImGui::Spacing();
                ImGui::TreePop();
            }

            ImGui::Spacing();

            // --- Collisions ---
            if (ImGui::TreeNode("Collisions"))
            {
                ImGui::Spacing();
                ImGui::Checkbox("Active", &params.collisionsEnabled);
                ImGui::SliderFloat("Radius", &params.collisionRadius, 10.0f, 200.0f, "%.0f px");
                ImGui::SliderFloat("Restitution", &params.restitution, 0.0f, 1.5f, "%.2f");
                ImGui::Spacing();
                ImGui::TreePop();
            }

            ImGui::Spacing();
            ImGui::Unindent(10);
        }

        ImGui::Spacing();

        // ========== TEXTURE & COLORS ==========
        if (ImGui::CollapsingHeader("[ COLORS ]"))
        {
            ImGui::Indent(10);
            ImGui::Spacing();

            // 1. Texture Settings
            if (ImGui::TreeNodeEx("Texture Settings")) {
                const char* fmtItems[] = { "R8 (1 Ch: Low Bandwidth)", "RG8 (2 Ch: Medium)", "RGBA8 (4 Ch: Standard)" };
                ImGui::Combo("Format", &params.textureFormat, fmtItems, IM_ARRAYSIZE(fmtItems));
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("R8=Solo Rosso (veloce), RG8=Rosso+Verde, RGBA8=Full Pixel Color");

                const char* resItems[] = { "720p (HD)", "1080p (FHD)", "1440p (QHD)", "2160p (4K)" };
                ImGui::Combo("Resolution", &params.resolutionPreset, resItems, IM_ARRAYSIZE(resItems));

                ImGui::TreePop();
                ImGui::Separator();
                ImGui::Spacing();
            }

            // 2. Trail Emission
            if (ImGui::TreeNode("Trail Emission")) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.7f,0.8f,0.7f,1.0f), "[ Data Generation ]");

                // Decay
                ImGui::SliderFloat("Trail Decay", &params.trailFade, 0.90f, 0.9999f, "%.4f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Determina quanto velocemente la scia scompare (0.99 = lunga, 0.90 = breve)");

                ImGui::Spacing();

                // Colors
                ImGui::ColorEdit3("Color A", params.color1);
                ImGui::ColorEdit3("Color B", params.color2);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Colori base usati per l'interpolazione (A -> B)");

                ImGui::Spacing();

                // Source Logic
                static const char* colorSources[] = { "Particle Angle", "Speed (Manual Range)", "Speed (Auto Range)" };
                ImGui::Combo("Color Source", &params.colorSource, colorSources, IM_ARRAYSIZE(colorSources));

                if (params.colorSource == 1) { // Manual Speed
                    ImGui::Indent();
                    ImGui::SliderFloat("Speed Min", &params.colorSpeedMin, 0.0f, 1000.0f, "%.0f");
                    ImGui::SliderFloat("Speed Max", &params.colorSpeedMax, params.colorSpeedMin + 1.0f, 2000.0f, "%.0f");
                    ImGui::Unindent();
                } else if (params.colorSource == 2) { // Auto Speed
                    ImGui::Indent();
                    float autoMin = simulation.getAutoColorSpeedMin();
                    float autoMax = simulation.getAutoColorSpeedMax();
                    ImGui::TextColored(ImVec4(0.6f,0.8f,1.0f,1.0f), "Auto Range: %.0f - %.0f", autoMin, autoMax);
                    ImGui::Unindent();
                }

                ImGui::Spacing();
                // Mutation
                ImGui::SliderFloat("Mutation Offset", &params.colorOffset, 0.0f, 1.0f, "%.2f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Ruota la palette colori (offset globale)\nGenera variazioni nel tempo.");

                ImGui::Spacing();
                ImGui::TreePop();
            }

            ImGui::Spacing();

            // 3. Post-Processing
            if (ImGui::TreeNode("Post-Processing")) {
                ImGui::Spacing();
                ImGui::TextColored(ImVec4(0.7f,0.8f,0.7f,1.0f), "[ Visual Style ]");

                ImGui::ColorEdit3("Background", params.backgroundColor);
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Colore di pulizia dello schermo (sfondo)");

                static const char* colorModes[] = { "Standard", "Legacy Supernova", "Neon Thermal", "Bismuth Iridescent", "Psycho Overflow" };
                ImGui::Combo("Aesthetics Mode", &params.colorMode, colorModes, IM_ARRAYSIZE(colorModes));

                if (params.colorMode >= 2) { // Neon effects
                    ImGui::Indent();
                    ImGui::SliderFloat("Cycle Speed", &params.neonSpeed, 0.0f, 5.0f);
                    ImGui::SliderFloat("Band Frequency", &params.neonRange, 0.1f, 5.0f);
                    ImGui::Unindent();
                }

                ImGui::Separator();
                ImGui::Text("Camera / Exposure");
                ImGui::SliderFloat("Exposure", &params.toneExposure, 0.1f, 10.0f, "%.2f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Moltiplicatore di luminosita' globale");

                ImGui::SliderFloat("Auto-Dim Threshold", &params.autoDimThreshold, 0.0f, 1.0f, "%.2f");
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("Soglia di luminosita' media oltre cui scurire l'immagine");

                ImGui::SliderFloat("Auto-Dim Strength", &params.autoDimStrength, 0.0f, 1.0f, "%.2f");
                ImGui::SliderFloat("Global Dim", &params.autoDimGlobal, 0.0f, 20.0f, "%.1f");

                ImGui::TreePop();
            }

            ImGui::Spacing();
            ImGui::Unindent(10);
        }

        ImGui::Spacing();

        // ========== MOUSE EFFECTS ==========
        if (ImGui::CollapsingHeader("[ MOUSE EFFECTS ]"))
        {
            ImGui::Indent(10);
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.7f,0.8f,0.9f,1.0f), "Comportamento");
            ImGui::RadioButton("Attract", &params.mouseMode, 0); ImGui::SameLine();
            ImGui::RadioButton("Repel", &params.mouseMode, 1); ImGui::SameLine();
            ImGui::RadioButton("Ring", &params.mouseMode, 2); ImGui::SameLine();
            ImGui::RadioButton("Vortex", &params.mouseMode, 3);
            ImGui::Spacing();

            static const char* falloffNames[] = { "1/r", "1/r^2", "1/r^3", "Gaussian", "Oscillatory" };
            ImGui::TextColored(ImVec4(0.7f,0.8f,0.9f,1.0f), "Legge di forza");
            ImGui::Combo("##MouseFalloff", &params.mouseFalloff, falloffNames, IM_ARRAYSIZE(falloffNames));
            ImGui::SliderFloat("Strength", &params.mouseStrength, 0.0f, 10.0f, "%.2f");
            if (params.mouseFalloff == 3) {
                ImGui::SliderFloat("Gaussian sigma (px)", &params.mouseGaussianSigma, 10.0f, 2000.0f, "%.0f");
            }
            if (params.mouseFalloff == 4) {
                ImGui::SliderFloat("Osc freq (cycles/px)", &params.mouseOscFreq, 0.01f, 5.0f, "%.3f");
            }

            ImGui::Separator();
            ImGui::Checkbox("Ring overlay (attr+rep)", &params.mouseRingOverlay);
            if (params.mouseRingOverlay || params.mouseMode == 2) {
                ImGui::SliderFloat("Ring radius", &params.mouseRingRadius, 50.0f, 2000.0f, "%.0f px");
            }
            ImGui::TextColored(ImVec4(0.6f,0.7f,0.8f,1.0f), "L'effetto ora agisce su tutta l'area, con decadimento scelto.");
            ImGui::Spacing();
            ImGui::Unindent(10);
        }

        ImGui::Spacing();

        ImGui::PopStyleColor(3);

        ImGui::EndChild(); // End scrollable region
        ImGui::PopItemWidth();
    }
    ImGui::End();
    ImGui::PopStyleVar();
}
