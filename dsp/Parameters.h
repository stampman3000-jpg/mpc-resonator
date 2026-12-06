#pragma once

#include <array>
#include <cmath>
#include <cstddef>

namespace resonator {

enum Parameter : std::size_t {
    Level, Body, Exciter, Hardness, Stiffness, Velocity, Decay, Material,
    Damping, Inharmonicity, Position, Size, FmTarget, FmRatio, FmAmount,
    Spread, Tone, Drive, Head, ParameterCount
};

enum BodyType { Bar, Bell, Plate, Membrane, Tube, String };
enum ExciterType { Mallet, Noise, Pluck, Bow };
enum FmDestination { Strike, Modes };
enum HeadType { OpenHead, KettleHead, TwinHead, DryHead, HeadCount };

inline constexpr std::array<const char*, HeadCount> headNames {"Open", "Kettle", "Twin", "Dry"};

enum class ParamKind { Continuous, Log, Choice };

struct ParameterInfo {
    const char* id;
    const char* name;
    float min;
    float max;
    float initial;
    const char* unit = "%";
    ParamKind kind = ParamKind::Continuous;
    int decimals = 0;
};

inline constexpr std::array<ParameterInfo, ParameterCount> parameterInfo {{
    {"level",       "Level",       0,    100,   78},
    {"body",        "Body",        0,      5, Bell, "",   ParamKind::Choice},
    {"exciter",     "Exciter",     0,      3, Mallet, "", ParamKind::Choice},
    {"hardness",    "Hardness",    0,    100,   62},
    {"stiffness",   "Stiffness",   0,    100,   76},
    {"velocity",    "Vel to Hard", 0,    100,   46},
    {"decay",       "Decay",      45,   6500, 1720, "ms", ParamKind::Log},
    {"material",    "Material",    0,    100,   68},
    {"damping",     "Damping",     0,    100,   32},
    {"inharmonic",  "Inharm",      0,    100,   33},
    {"position",    "Position",    0,    100,   27},
    {"size",        "Size",      -12,     12,    0, "st", ParamKind::Continuous, 1},
    {"fm_target",   "FM Target",   0,      1, Modes, "",  ParamKind::Choice},
    {"fm_ratio",    "FM Ratio", 0.25f,     8, 1.41f, "x", ParamKind::Log, 2},
    {"fm_amount",   "FM Amount",   0,    100,   22},
    {"spread",      "Spread",      0,    100,   36},
    {"tone",        "Tone",        0,    100,   85},
    {"drive",       "Drive",       0,    100,    9},
    {"head",        "Head",        0, HeadCount - 1, OpenHead, "", ParamKind::Choice},
}};

using Parameters = std::array<float, ParameterCount>;

constexpr Parameters defaultParameters()
{
    Parameters result {};
    for (std::size_t i = 0; i < result.size(); ++i)
        result[i] = parameterInfo[i].initial;
    return result;
}

inline float noteToHz(float note)
{
    return 440.0f * std::exp2((note - 69.0f) / 12.0f);
}

} // namespace resonator
