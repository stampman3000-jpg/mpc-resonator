#pragma once

#include "Parameters.h"

#include <string>
#include <vector>

namespace resonator {

struct ExpansionPreset {
    std::string name;
    std::string category;
    Parameters values;

    std::string programName() const;
};

// Scan once during instance construction. Values use the plugin's plain units.
std::vector<ExpansionPreset> loadExpansionPresets(const std::string& pluginFolder);

} // namespace resonator
