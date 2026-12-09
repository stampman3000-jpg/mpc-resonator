# Resonator build report

## 1.1.0 test builds

The test packages use Painted Lid and include the 270 × 110 Sounds-tab tile. Local checks cover JSON bank discovery, compatibility with 1.0.0 state, and the MPC host sequence on both ARM architectures. The CPU pass uses ARMv7 emulated instruction counts and checks float output against 1.0.0. Hardware timing and the Open MPC CPU bench require an MPC. [Test build instructions](../README.md#local-build)

## 1.0.0 candidate history

Resonator 1.0.0 is an MPC instrument with eight voices, up to 16 modes per voice, and 20 factory patches. The candidates use the graphite skin, scripted UI version `0.1.0.0`, and one registration entry per architecture. The build writes the two local candidates to `dist/`. [Candidate build instructions](../README.md#local-build)

## CPU and checks

The benchmark times 256-frame blocks and takes the median of five runs of about one second of audio each. Figures below are at 44.1 and 48 kHz respectively.

- **Apple Silicon native** used **0.86% and 0.74%** of the block budget with eight sustained voices and mode FM. The static bank used 0.64% and 0.37%.
- **ARMv7 Docker emulation** used **27.35% and 29.98%** with eight sustained voices and mode FM. The static bank used 17.43% and 19.05%. At 48 kHz, mode FM took a median of 1.60 ms and a 95th-percentile block of 1.69 ms against a 5.33 ms budget.

The engine and VST2 checks passed on the native host and both ARM containers. Checks cover extreme settings, pitch within three cents, FM sidebands, velocity response, membrane heads, denormals, voice stealing, and state restoration. The SDK validator reported zero warnings and errors. All 20 factory renders and four head comparisons matched the 0.2.1 instrument renders byte for byte. Gen 1 CPU margin and touchscreen behaviour still need an MPC audition.

## Audition

- **Glass Bloom** and **Thumb Tines** for the soft-to-hard strike range and plucked notes. On Glass Bloom, switch **FM Target** between **Exciter** and **Modes**.
- **Steel Pan** and **Bronze Courtyard** for metallic attacks. Sweep **Position** to bring out different overtones.
- **Black Sheet** and **Ice Filament** for bowed textures. Hold eight notes before releasing the chord to hear the tails and exercise the voice limit.
- **Kick Shell** and **Alloy Rim** for Twin's low pitch knock and Dry's short snap. In the same-hit comparison, Twin measures about 2 dB louder than Open over an early 25 ms window. Dry falls to about −89 dBFS RMS at 165–265 ms after that hit, where Open is around −34 dBFS.

[Factory WAVs and head comparison](renders/README.md) · [Panel previews](ui-drafts/README.md)
