# Resonator 0.2.0

An MPC instrument and stereo insert by Stampman3000. Six resonant bodies turn mallets, noise, plucks and sustained bow noise into pitched percussion and textures. The instrument has eight voices with up to 16 modes each. The bank includes 20 instrument patches and four insert patches.

## Play

- Use **Body**, **Decay**, **Damping** and **Material** to set the ring. Use the **Exciter** row to set the strike and move **Position** to find different overtones. **TRIM** has velocity-to-hardness and drive.
- With **Membrane** selected, turn **Head** for the original **Open** drumhead, pitched **Kettle**, punchier **Twin** or short **Dry** head. Twin adds a velocity-sensitive pitch knock to struck notes. The Toybox skin puts Head under the six direct-touch body keys. On the graphite skin, Head is on the instrument's **TRIM** tab and the insert's **HEAD** tab.
- **FM Target** selects a two-operator strike burst or frequency modulation of the upper modes. Use **FM Ratio** and **FM Amount** to hear how the strike or the ring changes. **Size** shifts tuning by up to an octave. Larger sizes lower the pitch.
- **Resonator FX** uses the input audio to strike its two banks. Use **Mix** and choose a MIDI note number with **Root Note**, where A4 is 69. **FX Tuning → MIDI** follows the last held note when the host delivers MIDI to the insert. MPC inserts use the Root Note fallback. [SDK host simulator](https://github.com/inmusic-software/mpc-plugin-builder-sdk/blob/main/tools/host-sim/host_sim.cpp#L539)
- In Screen Q-Link mode the four encoders on the MPC One step through the page's rows top to bottom. In Program Q-Link mode the first bank covers Decay, Hardness, Position and FM Amount on the instrument, and Mix, Decay, Position and FM Amount on the insert. The Force has a separate eight-knob mapping.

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

`build_all.sh` uses local Docker images `arm32v7/gcc:11-bullseye`, `arm64v8/gcc:12-bookworm` and `python:3.11-slim`. It runs the engine and VST2 ABI tests on both targets, then validates the combined staging folders and writes one archive per architecture to `dist/`. ARMv7 uses `-march=armv7-a -mtune=cortex-a17 -mfpu=neon-vfpv4 -mfloat-abi=hard`. AArch64 uses `-march=armv8-a -mtune=cortex-a55`. Both use `-O3`, static GCC and C++ runtimes, and the SDK export map. Native and ARMv7 benchmark logs go under `build/`.

The default archive contains both plugin folders. With built ARM binaries and skins, run `python3 tools/package_candidates.py "$MPC_SDK" --skin painted-lid --split` to get one instrument ZIP and one FX ZIP per architecture. Each archive contains `INSTALL.txt` and the optional registration entries for its plugin folders. Gen 1 uses `pluginList-arm` and Gen 2 uses `pluginList-arm-64bit`. All packages use scripted UI version `0.1.0.0`.

## Audition files

Run `make renders` for the [factory WAVs and head comparison](docs/renders/README.md). Run `make ui` for the first three [panel drafts](docs/ui-drafts/README.md) or `make toybox` for the wooden studies. The [design](docs/DESIGN.md) covers the modelling choices. The [prototype report](docs/REPORT.md) covers the benchmark and audition.

MIT licensed. See [LICENSE](LICENSE) and [NOTICE](NOTICE.md).
