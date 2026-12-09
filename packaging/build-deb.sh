#!/usr/bin/env bash
# Build a Debian/Ubuntu package from a built "thisismade COD-1.vst3" bundle.
#   packaging/build-deb.sh "<path/to/thisismade COD-1.vst3>" [version] ["<path/to/thisismade COD-1.clap>"]
# Without the third argument the CLAP is taken from ../CLAP/ next to the VST3 folder (the CMake layout).
# Output: thisismade-cod-1_<version>_amd64.deb in the current directory.
# Installs the plugin to "/usr/lib/vst3/thisismade COD-1.vst3" and
# "/usr/lib/clap/thisismade COD-1.clap" (REAPER, Bitwig, Ardour, Carla and other Linux hosts
# scan these folders).
set -euo pipefail

SRC="$(cd "$1" && pwd)"
VERSION="${2:-1.1.0}"
HERE="$(cd "$(dirname "$0")" && pwd)"
PKG=thisismade-cod-1
NAME="thisismade COD-1"
ARCH=amd64
OUT="$PWD/${PKG}_${VERSION}_${ARCH}.deb"
ROOT="$(mktemp -d)"
trap 'rm -rf "$ROOT"' EXIT
chmod 0755 "$ROOT"
chmod 0755 "$ROOT"

SO="$SRC/Contents/x86_64-linux/$NAME.so"
[[ -f "$SO" ]] || { echo "not a Linux VST3 bundle: $SRC"; exit 1; }
CLAP="${3:-$(dirname "$SRC")/../CLAP/$NAME.clap}"
[[ -f "$CLAP" ]] || { echo "CLAP not found: $CLAP"; exit 1; }

install -d "$ROOT/usr/lib/vst3" "$ROOT/usr/lib/clap" "$ROOT/usr/share/doc/$PKG" "$ROOT/DEBIAN"
cp -R "$SRC" "$ROOT/usr/lib/vst3/"
strip --strip-unneeded "$ROOT/usr/lib/vst3/$NAME.vst3/Contents/x86_64-linux/$NAME.so" || true
cp "$CLAP" "$ROOT/usr/lib/clap/$NAME.clap"
strip --strip-unneeded "$ROOT/usr/lib/clap/$NAME.clap" || true
find "$ROOT/usr" -type d -exec chmod 0755 {} +
find "$ROOT/usr" -type f -exec chmod 0644 {} +
chmod 0755 "$ROOT/usr/lib/vst3/$NAME.vst3/Contents/x86_64-linux/$NAME.so"
chmod 0755 "$ROOT/usr/lib/clap/$NAME.clap"

cp "$HERE/copyright" "$ROOT/usr/share/doc/$PKG/copyright"
cp "$HERE/../Resources/fonts/Inter-LICENSE.txt" "$ROOT/usr/share/doc/$PKG/Inter-LICENSE.txt"
printf '%s (%s) stable; urgency=low\n\n  * Release %s.\n\n -- thisismade <noreply@thisismade.de>  %s\n' \
    "$PKG" "$VERSION" "$VERSION" "$(date -R)" | gzip -9n > "$ROOT/usr/share/doc/$PKG/changelog.gz"

# Lowest glibc symbol version actually required by the binary
GLIBC_MIN=$(objdump -T "$SO" | grep -oE 'GLIBC_[0-9]+\.[0-9]+' | sed 's/GLIBC_//' | sort -V | tail -1)
SIZE_KB=$(du -sk "$ROOT/usr" | cut -f1)

cat > "$ROOT/DEBIAN/control" <<CTRL
Package: $PKG
Version: $VERSION
Section: sound
Priority: optional
Architecture: $ARCH
Maintainer: thisismade <noreply@thisismade.de>
Installed-Size: $SIZE_KB
Depends: libc6 (>= $GLIBC_MIN), libstdc++6, libgcc-s1, libfreetype6, libfontconfig1, libx11-6, libxext6
Homepage: https://thisismade.de
Description: thisismade COD-1 - diode bridge limiter / compressor (VST3, CLAP)
 Stereo compressor/limiter plug-in modelled on the 33609 diode-bridge design:
 stepped controls, feedback compressor (1.5:1 to 6:1), limiter, a1/a2
 program-dependent recovery, stereo link, gain-reduction meters and Auto Gain.
 Installs the VST3 bundle to /usr/lib/vst3 and the CLAP to /usr/lib/clap for
 REAPER, Bitwig, Ardour and other Linux plug-in hosts.
CTRL

cat > "$ROOT/DEBIAN/postinst" <<'POST'
#!/bin/sh
set -e
if [ "$1" = "configure" ]; then
    echo "thisismade COD-1 installed to /usr/lib/vst3 and /usr/lib/clap - rescan plug-ins in your DAW."
    echo "If an older thisismade.vst3 is in ~/.vst3, remove it to avoid a duplicate."
fi
exit 0
POST
chmod 0755 "$ROOT/DEBIAN/postinst"

dpkg-deb --root-owner-group --build "$ROOT" "$OUT"
echo "Package: $OUT"
