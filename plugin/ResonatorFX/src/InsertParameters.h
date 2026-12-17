#pragma once

#include "../../../dsp/Parameters.h"

namespace resonator::fx {

enum Parameter : std::size_t {
    Level, Body, Decay, Material, Damping, Inharmonicity, Position, Size,
    FmRatio, FmAmount, Spread, Tone, Drive, Mix, Follow, Root, Head, ParameterCount
};

// This order is the released RsnF VST parameter index order.
inline constexpr std::array<ParameterInfo, ParameterCount> parameterInfo {{
    resonator::parameterInfo[resonator::Level],
    resonator::parameterInfo[resonator::Body],
    resonator::parameterInfo[resonator::Decay],
    resonator::parameterInfo[resonator::Material],
    resonator::parameterInfo[resonator::Damping],
    resonator::parameterInfo[resonator::Inharmonicity],
    resonator::parameterInfo[resonator::Position],
    resonator::parameterInfo[resonator::Size],
    resonator::parameterInfo[resonator::FmRatio],
    resonator::parameterInfo[resonator::FmAmount],
    resonator::parameterInfo[resonator::Spread],
    resonator::parameterInfo[resonator::Tone],
    resonator::parameterInfo[resonator::Drive],
    {"mix", "Mix", 0, 100, 45},
    {"follow", "FX Tuning", 0, 1, 0, "", ParamKind::Choice},
    {"root", "Root Note", 12, 108, 48, ""},
    resonator::parameterInfo[resonator::Head],
}};

using Parameters = std::array<float, ParameterCount>;

constexpr Parameters defaultParameters()
{
    Parameters values {};
    for (std::size_t i = 0; i < values.size(); ++i)
        values[i] = parameterInfo[i].initial;
    return values;
}

} // namespace resonator::fx
