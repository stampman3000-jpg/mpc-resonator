# Resonator

The original DSP and factory programs live in `dsp/`. `plugin/Plugin.cpp` adapts the instrument engine to the official MPC SDK. Keep the `Rsn1` UID, 19 parameter IDs and host index order, 20 factory programs, and saved state compatible with 1.0.0. Keep fixed, lock-free storage on the audio path and preserve scripted UI version `0.1.0.0`.

Expansion programs are appended during instance construction. Scan banks off the audio path. Keep paid bank data in the separate preset-pack repository and use made-up fixtures in `tests/fixtures/`. Preserve the Sounds browser's 500 ms post-chunk program guard.

## Build and test

Set `MPC_SDK` to the Akai MPC Plugin Builder SDK checkout. Set `OPEN_MPC` or `FONT_DIR` for the Titillium Web fonts if the sibling Open MPC checkout is elsewhere. Use `make test` for the standalone engine, `make test-plugin` for the VST2 entry point and SDK host sim, and `make renders` for local factory auditions. Generate graphite with `make ui`, Toybox with `make toybox`, or Painted Lid with `make painted-lid`. [Build flags and prerequisites](README.md#local-build)

## Package and release

- `bash tools/build_all.sh` runs the ARMv7 and AArch64 Docker builds and packages local candidates under `dist/`. Use `--release` for the Open MPC installer archives and `--deploy` for folder-only test zips. Both options default to Painted Lid. Set `SKIN` to select a different skin.
- Before packing, verify the selected skin has the current 270 × 110 PNG at `Plugin Skins/browser_images/soundsmode.png`. The renderer uses `tools/woodwork.py` for the tile. Generate and commit a matching tile change if it is missing or stale, then check it in both archives. Keep tile-only fixes out of releases and catalogue PRs.
- For folder-only MPC deploy zips, use the built SDK folders. Keep the plugin folder at the root with only `file32` for Gen1 or `file64` for Gen2. Keep numeric `X.Y.Z` and UID `Rsn1` in `plugin.json`. Exclude `.sh` and `.DS_Store`.
- For catalogue releases, package the staged SDK instrument with Open MPC's `tools/sdk_release.py` for armv7 and aarch64. Run `tools/catalog_check.py --catalog` on both zips. Use `pluginList-arm-64bit` for Gen2 legacy registration. [Open MPC release guide](https://open-mpc.github.io/workflow.html)
- Keep the source and build flags public and tag the exact build commit for an approved release. Keep old archives intact. Ship any fix as a new version.

Use the Stampman3000 commit identity from the global agent rules. Keep build products, generated raster art and audio examples, zips and private details out of git. Ask Johnny before MPC access, pushes, new or changed remotes, tags, PRs, releases or any publication. Leave other projects untouched.
