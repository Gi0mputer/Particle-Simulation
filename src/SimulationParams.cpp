#include "SimulationParams.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

using P = SimulationParams;

const std::vector<ParamDesc>& paramTable()
{
    // L'ordine replica quello storico dei .cfg per compatibilità con i preset esistenti.
    static const std::vector<ParamDesc> table = {
        {"physarumEnabled",    &P::physarumEnabled},
        {"physarumIntensity",  &P::physarumIntensity, 0.0f, 5.0f},
        {"sensorDistance",     &P::sensorDistance, 1.0f, 500.0f},
        {"sensorAngle",        &P::sensorAngle, 0.05f, 1.57f},
        {"turnAngle",          &P::turnAngle, 0.05f, 1.57f},
        {"speedMin",           &P::speedMin, 0.0f, 1e9f},
        {"speedMax",           &P::speedMax, 0.0f, 1e9f},
        {"speed",              &P::speed, 0.0f, 1e9f},
        {"trailFade",          &P::trailFade, 0.5f, 0.9999f},
        {"toneExposure",       &P::toneExposure, 0.01f, 20.0f},
        {"autoDimThreshold",   &P::autoDimThreshold, 0.0f, 1.0f},
        {"autoDimStrength",    &P::autoDimStrength, 0.0f, 1.0f},
        {"autoDimGlobal",      &P::autoDimGlobal, 0.0f, 20.0f},
        {"color1",             &P::color1},
        {"color2",             &P::color2},
        {"backgroundColor",    &P::backgroundColor},
        {"colorOffset",        &P::colorOffset, 0.0f, 1.0f},
        {"colorSource",        &P::colorSource, 0, 2},
        {"colorSpeedMin",      &P::colorSpeedMin, 0.0f, 2000.0f},
        {"colorSpeedMax",      &P::colorSpeedMax, 0.0f, 5000.0f},
        {"colorMode",          &P::colorMode, 0, 4},
        {"neonSpeed",          &P::neonSpeed, 0.0f, 10.0f},
        {"neonRange",          &P::neonRange, 0.01f, 10.0f},
        {"boidsEnabled",       &P::boidsEnabled},
        {"alignment",          &P::alignment, 0.0f, 2.0f},
        {"separation",         &P::separation, 0.0f, 2.0f},
        {"cohesion",           &P::cohesion, 0.0f, 2.0f},
        {"radius",             &P::radius, 5.0f, 300.0f},
        {"inertia",            &P::inertia, 0.0f, 0.99f},
        {"restitution",        &P::restitution, 0.0f, 1.5f},
        {"collisionsEnabled",  &P::collisionsEnabled},
        {"collisionRadius",    &P::collisionRadius, 5.0f, 400.0f},
        {"boundaryMode",       &P::boundaryMode, 0, 2},
        {"mouseMode",          &P::mouseMode, 0, 3},
        {"mouseFalloff",       &P::mouseFalloff, 0, 4},
        {"mouseStrength",      &P::mouseStrength, 0.0f, 10.0f},
        {"mouseGaussianSigma", &P::mouseGaussianSigma, 10.0f, 5000.0f},
        {"mouseOscFreq",       &P::mouseOscFreq, 0.01f, 20.0f},
        {"mouseRingOverlay",   &P::mouseRingOverlay},
        {"mouseRingRadius",    &P::mouseRingRadius, 10.0f, 5000.0f},
        {"targetParticleCount",&P::targetParticleCount, 10000, 5000000},
        {"resolutionPreset",   &P::resolutionPreset, 0, 3},
        {"textureFormat",      &P::textureFormat, 0, 2},
    };
    return table;
}

void clampParams(SimulationParams& p)
{
    for (const auto& d : paramTable()) {
        std::visit([&](auto ptr) {
            using T = std::decay_t<decltype(ptr)>;
            if constexpr (std::is_same_v<T, ParamDesc::FloatPtr>) {
                p.*ptr = std::clamp(p.*ptr, d.minV, d.maxV);
            } else if constexpr (std::is_same_v<T, ParamDesc::IntPtr>) {
                p.*ptr = std::clamp(p.*ptr, static_cast<int>(d.minV), static_cast<int>(d.maxV));
            } else if constexpr (std::is_same_v<T, ParamDesc::Color3Ptr>) {
                for (float& c : p.*ptr) c = std::clamp(c, 0.0f, 1.0f);
            }
            // bool: nessun clamp necessario
        }, d.member);
    }

    // Vincoli incrociati tra campi, non esprimibili nella tabella
    p.speedMax = std::max(p.speedMax, p.speedMin + 1.0f);
    p.speed = std::clamp(p.speed, p.speedMin, p.speedMax);
    p.colorSpeedMax = std::max(p.colorSpeedMax, p.colorSpeedMin + 1.0f);
}

bool saveParamsToFile(const SimulationParams& params, const std::string& path)
{
    SimulationParams data = params;
    clampParams(data);
    try {
        std::filesystem::path fsPath(path);
        if (fsPath.has_parent_path()) {
            std::filesystem::create_directories(fsPath.parent_path());
        }
        std::ofstream out(path);
        if (!out.is_open()) return false;

        for (const auto& d : paramTable()) {
            out << d.name << " ";
            std::visit([&](auto ptr) {
                using T = std::decay_t<decltype(ptr)>;
                if constexpr (std::is_same_v<T, ParamDesc::BoolPtr>) {
                    out << (data.*ptr ? 1 : 0);
                } else if constexpr (std::is_same_v<T, ParamDesc::Color3Ptr>) {
                    const auto& c = data.*ptr;
                    out << c[0] << " " << c[1] << " " << c[2];
                } else {
                    out << data.*ptr;
                }
            }, d.member);
            out << "\n";
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool loadParamsFromFile(SimulationParams& p, const std::string& path)
{
    std::ifstream in(path);
    if (!in.is_open()) return false;

    std::string line, key;
    while (std::getline(in, line)) {
        std::istringstream iss(line);
        if (!(iss >> key)) continue;

        for (const auto& d : paramTable()) {
            if (key != d.name) continue;
            std::visit([&](auto ptr) {
                using T = std::decay_t<decltype(ptr)>;
                if constexpr (std::is_same_v<T, ParamDesc::BoolPtr>) {
                    int v;
                    if (iss >> v) p.*ptr = (v != 0);
                } else if constexpr (std::is_same_v<T, ParamDesc::Color3Ptr>) {
                    auto& c = p.*ptr;
                    iss >> c[0] >> c[1] >> c[2];
                } else {
                    iss >> p.*ptr;
                }
            }, d.member);
            break;
        }
    }
    clampParams(p);
    return true;
}
