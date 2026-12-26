# thisismade COD-1 · VST3, AU und CLAP für Linux und macOS

Stereo **Diode-Bridge Limiter / Kompressor** nach dem Vorbild des 33609, für Linux (VST3, CLAP) und macOS (VST3, Audio Unit, CLAP), im Design des thisismade CDP-2.

![thisismade COD-1](screenshot.png)

## Installieren auf macOS (Apple Silicon und Intel)
1. `thisismade-COD-1-*-macOS.dmg` unter [**Releases**](../../releases) herunterladen, öffnen und den Installer darin starten, oder direkt `thisismade-COD-1-*-macOS.pkg` laden. Beide installieren dasselbe.
2. Der Installer ist nicht von Apple notarisiert. Blockiert macOS ihn: **Systemeinstellungen → Datenschutz & Sicherheit → „Dennoch öffnen“**.
3. In der DAW die Plug-ins neu scannen.

Installiert VST3, Audio Unit und CLAP nach `/Library/Audio/Plug-Ins`.

## Installieren auf Linux

Unter [**Releases**](../../releases) die Datei `thisismade-cod-1_<version>_amd64.deb` herunterladen, dann:

```bash
sudo apt install ./thisismade-cod-1_1.1.0_amd64.deb
```

Oder Doppelklick auf die `.deb` und „Installieren“.

Das Paket installiert `/usr/lib/vst3/thisismade COD-1.vst3` und `/usr/lib/clap/thisismade COD-1.clap`.

Ohne Installer: `thisismade-COD-1-linux-x86_64-vst3.zip` aus dem Release entpacken und den Ordner `thisismade COD-1.vst3` nach `~/.vst3/` kopieren; für CLAP `thisismade-COD-1-linux-x86_64-clap.zip` entpacken und die Datei `thisismade COD-1.clap` nach `~/.clap/` kopieren.
Danach in der DAW die Plug-ins neu scannen; es heißt **thisismade COD-1** (Kategorie Dynamics).

- **REAPER:** Options → Preferences → Plug-ins → VST bzw. CLAP → *Re-scan*. `/usr/lib/vst3` und `/usr/lib/clap` sind standardmäßig in der Liste.
- Läuft auch in Bitwig, Ardour, Carla und anderen Linux-Hosts mit VST3 oder CLAP.
- Voraussetzung: 64-bit, Ubuntu 24.04 oder neuer (glibc 2.38+).
- Entfernen: `sudo apt remove thisismade-cod-1`
- Hattest du vorher die alte `thisismade.vst3` in `~/.vst3/`, diese löschen, sonst erscheint das Plugin doppelt.

## Regler (pro Kanal A / B)

| Bereich | Regler | Stellungen |
|---|---|---|
| Kanal | bypass | Dynamik komplett umgehen |
| Limiter | limit in | an / aus |
| | THRESHOLD dBu | +4 … +15 (1-dB-Schritte) |
| | RECOVERY ms | 50, 100, 200, 800, a1 (100 ms / 2 s), a2 (50 ms / 5 s) |
| | slow attack | schnell 2 ms / langsam 4 ms |
| Kompressor | compress in | an / aus |
| | THRESHOLD dBu | −20 … +10 (2-dB-Schritte) |
| | RATIO | 1.5:1, 2:1, 3:1, 4:1, 6:1 |
| | RECOVERY ms | 100, 400, 800, 1500, a1, a2 |
| | slow attack | schnell 3 ms / langsam 6 ms (langsam: zusätzlich 100-Hz-Hochpass im Sidechain) |
| | GAIN dB | 0 … 20 (2-dB-Schritte), vor dem Limiter |
| Global | stereo link | gemeinsamer Sidechain; Kanal A steuert beide Kanäle |
| | auto gain | Ausgangslautstärke folgt der Eingangslautstärke (±24 dB) |
| | 0 dBFS = | Kalibrierung +14 … +24 dBu (Standard +18 dBu) |

**Meter:** Zeigerinstrument für die Pegelreduktion pro Kanal (0–20 dB), mit LIMIT-Anzeige.

## Signalweg

```
in → Eingangsübertrager → Feedback-Diode-Bridge-Kompressor → Make-up Gain
   → Limiter → Ausgangsübertrager → [Auto-Gain-Trim] → out     (2x Oversampling)
```

Gemessen gegen die veröffentlichten Daten des 33609 (`tests/dsp_test.cpp`, Ergebnisse in `tests/dsp_test_results.txt`):
Ratios 1.50 / 2.00 / 3.03 / 4.01 / 6.03, Limiter 0.10 dB Änderung bei 10 → 20 dBu, Klirrfaktor in allen Modi innerhalb der Spezifikation.

> Unabhängige Emulation, nicht mit AMS Neve verbunden oder von AMS Neve unterstützt. „33609“ beschreibt nur das Vorbild.

## Selbst bauen

```bash
sudo apt install build-essential cmake git libasound2-dev libx11-dev libxinerama-dev libxext-dev \
  libxrandr-dev libxcursor-dev libxcomposite-dev libxrender-dev libfreetype6-dev libfontconfig1-dev
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Thisismade_VST3 Thisismade_CLAP --parallel
packaging/build-deb.sh "build/Thisismade_artefacts/Release/VST3/thisismade COD-1.vst3" 1.1.0
```

macOS (Xcode und CMake nötig), ergibt `.pkg` und `.dmg` in `dist/`:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target Thisismade_VST3 Thisismade_AU Thisismade_CLAP --parallel
packaging/build-macos.sh 1.1.0
```

Jeder Push auf `main` baut und prüft beide Systeme mit GitHub Actions. Ein Release entsteht über *Actions → Run workflow* mit Versionsnummer oder über ein Tag `v*`.

## Lizenzen

- Gebaut mit [JUCE](https://juce.com). JUCE wird unter AGPLv3 oder einer JUCE-Lizenz verwendet.
- CLAP über die [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions) (MIT).
- Schrift **Inter**: SIL Open Font License 1.1, siehe `Resources/fonts/Inter-LICENSE.txt`.
