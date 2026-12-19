# dvd.bliss 0.14.1

## SEQ (neu in 0.14)

Ein Step-Sequencer mit drei Spuren, die gehaltene Tasten spielen. Jede Spur hat ihre eigene Länge (1-16 Steps), dadurch laufen sie gegeneinander (Polymeter).

- NOTE: Step an oder Pause, Transpose -12..+12 pro Step.
- VEL: Velocity pro Step für Akzente.
- MOD: Wert pro Step, bewegt CUTOFF, RES, DRIVE, LEVEL oder PAN (MOD TO + DEPTH).
- RATE 1/32 bis 1/4, GATE für die Notenlänge. Läuft zum Host-Tempo, sonst zum BPM des Plugins.
- Gilt für die ganze Combi. Spuren werden mit dem Patch gespeichert.


## COMBI (neu in 0.13)

Bis zu vier Patches spielen zusammen, wie bei einer Workstation-Combi.

- Part 1 ist der Patch, den du gerade bearbeitest. Parts 2-4 spielen je einen ROM-Patch (Bank + Nummer).
- Jeder Part hat LEVEL, KEY LO/HI (Split), VEL LO/HI (Velocity-Switch) und TRANS (+-24 Halbtöne).
- Die COMBI-Seite zeigt alle Zonen über der ganzen Tastatur. Werte-Boxen hoch oder runter ziehen, Doppelklick setzt zurück.
- Combi-Einstellungen werden mit dem Patch gespeichert. Bank 3 COMBI ist neu gebrannt: Layer (Pad/Strings), Bass-Split, Velocity-Glocken über Pad-Teppich, Layer plus Split.
- FX-Rack, ERA und AGE gelten für die ganze Combi.


## Geräte-Oberfläche (neu in 0.12)

Das Plugin öffnet jetzt als Gerät im Pixel-Look (640 x 410 Pixel, doppelt skaliert, Standard 1280 x 820, frei skalierbar im Seitenverhältnis).

- Kopf: ROM-Anzeige mit Bank und Nummer, `<` `>` zum Blättern, BURN, ERA 82/91/98 mit LOCK, Seiten VOICE/MOD/FX/LAB, Chord-Mini (Klick öffnet die Chord-Seite).
- Bankzeile: die zehn ROM-Banken direkt anklickbar.
- VOICE: ENGINE (VA/SUPER/WAVE/TINE/REED mit je vier Reglern + DRIFT), MIX, VOICES (8 Voice Cards, POLY/MONO/ARP, AGE, CONTOUR), FILTER (11 Kerne), AMP.
- Mod-Leiste: acht Quellen. Den Griff unter einer Quelle auf einen Regler ziehen legt eine Route an. Klick auf einen Regler zeigt, was ihn bewegt (Tiefe ziehen, entfernen, + ADD).
- MOD: alle 10 Routen, LFOs und ENV 3. FX: Space, Ensemble, Disc Delay, Hall, Sparkle, Arp. CHORD: Chord Lane optional, standardmäßig aus.
- LAB: die bisherige Oberfläche mit allen Detailseiten (Sweep, Rack 24, Pads).
- Schriften: Inter und JetBrains Mono (SIL Open Font License, Lizenzen in `Resources/fonts/`).

## Engines und FX-Rack (neu in 0.11)

Statt des DCO-Paars kann jede Stimme eine von vier neuen **Engines** spielen. Danach laufen wie gewohnt Mixer, Filter und Hüllkurve. Jede Engine hat vier Regler:

| Engine | Regler | Klang |
| --- | --- | --- |
| VA | (DCO-Paar wie bisher) | Klassischer Analog-Synth, Rack 24 |
| SUPER | DETUNE, MIX, SUB, SPREAD | Sieben verstimmte Sägezähne, Sub-Rechteck, Stereo-Breite pro Stimme |
| WAVE | POS, ENV, BITS, SCAN | Acht ROM-Wellen (Sinus bis Digital), abklingender Positions-Sweep, Bittiefe, LFO-Scan |
| TINE | BARK, BELL, DECAY, PICKUP | E-Piano: FM-Bark beim Anschlag, Tine-Glocke, natürliches Abklingen (hohe Töne kürzer), Pickup-Asymmetrie |
| REED | GROWL, BRIGHT, DECAY, BUZZ | Reed-Piano: Anschlag-Growl, zweite Harmonische, Abklingen, harter Reed-Buzz |

Das **FX-Rack** liegt hinter den bisherigen Effekten, in fester Reihenfolge: **DRIVE** (Band-Wärme), **ENSEMBLE** (dreiphasiger String-Chorus), **DELAY** (Ping-Pong im Songtempo, 1/16 bis 1/2), **REVERB** (Hall mit acht Leitungen). Steht ein Anteil auf 0, ist die Einheit aus, alte Patches klingen also gleich.

Das ROM ist mit den Engines und dem Rack neu gebrannt. Jede Bank startet mit handgebauten Seeds, zum Beispiel KEYS 000 **Deep Tines**, 001 **Suitcase Night** (Tremolo und Autopan), 003 **Basement Reed**, ROM 000 **Vowel Rom**, STRINGS 000 **Super Strings**, TRANCE 000 **Euphoria Lead**, BASS 001 **Super Sub Bass**. Engines und Rack bekommen ihre Regler mit der Geräte-Oberfläche im nächsten Schritt; bis dahin erreichst du sie über die ROM-Patches und die Host-Automation.

## ROM, ERA und AGE (seit 0.10)

dvd.bliss arbeitet jetzt wie ein 90er-Rackmodul mit einem **ROM aus 10 Bänken mit je 100 Patches**. Die Bänke 0–8 sind ab Werk gefüllt (900 Patches), Bank 9 gehört dir.

| Bank | Inhalt |
| --- | --- |
| 0 KEYS | Orgeln, Reeds, Tines und Mallets mit schnellem Anschlag |
| 1 ROM | Glas, Vokale, Comb- und FM-artige Flächen |
| 2 PADS | Langsame, breite Flächen |
| 3 COMBI | Akkord-Stacks, bis COMBI mit vier Parts kommt |
| 4 STRINGS | Ensembles und Oktavflächen |
| 5 TRANCE | Arps, Gates und Leads |
| 6 BELLS | Glocken, Comb- und Phaser-Mallets |
| 7 BASS | Mono-Bässe |
| 8 STABS | Kurze Akkord- und Brass-Hits |
| 9 USER | Deine gebrannten Patches |

Oben im Kopf wählst du die Bank, mit **<** und **>** blätterst du durch die Patches. **BURN** speichert den aktuellen Klang in die User-Bank (freier Platz oder der gerade geladene User-Platz). Die User-Bank liegt als Textdatei im Benutzerordner (`DVD/dvd.bliss/user-bank.txt`) und ist in jeder Instanz verfügbar. Ein leerer User-Platz lädt Init Synth.

**ERA** gehört zum Patch und färbt die ganze Stimme nach der Engine:

| ERA | Board | Klang |
| --- | --- | --- |
| 82 | Analog | Mehr Bauteil-Streuung und Drift, sanfte Sättigung, weiche Höhen |
| 91 | Hybrid-ROM | 12 Bit bei 32 kHz mit dem typischen Aliasing, mittlere Streuung |
| 98 | Workstation | Sauber, etwas heller und breiter, kaum Streuung |

**LOCK** hält die ERA fest, wenn du Patches wechselst.

**AGE** ist ein globaler Regler: Er gehört zur Instanz und wird von keinem Patch verändert. Jede der 16 Stimmen hat eine feste **Voice Card** mit eigenen Toleranzen für Stimmung (bis ±12 Cent), Cutoff (±8 %), Hüllkurvenzeiten (±12 %), Panorama und Drift. AGE bestimmt, wie stark diese Toleranzen wirken: bei 0 klingen alle Stimmen gleich, bei 30 % (Standard) leicht verschieden, bei 100 % wie ein altes Gerät. Ab 60 % kommen leises Netzbrummen und Rauschen dazu, nur solange etwas klingt. Weil die Stimmen der Reihe nach vergeben werden, klingt jeder Anschlag ein wenig anders.

Hinweis: Mit AGE 30 % und ERA 82 klingen alte Projekte minimal anders als in 0.9. Für den alten Klang AGE auf 0 stellen.

### Patch Burner

Das Werks-ROM wird mit `Tools/Burner.cpp` erzeugt: Aus den handgebauten Seeds jeder Bank entstehen Varianten innerhalb der Bankregeln (z. B. PADS langsamer Attack, BASS dunkler Cutoff). Jede Variante wird gerendert und verworfen, wenn sie clippt, still ist oder zu ähnlich zu einem schon gebrannten Patch klingt (spektraler Fingerabdruck). Neu brennen:

```
cmake -S . -B build -DBLISS_BUILD_BURNER=ON
cmake --build build --target bliss_burner
./build/bliss_burner Resources/rom.dat
```

Das ROM wird neu gebrannt, sobald die neuen Engines (TINE, REED, WAVE, SUPER) dazukommen.


## Start playing

A fresh instance opens on **Synth** with **Init Synth**. MIDI is played directly, the filter starts in Low-pass 24 dB, and the oscillator pair, amp ADSR, cutoff and resonance are available immediately. **Chord Off/On** independently enables A–D chord expansion. **Voicing** uses the same display to edit a pattern, see pitch motion and choose a map. Selecting a factory preset recalls its authored mode while keeping the current editor tab. **Sweep** and **Matrix** open the deeper modulation tools. **Open Extras** unfolds Read, Depth, Print, play modes, hit pads and Sparkle. The filter remains reachable from every view.



Blissfinder ist ein polyphones Rack-Instrument für langsame Pads, House-Stabs und nahe Akkordwechsel. Der Startpatch **Late Rack** spielt A–A–A–B. Über C wechselt im vierten Takt nur B♭ zu A. Gleichzeitig zieht der Filter auf und **Auto Read** hält einen Teil des vorigen Akkords fest.

## Expression Matrix

**MOD MATRIX** öffnet zehn frei belegbare Routen pro Stimme. Jede Route hat eine Quelle, ein Ziel und eine bipolare Tiefe. Mehrere Routen auf dasselbe Ziel werden addiert und begrenzt. **Enable** schaltet die Matrix für einen Hörvergleich aus und an. Die Markierung neben jedem aktiven Ziel zeigt den Beitrag der Route für die zuletzt ausgelöste gehaltene Stimme.

Die zwei zusätzlichen LFOs haben eigene Raten in Hz und die Wellenformen Sinus, Dreieck, Rechteck, Sägezahn und Sample & Hold. Sie starten pro Stimme bei Note-on. **Env 3** hat eigenes Attack, Decay, Sustain und Release. Die Tracking-Kurve hat fünf verschiebbare Punkte und übersetzt Tastenlage, Velocity, Modwheel, Pressure oder einen der beiden LFOs in einen bipolaren Wert. Bei Tastenlage entspricht die Kurve MIDI 24–96. MIDI CC1 steuert Modwheel. Pressure nimmt Channel Pressure oder Poly Aftertouch für die klingende Stimme entgegen.

| Ab | Patch | Spielweise |
| --- | --- | --- |
| 0:00 | Touch Alloy | Gleiche Noten weich und hart anschlagen, um die Velocity-Kurve im Ringmodulator zu hören. |
| 0:05 | Paper Bloom | Akkord halten. Env 3 zieht Rauschen langsam über die PWM-Fläche. |
| 0:10 | Torque Lane | Kurzer Mono-Bass mit Sample & Hold auf der Tonhöhe des zweiten DCO. |
| 0:15 | Prism Steps | Pendel-Arp mit verschieden schnellen Bewegungen im Panorama und Filter. |
| 0:20 | Comb Cartography | Tastenlage bewegt die Comb-Tonhöhe. Env 3 fährt Feedback hoch. |
| 0:25 | Velvet Phase | Poly-Brass mit Aftertouch auf Cutoff und zwei unabhängig laufenden LFOs. |
| 0:30 | Radio Hand | Modwheel fährt die gezeichnete Tracking-Kurve für Filter und Rauschanteil entlang. |
| 0:35 | Little Thunder | Anschlagstärke verändert die Textur des Mallet-Patches. |

In der Hörprobe wechselt jeder Abschnitt von niedriger zu hoher Velocity. Später kommen MIDI-Modwheel und Channel Pressure hinzu. **Matrix / Expression** enthält alle acht Patches. Die Routen, Steuerwerte und die Tracking-Kurve werden im Projekt gespeichert.

## Matrix-Bank und Hit Pads

Die Matrix-Bank enthält 18 eigene Patches in fünf Gruppen: **Arps, Mono, Textures, Keys & Brass und Pads**. Der Synth hat zusätzlich pro Stimme gefiltertes Rauschen und eine Ringmodulations-Mischung zwischen den beiden Oszillatoren. Diese Quellen speisen den jeweils gewählten Filter.

Der **Play Mode** lässt zwischen polyphonem Spiel, Mono mit Priorität für die zuletzt gehaltene Note, Arp Up, Down und Pendulum wählen. Rate, Gate und Oktavumfang stehen in der Play-Leiste. **Chord Lane Off** arpeggiert die tatsächlich gehaltenen MIDI-Noten. Bei **Chord Lane Clock** spielen die Arp-Presets auch aus einer einzigen gehaltenen Note die Töne des aktuellen Voicings. Die Rate folgt dem Hosttempo oder dem internen BPM-Regler.

Für einen **Hit Pad**-Print einen Klang spielen, ein Pad wählen und **Print Stab** drücken. Die Aufnahme beginnt am letzten Anschlag und enthält bis zu 1,25 Sekunden bis zum nächsten Anschlag oder zum Zeitpunkt des Prints. Wenn der jüngste Anschlag gerade erst begonnen hat, verwendet Print den letzten hörbaren Treffer. **Print FX** bestimmt, ob mit oder ohne Effekte aufgenommen wird. Die vier Pads können per Klick oder per MIDI-Kanal 16 auf den MIDI-Noten 36–39 gespielt werden. **Pads only** schaltet die Synth- und Loop-Ausgabe für einen Hörvergleich stumm. Die Pads werden mit der Plug-in-Instanz gespeichert. **Print** oben nimmt weiterhin die letzte vollständige Vier-Schritt-Runde auf.

Die Hörprobe spielt 18 Patches mit je vier Sekunden. Einstiegspunkte: **0:00 Metro Glass**, **0:16 Low Pressure**, **0:36 Dust Choir**, **0:52 Ring Glass Mallet**, **1:00 Night Ribbon**.

## Dual Sweep

**A / Cutoff** zeichnet den schnellen Filterverlauf. **B / Mod** hat eine eigene Kurve, eigene Wiedergabeformen und dieselbe Auswahl an Zeitquellen. Beide Kurven werden im Display überlagert. Grün gehört zu A, Violett zu B. Nur die gewählte Kurve nimmt Zeichenbewegungen an.

B ist bipolar. Die Mitte steht für den eingestellten Grundwert. **Comb st** verschiebt die Comb-Resonanz in Halbtönen. **To FB** bewegt den Feedback-Anteil in Comb und Phaser. **To Mix** moduliert den Anteil des bearbeiteten Signals. Negative Werte kehren die Bewegungsrichtung je Ziel um. Alle drei Ziele können gleichzeitig laufen. Für einen direkten A/B-Vergleich **Enable B** aus- und wieder einschalten. **Host grid** läuft im Standalone-Modus ab dem ersten Anschlag auf einem internen Raster weiter, auch in Spielpausen.

| Hörprobe | Preset | Zusammenspiel |
| --- | --- | --- |
| 0:00 | Teeth in Orbit | Positive Comb-Stabs mit Tonhöhen-, Feedback- und Mix-Bewegung über vier Takte. |
| 0:08 | Reverse Polarity | Negativer Comb über zwei Takte mit gegensinnigen Bewegungen. |
| 0:16 | Chrome Breathing | Durchgehender Akkord mit frei laufender Phaser-Tiefe und Feedback. |
| 0:24 | Dry Floor | Kurzer House-Stab mit einem wandernden Verhältnis von trockenem Signal und 24-dB-Filter. |

## Sweep Deck

Im Preset-Menü unter **Sweep Deck** liegen acht direkt spielbare Patches. **Pocket Stab** hat ein 92-ms-Gate mit einem sofortigen Filter-Peak. **Silver Teeth** und **Hollow Strike** demonstrieren die beiden Comb-Polaritäten. **Phase Clamp** und **Recoil Relay** zeigen, wie dieselbe Art von gezeichneter Kurve ein Akkordpattern oder ein Filter mit zwei Resonanzen bewegen kann.

**DRAW SWEEP** öffnet die Kurvenanzeige. Direktes Zeichnen aktiviert die Kurve. Der grüne Strich zeigt die umgerechnete Kurve, der orange Marker den Sollwert beim Abspielen. **Load curve** lädt eine von acht editierbaren Formen. Mit **Amount** mischst du die Kurve in die bisherige Sweep-Quelle. **Slew** rundet abrupte Wechsel ab. **Stabs** aktiviert den Gate-Regler. Ein Gate ungleich null legt die maximale Haltedauer jeder frisch ausgelösten Synth-Stimme in Millisekunden fest. Attack und Release bleiben auf der Tone-Seite.

| Sync | Verhalten |
| --- | --- |
| MIDI / ms | Beginnt beim Trigger, läuft einmal über die angegebene Dauer. |
| MIDI / beats | Beginnt beim Trigger, läuft einmal über die gewählte Beat-Division. |
| Chord step | Eine Kurve pro Clock-Schritt. |
| Chord round | Eine Kurve über alle vier Clock-Schritte. |
| Host grid | Wiederholt die Kurve im Raster des Hosts, mit Triolen und punktierter Achtel. |
| Free / Hz | Wiederholt die Kurve mit frei einstellbarer Frequenz. |

MIDI-Sync wird bei Clock-Stabs auch durch jeden neuen Chord-Schritt ausgelöst. Die Wiedergabeformen **Smooth, Linear, Steps, Reverse, Ping Pong** und **Bounce x3** verändern die gezeichnete Kurve. Die 32 Stützwerte und die übrigen Deck-Parameter werden im Host gespeichert.

**Filter Circuit** wählt TPT-Lowpass mit 12 oder 24 dB/Oktave, Bandpass, Highpass, Notch, einen LP/BP/HP-Morph, positive oder negative Feedback-Combs, sechs Allpass-Stufen oder Dual Peaks. **Feedback** formt Comb und Phaser. **Filter Mix** blendet das gefilterte mit dem ursprünglichen Signal. Die VCF-Stufe ist auf schnelle Modulation ausgelegt, als eigene Implementierung auf Grundlage von Aaron Wishnicks *Time-Varying Filters for Musical Applications* und Vadim Zavalishins *The Art of VA Filter Design*. Der Comb folgt Julius O. Smiths Feedback-Delay-Struktur mit interpolierter Delay-Zeit, Dämpfung und Sättigung.

Die Sweep-Hörprobe zeigt die acht Patches in der Reihenfolge des Preset-Menüs. Jeder Patch erhält fünf Sekunden. Kurze Presets erhalten eine MIDI-Phrase. Die Hörprobe ist als Pegelvergleich angeglichen.

## Rack 24

Im Preset-Menü findest du unter **Rack 24** zwölf zusätzliche Patches. Der Modus lässt sich auch für bestehende Sounds zuschalten. Er hat sechs DCO-Paare, die Mischung und Stimmung des zweiten Oszillators, ein resonantes 24-dB-Tiefpassmodell und einen eigenen Filter-Contour. **MOD** öffnet die Routen vom LFO zu Pulsbreite und Filter sowie Contour und Keytracking zum Filter. Die Modulation läuft pro Stimme. Drive, Pulsbreite und Amp-Hüllkurve stehen auf der normalen Tone-Seite.

| Hörprobe | Preset | Richtung |
| --- | --- | --- |
| 0:00 | Soft Relay | Langsame PWM-Strings, Maj9 nach 6/9 |
| 0:05 | Satin Octaves | Breite Sägezahn-Oktaven |
| 0:10 | Glass Blanket | Leise Dreieck-/Puls-Fläche in Quarten |
| 0:15 | Low Brass | Dunkles Poly-Brass mit kurzem Filterimpuls |
| 0:20 | Copper Swell | Brass-Swell mit Quinte im zweiten DCO |
| 0:25 | Basement Answer | Kurzer Moll-Stab mit Antwort in B |
| 0:30 | Club Organ | Knappes Orgel-Voicing mit Suboktave |
| 0:35 | Concrete Pulse | Zwei schmale Pulse als angezerrter House-Stab |
| 0:40 | Last Tram | Trockener Moll-Pad mit fallendem Filter-Contour |
| 0:45 | Vowel Transmission | Weiches Formant-Pad |
| 0:50 | Signal Through Wall | Wanderndes Filterloch und Read-Nachbild |
| 0:55 | Far Receiver | Langsames Ambient-Pad mit Quinte |

Die Hörprobe spielt dasselbe C für jedes Preset. Lange Schritte sind für die Abfolge auf zwei Beats gekürzt und die Einzelausschnitte sind im Pegel angeglichen. Der Rack-Modus ist von DCO-Aufbau und Modulationswegen des Matrix-1000 inspiriert und verwendet eigene DSP-Modelle.

## Spielen

1. **Play C** hält einen C-Akkord. Alternativ spiele eine MIDI-Note oder verwende die Klaviatur. **Clock** spielt die vier Schritte synchron. Bei laufendem Host benutzt die Lane die Viertelposition und das Hosttempo. Bei stehendem Transport beginnt die Lane beim ersten Anschlag mit A, im Tempo des Hosts oder dem internen BPM-Regler. Ein Bar-Slot entspricht vier Vierteln.
2. Klick auf einen Schritt, um seinen Sweep zu bearbeiten. Rechtsklick auf den Buchstaben schaltet A–D durch. Zieh einen Ton im Display nach oben oder unten. Mehrere Schritte mit demselben Buchstaben verwenden dasselbe Voicing. Rechtsklick auf einen Ton schaltet ihn stumm oder setzt ihn wieder ein. Mit **Learn Voicing** übernimmst du bis zu fünf gleichzeitig gehaltene MIDI-Noten. Die tiefste Note wird zum relativen Grundton.
3. **Per Note** schaltet beim nächsten Anschlag weiter. In **Off** spielst du die Synth-Stimmen chromatisch und polyphon per MIDI. **Bass** schaltet die erste Stimme der Chord Lane stumm. **Stabs** setzt bei jedem Schritt einen neuen Anschlag und verkürzt das Gate.
4. **Read** liest beim gehaltenen Klang bis zu drei Teiltöne pro Stimme. **Follow** lässt die analysierten Resonanzen beim Akkordwechsel an ihrer alten Frequenz oder zieht sie zur entsprechenden neuen Stimme. Der Effekt klingt mit **Decay** ab. Der Screen zeigt den Pegel der eingefangenen Resonanzen.
5. Halte den Akkord durch mindestens eine gesamte Vier-Schritt-Runde. Sobald **ROUND READY** leuchtet, übernimmt **Print** diese Runde in den Sample-Speicher. **Print FX** schaltet den Aufnahmeabgriff um. **Loop** läuft phrasensynchron, **Stab** spielt einen kurzen, transponierbaren Ausschnitt und **Layer** blendet das Material mit dem Sweep ein. Ein Klick in die Wellenform wählt einen von vier Stab-Ausschnitten. Eine aufgelöste Runde kann bis zum Ende weiter aufgenommen werden, um Ausklänge mitzunehmen.

## Signalweg

Zwei bandbegrenzte, DCO-artige Wellenformen pro Stimme, modulierte Pulsbreite und leichte Verstimmung laufen in einen nichtlinearen Mixer und einen resonanten Filter. **Texture** mischt eine zusätzliche synthetische Obertonquelle in den Mixer. **Print** und WAV-Import liefern aufgenommenes Material für den zweiten, stereo abspielenden Layer. Der Synth ist eine eigene DSP-Interpretation der Rack-Idee. Bauteilmessungen, vollständige Schaltungsmodelle und ein mitgelieferter PCM-Sample-Katalog stehen für diese Version aus.

Sechsundfünfzig Klangpresets, drei Filterformen und drei Raum-Presets sind eingebaut. Die native Version speichert Parameter und den aktuell gedruckten oder importierten Clip im Host-Projekt. Print übernimmt das letzte vollständige Vier-Schritt-Fenster. Das Limit für Aufnahmen und importierte WAVs beträgt 24 Sekunden. Der Import setzt C3 als Grundton, Print übernimmt den gespielten Grundton.

Die Quellen im Ordner Preview gehören zur HTML-Vorschau mit der ersten Preset-Bank. Die Rack-24-Bank ist in der nativen Ausgabe und der Hörprobe verfügbar.

## Native Builds

CMake ab 3.22 und Git. CMake lädt JUCE 8.0.12 beim ersten Konfigurieren. Mit `-DBLISS_JUCE_DIR=<Pfad>` kann eine lokale JUCE-Kopie verwendet werden.

**Windows** mit Visual Studio 2022 und der Workload „Desktopentwicklung mit C++“ in einem Developer-Terminal.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 3
```

**macOS** mit den Xcode Command Line Tools.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'
cmake --build build --config Release --parallel 3
```

Die Ausgabe liegt unter `build/dvd_bliss_artefacts/Release`. Windows baut VST3 und Standalone. macOS baut VST3, AU und Standalone. Für Ableton den kompletten `dvd.bliss.vst3`-Ordner auf Windows in `C:\Program Files\Common Files\VST3` bzw. auf macOS nach `~/Library/Audio/Plug-Ins/VST3` kopieren. Das mitgelieferte VST3-Paket ist ein Windows-x64-Crossbuild. Der Windows-Binärtyp sowie VST3-Exporte und Modulimporte wurden geprüft. DSP- und Zustandsprüfung liefen unter Linux. Ein Test im Windows-Ableton-Host steht aus.

Der mitgelieferte Workflow **Build dvd.bliss** startet in GitHub Actions manuell und legt die Pakete als Artefakte ab. Das Betriebssystem muss zum jeweiligen Plugin-Paket passen.

Für die DSP-Integrationsprüfung mit `-DBLISS_BUILD_SMOKE=ON` konfigurieren, bauen und `ctest --test-dir build -C Release --output-on-failure` ausführen. Der Test prüft MIDI-Zeitpunkt, Akkordschritte, Read, Print, WAV, Stab und State Recall. Das optionale erste Argument von `bliss_smoke` ist der Pfad für einen 16-Sekunden-Render von Late Rack.

Mit `bliss_smoke --rack-demo rack-24.wav` kannst du die neue Preset-Bank erneut rendern.

Mit `bliss_smoke --sweep-demo sweep-03.wav` kannst du die neue Sweep-Hörprobe erneut rendern.

Die Dual-Sweep-Hörprobe entsteht mit `bliss_smoke --dual-demo dual.wav`.

Die Matrix-Hörprobe entsteht mit `bliss_smoke --matrix-demo matrix.wav`.

Die Expression-Hörprobe entsteht mit `bliss_smoke --response-demo expression.wav`.

## 0.8.0 Sparkle
The Sparkle return reads a short stereo history of the post-filter signal (including a playing WAV layer).
Octave uses two overlapping read heads per side for a +12-semitone lift. Scatter uses a detuned fifth-up return with stereo offsets that respond to sweep position.
Amount is parallel and defaults to zero. Size controls the read window in milliseconds. There is no feedback from Sparkle into its own buffer.
PRINT FX includes the return; a dry print excludes it. The two example sounds are Afterglow and Prism Relay.
