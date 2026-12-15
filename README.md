# GELENKBUSFAHRER

A free quad analog synthesizer plugin in the spirit of the Vermona PERfourMER MKII: four complete monophonic synths
side by side - each its own VCO, 24 dB ladder filter, envelope, LFO and VCA - played alone, stacked in unison, one
after another, as two-oscillator duos or as a four-voice poly where every voice is a different synth. Strips 2-4 sync
to and are frequency-modulated by the strip above.

Download: https://swtdr34mz-afk.github.io

- Windows: VST3, CLAP
- Mac: VST3, AU, CLAP, Standalone (installer)
- Linux: VST3, LV2, CLAP, Standalone

Unofficial and independent - not affiliated with VERMONA / HDB electronic. PERfourMER is their product.

Build: `cmake -S . -B build && cmake --build build` (JUCE 8 comes from GitHub). Engine tests:
`cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`.
