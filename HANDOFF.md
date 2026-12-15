# HANDOFF – GELENKBUSFAHRER

## Stand (11.12.2026)
- Neuer Synth nach Vorbild des Vermona PERfourMER MKII (vier Mono-Synths), Grundlage: Manual (vom Nutzer als PDF), Reviews (Sound on Sound 4/2012, greatsynthesizers, RA, Thomann-Bewertungen), 13 Thomann-Fotos. Manual und Fotos liegen NICHT im Repo (Urheberrecht), nur im Chat-Arbeitsordner.
- Engine `dsp/Engine.cpp`: 4 Kanäle (VCO mit BLEP/BLAMP und Hard Sync, 24-dB-Ladder mit Resonanz-Lautheitsausgleich und Hot Noise, ADSR, Gate-Env, LFO mit Sync/Phase/Clock-Teilern, VCA), FM-/Sync-Kette 1→2→3→4, Playmodes M1/M2/D1/D2/P1/P2 nach MIDI-Kanal-Gruppen, TRIG mit 12 Sequenzen, MPE, VCM (`swtd_vcm.h`), Drift, FINISH (`Finish.h` aus HOLYMOLY), Ausgangsschutz. Vier Mono-Zusatzausgänge Ch 1–4.
- Tests `tests/engine_tests.cpp`: alle grün (Stimmung, Sync, Release, Presets, Zufallspatches ≤ −3 dBFS, hängende Noten, Poly 1, CC 74, Einzelausgänge, TRIG, Leerlauf-Kosten).
- GUI `src/PluginEditor.cpp`: Panel 1748×1276 (seit GUI-Runde 3) nach Fotos – schwarzer Pulverlack (Theme 7), Elfenbein-/Khaki-Sternknöpfe (`rvart::starKnob` in `src/ui/Render.cpp`, drehen sich als Ganzes, beim Drehen leichtes Rendern), Chrom-Schiebeschalter, Buchsen, Amber-LEDs, EDIT-Seite (Edit 1–8 + MIDI-Kanal je Strip, Clock, Bend, Hot Noise, VCM, FINISH, MPE), Programmfenster, PHONE, ?, Section Zoom (Strips + Programmierteil). Bild: `docs/panel.png`.
- Presets: Init + SIG Round Table (Poly), SIG Four Winds (Pad), SIG Stammtisch Bass (Bass).
- Manual-Eintrag für die Homepage: `docs/manual-entry.py` (noch nicht veröffentlicht).

## GUI-Runde 2 (11.12.2026, 23 Uhr)
- Dunkle Nacht-Version (Tischlampe) probiert, von Tom verworfen: stattdessen ruhige Farben, die im dunklen Studio nicht blenden (Knöpfe gealtertes, vergrautes Elfenbein, Khaki dunkler, Schrift/Rahmen weiches Grau, Amber gedämpft). Der Nachtcode steht noch (`nightLook = false`).
- Kippschalter neu nach Toms Fotos: `rvart::chromeLever` rendert den Hebel in 3D (Schaft verjüngt, Rille unter der Kappe, flache Kappe, Chrom mit Lampe, weicher Schatten, Teil im Schlitz verschwindet im Dunkeln).

## GUI-Runde 3 (11.12.2026, Mitternacht)
- Mehr Gebrauchsspuren: Staubkörner mit Licht/Schatten überall (am Rand dichter), Fusseln/Härchen, Staub am Fuß jedes Reglers und ab und zu ein Härchen auf der Kappe (dreht mit), etwas mehr Fingerspuren und Haarkratzer (`rvart::wear`, `knobDust` in `src/ui/Render.cpp`).
- Layout neu, weil Skalen Linien/Tabs berührten: Panel breiter und höher, Spalten gleichmäßig verteilt, VOLUME im Strip jetzt Khaki-Größe (DK), keine Punkte mehr an den Skalen (die langen Striche markieren Anfang/Mitte/Ende), FRQ/PWM und VCO/VCF neben den offenen Skalenenden (`endNames`).
- Layout-Prüfung: `GELENKBUSFAHRER_LAYCHECK=1 GelenkbusfahrerShot shot.png 1` misst jede Skala, Beschriftung, jeden Tab und jede Linie gegeneinander und muss „LAYOUT: 0 problems“ melden. Vor jedem Zeigen laufen lassen.

## Offen
- PR mit Label `hold`: erst nach Freigabe durch Tom („raus") mergen. Davor Label `mac` setzen, wenn Windows/Linux grün sind.
- Beim Release: Homepage-Karte (Synths, ~200–255 Zeichen, „in the spirit of the Vermona PERfourMER MKII"), Manual-Seite aus `docs/manual-entry.py`, Discord-Post erst nach komplettem Release.
- Wünsche von Tom zur Optik/zum Klang nach dem ersten Test einarbeiten.

## Nächster Schritt
- Toms Rückmeldung zum Windows-Testbuild (Artefakt des PR-Builds) abwarten.
