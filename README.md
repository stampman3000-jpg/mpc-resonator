# Resonator 1.0.0

Resonator is a physical-modelling toy box for MPC. Strike, pluck and bow resonant bodies, then bend the sound with FM.

Built by Stampman3000, Resonator has six body models, eight voices with up to 16 modes each, and 20 factory patches.

## Play

- Use **Body**, **Decay**, **Damping** and **Material** to set the ring. Use the **Exciter** row to set the strike and move **Position** to find different overtones. **TRIM** has velocity-to-hardness and drive.
- With **Membrane** selected, turn **Head** for the original **Open** drumhead, pitched **Kettle**, punchier **Twin** or short **Dry** head. Twin adds a velocity-sensitive pitch knock to struck notes. Find **Head** on **TRIM** in graphite, below the body keys in Toybox, and in the **Ring** row in Painted Lid.
- **FM Target** selects a two-operator strike burst or frequency modulation of the upper modes. Use **FM Ratio** and **FM Amount** to hear how the strike or the ring changes. **Size** shifts tuning by up to an octave. Larger sizes lower the pitch.
- In Screen Q-Link mode the four encoders on the MPC One step through the page's groups. In Program Q-Link mode the first bank covers Decay, Hardness, Position and FM Amount. The Force has a separate eight-knob mapping.

## Install

Unzip `Resonator-1.0.0-mpc-armv7.zip` (Gen 1) or `Resonator-1.0.0-mpc-aarch64.zip` (Gen 2) and copy `portable/Stampman3000 - VST - Resonator` into `VST2 Plugins` on your drive. Open it as an instrument. The zip's `INSTALL.md` has the scripted installer notes. Gen 1 uses `pluginList-arm` and Gen 2 uses `pluginList-arm-64bit`.

## Local build

The engine needs a C++17 compiler and Make. The plugin also uses the official Akai MPC Plugin Builder SDK. The candidate was checked with SDK commit `c2a720c87dd68cec2d95fe0382099f9b279c3707`. Artwork uses Python 3.9+, Pillow, and Titillium Web from a sibling `open-mpc` checkout. Set `OPEN_MPC` or `FONT_DIR` for another location. [Akai SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) · [Open MPC](https://github.com/open-mpc/mpc-vst-plugins)

```sh
make test
make renders
export MPC_SDK=/path/to/mpc-plugin-builder-sdk
make test-plugin
make ui
bash tools/build_all.sh
```

`make toybox` renders the three wooden studies and the playable Toybox skin. `SKIN=toybox bash tools/build_all.sh` packages that skin in the two `-toybox-candidate-` archives. The [art sources and prompts](docs/ui-drafts/toybox-assets/README.md) list the local image inputs.

`make painted-lid` renders the brown-wood Painted Lid panel and its skin bindings. `SKIN=painted-lid bash tools/build_all.sh` packages it in the `-painted-lid-candidate-` archives.

`build_all.sh` uses local Docker images `arm32v7/gcc:11-bullseye`, `arm64v8/gcc:12-bookworm` and `python:3.11-slim`. It runs the engine and VST2 ABI tests on both targets, validates the staged instrument, and writes one archive per architecture to `dist/`. ARMv7 uses `-march=armv7-a -mtune=cortex-a17 -mfpu=neon-vfpv4 -mfloat-abi=hard`. AArch64 uses `-march=armv8-a -mtune=cortex-a55`. Both use `-O3`, static GCC and C++ runtimes, and the SDK export map. Native and ARMv7 benchmark logs go under `build/`.

The default graphite candidates are `Resonator-1.0.0-candidate-mpc-armv7.zip` and `Resonator-1.0.0-candidate-mpc-aarch64.zip`. Each includes the instrument folder, `INSTALL.txt`, and an optional registration entry. Gen 1 uses `pluginList-arm` and Gen 2 uses `pluginList-arm-64bit`. Both use scripted UI version `0.1.0.0`.

## Audition files

Run `make renders` for the [factory WAVs and head comparison](docs/renders/README.md). Run `make ui` for the first three [panel drafts](docs/ui-drafts/README.md) or `make toybox` for the wooden studies. The [design](docs/DESIGN.md) covers the modelling choices. The [candidate report](docs/REPORT.md) covers the benchmark and checks.

MIT licensed. See [LICENSE](LICENSE) and [NOTICE](NOTICE.md).

☕ If this saves you time, you can [buy me a coffee](https://paypal.me/johnnybarter1).
