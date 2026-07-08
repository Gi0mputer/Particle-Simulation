#pragma once

#include <string>
#include <variant>
#include <vector>

// Tutti i parametri regolabili della simulazione, in un unico posto.
// La UI scrive qui; ogni frame main.cpp travasa i valori in SimulationGPU.
struct SimulationParams {
    // Physarum
    bool  physarumEnabled = false;
    float physarumIntensity = 1.0f;
    float sensorDistance = 20.0f;
    float sensorAngle = 0.785f;
    float turnAngle = 0.785f;
    float speedMin = 10.0f;
    float speedMax = 300.0f;
    float speed = 100.0f;
    float trailFade = 0.99f;
    float toneExposure = 3.0f;
    float autoDimThreshold = 0.25f;
    float autoDimStrength = 0.5f;
    float autoDimGlobal = 4.0f;

    // Colors
    float color1[3] = {0.0f, 1.0f, 1.0f};
    float color2[3] = {1.0f, 0.0f, 1.0f};
    float backgroundColor[3] = {0.0f, 0.0f, 0.0f};
    float colorOffset = 0.0f;
    int   colorSource = 0;       // 0=angle, 1=speed manual, 2=speed auto
    float colorSpeedMin = 0.0f;
    float colorSpeedMax = 300.0f;
    int   colorMode = 0;
    float neonSpeed = 1.0f;
    float neonRange = 1.0f;

    // Boids
    bool  boidsEnabled = false;
    float alignment = 1.0f;
    float separation = 1.2f;
    float cohesion = 1.0f;
    float radius = 50.0f;
    float inertia = 0.85f;
    float restitution = 1.0f;

    // Collisions
    bool  collisionsEnabled = false;
    float collisionRadius = 40.0f;

    // Boundaries
    int boundaryMode = 0;

    // Mouse
    int   mouseMode = 0;
    int   mouseFalloff = 1; // 0=1/r,1=1/r^2,2=1/r^3,3=gauss,4=oscillatory
    float mouseStrength = 1.0f;
    float mouseGaussianSigma = 250.0f; // pixel radius for gaussian
    float mouseOscFreq = 0.5f; // cycles per 1000px approx (scaled)
    bool  mouseRingOverlay = false;
    float mouseRingRadius = 400.0f;

    // Particles
    int targetParticleCount = 1000000;

    // Texture / Resolution
    int resolutionPreset = 1; // 0=720, 1=1080, 2=1440, 3=4K
    int textureFormat = 2;    // 0=R8, 1=RG8, 2=RGBA8
};

// Descrittore di un parametro: collega il nome usato nei file .cfg al campo
// della struct (tramite puntatore a membro) e al suo range di validità.
// Clamp, save e load iterano questa tabella: aggiungere un parametro
// significa aggiungere il campo nella struct e UNA riga alla tabella.
struct ParamDesc {
    using FloatPtr  = float SimulationParams::*;
    using IntPtr    = int SimulationParams::*;
    using BoolPtr   = bool SimulationParams::*;
    using Color3Ptr = float (SimulationParams::*)[3];

    const char* name;
    std::variant<FloatPtr, IntPtr, BoolPtr, Color3Ptr> member;
    float minV = 0.0f; // ignorato per bool e color (i color clampano 0..1)
    float maxV = 0.0f;
};

// Tabella unica di tutti i parametri (ordine = ordine di scrittura nei .cfg).
const std::vector<ParamDesc>& paramTable();

void clampParams(SimulationParams& p);
bool saveParamsToFile(const SimulationParams& p, const std::string& path);
bool loadParamsFromFile(SimulationParams& p, const std::string& path);
