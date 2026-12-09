# Resonator

A physical-modelling toy box for MPC. Strike, pluck or bow a body and bend the ring with FM.

![Resonator's graphite Play panel](screenshots/resonator.png)

Built by Stampman3000, Resonator has six body models, eight voices with up to 16 modes each, and 20 factory patches.

## Play

- Use **Body**, **Decay**, **Damping** and **Material** to set the ring. Use the **Exciter** row to set the strike and move **Position** to find different overtones. **TRIM** has velocity-to-hardness and drive.
- With **Membrane** selected, turn **Head** for the original **Open** drumhead, pitched **Kettle**, punchier **Twin** or short **Dry** head. Twin adds a velocity-sensitive pitch knock to struck notes. Find **Head** on **TRIM** in graphite, below the body keys in Toybox, and in the **Ring** row in Painted Lid.
- **FM Target** selects a two-operator strike burst or frequency modulation of the upper modes. Use **FM Ratio** and **FM Amount** to hear how the strike or the ring changes. **Size** shifts tuning by up to an octave. Larger sizes lower the pitch.
- In Screen Q-Link mode the four encoders on the MPC One step through the page's groups. In Program Q-Link mode the first bank covers Decay, Hardness, Position and FM Amount. The Force has a separate eight-knob mapping.

## Install

For **1.1.1**, choose the zip for your MPC and follow its `INSTALL.md`. To install manually on MPC OS 3.10.1 or later, turn on **Enable Enhancements** and **External Plugin Support** in **Preferences → Enhancements**. Find `Stampman3000 - VST - Resonator` under `portable/` in the zip and copy it into `VST2 Plugins` at the root of your drive. Open Resonator as an external instrument. [Resonator 1.1.1](https://github.com/stampman3000-jpg/mpc-resonator/releases/tag/v1.1.1)

- **Gen1** uses `Resonator-1.1.1-mpc-armv7.zip`.
- **Gen2** uses `Resonator-1.1.1-mpc-aarch64.zip`.

The 1.1.0 downloads are folder-only archives for manual installation. [Resonator catalogue page](https://open-mpc.github.io/p/resonator.html) · [Resonator 1.1.0](https://github.com/stampman3000-jpg/mpc-resonator/releases/tag/v1.1.0)

## Expansion packs

1. Put `.json` banks in `MPC Documents/Resonator Banks/` at the root of the drive that holds `VST2 Plugins`. This folder survives plugin updates. Resonator also scans `Content/banks/` and `banks/` inside its plugin folder.
2. Open a fresh Resonator instance after installing or editing a bank. Expansion presets appear after the 20 factory patches in the MPC preset picker. Category labels use the form `Cat: Name`, shortened to fit.
3. A bank can contain a `presets` array or a `candidates` array, with an optional shared `base`. Individual JSON presets also work. Use Resonator's parameter IDs and plain values in each `params` object, such as milliseconds for `decay` and percent for `level`. [Example bank](tests/fixtures/banks/tiny.json) · [Parameter IDs](dsp/Parameters.h)

The MPC Sounds browser can show stale or missing preset names and may load the factory preset in that slot. Load expansion presets from Resonator's own preset list instead.

Load individual `.xpl` presets through the MPC Sounds browser. Resonator gives a loaded state 500 ms before accepting another program selection, so the browser's follow-up message preserves the saved sound.

## Compatibility

Resonator 1.1.0 was tested on a Gen1 **MPC One running MPC OS 3.10.1** on 9 December 2026. The 1.1.1 installer release was rebuilt to report its version, and both ARM renders match 1.1.0 bit for bit. The 1.0.0 release was tested on an MPC One running MPC OS 3.10.1.12. [Test record](tested.json) · [1.0.0 hardware notes](https://github.com/stampman3000-jpg/mpc-resonator/releases/tag/v1.0.0)

## Local build

The engine needs a C++17 compiler and Make. The plugin also uses the official Akai MPC Plugin Builder SDK. The candidate was checked with SDK commit `c2a720c87dd68cec2d95fe0382099f9b279c3707`. Artwork uses Python 3.9+, Pillow, and Titillium Web from a sibling `open-mpc` checkout. Set `OPEN_MPC` or `FONT_DIR` for another location. [Akai SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) · [Open MPC](https://github.com/open-mpc/mpc-vst-plugins)

```sh
make test
make renders
export MPC_SDK=/path/to/mpc-plugin-builder-sdk
make test-plugin
make ui
bash tools/build_all.sh
bash tools/build_all.sh --release
```

`make toybox` renders the three wooden studies and the playable Toybox skin. `SKIN=toybox bash tools/build_all.sh` packages that skin in the two `-toybox-candidate-` archives. The [art sources and prompts](docs/ui-drafts/toybox-assets/README.md) list the local image inputs.

`make painted-lid` renders the brown-wood Painted Lid panel and its skin bindings. `SKIN=painted-lid bash tools/build_all.sh` packages it in the `-painted-lid-candidate-` archives.

`build_all.sh` uses local Docker images `arm32v7/gcc:11-bullseye`, `arm64v8/gcc:12-bookworm` and `python:3.11-slim`. It runs the engine, VST2 ABI and SDK host simulator tests on both targets, validates the staged instrument, and writes one archive per architecture to `dist/`. ARMv7 uses `-march=armv7-a -mtune=cortex-a17 -mfpu=neon-vfpv4 -mfloat-abi=hard`. AArch64 uses `-march=armv8-a -mtune=cortex-a55`. Both use `-O3`, static GCC and C++ runtimes, and the SDK export map. Native and ARMv7 benchmark logs go under `build/`.

The default graphite candidates carry `-candidate-` in their filenames and include `INSTALL.txt` and an optional registration entry. Gen1 uses `pluginList-arm` and Gen2 uses `pluginList-arm-64bit`. Use `--release` for the Open MPC installer archives or `--deploy` for folder-only test archives. Both options default to Painted Lid and use the local Open MPC checkout. All packages use scripted UI version `0.1.0.0`.

## Audition files

Run `make renders` for the [factory WAVs and head comparison](docs/renders/README.md). Run `make ui` for the first three [panel drafts](docs/ui-drafts/README.md) or `make toybox` for the wooden studies. The [design](docs/DESIGN.md) covers the modelling choices. The [candidate report](docs/REPORT.md) covers the benchmark and checks.

## Credits

Stampman3000 wrote the modelling engine, MPC instrument and factory patches. The official Akai SDK provides the plugin host adapter, and the art notes credit the wood textures and typefaces. [MIT licence](LICENSE) · [Attribution](NOTICE.md)

If Resonator gives you a sound worth keeping, you can [buy me a coffee](https://paypal.me/johnnybarter1).

## More from Stampman3000

- **Instruments** — [Twenty](https://github.com/stampman3000-jpg/twenty) ([catalogue](https://open-mpc.github.io/p/twenty.html)), [Phase](https://github.com/stampman3000-jpg/phase) ([catalogue](https://open-mpc.github.io/p/phase.html)), [OP3000](https://github.com/stampman3000-jpg/op3000) ([catalogue](https://open-mpc.github.io/p/op3000.html)), [Sidboy](https://github.com/stampman3000-jpg/sidboy) ([catalogue](https://open-mpc.github.io/p/sidboy.html))
- **Effects and recording** — [Twenty FX](https://github.com/stampman3000-jpg/twenty) ([catalogue](https://open-mpc.github.io/p/twenty-fx.html)), [Voxman](https://github.com/stampman3000-jpg/voxman) ([catalogue](https://open-mpc.github.io/p/voxman.html)), [Voxboy](https://github.com/stampman3000-jpg/voxman) ([catalogue](https://open-mpc.github.io/p/voxboy.html)), [Tributary](https://github.com/stampman3000-jpg/mpc-tributary) ([catalogue](https://open-mpc.github.io/p/tributary.html)), [Stream](https://github.com/stampman3000-jpg/mpc-stream) ([catalogue](https://open-mpc.github.io/p/stream.html)), [Recorder](https://github.com/stampman3000-jpg/mpc-recorder) ([catalogue](https://open-mpc.github.io/p/recorder.html))
- **Sequencing and clips** — [TrackBoy](https://github.com/stampman3000-jpg/trackboy) ([catalogue](https://open-mpc.github.io/p/trackboy.html)), [Groover](https://github.com/stampman3000-jpg/groover) ([catalogue](https://open-mpc.github.io/p/groover.html)), [MPC Clip Bridge](https://github.com/stampman3000-jpg/mpc-clip-bridge) ([catalogue](https://open-mpc.github.io/p/clip-bridge.html))
