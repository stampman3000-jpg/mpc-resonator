#pragma once

#include "Parameters.h"

#include <initializer_list>
#include <utility>

namespace resonator {

struct Preset {
    const char* name;
    Parameters values;
    int auditionNote;
};

constexpr Preset patch(const char* name, int note, BodyType body, ExciterType exciter,
                       std::initializer_list<std::pair<Parameter, float>> edits = {})
{
    auto values = defaultParameters();
    values[Body] = body;
    values[Exciter] = exciter;
    for (const auto& [parameter, value] : edits)
        values[parameter] = value;
    return {name, values, note};
}

inline constexpr Preset instrumentPresets[] {
    patch("Glass Bloom", 64, Bell, Mallet),
    patch("Thumb Tines", 57, String, Pluck,
          {{Decay, 670}, {Material, 24}, {Damping, 63}, {Position, 20}, {Inharmonicity, 7},
           {Hardness, 24}, {FmAmount, 0}, {Tone, 57}, {Drive, 12}}),
    patch("Steel Pan", 60, Plate, Mallet,
          {{Decay, 570}, {Material, 82}, {Damping, 39}, {Position, 5}, {Inharmonicity, 23},
           {Hardness, 92}, {Stiffness, 96}, {FmRatio, 1.54f}, {FmAmount, 12}, {Tone, 94}, {Level, 70}}),
    patch("Bronze Courtyard", 53, Bar, Mallet,
          {{Decay, 1120}, {Damping, 19}, {Material, 83}, {Inharmonicity, 84}, {Position, 74},
           {Stiffness, 96}, {Hardness, 77}, {FmTarget, Strike}, {FmRatio, 1.6f}, {FmAmount, 42}, {Drive, 18}}),
    patch("Hollow Chimes", 62, Tube, Pluck,
          {{Decay, 1200}, {Damping, 48}, {Material, 59}, {Inharmonicity, 86}, {Position, 33},
           {FmTarget, Strike}, {FmRatio, 2.71f}, {FmAmount, 26}, {Tone, 82}, {Spread, 55}}),
    patch("Black Sheet", 38, Plate, Bow,
          {{Decay, 3850}, {Damping, 78}, {Material, 78}, {Position, 73}, {Hardness, 28},
           {Stiffness, 25}, {FmRatio, .77f}, {FmAmount, 58}, {Tone, 35}, {Spread, 70}, {Drive, 26}}),
    patch("Alloy Rim", 55, Membrane, Noise,
          {{Head, DryHead}, {Decay, 180}, {Material, 57}, {Damping, 26}, {Hardness, 98}, {Stiffness, 99},
           {Inharmonicity, 87}, {Position, 19}, {FmTarget, Strike}, {FmRatio, 3.76f}, {FmAmount, 78}, {Drive, 29}}),
    patch("Ice Filament", 49, String, Bow,
          {{Decay, 4670}, {Material, 66}, {Stiffness, 32}, {Hardness, 74}, {Damping, 37},
           {Inharmonicity, 37}, {FmRatio, .53f}, {FmAmount, 70}, {Spread, 92}, {Tone, 79}, {Level, 62}}),
    patch("Marimba Felt", 55, Bar, Mallet,
          {{Decay, 390}, {Material, 14}, {Damping, 52}, {Position, 14}, {Inharmonicity, 0},
           {Stiffness, 42}, {Hardness, 38}, {FmAmount, 0}, {Tone, 67}, {Spread, 23}}),
    patch("Frosted Glass", 72, Bell, Noise,
          {{Decay, 2040}, {Material, 96}, {Hardness, 91}, {Stiffness, 85}, {Damping, 29}, {Position, 89},
           {FmRatio, 2.03f}, {FmAmount, 49}, {Spread, 84}, {Tone, 92}, {Level, 69}}),
    patch("Carbon Block", 50, Bar, Pluck,
          {{Decay, 124}, {Material, 22}, {Position, 82}, {Inharmonicity, 100}, {Damping, 74},
           {Hardness, 89}, {FmTarget, Strike}, {FmAmount, 25}, {FmRatio, 5.13f}, {Drive, 31}}),
    patch("Bent Gong", 43, Plate, Mallet,
          {{Decay, 2850}, {Damping, 25}, {Material, 91}, {Position, 80}, {Size, 3}, {Stiffness, 88},
           {Hardness, 83}, {Inharmonicity, 93}, {FmRatio, .49f}, {FmAmount, 85}, {Tone, 73}, {Spread, 75}}),
    patch("Kick Shell", 36, Membrane, Mallet,
          {{Head, TwinHead}, {Decay, 315}, {Material, 37}, {Damping, 80}, {Size, 7}, {Position, 15}, {Stiffness, 64},
           {Hardness, 54}, {FmAmount, 4}, {Spread, 5}, {Tone, 49}, {Drive, 29}}),
    patch("Wire Lattice", 61, String, Pluck,
          {{Decay, 1400}, {Hardness, 68}, {Position, 9}, {Inharmonicity, 82}, {Damping, 27},
           {FmTarget, Strike}, {FmRatio, .76f}, {FmAmount, 58}, {Spread, 70}, {Tone, 90}}),
    patch("Air Column", 50, Tube, Bow,
          {{Decay, 1940}, {Material, 48}, {Damping, 64}, {Stiffness, 53}, {Hardness, 45},
           {Inharmonicity, 100}, {Position, 26}, {FmRatio, 1.0f}, {FmAmount, 16}, {Spread, 61}, {Tone, 57}}),
    patch("Rain on Foil", 70, Plate, Noise,
          {{Decay, 420}, {Material, 81}, {Damping, 53}, {Position, 76}, {Inharmonicity, 72}, {Hardness, 95},
           {Stiffness, 81}, {FmRatio, 3.27f}, {FmAmount, 71}, {Tone, 98}, {Spread, 85}, {Level, 69}}),
    patch("Relay Clank", 46, Bell, Pluck,
          {{Decay, 350}, {Damping, 41}, {Position, 15}, {Inharmonicity, 92}, {Hardness, 100},
           {FmTarget, Strike}, {FmRatio, 3.91f}, {FmAmount, 94}, {Tone, 86}, {Drive, 33}}),
    patch("Low Lantern", 45, Bell, Bow,
          {{Decay, 5400}, {Material, 81}, {Damping, 83}, {Position, 19}, {Inharmonicity, 19}, {Hardness, 42},
           {Stiffness, 27}, {FmRatio, .25f}, {FmAmount, 76}, {Tone, 49}, {Spread, 100}, {Level, 59}}),
    patch("Hard Rubber", 52, Bar, Mallet,
          {{Decay, 210}, {Material, 4}, {Damping, 49}, {Inharmonicity, 43}, {Hardness, 31},
           {Stiffness, 30}, {Velocity, 95}, {FmTarget, Strike}, {FmRatio, 4.0f}, {FmAmount, 36}, {Tone, 74}}),
    patch("Tension Cloud", 50, Membrane, Bow,
          {{Head, KettleHead}, {Decay, 3420}, {Material, 76}, {Damping, 55}, {Inharmonicity, 57}, {Position, 95}, {Hardness, 34},
           {Stiffness, 19}, {FmRatio, 1.62f}, {FmAmount, 93}, {Spread, 87}, {Tone, 60}, {Level, 66}}),
};

inline constexpr Preset insertPresets[] {
    patch("Tuned Bronze", 48, Bell, Mallet,
          {{Mix, 45}, {Root, 48}, {Decay, 1530}, {Material, 78}, {FmAmount, 12}}),
    patch("Pipe Doubler", 45, Tube, Mallet,
          {{Mix, 57}, {Root, 45}, {Follow, 1}, {Decay, 540}, {Inharmonicity, 72}, {Position, 37}, {FmAmount, 0}}),
    patch("Sheet Wash", 43, Plate, Mallet,
          {{Mix, 86}, {Root, 43}, {Decay, 3350}, {Material, 85}, {Position, 70}, {Damping, 47},
           {FmAmount, 72}, {FmRatio, .69f}, {Spread, 82}, {Drive, 30}}),
    patch("Drum Skin", 36, Membrane, Mallet,
          {{Head, TwinHead}, {Mix, 68}, {Root, 36}, {Decay, 375}, {Damping, 65}, {Material, 24}, {Position, 18},
           {FmAmount, 26}, {FmRatio, 1.6f}, {Drive, 47}}),
};

} // namespace resonator
