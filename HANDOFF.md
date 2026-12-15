# HANDOFF - GELENKBUSFAHRER

## Stand (15.12.2026)
- Engine fertig (dsp/): VCO Pulse/Saw/Sub (1 Okt, 2 Okt, 2 Okt Puls)/Noise, Drive, 24-dB-Filter, ENV 1 + ENV 2,
  VCA ENV 1 / ENV 2 / GATE / DRONE, LFO 6 Wellen + Delay + Clock-Sync, Portamento OFF/ON/AUTO, Arp (5 Modi, 1-3 Okt),
  64-Step-Sequencer (REC/REST/TIE/CLEAR, Transponieren per Taste). Tests: tests/engine_tests.cpp, alle gruen.
- 3 SIGNATURE-Presets (Lead, Bass, Sequenz) in dsp/Presets.cpp.
- GUI neu im Stil des Vorbilds (Fader mit gruenem Fenster, Schiebeschalter mit orangem Streifen, schwarze Knoepfe,
  weisse Step-Tasten, OLED); KEYS klappt eine transparente 32-Tasten-Klaviatur aus (BEND, MOD, OCT -/+, HOLD).
- Entwurfs-PR #1 (Branch first-version, Label hold).

## Engine nach dem Manual (15.12.)
- Quelle: Manual V0.9 (vom Nutzer hochgeladen). Umgesetzt: Mixer mit TRI, VCA ENV2/GATE/CYCLE/DRONE, ENV-Menue (MERGE, RETRIG, VEL),
  LFO TRI/SQR/RND/NOISE (+SAW/SINE), AUDIO RATE, LFO RETRIG ON/OFF/FREE, Glide bis 5 s, Arp DWN/D&U/U&D/UP/RND.
- Eigenes: VOICES MONO / POLY 6 / UNISON 6 (Arp/Seq einstimmig), DRIVE statt EXT IN, LFO DELAY.
- Noch nicht: Song Mode, Trigger Edit fuers Arp, Step-Velocity, MPE fuer POLY.

## Offen
- Toms Urteil zum Look, Feinschliff nach Baustandard 2a (Abnutzung je Fader, Staub, Licht).
- TipsText.h / ManualText.h sind noch von DOPPELKOPF: Manual-Eintrag schreiben, tips.py laufen lassen.
- Homepage-Karte, Windows-Testversion an Tom, Release (Notiz mit [major]).
- Bild-Werkzeug: GELENKBUSFAHRER_NOCLICK=1 GELENKBUSFAHRER_VIEW=1 GelenkbusfahrerShot out.png 1 <programm>

## Naechster Schritt
Toms Rueckmeldung zum Panel einarbeiten.
