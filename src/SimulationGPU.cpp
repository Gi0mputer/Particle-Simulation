#include "SimulationGPU.h"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <vector>
#include <cstdlib> // rand()
#include <iostream>
#include <algorithm>
#include <cmath>

// --------------------------------------------------

SimulationGPU::SimulationGPU(int particleCount, int width, int height)
    : m_maxParticles(particleCount)
    , m_activeParticles(particleCount)
    , m_width(width)
    , m_height(height)
    , m_targetParticles(particleCount)
    , m_rampingUp(true)
    , m_frameCount(0)
    , m_initialized(false)
    , m_currentBuffer(0)
    , m_textureIDIn(0)
    , m_textureIDOut(0)
    , m_sensorDistance(20.0f)
    , m_sensorAngle(0.785f)
    , m_turnAngle(0.785f)
    , m_speedMin(10.0f)
    , m_speedMax(300.0f)
    , m_speed(100.0f)
    , m_trailFade(0.99f)
    , m_toneExposure(3.0f)
    , m_autoDimThreshold(0.25f)
    , m_autoDimStrength(0.5f)
    , m_autoDimGlobal(4.0f)
    , m_inertia(0.85f)
    , m_restitution(1.0f)
    , m_randomWeight(0.05f)
    , m_boundaryMode(0)
    , m_physarumEnabled(false)
    , m_physarumIntensity(1.0f)
    , m_colorOffset(0.0f) // New
    , m_colorSource(0)
    , m_colorSpeedMin(0.0f)
    , m_colorSpeedMax(300.0f)
    , m_autoSpeedMin(0.0f)
    , m_autoSpeedMax(1.0f)
    , m_autoSpeedValid(false)
    , m_speedSampleInterval(3.0f)
    , m_speedSampleTimer(0.0f)
    , m_speedSampleCount(4096)
    , m_boidsEnabled(false)
    , m_alignmentWeight(1.0f)
    , m_separationWeight(1.2f)
    , m_cohesionWeight(1.0f)
    , m_boidsRadius(50.0f)
    , m_collisionsEnabled(false)
    , m_collisionRadius(30.0f)
    , m_mouseFalloff(1)
    , m_mouseStrength(1.0f)
    , m_mouseGaussianSigma(250.0f)
    , m_mouseOscFreq(0.5f)
    , m_mouseRingOverlay(false)
    , m_mouseRingRadius(400.0f)
    , m_gridWidth(0)
    , m_gridHeight(0)
    , m_cellSize(40.0f)
    , m_gridHeadBuffer(0)
    , m_particleNextBuffer(0)
    , m_textureFormat(TextureFormat::RGBA8)
{
    m_color1[0] = 0.0f; m_color1[1] = 1.0f; m_color1[2] = 1.0f; // Cyan
    m_color2[0] = 1.0f; m_color2[1] = 0.0f; m_color2[2] = 1.0f; // Magenta
    m_particleBuffers[0] = 0;
    m_particleBuffers[1] = 0;
}

SimulationGPU::~SimulationGPU()
{
    // Rilascia risorse (i ComputeProgram si distruggono da soli)
    glDeleteTextures(1, &m_textureIDIn);
    glDeleteTextures(1, &m_textureIDOut);
    glDeleteBuffers(2, m_particleBuffers);
    glDeleteBuffers(1, &m_gridHeadBuffer);
    glDeleteBuffers(1, &m_particleNextBuffer);

    glDeleteQueries(8, &m_timeQueries[0][0]);
}

void SimulationGPU::initialize()
{
    if (m_initialized) return;

    createComputeShaders();
    createTextures();
    createGridBuffers();

    // Crea i due SSBO per le particelle
    glGenBuffers(2, m_particleBuffers);
    size_t bufferSize = static_cast<size_t>(m_maxParticles) * sizeof(GpuParticle);

    for(int i=0; i<2; ++i) {
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particleBuffers[i]);
        glBufferData(GL_SHADER_STORAGE_BUFFER, bufferSize, nullptr, GL_DYNAMIC_COPY);
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);

    // Inizializza le particelle (all at center now for ramp-up)
    initializeParticles();
    m_activeParticles = 0; // Start with 0
    
    m_currentBuffer = 0;

    m_initialized = true;

    // Performance Queries (double buffered)
    glGenQueries(8, &m_timeQueries[0][0]);
    m_querySet = 0;
    m_querySetValid[0] = false;
    m_querySetValid[1] = false;
}

void SimulationGPU::setActiveParticleCount(int count)
{
    int clamped = std::max(1, std::min(count, m_maxParticles));
    if (clamped == m_activeParticles) return;

    // If we are enabling more particles, seed them with random values.
    if (clamped > m_activeParticles) {
        int start = m_activeParticles;
        int toInit = clamped - m_activeParticles;

        std::vector<GpuParticle> particles(toInit);
        for (int i = 0; i < toInit; ++i)
        {
            particles[i].position[0] = static_cast<float>(rand() % m_width);
            particles[i].position[1] = static_cast<float>(rand() % m_height);
            particles[i].angle = static_cast<float>(rand()) / RAND_MAX * 6.28318530718f;

            float r = static_cast<float>(rand()) / RAND_MAX;
            particles[i].speed = m_speedMin + r * (m_speedMax - m_speedMin);
            particles[i].species = static_cast<float>(rand() % 3);
            particles[i]._pad[0] = 0; particles[i]._pad[1] = 0; particles[i]._pad[2] = 0;
        }

        GLintptr offset = static_cast<GLintptr>(start) * sizeof(GpuParticle);
        GLsizeiptr sizeBytes = static_cast<GLsizeiptr>(toInit) * sizeof(GpuParticle);
        for (int i = 0; i < 2; ++i) {
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particleBuffers[i]);
            glBufferSubData(GL_SHADER_STORAGE_BUFFER, offset, sizeBytes, particles.data());
        }
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
    }

    m_targetParticles = clamped;
    // If we are ramping up, we just let the update loop handle it. 
    // If not ramping (steady state), we might want to just set it effectively if reducing.
    if (m_targetParticles < m_activeParticles) {
        m_activeParticles = m_targetParticles;
    }
}

// --------------------------------------------------
void SimulationGPU::update(float dt, float mouseX, float mouseY, bool mousePressed, int mouseMode)
{
    if (!m_initialized) return;
    
    const int activeCount = m_activeParticles;
    
    // Ramp Up Logic
    if (activeCount < m_targetParticles) {
        int growthRate = std::max(100, m_targetParticles / 100); // 1% per frame, min 100
        int nextCount = std::min(activeCount + growthRate, m_targetParticles);
        
        // If we are adding particles, reset their position to center to get the "explosion" effect
        if (nextCount > activeCount) {
             resetParticlePositions(activeCount, nextCount - activeCount);
             m_activeParticles = nextCount;
        }
    } else if (activeCount > m_targetParticles) {
        // Immediate shrink if target is lower
        m_activeParticles = m_targetParticles;
    }

    m_speedSampleTimer += dt;
    bool shouldSampleSpeed = (m_colorSource == 2 && m_speedSampleTimer >= m_speedSampleInterval);

    // Set di query su cui scrivere (qw) e da leggere (qr, frame precedente)
    const int qw = m_querySet;
    const int qr = 1 - m_querySet;

    // 0. Start Timer
    glQueryCounter(m_timeQueries[qw][0], GL_TIMESTAMP);

    // --- PASS 0: Grid Reset & Build (needed for Boids or Collisions) ---
    if (m_boidsEnabled || m_collisionsEnabled) {
        rebuildGridIfNeeded();

        m_gridResetProgram.use();
        int numCells = m_gridWidth * m_gridHeight;
        m_gridResetProgram.set1i("uNumCells", numCells);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, m_gridHeadBuffer);
        glDispatchCompute((numCells + 255) / 256, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        m_gridBuildProgram.use();
        m_gridBuildProgram.set1i("uParticleCount", activeCount);
        m_gridBuildProgram.set1f("uCellSize", m_cellSize);
        m_gridBuildProgram.set1i("uGridWidth", m_gridWidth);
        m_gridBuildProgram.set1i("uGridHeight", m_gridHeight);

        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, m_particleBuffers[m_currentBuffer]);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, m_gridHeadBuffer);
        glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, m_particleNextBuffer);

        glDispatchCompute((activeCount + 255) / 256, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    }
    
    // 1. Grid Done
    glQueryCounter(m_timeQueries[qw][1], GL_TIMESTAMP);

    // --- PASS 1: Particle Update & Deposit ---
    {
       m_updateProgram.use();

       m_updateProgram.set1f("uDt", dt);
       m_updateProgram.set1ui("uFrame", m_frameCount++);
       m_updateProgram.set1i("uParticleCount", activeCount);
       m_updateProgram.set2f("uSimSize", (float)m_width, (float)m_height);
       m_updateProgram.set1i("uBoundaryMode", m_boundaryMode);

       m_updateProgram.set1i("uPhysarumEnabled", m_physarumEnabled ? 1 : 0);
       m_updateProgram.set1f("uPhysarumIntensity", m_physarumIntensity);
       m_updateProgram.set1f("uSensorDistance", m_sensorDistance);
       m_updateProgram.set1f("uSensorAngle", m_sensorAngle);
       m_updateProgram.set1f("uTurnAngle", m_turnAngle);
       m_updateProgram.set1f("uSpeed", m_speed);
       m_updateProgram.set1f("uSpeedMin", m_speedMin);
       m_updateProgram.set1f("uSpeedMax", m_speedMax);
       m_updateProgram.set1f("uInertia", m_inertia);
       m_updateProgram.set1f("uRestitution", m_restitution);
       m_updateProgram.set1f("uRandomWeight", m_randomWeight);

       // Colors
       m_updateProgram.set3fv("uColor1", m_color1);
       m_updateProgram.set3fv("uColor2", m_color2);
       m_updateProgram.set1f("uColorOffset", m_colorOffset);
       m_updateProgram.set1i("uColorSource", m_colorSource == 0 ? 0 : 1);

       float effectiveMin = m_colorSpeedMin;
       float effectiveMax = m_colorSpeedMax;
       if (m_colorSource == 2 && m_autoSpeedValid) {
           effectiveMin = m_autoSpeedMin;
           effectiveMax = m_autoSpeedMax;
       }
       if (effectiveMax <= effectiveMin) {
           effectiveMax = effectiveMin + 1.0f;
       }
       m_updateProgram.set1f("uColorSpeedMin", effectiveMin);
       m_updateProgram.set1f("uColorSpeedMax", effectiveMax);

       m_updateProgram.set1i("uCollisionsEnabled", m_collisionsEnabled ? 1 : 0);
       m_updateProgram.set1f("uCollisionRadius", m_collisionRadius);

       m_updateProgram.set1i("uBoidsEnabled", m_boidsEnabled ? 1 : 0);
       if (m_boidsEnabled || m_collisionsEnabled) {
           m_updateProgram.set1f("uAlignmentWeight", m_alignmentWeight);
           m_updateProgram.set1f("uSeparationWeight", m_separationWeight);
           m_updateProgram.set1f("uCohesionWeight", m_cohesionWeight);
           m_updateProgram.set1f("uBoidsRadius", m_boidsRadius);
           m_updateProgram.set1f("uCellSize", m_cellSize);
           m_updateProgram.set1i("uGridWidth", m_gridWidth);
           m_updateProgram.set1i("uGridHeight", m_gridHeight);

           glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 3, m_gridHeadBuffer);
           glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 4, m_particleNextBuffer);
       }

       m_updateProgram.set2f("uMousePos", mouseX, mouseY);
       m_updateProgram.set1i("uMousePressed", mousePressed ? 1 : 0);
       m_updateProgram.set1i("uMouseMode", mouseMode);
       m_updateProgram.set1i("uMouseFalloff", m_mouseFalloff);
       m_updateProgram.set1f("uMouseStrength", m_mouseStrength);
       m_updateProgram.set1f("uMouseGaussianSigma", m_mouseGaussianSigma);
       m_updateProgram.set1f("uMouseOscFreq", m_mouseOscFreq);
       m_updateProgram.set1i("uMouseRingOverlay", m_mouseRingOverlay ? 1 : 0);
       m_updateProgram.set1f("uMouseRingRadius", m_mouseRingRadius);

       int nextBuffer = 1 - m_currentBuffer;
       glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, m_particleBuffers[m_currentBuffer]);
       glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, m_particleBuffers[nextBuffer]);

        GLint glFormat = GL_RGBA8;
        if (m_textureFormat == TextureFormat::R8) glFormat = GL_R8;
        else if (m_textureFormat == TextureFormat::RG8) glFormat = GL_RG8;

        glBindImageTexture(2, m_textureIDIn, 0, GL_FALSE, 0, GL_READ_WRITE, glFormat);

       GLuint groupSize = 128; 
       GLuint numGroups = (activeCount + groupSize - 1) / groupSize;
       glDispatchCompute(numGroups, 1, 1);

       glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_SHADER_STORAGE_BARRIER_BIT);
       m_currentBuffer = nextBuffer;
    }
    if (shouldSampleSpeed) {
        m_speedSampleTimer = 0.0f;
        int sampleCount = std::min(m_activeParticles, m_speedSampleCount);
        if (sampleCount > 0) {
            std::vector<GpuParticle> sample(sampleCount);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particleBuffers[m_currentBuffer]);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, static_cast<GLsizeiptr>(sampleCount * sizeof(GpuParticle)), sample.data());
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);

            float minS = sample[0].speed;
            float maxS = sample[0].speed;
            for (int i = 1; i < sampleCount; ++i) {
                float s = sample[i].speed;
                if (s < minS) minS = s;
                if (s > maxS) maxS = s;
            }
            if (maxS <= minS) maxS = minS + 1.0f;
            m_autoSpeedMin = minS;
            m_autoSpeedMax = maxS;
            m_autoSpeedValid = true;
        }
    }
    
    // 2. Update Done
    glQueryCounter(m_timeQueries[qw][2], GL_TIMESTAMP);

    // --- PASS 2: Blur ---
    {
       m_blurProgram.use();

       m_blurProgram.set2i("uImageSize", m_width, m_height);
       m_blurProgram.set1f("uFade", m_trailFade);
       m_blurProgram.set1f("uToneExposure", m_toneExposure);
       m_blurProgram.set1f("uAutoDimThreshold", m_autoDimThreshold);
       m_blurProgram.set1f("uAutoDimStrength", m_autoDimStrength);
       m_blurProgram.set1f("uAutoDimGlobal", m_autoDimGlobal);

       GLint glFormat = GL_RGBA8;
       if (m_textureFormat == TextureFormat::R8) glFormat = GL_R8;
       else if (m_textureFormat == TextureFormat::RG8) glFormat = GL_RG8;

       glBindImageTexture(0, m_textureIDIn,  0, GL_FALSE, 0, GL_READ_ONLY,  glFormat);
       glBindImageTexture(1, m_textureIDOut, 0, GL_FALSE, 0, GL_WRITE_ONLY, glFormat);

       GLuint gx = (m_width  + 15) / 16;
       GLuint gy = (m_height + 15) / 16;
       glDispatchCompute(gx, gy, 1);

       glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);

       std::swap(m_textureIDIn, m_textureIDOut);
    }
    
    // 3. Blur Done
    glQueryCounter(m_timeQueries[qw][3], GL_TIMESTAMP);

    // Leggi i tempi del frame precedente e ruota i set
    if (m_querySetValid[qr]) {
        printPerformanceStats(qr);
    }
    m_querySetValid[qw] = true;
    m_querySet = qr;
}

// --------------------------------------------------
void SimulationGPU::createComputeShaders()
{
    std::string defines = "#define FORMAT_RGBA8";
    if (m_textureFormat == TextureFormat::R8) defines = "#define FORMAT_R8";
    else if (m_textureFormat == TextureFormat::RG8) defines = "#define FORMAT_RG8";

    // load() distrugge l'eventuale program precedente: ricaricare è sicuro
    m_updateProgram.load("shaders/update.comp", defines);
    m_blurProgram.load("shaders/blur.comp", defines);
    m_gridResetProgram.load("shaders/grid_reset.comp");
    m_gridBuildProgram.load("shaders/grid_build.comp");
}

void SimulationGPU::createTextures()
{
    GLint internalFormat = GL_RGBA8;
    GLenum format = GL_RGBA;

    if (m_textureFormat == TextureFormat::R8) {
        internalFormat = GL_R8;
        format = GL_RED;
    } else if (m_textureFormat == TextureFormat::RG8) {
        internalFormat = GL_RG8;
        format = GL_RG;
    }

    // Creiamo due texture
    glGenTextures(1, &m_textureIDIn);
    glBindTexture(GL_TEXTURE_2D, m_textureIDIn);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, m_width, m_height, 0,
                 format, GL_UNSIGNED_BYTE, nullptr);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindTexture(GL_TEXTURE_2D, 0);

    // Seconda texture per ping-pong
    glGenTextures(1, &m_textureIDOut);
    glBindTexture(GL_TEXTURE_2D, m_textureIDOut);
    glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, m_width, m_height, 0,
                 format, GL_UNSIGNED_BYTE, nullptr);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    glBindTexture(GL_TEXTURE_2D, 0);
}

void SimulationGPU::initializeParticles()
{
    std::vector<GpuParticle> particles(m_maxParticles);
    for (int i = 0; i < m_maxParticles; ++i)
    {
        // Initialize to 0,0 or center, doesn't matter much as they are inactive
        particles[i].position[0] = m_width * 0.5f;
        particles[i].position[1] = m_height * 0.5f;
        particles[i].angle = 0.0f;
        particles[i].speed = m_speedMin;
        particles[i].species = static_cast<float>(rand() % 3);
        particles[i]._pad[0] = 0; particles[i]._pad[1] = 0; particles[i]._pad[2] = 0;
    }

    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particleBuffers[0]);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0,
                    particles.size() * sizeof(GpuParticle),
                    particles.data());
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}

void SimulationGPU::createGridBuffers()
{
    // Calcola dimensione griglia
    m_gridWidth = (m_width + (int)m_cellSize - 1) / (int)m_cellSize;
    m_gridHeight = (m_height + (int)m_cellSize - 1) / (int)m_cellSize;
    int numCells = m_gridWidth * m_gridHeight;
    
    // GridHead (init to -1)
    std::vector<int> initialHeads(numCells, -1);
    glGenBuffers(1, &m_gridHeadBuffer);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_gridHeadBuffer);
    glBufferData(GL_SHADER_STORAGE_BUFFER, numCells * sizeof(int), initialHeads.data(), GL_DYNAMIC_DRAW);
    
    // ParticleNext
    glGenBuffers(1, &m_particleNextBuffer);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particleNextBuffer);
    glBufferData(GL_SHADER_STORAGE_BUFFER, m_maxParticles * sizeof(int), nullptr, GL_DYNAMIC_DRAW);
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);

    std::cout << "[Grid] Initialized " << m_gridWidth << "x" << m_gridHeight 
              << " cells (" << numCells << ") for Spatial Hashing." << std::endl;
}

void SimulationGPU::rebuildGridIfNeeded()
{
    if (!(m_boidsEnabled || m_collisionsEnabled)) return;

    float targetRadius = std::max(m_boidsRadius, m_collisionRadius);
    float desiredCell = std::max(10.0f, targetRadius * 0.8f);
    desiredCell = std::min(desiredCell, 80.0f);

    if (std::abs(desiredCell - m_cellSize) < 0.1f) return;

    m_cellSize = desiredCell;

    if (m_gridHeadBuffer) {
        glDeleteBuffers(1, &m_gridHeadBuffer);
        m_gridHeadBuffer = 0;
    }
    if (m_particleNextBuffer) {
        glDeleteBuffers(1, &m_particleNextBuffer);
        m_particleNextBuffer = 0;
    }

    createGridBuffers();
}

void SimulationGPU::printPerformanceStats(int setIndex)
{
    GLint available = 0;
    // Se la GPU non ha ancora finito il frame precedente, salta il campione
    // (il set verrà comunque riscritto al prossimo frame)
    glGetQueryObjectiv(m_timeQueries[setIndex][3], GL_QUERY_RESULT_AVAILABLE, &available);
    if (!available) return;

    GLuint64 times[4];
    glGetQueryObjectui64v(m_timeQueries[setIndex][0], GL_QUERY_RESULT, &times[0]);
    glGetQueryObjectui64v(m_timeQueries[setIndex][1], GL_QUERY_RESULT, &times[1]);
    glGetQueryObjectui64v(m_timeQueries[setIndex][2], GL_QUERY_RESULT, &times[2]);
    glGetQueryObjectui64v(m_timeQueries[setIndex][3], GL_QUERY_RESULT, &times[3]);

    double gridMs = (times[1] - times[0]) / 1000000.0;
    double updateMs = (times[2] - times[1]) / 1000000.0;
    double blurMs = (times[3] - times[2]) / 1000000.0;

    static int logCounter = 0;
    if (logCounter++ % 60 == 0) {
         std::cout << "[GPU] Particles: " << m_activeParticles
                   << " | Grid: " << gridMs << "ms | Update: " << updateMs
                   << "ms | Blur: " << blurMs << "ms" << std::endl;
    }
}
void SimulationGPU::resize(int width, int height, TextureFormat format)
{
    if (m_width == width && m_height == height && m_textureFormat == format) return;

    m_width = width;
    m_height = height;
    m_textureFormat = format;

    // Wait until GPU is idle
    glFinish();

    // Recreate Textures
    glDeleteTextures(1, &m_textureIDIn);
    glDeleteTextures(1, &m_textureIDOut);
    createTextures();

    // Recreate Grid (depends on width/height)
    if (m_gridHeadBuffer) { glDeleteBuffers(1, &m_gridHeadBuffer); m_gridHeadBuffer = 0; }
    if (m_particleNextBuffer) { glDeleteBuffers(1, &m_particleNextBuffer); m_particleNextBuffer = 0; }
    createGridBuffers();

    // Recompile Shaders (Defines changed) — load() rimpiazza i vecchi program
    // (prima qui i program della griglia venivano ricreati senza liberare i vecchi: leak)
    createComputeShaders();

    // Re-distribute particles to new bounds
    // Re-distribute particles: Start from scratch with ramp up
    initializeParticles();
    m_activeParticles = 0; // Reset active count to trigger ramp-up again
    m_targetParticles = m_maxParticles; // Should preserve current target actually? Let's check main.
                                        // Main sets targetParticleCount every frame. So it will ramp up to that.
}

void SimulationGPU::resetParticlePositions(int startIdx, int count)
{
    if (count <= 0) return;
    
    std::vector<GpuParticle> particles(count);
    float cx = m_width * 0.5f;
    float cy = m_height * 0.5f;
    
    for (int i = 0; i < count; ++i)
    {
        // Random point in a small circle at center
        float r = 10.0f * sqrt(static_cast<float>(rand()) / RAND_MAX);
        float theta = static_cast<float>(rand()) / RAND_MAX * 6.2831853f;
        
        particles[i].position[0] = cx + r * cos(theta);
        particles[i].position[1] = cy + r * sin(theta);
        
        // Random direction out
        particles[i].angle = theta; // Explode outwards
        // Or random angle:
        // particles[i].angle = static_cast<float>(rand()) / RAND_MAX * 6.2831853f;

        float rnd = static_cast<float>(rand()) / RAND_MAX;
        particles[i].speed = m_speedMin + rnd * (m_speedMax - m_speedMin);
        particles[i].species = static_cast<float>(rand() % 3);
        particles[i]._pad[0] = 0; particles[i]._pad[1] = 0; particles[i]._pad[2] = 0;
    }

    GLintptr offset = static_cast<GLintptr>(startIdx) * sizeof(GpuParticle);
    GLsizeiptr sizeBytes = static_cast<GLsizeiptr>(count) * sizeof(GpuParticle);
    
    // Update both buffers just in case
    for (int i = 0; i < 2; ++i) {
        glBindBuffer(GL_SHADER_STORAGE_BUFFER, m_particleBuffers[i]);
        glBufferSubData(GL_SHADER_STORAGE_BUFFER, offset, sizeBytes, particles.data());
    }
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, 0);
}
