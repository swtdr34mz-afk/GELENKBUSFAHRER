# GELENKBUSFAHRER

A free fader monosynth plugin in the spirit of the Donner Essential L1 and the classic one-oscillator synth behind it:
one VCO with saw, pulse, triangle, noise and a locked sub, a squelchy 24 dB filter, two snappy envelopes, a modulator
with raw noise and audio rate, an arpeggiator with trigger edit, a 64-step sequencer with velocity per step, a
shimmering TUNNEL reverb and a fold-out 32-key keyboard. Plus a STOP button you should never press.

Download: https://swtdr34mz-afk.github.io

- Windows: VST3
- Mac: VST3, AU, Standalone (installer)
- Linux: VST3, LV2, Standalone

Unofficial and independent - not affiliated with Donner or Roland. ESSENTIAL L1 and SH-101 are their products.

Build: `cmake -S . -B build && cmake --build build` (JUCE 8 comes from GitHub). Engine tests:
`cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests`.
