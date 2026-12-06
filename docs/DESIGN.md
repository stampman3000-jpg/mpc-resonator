# Resonator design

## Body model

- A modal bank gives each partial its own frequency, decay and coupling to the strike position. A tuned marimba and a uniform free bar have different bending-mode ratios. Bell partials cluster around the prime and include an octave-low hum. Thin plates use two-dimensional bending modes, drumheads use membrane modes, and ideal open and stopped tubes have harmonic and odd-harmonic series respectively. [IRCAM Modalys](https://support.ircam.fr/docs/Modalys/3.3/co/Introduction.html) · [Legge and Petrolito, *Designing idiophones with tuned overtones*](https://www.acoustics.asn.au/journal/2007/2007_35_2_Legge_Petrolito.pdf) · [Rossing, *Acoustics of Eastern and Western Bells*](https://www.jstage.jst.go.jp/article/ast1980/10/5/10_5_241/_article)
- A digital waveguide uses travelling waves and filtered delay loops. Karplus–Strong is an inexpensive plucked-string case. Waveguides work well for strings and bores with nearly harmonic spacing. A hybrid can put that loop behind an impact exciter or couple it to a modal body for bar, plate or bridge resonances. [Smith, *Digital Waveguide Models*](https://ccrma.stanford.edu/~jos/pasp/Digital_Waveguide_Models.html) · [Välimäki et al., *Discrete-time modelling of musical instruments*](https://doi.org/10.1088/0034-4885/69/1/R01)
- Collision routes mallet and noise exciters into configurable resonators. Corpus takes external audio into a resonator and offers MIDI tuning. Resonator adopts that separation with one body per note and an insert that feeds the same model from audio. [Ableton Collision](https://www.ableton.com/en/live-manual/12/live-instrument-reference/#collision) · [Ableton Corpus](https://www.ableton.com/en/live-manual/12/live-audio-effect-reference/#corpus)

Use sixteen damped complex poles per voice for Bar, Bell, Plate, Membrane, Tube, and String. Give each body a distinct modal spectrum and strike-position weighting. Use tunable approximate spectra for the percussion bodies and harmonic families for Tube and String. Keep the root on the MIDI key at neutral Size. Inharmonicity moves the upper partials, Size scales pitch, and Material and Damping set the time and colour of the ring.

## Excitation and FM

Mallet is a short contact pulse with a little impact noise. Stiffness sets contact time and Hardness controls the brightness, with velocity opening up the top end. Noise has a shaped burst, Pluck uses a short impulse, and Bow feeds coloured noise while the note is held. These share a small oscillator and noise source. The Exciter FM target blends in a two-operator strike burst. The Modes target uses a shared phase rotation before and after the upper bank. The difference in phase between samples shifts the poles' instantaneous frequencies while preserving their decay and leaving the root steady.

Polyphony is eight notes, with released tails preferred for stealing and a short fade across the steal. The two-input insert uses the same bank with fixed-note or last-held MIDI tuning and a dry/wet control. Both paths share a one-pole tone filter, drive and stereo pickup.

## CPU and validation

Target sixteen modes × eight voices at 44.1 and 48 kHz, within half a Gen 1 Cortex-A17 core as a hardware audition target. Use single-precision fixed storage, prepare new pole coefficients only when settings or notes change, skip modes near Nyquist, and flush denormals around rendering. Keep the audio callback free of allocation, locks, logging and I/O.

Time full-voice sustained noise and mode FM at both rates on the native host and in ARMv7 Docker. Report the block size and real-time fraction. Emulation provides a reproducible workload and ARM execution check. Confirm the actual CPU margin on MPC hardware during audition. Cover stability, tuning, silence and denormals, voice stealing, repeatability, and both plugin entry points.
