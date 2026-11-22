**thisismade COD-1** - Diode Bridge Limiter / Compressor als VST3 für Linux, im CDP-2-Design.

### Installation (Ubuntu 24.04 oder neuer)
1. `thisismade-cod-1_*_amd64.deb` unten herunterladen.
2. Im Terminal: `sudo apt install ./thisismade-cod-1_*_amd64.deb`
   (oder Doppelklick auf die Datei → „Installieren“).
3. In der DAW die Plug-ins neu scannen. Das Plugin heißt **thisismade COD-1** (Dynamics).

Installiert nach `/usr/lib/vst3/thisismade COD-1.vst3`. Entfernen mit `sudo apt remove thisismade-cod-1`.
Falls du vorher die alte `thisismade.vst3` nach `~/.vst3` kopiert hast, diese löschen, damit das Plugin nicht doppelt erscheint.

### Ohne Installer: VST3 direkt
`thisismade-COD-1-linux-x86_64-vst3.zip` herunterladen, entpacken und den Ordner `thisismade COD-1.vst3` nach `~/.vst3/` kopieren:
```bash
mkdir -p ~/.vst3 && cp -r "thisismade COD-1.vst3" ~/.vst3/
```
