#include "PresetManager.h"

#include <algorithm>
#include <filesystem>

PresetManager::PresetManager(const std::string& configDir, const std::string& hardwarePresetName)
    : m_configDir(configDir)
    , m_hardwareName(hardwarePresetName)
{
    std::filesystem::create_directories(m_configDir);
}

std::string PresetManager::pathFor(const std::string& presetName) const
{
    return m_configDir + "/" + presetName + ".cfg";
}

void PresetManager::loadInitial(SimulationParams& params)
{
    const std::string hwPath = pathFor(m_hardwareName);
    if (std::filesystem::exists(hwPath) && loadParamsFromFile(params, hwPath)) {
        m_currentLabel = m_hardwareName + ".cfg";
        m_status = "Preset hardware caricato";
        return;
    }

    const std::string defaultPath = pathFor("default");
    if (std::filesystem::exists(defaultPath) && loadParamsFromFile(params, defaultPath)) {
        m_currentLabel = "default.cfg";
        m_status = "Caricato default.cfg (fallback)";
        return;
    }

    clampParams(params);
    m_status = "Usando impostazioni di default hardcoded";
}

bool PresetManager::load(SimulationParams& params, const std::string& presetName)
{
    const std::string path = pathFor(presetName);
    if (loadParamsFromFile(params, path)) {
        m_currentLabel = path;
        m_status = "Caricato " + path;
        return true;
    }
    m_status = "Impossibile caricare " + path;
    return false;
}

bool PresetManager::save(const SimulationParams& params, const std::string& presetName)
{
    const std::string path = pathFor(presetName);
    if (saveParamsToFile(params, path)) {
        m_currentLabel = path;
        m_status = "Salvato " + path;
        return true;
    }
    m_status = "Errore salvataggio " + path;
    return false;
}

bool PresetManager::loadDefault(SimulationParams& params)
{
    if (loadParamsFromFile(params, pathFor("default"))) {
        m_currentLabel = "default.cfg";
        m_status = "Caricato default.cfg";
        return true;
    }
    m_status = "default.cfg non trovato";
    return false;
}

bool PresetManager::saveDefault(const SimulationParams& params)
{
    if (saveParamsToFile(params, pathFor("default"))) {
        m_currentLabel = "default.cfg";
        m_status = "Default aggiornato";
        return true;
    }
    m_status = "Errore nel salvataggio default.cfg";
    return false;
}

bool PresetManager::remove(const std::string& fileName)
{
    const std::string path = m_configDir + "/" + fileName;
    try {
        if (std::filesystem::remove(path)) {
            m_status = "Eliminato " + fileName;
            if (m_currentLabel == path || m_currentLabel == fileName) {
                m_currentLabel = "Nessun preset";
            }
            return true;
        }
        m_status = "Errore eliminazione " + fileName;
    } catch (...) {
        m_status = "Eccezione eliminazione " + fileName;
    }
    return false;
}

std::vector<std::string> PresetManager::list() const
{
    std::vector<std::string> presetList;
    try {
        for (const auto& entry : std::filesystem::directory_iterator(m_configDir)) {
            if (entry.is_regular_file() && entry.path().extension() == ".cfg") {
                presetList.push_back(entry.path().filename().string());
            }
        }
        std::sort(presetList.begin(), presetList.end());
    } catch (...) {
        // directory non leggibile: lista vuota
    }
    return presetList;
}

bool PresetManager::isCurrent(const std::string& fileName) const
{
    return m_currentLabel == fileName || m_currentLabel == (m_configDir + "/" + fileName);
}
