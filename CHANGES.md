# Changes

## Unreleased

## 2.0
- The filter envelope now opens the filter all the way: with CUTOFF closed and the envelope amount at its end it used to stop short of the top. The lower half of the amount knob is as before, the upper half reaches further. Your projects and presets sound as they did. <!-- no-announce -->

## 1.9
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 1.8
- MPE: the slide (CC 74) no longer shuts the filter on controllers that start it at 0 (like the Osmose). New MPE SLIDE menu: UP ONLY (new default), AROUND KNOB (the old way, kept by older projects) or OFF, plus its depth. <!-- no-announce -->

## 1.7
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.6
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.5
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.4
- With LFO CLOCK SYNC on, the LFO RATE shows its note value (1/4, 1/8, 1/16 ...) instead of a number. <!-- no-announce -->

## 1.3
- Fix: knobs and the mouse wheel send the DAW one clean automation move each (no stuck touch, no jagged curve); trackpad scrolling no longer races; the phone remote keeps the order of quick moves. <!-- no-announce -->

## 1.2
- Fix: the window opens again at once - the drawn panel stays ready while the plugin is loaded instead of being drawn anew every time <!-- no-announce -->

## 1.1
- Windows: no longer needs the Visual C++ runtime installed – fixes the plugin not showing up in some DAWs (e.g. Ableton Live on Windows 10). <!-- no-announce -->

## 1.0.8
- Look: the Ko-fi cup has a rim now. <!-- no-announce -->

## 1.0.7
- Sound: VCM key follow - each voice card now also has its own slight tuning scale, spot on at middle C and a few cents sharp or flat towards the ends of the keyboard, like the expo converters of real voice cards. <!-- no-announce -->

## 1.0.6
- No more click when a note stops with PWM up (the pulse's DC is kept out of the VCA, as on the hardware)
- The orange stripe on the slide switches sits level with the position dots
- The VCA switch no longer says VCA twice

## 1.0.5
- Filter: the resonance gives out towards the very top, as an analogue filter's does - no piercing whistle with CUTOFF and RESONANCE all the way up. Self-oscillation below 10 kHz plays as before. <!-- no-announce -->

## 1.0.4
- New: the Mac app has its own icon. <!-- no-announce -->
- Fix: built with JUCE 8.0.15 (window under Wine). <!-- no-announce -->

## 1.0.3
- DRIVE really drives now: a growl before the filter and grit after it, even with the filter nearly shut, without aliasing

## 1.0.2
- Knobs, faders and switches stand out better from the black panel (a little light on their edges)

## 1.0.1
- LFO NOISE: one analog noise source for the mixer and the modulator, as on the classic; the mod wheel takes the noise too
- A Ko-fi button beside the ?
- ARP + HOLD: a chord stays whole after you let go of the keys (it played only the last note)

## 1.0.0
- GELENKBUSFAHRER: a fader monosynth in the classic one-oscillator style - pulse, saw, triangle, a sub locked to the oscillator, noise, drive, a 24 dB OTA filter, two envelopes, VCA ENV 2 / GATE / CYCLE / DRONE, LFO with raw noise and audio rate, glide, a big shimmering TUNNEL reverb, arpeggiator with trigger edit, 64-step sequencer with velocity per step, a fold-out keyboard - and the driver's STOP button

