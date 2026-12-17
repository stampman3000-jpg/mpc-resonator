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

## Mac desktop (advanced)

Use MPC Desktop 3.10.2 or later. Use the plugin folder under `portable/` in either Resonator 1.2.0 catalogue ZIP. Copy the plugin folder into `MPC 3/VST2 Plugins` inside your Documents folder. The Apple silicon binaries have linker-generated ad-hoc signatures. The Intel binaries are unsigned. These builds have no Developer ID or notarization.

If macOS blocks the downloaded plugin, remove quarantine in Terminal for plugins you trust:

```sh
xattr -dr com.apple.quarantine "<your Documents folder>/MPC 3/VST2 Plugins/Stampman3000 - VST - Resonator"
```

Then choose **Tools > Rescan 'External' Plugins** or restart MPC Desktop.

## Expansion packs

Resonator 1.2.0 uses MPC `.xpl` preset files in `Presets/` inside its plugin folder. It does not read `MPC Documents/Resonator Banks`. The 20 factory patches are numbered `001-Factory-...` through `020-Factory-...` so Factory loads first.

An expansion pack is more `.xpl` files in that same folder. The MPC sorts the whole filename, shows the middle field as the folder, and stops its scrollable preset list at any gap in the numbers. Factory uses `001`–`020`, so the first pack starts at `021` with no gap (`021-My Bank-Warm Bass.xpl`). Pass `--start` when stacking another pack after an existing one. Copy the files into `Presets/` beside Factory. A catalogue upgrade replaces only the `.xpl` files that ship in the zip and leaves every other `.xpl` in place. Note: a future release adding factory presets would collide with pack numbers, so new factory presets should be appended at the end or packs renumbered.

```sh
export MPC_SDK=/path/to/mpc-plugin-builder-sdk-1.2
python3 tools/bank_to_xpl "My Bank.json" dist/my-pack --pack "My Bank"
python3 tools/bank_to_xpl "Second Bank.json" dist/my-pack-2 --pack "Second Bank" --start 45
```

`tools/xpl.py convert` still converts a banks root, one pack folder, or one JSON file, numbering straight on from `021` with the pack name as the folder. It reproduces the old loader's defaults, clamping, choice rounding, shared `base`, and `candidates`/`presets` selection rules.

Resonator keeps its 500 ms post-chunk program guard so saved state and Sounds browser loads are preserved if the host sends a follow-up `effSetProgram`.

## Compatibility

Resonator 1.1.0 was tested on a Gen1 **MPC One running MPC OS 3.10.1** on 9 December 2026. The 1.1.1 installer release was rebuilt to report its version, and both ARM renders match 1.1.0 bit for bit. The 1.0.0 release was tested on an MPC One running MPC OS 3.10.1.12. [Test record](tested.json) · [1.0.0 hardware notes](https://github.com/stampman3000-jpg/mpc-resonator/releases/tag/v1.0.0)

## Local build

The engine needs a C++17 compiler and Make. The plugin uses Akai MPC Plugin Builder SDK 1.2 (commit `0e1866d2bb7d7527b4a1bde532aa754516bd0544`). Artwork uses Python 3.9+, Pillow, and Titillium Web from a sibling `open-mpc` checkout. Set `OPEN_MPC` or `FONT_DIR` for another location. [Akai SDK](https://github.com/inmusic-software/mpc-plugin-builder-sdk) · [Open MPC](https://github.com/open-mpc/mpc-vst-plugins)

```sh
make test
make renders
export MPC_SDK=/path/to/mpc-plugin-builder-sdk-1.2
make test-plugin
bash tools/build_all.sh
bash tools/build_all.sh --deploy
bash tools/build_all.sh --release
```

`bash tools/build_all.sh` runs the native engine, VST2 ABI, `host_sim`, Factory XPL, offline converter and Docker ARMv7/AArch64 checks, and builds one complete SDK 1.2 plugin folder at `plugin/Resonator/build/Stampman3000 - VST - Resonator/` containing `file32`, `file64`, unsigned `macOS-arm64` and `macOS-intel64`, shared `Plugin Skins/` (touch + desktop `GUI-Popout.json` / `GUI-ProgramEdit.json` + `browser_images/soundsmode.png` and `trackedit.png`), and the 20 Factory `.xpl` presets in `Presets/`. It defaults to Painted Lid; set `SKIN=graphite` or `SKIN=toybox` for alternate skins.

`--deploy` writes folder-only Gen1 (`file32`) and Gen2 (`file64`) hardware zips to `dist/`. `--release` writes Open MPC installer archives validated with `catalog_check.py --catalog`. Hardware zips drop desktop library keys and bundles and carry only the matching ARM binary and the 20 Factory `.xpl` files. All packages use scripted UI version `0.1.0.0`.

## Resonator FX

Resonator FX is a separate stereo insert in this repository. Its four built-in programs use incoming audio to excite the same body models. The 1.2.0 effect matches the level of the wet/dry mix to the dry input with bounded, stereo-linked gain. Mix at 0% passes the dry signal through. Projects saved with the December 0.2.1 build keep their FX settings and use the new gain matching.

Set `MPC_SDK` as above and run `bash tools/build_fx.sh` to build and check FX for both MPC generations. The script writes separate `Resonator-FX-1.2.0-mpc-*.zip` catalogue-format archives and folder-only `Resonator-FX-1.2.0-Gen1.zip` and `Resonator-FX-1.2.0-Gen2.zip` add-ins under `dist/`. It checks the four factory programs on both ARM architectures.

## Audition files

Run `make renders` for the [factory WAVs and head comparison](docs/renders/README.md). Run `make ui` for the first three [panel drafts](docs/ui-drafts/README.md) or `make toybox` for the wooden studies. The [design](docs/DESIGN.md) covers the modelling choices. The [candidate report](docs/REPORT.md) covers the benchmark and checks.

## Credits

Stampman3000 wrote the modelling engine, MPC instrument and factory patches. The official Akai SDK provides the plugin host adapter, and the art notes credit the wood textures and typefaces. [MIT licence](LICENSE) · [Attribution](NOTICE.md)

If Resonator gives you a sound worth keeping, you can [buy me a coffee](https://paypal.me/johnnybarter1).

## More from Stampman3000

- **Instruments** — [Twenty](https://github.com/stampman3000-jpg/twenty) ([catalogue](https://open-mpc.github.io/p/twenty.html)), [Phase](https://github.com/stampman3000-jpg/phase) ([catalogue](https://open-mpc.github.io/p/phase.html)), [OP3000](https://github.com/stampman3000-jpg/op3000) ([catalogue](https://open-mpc.github.io/p/op3000.html)), [Sidboy](https://github.com/stampman3000-jpg/sidboy) ([catalogue](https://open-mpc.github.io/p/sidboy.html))
- **Effects and recording** — [Twenty FX](https://github.com/stampman3000-jpg/twenty) ([catalogue](https://open-mpc.github.io/p/twenty-fx.html)), [Voxman](https://github.com/stampman3000-jpg/voxman) ([catalogue](https://open-mpc.github.io/p/voxman.html)), [Voxboy](https://github.com/stampman3000-jpg/voxman) ([catalogue](https://open-mpc.github.io/p/voxboy.html)), [Tributary](https://github.com/stampman3000-jpg/mpc-tributary) ([catalogue](https://open-mpc.github.io/p/tributary.html)), [Stream](https://github.com/stampman3000-jpg/mpc-stream) ([catalogue](https://open-mpc.github.io/p/stream.html)), [Recorder](https://github.com/stampman3000-jpg/mpc-recorder) ([catalogue](https://open-mpc.github.io/p/recorder.html))
- **Sequencing and clips** — [TrackBoy](https://github.com/stampman3000-jpg/trackboy) ([catalogue](https://open-mpc.github.io/p/trackboy.html)), [Groover](https://github.com/stampman3000-jpg/groover) ([catalogue](https://open-mpc.github.io/p/groover.html)), [MPC Clip Bridge](https://github.com/stampman3000-jpg/mpc-clip-bridge) ([catalogue](https://open-mpc.github.io/p/clip-bridge.html))
