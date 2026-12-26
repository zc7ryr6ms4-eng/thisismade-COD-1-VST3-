#!/usr/bin/env bash
# Baut den macOS-Installer (.pkg) und das Disk-Image (.dmg) aus den fertigen Plugins.
# Vorher: cmake --build build --config Release --target Thisismade_VST3 Thisismade_AU Thisismade_CLAP
# Aufruf: packaging/build-macos.sh [VERSION]
#   -> dist/thisismade-COD-1-VERSION-macOS.pkg und .dmg
# Die Plugins sind ad hoc signiert, aber nicht von Apple notarisiert.
set -euo pipefail

VERSION="${1:-1.1.0}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NAME="thisismade COD-1"
ART="$ROOT/build/Thisismade_artefacts/Release"
DIST="$ROOT/dist"
PKG="$DIST/thisismade-COD-1-${VERSION}-macOS.pkg"
DMG="$DIST/thisismade-COD-1-${VERSION}-macOS.dmg"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$DIST"
rm -f "$PKG" "$DMG"

PLUG="$WORK/root/Library/Audio/Plug-Ins"
mkdir -p "$PLUG/VST3" "$PLUG/Components" "$PLUG/CLAP"
ditto "$ART/VST3/$NAME.vst3"    "$PLUG/VST3/$NAME.vst3"
ditto "$ART/AU/$NAME.component" "$PLUG/Components/$NAME.component"
ditto "$ART/CLAP/$NAME.clap"    "$PLUG/CLAP/$NAME.clap"
for b in "$PLUG/VST3/$NAME.vst3" "$PLUG/Components/$NAME.component" "$PLUG/CLAP/$NAME.clap"; do
    codesign --force --deep --sign - "$b"
    codesign --verify --deep --strict "$b"
done

# Ohne diese Einstellung wuerde der Installer ein anderswo liegendes Plugin gleicher Kennung
# aktualisieren, statt in den Plug-in-Ordner zu installieren.
pkgbuild --analyze --root "$WORK/root" "$WORK/components.plist"
i=0
while /usr/libexec/PlistBuddy -c "Print :$i" "$WORK/components.plist" >/dev/null 2>&1; do
    /usr/libexec/PlistBuddy -c "Delete :$i:BundleIsRelocatable" "$WORK/components.plist" 2>/dev/null || true
    /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$WORK/components.plist"
    i=$((i + 1))
done
pkgbuild --root "$WORK/root" --component-plist "$WORK/components.plist" \
         --identifier de.thisismade.cod1.pkg --version "$VERSION" \
         --install-location / "$WORK/cod1.pkg"

cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="1">
    <title>thisismade COD-1 $VERSION</title>
    <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true"/>
    <choices-outline><line choice="cod1"/></choices-outline>
    <choice id="cod1" title="thisismade COD-1"><pkg-ref id="de.thisismade.cod1.pkg"/></choice>
    <pkg-ref id="de.thisismade.cod1.pkg" version="$VERSION">cod1.pkg</pkg-ref>
</installer-gui-script>
XML
productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" "$PKG"

# Disk-Image: Installer, dazu die Plugins einzeln zum Kopieren
mkdir -p "$WORK/dmg/Plugins einzeln"
cp "$PKG" "$WORK/dmg/$NAME installieren.pkg"
ditto "$PLUG/VST3" "$WORK/dmg/Plugins einzeln"
ditto "$PLUG/Components" "$WORK/dmg/Plugins einzeln"
ditto "$PLUG/CLAP" "$WORK/dmg/Plugins einzeln"
cp "$ROOT/packaging/INSTALL-macos.txt" "$WORK/dmg/Lies mich.txt"
cp "$ROOT/Resources/fonts/Inter-LICENSE.txt" "$WORK/dmg/Inter-LICENSE.txt"
for try in 1 2 3; do   # hdiutil meldet auf Build-Rechnern gelegentlich "Resource busy"
    hdiutil create -volname "$NAME" -srcfolder "$WORK/dmg" -fs HFS+ -format UDZO -ov "$DMG" && break
    [ "$try" = 3 ] && exit 1
    sleep 5
done
hdiutil verify "$DMG"
ls -la "$DIST"
