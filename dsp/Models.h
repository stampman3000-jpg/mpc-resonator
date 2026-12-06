#pragma once

#include "Engine.h"

namespace resonator {

struct Mode {
    float ratio;
    float gain;
    float decay = 1.0f;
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

inline constexpr std::array<BodyModes, HeadCount> heads {{
    bodies[Membrane],
    // Air-loaded kettle. The first four ratios follow the preferred diametric modes.
    {{{1, .91f, .89f}, {1.5f, .98f, 1.12f}, {2, .74f, 1.05f}, {2.5f, .64f, .92f},
      {3.03f, .40f, .71f}, {3.51f, .38f, .62f}, {3.91f, .28f, .46f}, {4.47f, .27f, .40f},
      {4.92f, .22f, .34f}, {5.34f, .19f, .32f}, {5.76f, .18f, .29f}, {6.22f, .15f, .25f},
      {6.62f, .14f, .23f}, {7.11f, .13f, .21f}, {7.60f, .11f, .19f}, {8.16f, .10f, .18f}}},
    // The low pair gives the sense of a smaller resonant head behind the strike head.
    {{{1, 1.18f, .66f}, {1.19f, .84f, .47f}, {1.76f, .52f, .39f}, {2.06f, .58f, .42f},
      {2.58f, .43f, .34f}, {3.16f, .42f, .28f}, {3.51f, .37f, .25f}, {4.07f, .35f, .25f},
      {4.83f, .29f, .22f}, {5.61f, .24f, .20f}, {6.43f, .21f, .18f}, {7.30f, .19f, .17f},
      {8.41f, .16f, .15f}, {9.77f, .14f, .14f}, {11.2f, .12f, .12f}, {12.8f, .10f, .11f}}},
    // A short shell/rim response with a dense, bright onset.
    {{{1, .84f, .27f}, {1.64f, .61f, .32f}, {2.18f, .68f, .29f}, {2.88f, .82f, .25f},
      {4.13f, 1.04f, .25f}, {5.22f, 1.16f, .21f}, {6.02f, 1.20f, .21f}, {7.40f, 1.09f, .20f},
      {8.92f, 1.00f, .18f}, {10.5f, .99f, .17f}, {12.7f, .91f, .16f}, {15.2f, .86f, .15f},
      {18.7f, .72f, .14f}, {22.5f, .59f, .13f}, {28.0f, .48f, .12f}, {34.2f, .35f, .11f}}},
}};

} // namespace resonator
