# Resonator prototype report

## 0.2.0 Toybox and membrane heads

The Toybox candidate has six body keys with individual pressed and released art, rotating toy knobs, horizontal faders, and torn paper labels under clear tape. Parts Drawer and Painted Lid are two more panel directions. [Panels](ui-drafts/README.md) · [ARMv7 Toybox](../dist/resonator-0.2.0-toybox-candidate-mpc-armv7.zip) · [AArch64 Toybox](../dist/resonator-0.2.0-toybox-candidate-mpc-aarch64.zip)

Open carries the original ring. Kettle emphasises the 3:2 partial. Twin measures about 2 dB louder than Open over an early 25 ms window and has a short pitch knock. Dry falls to roughly −89 dBFS RMS at 165–265 ms after that hit, where Open is around −34 dBFS. Steel Pan now uses a metal plate response. Start with Twin on Kick Shell and Dry on Alloy Rim. [Same-hit renders](renders/README.md#membrane-head-comparison)

Both Toybox archives passed strict SDK validation, and engine and VST2 checks passed natively and in both ARM containers. Legacy 0.1 chunks restore the Open head. With the same eight-voice Plate FM benchmark, 44.1 and 48 kHz each used under 1% on the native Mac and 28.58% and 31.21% in ARMv7 emulation. Touch behaviour and Gen 1 CPU margin still need an MPC audition.

## 0.1.0 baseline

Resonator 0.1.0 uses one MIT-licensed engine in two MPC entries. The instrument has eight voices with up to 16 modes per voice. The insert uses one bank per stereo input. Both local Docker candidates contain the instrument and insert, and both staged folders passed the SDK's strict validator with zero warnings. The AArch64 archive includes the `pluginList-arm-64bit` registration entries. [ARMv7 candidate](../dist/resonator-0.1.0-candidate-mpc-armv7.zip) · [AArch64 candidate](../dist/resonator-0.1.0-candidate-mpc-aarch64.zip)

### CPU and checks

The benchmark times 256-frame blocks and takes the median of five runs of about one second of audio each. Figures below are at 44.1 and 48 kHz respectively.

- **Apple Silicon native** used **0.88% and 0.75%** of the block budget with eight sustained voices and mode FM. The static bank used 0.49% and 0.36%. The stereo insert with FM used 0.19% at both rates.
- **ARMv7 Docker emulation** used **26.52% and 29.01%** with eight sustained voices and mode FM. The static bank used 16.75% and 18.35%. The stereo insert with FM used 7.17% and 7.79%. At 48 kHz the full mode-FM workload took a median of 1.55 ms and a 95th-percentile block of 1.63 ms against a 5.33 ms budget.

Engine and VST2 tests passed natively and in both ARM containers. The engine also passed AddressSanitizer and UndefinedBehaviorSanitizer in the AArch64 container. The checks cover extreme settings, tuning within three cents, FM sidebands, velocity response, denormals, voice stealing, state restoration and deterministic rendering. Gen 1 CPU margin, touch behaviour and actual audio on MPC hardware remain unverified. The SDK reports that the MPC host omits MIDI events for insert effects, so use Root Note on the MPC. [SDK host simulator](https://github.com/inmusic-software/mpc-plugin-builder-sdk/blob/main/tools/host-sim/host_sim.cpp#L539)

### Sound and audition

The 24 unnormalised WAVs peak between −18.0 and −0.4 dBFS. Black Sheet's released chord is still around −22 dBFS RMS in the half-second window starting at 3.65 seconds. Short presets such as Alloy Rim leave space between hits.

- **Glass Bloom** for a soft-to-hard strike, then switch FM Target between Exciter and Modes. Try **Thumb Tines** next for the shorter pluck.
- **Steel Pan** and **Bronze Courtyard** for metallic attacks. Move Position across the pads' velocity range to hear which strikes bring out the upper partials.
- **Black Sheet** for a held chord, then add notes until all eight voices are running. Release the chord while listening for steals and checking the Gen 1 CPU meter.
- **Sheet Wash** on a dry rim or drum loop. Sweep Mix and Root Note, then switch to **Drum Skin** for a tighter tail.

[Preset WAVs](renders/README.md)

### Skin and names

Draft **B** is the working skin. Its display follows the selected body, and its four rows line up with the MPC One's Q-Link banks. Drafts A and C are alternate directions for the next pass. [Panel previews](ui-drafts/README.md)

- **Ringform** suits the focus on resonant shapes and pitched playing.
- **Strikefield** puts the emphasis on impact and strike position.
- **Bellweld** fits the bell and metal sounds, with room for the rougher FM patches.
