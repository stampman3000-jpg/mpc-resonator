#pragma once

#include "Engine.h"

namespace resonator {

struct Mode {
    float ratio;
    float gain;
};

using BodyModes = std::array<Mode, modeCount>;

// Bar and bell use nominal bending and tuned bell ratios. Plate uses the low modes
// of a rectangular plate. Membrane uses circular drumhead ratios (Bessel zeros).
// The higher partials and pickup strengths are voiced for this instrument.
inline constexpr std::array<BodyModes, 6> bodies {{
    {{{1, 1}, {2.756f, .76f}, {5.404f, .56f}, {8.933f, .46f},
      {13.34f, .4f}, {18.65f, .33f}, {24.82f, .29f}, {31.87f, .26f},
      {39.80f, .23f}, {48.62f, .2f}, {58.31f, .18f}, {68.88f, .16f},
      {80.34f, .14f}, {92.67f, .12f}, {105.89f, .1f}, {120.00f, .08f}}},
    {{{1, 1}, {.5f, .30f}, {1.2f, .63f}, {1.5f, .52f},
      {2, .58f}, {2.49f, .38f}, {3.01f, .42f}, {3.60f, .30f},
      {4.17f, .36f}, {4.82f, .32f}, {5.46f, .30f}, {6.35f, .27f},
      {7.24f, .25f}, {8.50f, .20f}, {9.82f, .16f}, {11.1f, .14f}}},
    {{{1, .75f}, {2.06f, .77f}, {2.94f, .70f}, {3.70f, .64f},
      {4.00f, .63f}, {5.08f, .61f}, {5.65f, .55f}, {6.35f, .57f},
      {7.15f, .51f}, {7.59f, .49f}, {8.06f, .46f}, {8.88f, .40f},
      {9.46f, .36f}, {10.36f, .39f}, {11.16f, .32f}, {11.78f, .28f}}},
    {{{1, 1}, {1.593f, .82f}, {2.136f, .63f}, {2.295f, .66f},
      {2.653f, .51f}, {2.917f, .53f}, {3.156f, .42f}, {3.501f, .41f},
      {3.598f, .37f}, {3.651f, .40f}, {4.060f, .34f}, {4.154f, .33f},
      {4.230f, .27f}, {4.610f, .28f}, {4.831f, .25f}, {5.069f, .22f}}},
    {{{1, 1}, {2, .51f}, {3, .71f}, {4, .27f}, {5, .49f}, {6, .24f},
      {7, .39f}, {8, .18f}, {9, .32f}, {10, .16f}, {11, .26f}, {12, .13f},
      {13, .21f}, {14, .12f}, {15, .19f}, {16, .09f}}},
    {{{1, 1}, {2, .84f}, {3, .71f}, {4, .64f}, {5, .60f}, {6, .55f},
      {7, .49f}, {8, .46f}, {9, .43f}, {10, .40f}, {11, .38f}, {12, .36f},
      {13, .34f}, {14, .32f}, {15, .30f}, {16, .29f}}},
}};

} // namespace resonator
