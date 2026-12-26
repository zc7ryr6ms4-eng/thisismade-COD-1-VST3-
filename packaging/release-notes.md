**thisismade COD-1** - Diode Bridge Limiter / Compressor für Linux (VST3, CLAP) und macOS (VST3, Audio Unit, CLAP), im CDP-2-Design.

![thisismade COD-1](https://raw.githubusercontent.com/zc7ryr6ms4-eng/thisismade-COD-1-VST3-/main/screenshot.png)

**Neu in 1.1.0:** das Plugin gibt es für **macOS** (Apple Silicon und Intel) als `.dmg` und `.pkg` und zusätzlich als **CLAP**. Klang, Oberfläche und Regler sind unverändert.

### Installation macOS (Apple Silicon und Intel)
1. `thisismade-COD-1-*-macOS.dmg` herunterladen, öffnen und den Installer darin starten, oder direkt `thisismade-COD-1-*-macOS.pkg` laden. Beide installieren dasselbe.
2. Der Installer ist nicht von Apple notarisiert. Blockiert macOS ihn: **Systemeinstellungen → Datenschutz & Sicherheit → „Dennoch öffnen“**.
3. In der DAW die Plug-ins neu scannen.

Installiert VST3, Audio Unit und CLAP nach `/Library/Audio/Plug-Ins`.

### Installation Ubuntu 24.04 oder neuer
1. `thisismade-cod-1_*_amd64.deb` unten herunterladen.
2. Im Terminal: `sudo apt install ./thisismade-cod-1_*_amd64.deb`
   (oder Doppelklick auf die Datei → „Installieren“).
3. In der DAW die Plug-ins neu scannen. Das Plugin heißt **thisismade COD-1** (Dynamics).

Installiert nach `/usr/lib/vst3/thisismade COD-1.vst3` und `/usr/lib/clap/thisismade COD-1.clap`. Entfernen mit `sudo apt remove thisismade-cod-1`.
Falls du vorher die alte `thisismade.vst3` nach `~/.vst3` kopiert hast, diese löschen, damit das Plugin nicht doppelt erscheint.

### Linux ohne Installer
VST3: `thisismade-COD-1-linux-x86_64-vst3.zip` herunterladen, entpacken und den Ordner `thisismade COD-1.vst3` nach `~/.vst3/` kopieren:
```bash
mkdir -p ~/.vst3 && cp -r "thisismade COD-1.vst3" ~/.vst3/
```
CLAP: `thisismade-COD-1-linux-x86_64-clap.zip` herunterladen, entpacken und die Datei `thisismade COD-1.clap` nach `~/.clap/` kopieren:
```bash
mkdir -p ~/.clap && cp "thisismade COD-1.clap" ~/.clap/
```
