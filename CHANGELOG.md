# Changelog

## 1.2.0 (unreleased)

- Raise instrument output by 3 dB and round the loudest peaks with a stereo-linked soft limiter at −1 dBFS. Verify the level change against 1.1.1 and check that edited 1.1.1 project chunks still recall their exact settings.
- Build Resonator FX as a separate stereo insert with bounded gain matching to the dry input and short fades on preset or tuning changes. Retain the RsnF identity and December build’s four programs and saved parameter layout.
- Port Resonator to Akai MPC Plugin Builder SDK 1.2 (`"sdk-version": "1.2"`), building standalone ARMv7 (`file32`), AArch64 (`file64`), and unsigned desktop `macOS-arm64` / `macOS-intel64` libraries in one complete plugin folder.
- Add desktop `GUI-Popout.json` (grouped with Local tabs in a single root) and `GUI-ProgramEdit.json` layouts via `tools/desktop.py`.
- Add the round 64 × 64 `trackedit.png` Track Edit icon alongside the 270 × 110 `soundsmode.png` Sounds tile in `Plugin Skins/browser_images/`.
- Clean up touch skins for SDK 1.2 readability (22 px+ labels, 48 × 48+ controls, plain `TUI.json` and `Q-Links.json`, matching strip frames).
- Restore the 8by1 Q-Link variant, keep pack names when converting a legacy banks root, and include the Mac bundles in both Open MPC installer archives.
- Replace built-in `addProgram` registration and runtime JSON bank scanning with a Factory `.xpl` bank (`001-Factory-Glass Bloom.xpl` to `020-Factory-Tension Cloud.xpl`) and an offline JSON-to-`.xpl` converter (`tools/xpl.py`) that numbers converted packs from `100` after Factory. Preserves the Glass Bloom startup sound, 1.0.0 parameter/chunk compatibility, and the 500 ms post-chunk guard.
- `tools/bank_to_xpl` writes one JSON bank as `NNN-Pack-Preset.xpl` files in `Presets/`, numbered after Factory. `MPC Documents/Resonator Banks` is not read. A catalogue upgrade replaces Factory `.xpl` files and keeps other presets in that folder.

## 1.1.1

- Packaging fix: 1.1.0 zips were missing the Open MPC installer, so the catalogue couldn't install them. No sound or code changes.

## 1.1.0

- Load JSON expansion presets after the 20 factory programs, with category labels in the MPC preset picker.
- Protect loaded Sounds presets and saved state from the browser's immediate program selection.
- Reduce ARM instruction counts by caching parameter conversions and shared pole calculations, simplifying bounded phase lookups, and clearing settled silent blocks directly. The float output matches 1.0.0 in local ARM comparisons.
- Provide separate Gen1 and Gen2 zips with the Painted Lid skin and Sounds-tab tile.
- The MPC Sounds browser can show stale or missing preset names and may load the factory preset in that slot. Load expansion presets from Resonator's own preset list instead.

## 1.0.0

- First Open MPC catalogue release with six resonant bodies, four exciters, two FM targets, polyphony up to eight voices, and 20 factory programs.
