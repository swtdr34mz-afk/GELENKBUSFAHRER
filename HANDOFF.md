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
- Eigenes: VOICES MONO /  /  (Arp/Seq einstimmig), DRIVE statt EXT IN, LFO DELAY.
- Noch nicht: Song Mode, Trigger Edit fuers Arp, Step-Velocity, MPE fuer POLY.

## Offen
- swtdr34mz' Urteil zum Look, Feinschliff nach Baustandard 2a (Abnutzung je Fader, Staub, Licht).
- TipsText.h / ManualText.h kommen aus dem Manual-Eintrag (tools/manuals/content.py der Homepage, Kopie in docs/manual-entry.py).
- Homepage-Karte, Windows-Testversion an swtdr34mz, Release (Notiz mit [major]).
- Bild-Werkzeug: GELENKBUSFAHRER_NOCLICK=1 GELENKBUSFAHRER_VIEW=1 GelenkbusfahrerShot out.png 1 <programm>

## Naechster Schritt
swtdr34mz' Rueckmeldung zum Panel einarbeiten.


## Stand 15.12.2026, 14:45
- Fertig: Arp TRIGGER EDIT, Velocity pro Step, TUNNEL (Mercury-artiger Hall, Rechtsklick TIME/TONE/SHIMMER), STOP-Knopf (Furz-Modus, P_FART), nur noch MONO (POLY/UNISON entfernt), Tooltips/Manual-Text aus dem Manual.
- Hüllkurven: Minimum Attack 0,5 ms, Decay/Release 2 ms, RC-Kurven; Test 13 prüft den 303-tauglichen kurzen Decay.
- Homepage-PR #152 (Karte + Manual) mit `hold`: erst nach dem ersten Release mergen.
- PR #1: Labels `hold` + `mac`. Für den Release: `hold` entfernen, PR auf ready (CHANGES hat [major] → 1.0.0).
- Altlast: leerer Release/Tag v0.0.0 aus dem Bootstrap (stört den Ablauf nicht, kann gelöscht werden).
