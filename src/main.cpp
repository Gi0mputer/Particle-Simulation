#include <iostream>
#include <stdexcept>
#include <string>

// GLAD/GLFW
#include <glad/glad.h>
#include <GLFW/glfw3.h>

// Project Headers
#include "WindowManager.h"
#include "RenderPipeline.h"
#include "SimulationGPU.h"
#include "SimulationParams.h"
#include "PresetManager.h"
#include "Ui.h"
#include "GpuDiagnostics.h"
#include "Utils.h"
#include "InputHandler.h"

int main(int argc, char **argv)
{
    try
    {
        // 0. GPU DIAGNOSTICS (prima di creare la finestra)
        const auto gpuAdapters = Utils::enumerateGpuAdapters();
        const auto preferredGpu = Utils::pickBestGpu(gpuAdapters);
        Utils::logGpuAdapters(gpuAdapters, preferredGpu);

        //// 1. WINDOW CONTEXT
        WindowManager windowManager("Particle Simulation");
        GLFWwindow *window = windowManager.getWindow();

        InputHandler inputHandler(window);

        if (!Utils::initializeGLAD()){
            throw std::runtime_error("Cannot initialize GLAD.");
        }
        Utils::configureOpenGL();

        //// 2. UI (ImGui: context, stile, toolbar e menu)
        Ui ui(window);

        //// 3. SIMULATION
        int simWidth, simHeight;
        Utils::SimulationManager::getSimulationSize(Utils::SimulationResolution::FHD_1080, simWidth, simHeight);
        std::cout << "[Simulation] 1080p Resolution: " << simWidth << " x " << simHeight << std::endl;

        // Simulation Parameters (UI state) — struct e persistenza in SimulationParams.h
        SimulationParams params;
        constexpr int maxParticles = 5000000;

        const Utils::HardwareInfo hardwareInfo = Utils::getHardwareInfo();
        if (!hardwareInfo.renderer.empty())
        {
            std::cout << "[GPU] Renderer OpenGL attivo: " << hardwareInfo.renderer << std::endl;
        }

        UiHardwareInfo uiHardware;
        uiHardware.renderer = hardwareInfo.renderer;
        uiHardware.hasPreferredGpu = preferredGpu.has_value();
        uiHardware.usingPreferredGpu = preferredGpu && Utils::rendererMatchesAdapter(*preferredGpu, hardwareInfo.renderer);
        uiHardware.preferredGpuLabel = preferredGpu
            ? preferredGpu->name + " (" + Utils::formatMemoryMB(preferredGpu->dedicatedMemory) + ")"
            : "non rilevata";
        if (preferredGpu && !uiHardware.usingPreferredGpu)
        {
            std::cout << "[GPU] Attenzione: stai renderizzando con \"" << hardwareInfo.renderer
                      << "\" ma la GPU consigliata e' \"" << preferredGpu->name << "\"." << std::endl;
        }

        PresetManager presets("configs", Utils::makeHardwarePresetName(hardwareInfo));
        if (argc > 1) {
            // Avvio con preset esplicito: ParticleSimulation.exe <nomePreset>
            // (usato anche dai benchmark; senza estensione .cfg)
            if (!presets.load(params, argv[1])) {
                std::cout << "[Preset] '" << argv[1] << "' non trovato, uso caricamento standard" << std::endl;
                presets.loadInitial(params);
            }
        } else {
            presets.loadInitial(params);
        }

        SimulationGPU simulation(maxParticles, simWidth, simHeight);
        simulation.initialize();
        simulation.setActiveParticleCount(params.targetParticleCount);

        //// 4. RENDER PIPELINE
        RenderPipeline renderPipeline(simWidth, simHeight);
        renderPipeline.initialize();

        //// 5. TIMESTEPPER
        Utils::TimestepManager timeStepper(1.0/60.0);
        timeStepper.init(glfwGetTime());

        // Tempo "di simulazione": avanza solo con gli step eseguiti, così in
        // pausa si congelano anche gli effetti animati del display (uTime)
        double simTime = 0.0;

        //// 6. MAIN LOOP
        while (!windowManager.shouldClose())
        {
            glfwPollEvents();

            ui.beginFrame();
            ui.draw(params, simulation, windowManager, presets, uiHardware);

            // --- UPDATE RESOLUTION / FORMAT ---
            Utils::SimulationManager::getSimulationSize((Utils::SimulationResolution)params.resolutionPreset, simWidth, simHeight);
            simulation.resize(simWidth, simHeight, (SimulationGPU::TextureFormat)params.textureFormat);

            // --- UPDATE RENDER PIPELINE ---
            renderPipeline.setColorMode(params.colorMode);
            renderPipeline.setTime((float)simTime);
            renderPipeline.setColors(params.color1, params.color2);
            renderPipeline.setNeonParams(params.neonSpeed, params.neonRange);
            renderPipeline.setBackgroundColor(params.backgroundColor);
            simulation.setColorSource(params.colorSource);
            simulation.setColorSpeedRange(params.colorSpeedMin, params.colorSpeedMax);

            // --- UPDATE SIMULATION PARAMETERS FROM UI ---
            simulation.setColorOffset(params.colorOffset);
            simulation.setPhysarumEnabled(params.physarumEnabled);
            simulation.setPhysarumIntensity(params.physarumIntensity);
            simulation.setSensorDistance(params.sensorDistance);
            simulation.setSensorAngle(params.sensorAngle);
            simulation.setTurnAngle(params.turnAngle);
            simulation.setSpeedRange(params.speedMin, params.speedMax);
            simulation.setSpeed(params.speed);
            simulation.setTrailFade(params.trailFade);
            simulation.setToneExposure(params.toneExposure);
            simulation.setAutoDimThreshold(params.autoDimThreshold);
            simulation.setAutoDimStrength(params.autoDimStrength);
            simulation.setAutoDimGlobal(params.autoDimGlobal);
            simulation.setInertia(params.inertia);
            simulation.setRestitution(params.restitution);
            simulation.setRandomWeight(0.05f); // Fixed for now

            // Collisions
            simulation.setCollisionsEnabled(params.collisionsEnabled);
            simulation.setCollisionRadius(params.collisionRadius);
            simulation.setBoundaryMode(params.boundaryMode);
            simulation.setMouseFalloff(params.mouseFalloff);
            simulation.setMouseStrength(params.mouseStrength);
            simulation.setMouseGaussianSigma(params.mouseGaussianSigma);
            simulation.setMouseOscFreq(params.mouseOscFreq);
            simulation.setMouseRingOverlay(params.mouseRingOverlay);
            simulation.setMouseRingRadius(params.mouseRingRadius);

            // Colors
            simulation.setColor1(params.color1[0], params.color1[1], params.color1[2]);
            simulation.setColor2(params.color2[0], params.color2[1], params.color2[2]);

            // Boids
            simulation.setBoidsEnabled(params.boidsEnabled);
            simulation.setAlignmentWeight(params.alignment);
            simulation.setSeparationWeight(params.separation);
            simulation.setCohesionWeight(params.cohesion);
            simulation.setBoidsRadius(params.radius);

            // Particle pool
            simulation.setActiveParticleCount(params.targetParticleCount);

            // --- INPUT & SIMULATION ---
            inputHandler.update();

            auto [mx, my] = inputHandler.getMousePos();
            double winW = (double)windowManager.getWidth();
            double winH = (double)windowManager.getHeight();

            double nx = mx / winW;
            double ny = (winH - my) / winH;

            float simMouseX = (float)(nx * simWidth);
            float simMouseY = (float)(ny * simHeight);

            bool isPressed = inputHandler.isLeftClicked() && !ui.wantCaptureMouse();

            timeStepper.update(glfwGetTime());

            // In pausa l'accumulatore viene comunque svuotato (nessun recupero
            // di step arretrati alla ripresa); "step" esegue un singolo update.
            bool doSingleStep = ui.consumeStepRequest();
            while (timeStepper.hasSteps())
            {
                if (!ui.isPaused()) {
                    double dt = timeStepper.getStepDt();
                    simulation.update(static_cast<float>(dt), simMouseX, simMouseY, isPressed, params.mouseMode);
                    simTime += dt;
                }
            }
            if (ui.isPaused() && doSingleStep)
            {
                double dt = timeStepper.getStepDt();
                simulation.update(static_cast<float>(dt), simMouseX, simMouseY, isPressed, params.mouseMode);
                simTime += dt;
            }

            // --- RENDER ---
            renderPipeline.render(simulation, windowManager.getWidth(), windowManager.getHeight());
            ui.endFrame();

            windowManager.swapBuffers();
        }

        return 0;
    }
    catch (const std::exception &e)
    {
        std::cerr << "[FATAL ERROR] " << e.what() << std::endl;
        return -1;
    }
}
