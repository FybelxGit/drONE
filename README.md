# drONE + drONE FX

![drONE](docs/logo/drONE_logo_dust.svg)

**Drei Looks, ein Klang:** drONE gibt es als **drONE Analog Series** (das Hardware-Panel), **drONE Ink Series** (Tintendruck auf Papier über Moos, mit Tag- und Nacht-Skin) und **drONE Mythic Series** (Nebelwald hinter Milchglas mit leuchtendem Siegel). Jede Serie hat alle vier Plugins (drONE, drONE FX, drONE Lite, drONE FX Lite) mit denselben Funktionen und Presets; man installiert die Looks, die man mag.

![drONE Ink Series](docs/shots/drONE_Ink_Series_preview.jpg)

**Freie, quelloffene Ambient-Drone-Plugins (VST3 / AU / CLAP / Standalone) für Windows, macOS und Linux.**
Kostenlos, ohne Konto und ohne Internetverbindung. Lizenz: [AGPL-3.0](LICENSE).

*Free and open-source ambient drone instrument and effect (VST3 / AU / CLAP / standalone). AGPL-3.0, no account, no online features.*

## Download und Installation

1. Unter [**Releases**](../../releases/latest) die Datei für dein System herunterladen:
   - **Windows:** `drONE-…-Windows-Setup.exe` ausführen und durchklicken (die Looks lassen sich einzeln abwählen). Die Plugins landen als VST3 in `C:\Program Files\Common Files\VST3` und als CLAP in `C:\Program Files\Common Files\CLAP`, diese Ordner findet jede DAW von selbst. Ohne Installer: `drONE-…-Windows-Portable.zip` (Anleitung liegt bei).
   - **macOS:** `drONE-…-macOS.pkg` öffnen (VST3, Audio Unit für Logic Pro und GarageBand, CLAP).
   - **Linux:** `drONE-…-Linux.tar.gz` entpacken und `install.sh` ausführen.
2. DAW öffnen und nach neuen Plugins suchen lassen (siehe [Installation](#installation)).
3. **drONE &lt;Serie&gt;** / **drONE &lt;Serie&gt; Lite** als Instrument, **drONE &lt;Serie&gt; FX** / **… FX Lite** als Effekt laden (z. B. *drONE Ink*, *drONE Mythic FX*). Einsteiger beginnen am besten mit den Lite-Versionen: ein Regler, fertig.

Deinstallieren: Windows *Einstellungen → Apps → drONE*. Eigene Presets in `Dokumente/drONE` bleiben erhalten.

Windows-Releases werden signiert: [Code signing policy](CODE_SIGNING_POLICY.md). drONE sendet keine Daten ins Internet ([Datenschutz](CODE_SIGNING_POLICY.md#privacy-policy)).

Zwei Plugins aus einem Projekt (JUCE 8, C++17):

| Plugin | Typ | Einsatz |
|---|---|---|
| **drONE** | Instrument (VST3i / AU / CLAP / Standalone) | Auf eine Instrumentenspur legen und in der Piano Roll oder per MIDI-Keyboard spielen. 608 Factory-Presets in 13 Kategorien: Pad, Drone, Texture, Keys, Bass, Atmos, Lead, Pluck, Arp, Cinematic, Lo-Fi, Vocal, Experimental |
| **drONE FX** | Effekt (VST3 / AU / CLAP) | Als Insert im Mixer auf jede Spur, jeden Bus oder Return. 406 Factory-Presets in 11 Kategorien: Cloud, Space, Freeze, Character, Spectral, Tape, Echo, Vocal, Guitar, Drums, Cinematic |

![drONE](docs/shots/01_drONE_day.png)
![drONE FX](docs/shots/03_drONE_FX_day.png)
![Skins](docs/shots/Skins_drONE.png)

**Lite-Versionen:** `drONE Lite` (Instrument) und `drONE FX Lite` (Effekt) haben nur einen Regler, **drONE**: RAW → Drone-Atmosphäre. Das Logo zerfällt dabei von links nach rechts zu Staub. Über dem Regler wählt man einen von 16 Drone-Charakteren (auch als Programme im Host).

![drONE Lite](docs/shots/lite_synth_85.png)

Ausführliches Handbuch: [`docs/drONE Handbuch.pdf`](docs/drONE%20Handbuch.pdf)

## Die drei Serien

| Serie | Look | Besonderheit |
|---|---|---|
| **drONE Analog** | Vintage-Hardware: schwarzes Panel, Walnuss, Oszilloskop, Patchkabel | 7 Skins (Classic, Night, Ivory, ...). Hieß bis 1.1 einfach *drONE*; alte Projekte öffnen sich darin. |
| **drONE Ink** | Rorschach-Druck auf Papier, darunter Gras im Glitch-Look (Grasfotos in Blöcken und Schlieren, Linienzeichnung, Hex-Spalten auf weißem bzw. schwarzem Papier); Regler sind Tuschescheiben | Jedes Preset hat seinen eigenen **Abdruck**, berechnet aus dem Klang (Helligkeit = ausgefranste Ränder, Raum = Spritzer, Grain = Größe der Flecken, Harmony = Echo-Konturen, Release = Tropfen) und dem Preset-Namen. Beim Schrauben ist der Druck noch *nass* (weich), Speichern druckt ihn. Die letzten drei Noten hinterlassen kleine gespiegelte Tropfen. Tintenfarbe je Kategorie. Der Druck liegt glänzend und plastisch auf dem Papier. Unter jedem Regler steht sein Wert. Das Dropdown am Preset-Namen zeigt die Kategorien mit den Abdrücken ihrer Presets, die **Library** alle Abdrücke als Raster (A–Z oder **nach Ähnlichkeit** zum aktuellen Klang), rechts das gewählte Preset groß mit seinen Klang-Eigenschaften, Favorit und „export print“ (PNG). Eine Schrift (Inter) für alles. **DAY / NIGHT** unten rechts: schwarze Tinte auf weißem Papier oder helle Tinte auf schwarzem Papier. |
| **drONE Mythic** | Nebelwald hinter Milchglas, Serifenschrift | Das **Siegel** in der Mitte gehört zum Preset: die Flügel öffnen sich mit der Lautstärke, die Spiralen folgen der Helligkeit, die Ranken dem Release; jedes Grain ist ein Glühwürmchen. Glastasten leuchten beim Spielen. |

Die Hintergründe der Ink- und Mythic-Serie werden mit `tools/design/series_assets.py` vorgerendert (`Source/series/assets`, Schriften Inter und Cardo unter SIL OFL 1.1, Gras-Texturen von ambientCG unter CC0). Alles, was sich bewegt, zeichnet das Plugin selbst (`Source/shared/SeriesArt.cpp`).

![drONE Mythic Series](docs/shots/series_mythic_synth.png)

## Neu in 1.2

- **Drei Serien**: drONE Analog (bisher drONE), drONE Ink (Tag/Nacht) und drONE Mythic, je als drONE, drONE FX, drONE Lite und drONE FX Lite. Gleicher Klang, gleiche Presets, eigene Plugin-IDs pro Serie (Analog behält die alten, bestehende Projekte laden weiter).

- **Über 1000 Factory-Presets**: drONE hat jetzt 608, drONE FX 406 Presets in denselben Kategorien. Die neuen sind Variationen und Mischungen der handgebauten Presets jeder Kategorie (`tools/gen_presets.py`), jedes einzeln auf Lautstärke eingemessen und auf NaN/Stille geprüft.
- **Bedienung**: Einklapp-Tasten entfernt, STOP-Taste gegen überlappende Ausklänge (auch in den Lite-Versionen), Preset-Auswahl als Menü nach Kategorien plus eigene Library-Taste, Würfel-Symbol mit Animation, Schloss und Kopier-Taste an jedem Fenster, Logo führt zur Startseite und reagiert auf den Klang, Kabel sitzen genau in den Buchsen, Oszilloskop ohne überlappende Anzeige.
- **CLAP-Format** für alle vier Plugins (Bitwig, Reaper, FL Studio 2024+ und weitere), gebaut mit [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions).
- **Audio Unit** für alle vier Plugins (Logic Pro, GarageBand, MainStage), bei jedem Build mit Apples `auval` geprüft.
- **Presets teilen**: `SAVE` öffnet ein Menü mit *Preset exportieren* (eine `.drone`-Datei zum Verschicken), *Presets importieren* (`.drone`-Dateien oder ein `.zip`-Pack), *Alle eigenen Presets als Pack exportieren* und *Preset-Ordner zeigen*. `.drone`- und `.zip`-Dateien lassen sich auch einfach aufs Plugin ziehen; der Preset-Browser hat dafür die Taste `IMPORT`. Jede Datei weiß, ob sie für drONE oder drONE FX ist, falsche werden übersprungen.
- **Als WAV exportieren** (`SAVE` → *Render drone to WAV*): drONE hält eine Note, eine Quinte, eine Oktave, einen Dreiklang oder die gerade gedrückten Tasten 30 s bis 10 min lang und schreibt das Ergebnis samt Ausklang als 24-Bit-WAV (44,1/48/96 kHz, auf -1 dB normalisiert oder im Originalpegel). drONE FX schickt eine gewählte Audiodatei durch den Effekt und hängt 10 bis 60 s Ausklang an. Das Rendern läuft im Hintergrund mit Fortschrittsanzeige, das Plugin spielt dabei weiter.

## Neu in 1.1

- **Modulation**: 4 LFOs (6 Formen, Tempo-Sync), Random/Drift, 16 Matrix-Plätze. Quellen-Buchse per Drag & Drop auf jeden Regler ziehen; der Regler zeigt einen bernsteinfarbenen Modulationsring.
- **4 Makros** (Bloom, Motion, Dark, Texture), ab Werk vorbelegt, frei umlegbar.
- **Preset-Browser** mit Suche, Kategorien, automatischen Tags, Favoriten und Zufallspreset.
- **Sample-Import**: Audiodatei aufs Fenster ziehen. Instrument: Sample-Oszillator; FX: Capture-Speicher.
- **MIDI Learn** per Rechtsklick auf jeden Regler.
- **Klang**: Raumtypen Hall/Plate/Room/Cathedral mit Ducking, Tape-Echo (sync), Tape/Lo-Fi (Wow, Flutter, Sättigung, Hiss, Crackle, Age) mit VU-Meter, Spectral Freeze, Arpeggiator + Akkord-Modus, Mono/Legato mit Glide, Sidechain-Eingang in drONE FX.
- **Bedienung**: Undo/Redo, A/B-Vergleich, Würfel mit Schloss pro Fenster (gesperrte Fenster bleiben beim Würfeln erhalten), Einstellungen eines Fensters per Kopier-Taste in andere drONE-Instanzen übertragen, Info-Leiste mit Erklärungen.
- **Key Detector** (Seite KEY): erkennt Grundton, Tonleiter und Stimmung (A4 in Hz, Cent zu 440 Hz) der gespielten Melodie und schickt sie per Knopfdruck an die Pitchmap (neuer Regler A4 REF). Beide Plugins analysieren ihren Ausgang, also den Klang mit Verstimmung und Pitch-Effekten, nicht die gedrückten Tasten.
- **Skins**: Classic, Night, Ivory, Navy, Moss, Oxblood, Arctic (pro Plugin gespeichert). drONE FX hat eine eigene Anordnung (Scope links, breite Prozessor-Platte) und startet im Ivory-Skin.
- **Release**: Installer für Windows (Inno Setup), macOS (.pkg, optional signiert und notarisiert) und Linux; Qualitätsstufen Eco/HQ/Ultra mit Oversampling, CPU-Anzeige.

## Design

Vintage-Hardware-Emulation: schwarzes Panel mit cremefarbenem Siebdruck und Walnuss-Seitenteilen im Stil klassischer Analog-Synthesizer, in der Mitte ein beiges 2-Kanal-Speicheroszilloskop (DS-01). Echte Patchkabel verbinden die Scope-Eingänge mit den Panel-Buchsen. Es leuchtet nur, was an echter Hardware leuchtet: LEDs, die 7-Segment-Programmanzeige und die Phosphor-Spuren.

Die Materialien unterscheiden sich vor allem darin, wie sie Licht zurückwerfen (`Source/shared/Surface.h`, `Materials.h`): satiniertes schwarzes Pulverlack-Blech mit weichem Reflex, gebürstetes Alu mit horizontalem Glanzband, lackiertes Walnussholz mit Glanzlinie, glänzende Acryl-Tasten mit Lichtband, Schlagschatten der schwarzen Tasten und der Holzleiste, satinierte Knöpfe mit gedrehter Alu-Kappe und langem Schlagschatten, Glas mit Fensterreflex. Gebrauchsspuren sind bewusst sparsam. Die Texturen werden beim ersten Öffnen einmal berechnet (ca. 0,5 s) und danach wiederverwendet.

- **Oszilloskop**: CH1 (gelb) zeigt das Ausgangssignal, CH2 (cyan) das Spectral Gate als FFT. Die Punkte sind Grains mit Nachleuchten. Die gestrichelten XY-Cursor steuern Textur (X) und Raum (Y), einfach in den Schirm klicken und ziehen.
- **RUN/STOP** = Freeze, **HOLD** = Infinite, **drONE** = Hauptregler.

## Seiten im unteren Bereich

| Seite | Inhalt |
|---|---|
| AMP ENV / FILT ENV | Grafischer Hüllkurven-Editor: Punkte ziehen (Attack-Spitze, Decay/Sustain, Sustain-Ende, Release), den Ring auf der Attack-Kurve hoch/runter ziehen = Kurvenform. Daneben dieselben Werte als Drehregler (Attack, Decay, Sustain, Release, Curve, Velocity bzw. Filter-Amount). |
| FORMANT | Formant Shift, Width (Glättung der Spektralhülle), Vowel-Morph A–E–I–O–U, Vowel-Amount, mit Formant-Anzeige |
| PITCHMAP | Spektrale Tonhöhen-Quantisierung (Phase-Vocoder): Tune-Amount, Key, 18 Skalen (Dur, Moll, Modi, Pentatonik, Blues, Ganzton, Hirajoshi, In Sen, Double Harmonic …), Keep Formants, Freq Shift (±500 Hz), Warp (inharmonische Spreizung). Notenlampen zeigen die Skala, Klick auf eine Lampe setzt die Tonart. |
| SPECTRAL | Spectral Gate mit FFT-Größe 512/1024/2048/4096, Threshold, Depth, Tilt, Motion, Tame, Release, Blur, mit Spektrum-Analyzer und Schwellen-Linie |

Die Latenz ist 0,75 × FFT-Größe und wird bei jedem Wechsel an den Host gemeldet.

## Klangkette

`Quelle → Capture/Freeze → Granular + Harmonizer → Formant + Spectral Gate → Tape-Echo → Shimmer-Raum → Tape/Lo-Fi → Pitchmap → HPF/LPF → Output → Limiter (-1 dBFS)`

Die Pitchmap sitzt bewusst am Ende: Echo-Wow, Raum-Modulation und Tape-Flutter liegen davor, die eingestellte Tonart wird also exakt erreicht. Ganz am Schluss sitzt ein fester Limiter (Look-ahead 1,5 ms): Kein Sample verlässt das Plugin lauter als -1 dBFS, auch nicht bei voll aufgedrehtem OUTPUT oder mit dem Dry-Signal von drONE FX. Die Lampe LIMIT in der Info-Leiste leuchtet, solange er eingreift.

- **drONE**: Fenster 960×798 px mit spielbarer Klaviatur (C2–C7, Anschlagstärke je nach Klickhöhe auf der Taste) und Pitch-/Mod-Wheel. Vom Host gespielte Noten leuchten auf der Klaviatur. 8 Stimmen, 2 morphende Oszillatoren (Sine → Tri → Saw → Square) mit bis zu 7-fachem Unison, Sub, Noise, Analog-Drift, Filter mit Env/LFO, ADSR. Pitchbend ±2 Halbtöne, Mod-Wheel öffnet Filter und Textur, Sustain-Pedal.
- **drONE FX**: Fenster 960×670 px, dieselbe Texturkette für beliebiges Audio, mit latenzkompensiertem Dry/Wet.
- **drONE** (großer Regler im Display): Instrument = roher Synth ↔ Grain-Wolke; FX = Dry ↔ Wet.
- **Display**: In den Glaskreis klicken und ziehen. X = Textur (glatt → körnig), Y = Raum (nah → weit). Bewegt 11 Parameter gleichzeitig.
- **Presets**: Pfeile `< >` blättern, Klick auf den Namen öffnet ein Menü nach Kategorien, die Taste mit dem Buchsymbol die große Library (Suche, Tags, Favoriten). Das Quadrat (**STOP**) schneidet alle Ausklänge sofort ab, der Würfel würfelt einen neuen Klang, ein Klick aufs Logo führt zurück zur Startseite, `SAVE` öffnet das Menü zum Speichern, Exportieren, Importieren und Rendern. Eigene Presets liegen in `Dokumente/drONE/Presets/`, Renderings in `Dokumente/drONE/Renders/`. Die Factory-Presets erscheinen auch in der Programmliste des Hosts.

## Fertige Plugins bauen (ohne lokale Toolchain)

1. Repository auf GitHub anlegen und diesen Ordner hochladen.
2. Unter **Actions** startet der Workflow *Build drONE plugins* automatisch (oder per *Run workflow*).
3. Jede Serie wird pro System auf einem eigenen Runner gebaut und getestet (9 Jobs), danach entsteht pro System ein Installer mit allen drei Serien. Artefakte: **drONE-Windows-installer** (Setup.exe), **drONE-macOS-installer** (.pkg), **drONE-Linux-installer** (.tar.gz) sowie die rohen Plug-ins je Serie (`drONE-<System>-<Serie>`, als .tar).
4. Release: einen Tag `vX.Y.Z` pushen. Der Workflow baut alles, lässt die Windows-Dateien über SignPath signieren (Freigabe im SignPath-Portal) und veröffentlicht die Installer als GitHub-Release. Siehe [docs/RELEASING.md](docs/RELEASING.md).

## Lokal bauen

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release            # holt JUCE 8.0.4 automatisch
cmake --build build --config Release --target drONE_VST3 drONE_FX_VST3 drONE_CLAP drONE_FX_CLAP
cmake --build build --config Release --target drONE_Ink_VST3 drONE_Mythic_FX_VST3   # Ink / Mythic: Ziel-Präfix drONE_Ink, drONE_Mythic
```
Nur eine Serie konfigurieren: `-DDRONE_SERIES_ONLY=Analog` (bzw. `Ink`, `Mythic`).
CLAP holt [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) automatisch (abschalten mit `-DDRONE_CLAP=OFF`). Audio Units entstehen auf macOS mit `drONE_AU` usw.
Windows: Visual Studio 2022 mit „Desktop development with C++“. macOS: Xcode (Universal: `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`).

## Installation

| System | Ordner |
|---|---|
| Windows VST3 | `C:\Program Files\Common Files\VST3\` |
| Windows CLAP | `C:\Program Files\Common Files\CLAP\` |
| macOS VST3 | `/Library/Audio/Plug-Ins/VST3/` |
| macOS AU | `/Library/Audio/Plug-Ins/Components/` |
| macOS CLAP | `/Library/Audio/Plug-Ins/CLAP/` |
| Linux | `~/.vst3/`, `~/.clap/` (mit `install.sh --system`: `/usr/lib/vst3`, `/usr/lib/clap`) |

- **FL Studio**: *Options → Manage plugins → Find installed plugins*, dann drONE als Instrument im Channel Rack, drONE FX im Mixer-Slot.
- **Ableton Live**: *Einstellungen → Plug-Ins → VST3 benutzen*, *Neu scannen*. drONE auf eine MIDI-Spur, drONE FX auf eine Audio-Spur oder einen Return.
- **Logic Pro / GarageBand**: nutzen die Audio Units. drONE unter *AU-Instrumente → drONE Audio*, drONE FX unter *Audio Units → drONE Audio*.
- **Bitwig / Reaper**: finden die CLAP-Versionen automatisch.
- macOS bei unsignierten Builds einmalig: `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/drONE*.vst3`
- **Update von 1.1**: die Installer entfernen die alten Bundles `drONE.vst3`, `drONE FX.vst3`, ... (gleiche Plugin-IDs wie drONE Analog). Von Hand installiert: die alten Ordner selbst löschen.

## Tests

- `drone_preset_tool`: rendert alle Presets offline, prüft auf NaN/Inf und misst die Lautheit (Synth-Presets ≈ -16 dBFS).
- `tools/key_test.cpp`: Key Detector mit synthetischen Melodien (C-Dur 440, a-Moll 432, D-Dorisch 443, G-Mixolydisch 438, e-Moll).
- `tools/feature_test.cpp`, `tools/spectral_test.cpp`: DSP-Tests (Tape, Echo, Raumtypen, Ducking, Freeze, Glide, Sample-Osc, Arp, LFO, Pitchmap).
- `drone_snapshot`: rendert alle Screenshots für das Handbuch; `tools/make_manual.py` baut daraus das PDF.
- `drone_clap_test`: lädt jede `.clap` wie ein Host, spielt eine Note (Instrument) oder einen Testton (Effekt), prüft Pegel, NaN und State Save/Load. Läuft in jedem CI-Build für alle vier Plugins; auf macOS zusätzlich `auval` für alle Audio Units.
- `drone_fileops_test` (`-DDRONE_BUILD_HOST_TEST=ON`): Preset-Export/-Import, Packs, Schutz vor falschem Plugin, WAV-Render (Länge, 24 Bit, Normalisierung, Abbrechen) für Instrument und Effekt; Serien-Namen, eingebettete Grafiken und Schriften, Ink-Abdruck (gespiegelt, pro Preset gleich, zwischen Presets verschieden), Editoren aller acht Ink-/Mythic-Plugins.
- `drone_snapshot` mit `SERIES=1`: Screenshots aller Serien (Instrument, FX, Lite, Library).
- `drone_host_test` (`-DDRONE_BUILD_HOST_TEST=ON`): lädt die fertigen VST3s wie eine DAW. Prüft alle Programme, Sample-Raten von 44,1 bis 96 kHz, Blockgrößen von 64 bis 4096 (auch krumme), zufällige Automation, State Save/Load und den Editor.

## Projektstruktur

```
Source/dsp/       DSP-Kern ohne JUCE (Synth, Granular, STFT-Gate/Formant, FDN-Shimmer, Filter)
Source/shared/    Parameter-Tabelle, Factory-Presets, Preset-Manager, Prozessor, UI
Source/series/    vorgerenderte Hintergründe und Schriften der Ink- und Mythic-Serie
Source/synth/     Einstiegspunkt drONE
Source/fx/        Einstiegspunkt drONE FX
tools/            preset_tool, host_test, snapshot; tools/design: Hintergründe der Ink-/Mythic-Serie
.github/workflows Build für Windows, macOS und Linux
```

## Lizenz und Beiträge

drONE steht unter der [GNU Affero General Public License v3.0](LICENSE). Du darfst es frei nutzen, verändern und weitergeben, auch in kommerziellen Musikproduktionen; Änderungen am Plugin selbst müssen wieder unter derselben Lizenz veröffentlicht werden. Mit drONE erzeugte Musik gehört dir, die Lizenz betrifft nur das Programm.

Verwendete Bibliotheken: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). Fehler und Ideen gerne als Issue.
