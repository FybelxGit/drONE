#!/usr/bin/env bash
# Builds "drONE-<version>-macOS.pkg" from dist/ (VST3, AU, Standalone, manual).
# Optional signing / notarisation through environment variables (all optional):
#   DEV_ID_APP        "Developer ID Application: Name (TEAMID)"  -> signs bundles with hardened runtime
#   DEV_ID_INSTALLER  "Developer ID Installer: Name (TEAMID)"    -> signs the .pkg
#   APPLE_ID, APPLE_TEAM_ID, APPLE_APP_PASSWORD                 -> notarise + staple
# Without them the bundles get an ad-hoc signature and the pkg stays unsigned (fine for own use).
set -euo pipefail
VERSION="${1:-1.2.0}"
DIST="${2:-dist}"
OUT="${3:-installer-out}"
WORK="$(mktemp -d)"
mkdir -p "$OUT"

sign_bundle () {
  if [ -n "${DEV_ID_APP:-}" ]; then
    codesign --force --deep --timestamp --options runtime -s "$DEV_ID_APP" "$1"
  else
    codesign --force --deep -s - "$1"
  fi
}

# version 1.1 and older installed "drONE.vst3", "drONE FX.component", ... (now "drONE Analog ...", same plug-in IDs):
# the old bundles are removed first, or hosts would list them twice
mkdir -p "$WORK/scripts"
cat > "$WORK/scripts/preinstall" <<'SH'
#!/bin/sh
for n in "drONE" "drONE FX" "drONE Lite" "drONE FX Lite"; do
  rm -rf "/Library/Audio/Plug-Ins/VST3/$n.vst3" "/Library/Audio/Plug-Ins/Components/$n.component" "/Library/Audio/Plug-Ins/CLAP/$n.clap" "/Applications/drONE/$n.app"
done
exit 0
SH
chmod +x "$WORK/scripts/preinstall"

component () {   # id, payload dir, install location
  local id="$1" src="$2" dest="$3"
  pkgbuild --root "$src" --identifier "audio.drone.$id" --version "$VERSION" --install-location "$dest" --scripts "$WORK/scripts" "$WORK/$id.pkg"
}

stage () { mkdir -p "$WORK/root/$1"; cp -R "$2" "$WORK/root/$1/"; sign_bundle "$WORK/root/$1/$(basename "$2")"; }

# all three series (Analog, Ink, Mythic), each as drONE, drONE FX, drONE Lite and drONE FX Lite
for f in "$DIST"/VST3/*.vst3;           do stage vst3 "$f"; done
for f in "$DIST"/AU/*.component;        do stage au "$f"; done
for f in "$DIST"/CLAP/*.clap;           do [ -e "$f" ] && stage clap "$f"; done
for f in "$DIST"/Standalone/*.app;      do [ -e "$f" ] && stage app "$f"; done
mkdir -p "$WORK/root/doc"; [ -f "$DIST/drONE Handbuch.pdf" ] && cp "$DIST/drONE Handbuch.pdf" "$WORK/root/doc/"

component vst3 "$WORK/root/vst3" "/Library/Audio/Plug-Ins/VST3"
component au   "$WORK/root/au"   "/Library/Audio/Plug-Ins/Components"
[ -d "$WORK/root/clap" ] && component clap "$WORK/root/clap" "/Library/Audio/Plug-Ins/CLAP"
[ -d "$WORK/root/app" ] && component app "$WORK/root/app" "/Applications/drONE"
component doc  "$WORK/root/doc"  "/Applications/drONE"

cat > "$WORK/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>drONE $VERSION</title>
  <options customize="always" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <choices-outline>
    <line choice="vst3"/><line choice="au"/><line choice="clap"/><line choice="app"/><line choice="doc"/>
  </choices-outline>
  <choice id="vst3" title="VST3 plug-ins" description="Analog, Ink and Mythic series: drONE, drONE FX and both Lite versions as VST3"><pkg-ref id="audio.drone.vst3"/></choice>
  <choice id="au"   title="Audio Units"   description="All twelve plug-ins for Logic Pro, GarageBand, MainStage, ..."><pkg-ref id="audio.drone.au"/></choice>
  <choice id="clap" title="CLAP plug-ins" description="All twelve plug-ins for Bitwig, Reaper, ..."><pkg-ref id="audio.drone.clap"/></choice>
  <choice id="app"  title="Standalone apps"><pkg-ref id="audio.drone.app"/></choice>
  <choice id="doc"  title="Manual (PDF)"><pkg-ref id="audio.drone.doc"/></choice>
  <pkg-ref id="audio.drone.vst3">vst3.pkg</pkg-ref>
  <pkg-ref id="audio.drone.au">au.pkg</pkg-ref>
  <pkg-ref id="audio.drone.clap">clap.pkg</pkg-ref>
  <pkg-ref id="audio.drone.app">app.pkg</pkg-ref>
  <pkg-ref id="audio.drone.doc">doc.pkg</pkg-ref>
</installer-gui-script>
XML
[ -f "$WORK/clap.pkg" ] || sed -i '' -e '/drone.clap/d' -e 's#<line choice="clap"/>##' "$WORK/distribution.xml"
[ -f "$WORK/app.pkg" ] || sed -i '' -e '/drone.app/d' -e 's#<line choice="app"/>##' "$WORK/distribution.xml"

PKG="$OUT/drONE-$VERSION-macOS.pkg"
if [ -n "${DEV_ID_INSTALLER:-}" ]; then
  productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" --sign "$DEV_ID_INSTALLER" "$PKG"
else
  productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" "$PKG"
fi

if [ -n "${APPLE_ID:-}" ] && [ -n "${APPLE_TEAM_ID:-}" ] && [ -n "${APPLE_APP_PASSWORD:-}" ] && [ -n "${DEV_ID_INSTALLER:-}" ]; then
  xcrun notarytool submit "$PKG" --apple-id "$APPLE_ID" --team-id "$APPLE_TEAM_ID" --password "$APPLE_APP_PASSWORD" --wait
  xcrun stapler staple "$PKG"
fi
echo "built $PKG"
