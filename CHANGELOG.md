# Changelog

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
