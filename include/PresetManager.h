#pragma once

#include <string>
#include <vector>

#include "SimulationParams.h"

// Gestisce i file .cfg in configs/: caricamento iniziale (preset hardware →
// default → valori hardcoded), salvataggio/caricamento per nome, elenco,
// eliminazione. Tiene traccia di quale preset è attivo e dell'ultimo esito
// (stringhe mostrate dalla UI).
class PresetManager
{
public:
    PresetManager(const std::string& configDir, const std::string& hardwarePresetName);

    // All'avvio: prova <hardware>.cfg, poi default.cfg, altrimenti clampa i default hardcoded
    void loadInitial(SimulationParams& params);

    // presetName senza estensione (es. "my_preset")
    bool load(SimulationParams& params, const std::string& presetName);
    bool save(const SimulationParams& params, const std::string& presetName);
    bool loadDefault(SimulationParams& params);
    bool saveDefault(const SimulationParams& params);

    // fileName con estensione (es. "my_preset.cfg"), come restituito da list()
    bool remove(const std::string& fileName);
    std::vector<std::string> list() const;
    bool isCurrent(const std::string& fileName) const;

    const std::string& currentLabel() const { return m_currentLabel; }
    const std::string& status() const { return m_status; }
    const std::string& hardwarePresetName() const { return m_hardwareName; }

private:
    std::string pathFor(const std::string& presetName) const;

    std::string m_configDir;
    std::string m_hardwareName;
    std::string m_currentLabel = "default (non salvato)";
    std::string m_status = "Nessun preset caricato";
};
