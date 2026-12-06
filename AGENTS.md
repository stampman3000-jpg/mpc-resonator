# Resonator

The original DSP and factory programs live in `dsp/`. `plugin/Plugin.cpp` adapts the instrument engine to the official MPC SDK. Keep the `Rsn1` UID, parameter IDs and host index order stable. Use `make test` for the standalone engine and `make test-plugin` for the VST2 entry point.

Keep fixed, lock-free storage on the audio path. Generate graphite with `make ui`, Toybox with `make toybox` or Painted Lid with `make painted-lid`. The SDK `uiversion` stays `0.1.0.0`. Keep build products, raster art and audio examples out of git. `tools/build_all.sh` uses local Docker for both ARM targets and packages the candidates under `dist/`. Set `SKIN=toybox` or `SKIN=painted-lid` to package a wooden skin.

Run local builds and tests freely. Ask Johnny before MPC access, pushes, new or changed remotes, PRs, releases or any publication. Leave other projects untouched.
