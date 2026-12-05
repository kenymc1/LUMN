#!/usr/bin/env bash
# Builds LUMN-<version>-mac.pkg from a finished Release build.
# Usage: installer/mac/build_pkg.sh <build-dir> <version>
# Optional environment (leave unset for an unsigned test installer):
#   LUMN_APP_SIGN_ID        "Developer ID Application: <Name> (<TEAMID>)"
#   LUMN_INSTALLER_SIGN_ID  "Developer ID Installer: <Name> (<TEAMID>)"
#   LUMN_NOTARY_PROFILE     keychain profile made with `xcrun notarytool store-credentials`
set -euo pipefail

BUILD_DIR="${1:?build dir}"
VERSION="${2:?version}"
ART="$BUILD_DIR/LUMN_artefacts/Release"
IART="$BUILD_DIR/LUMNInstrument_artefacts/Release"
OUT="$BUILD_DIR/installer"
STAGE="$OUT/stage"
ID="com.mceastlandaudio.lumn"

rm -rf "$OUT"; mkdir -p "$STAGE/vst3" "$STAGE/au" "$STAGE/app" "$STAGE/ivst3" "$STAGE/iau" "$OUT/pkgs"

cp -R "$ART/VST3/LUMN.vst3"       "$STAGE/vst3/"
cp -R "$ART/AU/LUMN.component"    "$STAGE/au/"
cp -R "$ART/Standalone/LUMN.app"  "$STAGE/app/"
cp -R "$IART/VST3/LUMN Instrument.vst3"     "$STAGE/ivst3/"
cp -R "$IART/AU/LUMN Instrument.component"  "$STAGE/iau/"
BUNDLES=("$STAGE/vst3/LUMN.vst3" "$STAGE/au/LUMN.component" "$STAGE/app/LUMN.app"
         "$STAGE/ivst3/LUMN Instrument.vst3" "$STAGE/iau/LUMN Instrument.component")

if [[ -n "${LUMN_APP_SIGN_ID:-}" ]]; then
  for b in "${BUNDLES[@]}"; do
    codesign --force --deep --timestamp --options runtime --sign "$LUMN_APP_SIGN_ID" "$b"
    codesign --verify --deep --strict "$b"
  done
else
  # No Developer ID: sign "ad hoc" so Apple Silicon Macs will load the plugin (macOS still asks the user to approve the installer once).
  for b in "${BUNDLES[@]}"; do
    codesign --force --deep --sign - "$b"
  done
fi

pkgbuild --root "$STAGE/vst3" --identifier "$ID.vst3" --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/VST3" "$OUT/pkgs/LUMN-VST3.pkg"
pkgbuild --root "$STAGE/au" --identifier "$ID.au" --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/Components" "$OUT/pkgs/LUMN-AU.pkg"
pkgbuild --root "$STAGE/app" --identifier "$ID.app" --version "$VERSION" \
         --install-location "/Applications" "$OUT/pkgs/LUMN-App.pkg"
pkgbuild --root "$STAGE/ivst3" --identifier "$ID.instrument.vst3" --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/VST3" "$OUT/pkgs/LUMN-Instrument-VST3.pkg"
pkgbuild --root "$STAGE/iau" --identifier "$ID.instrument.au" --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/Components" "$OUT/pkgs/LUMN-Instrument-AU.pkg"

cat > "$OUT/distribution.xml" <<XML
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
  <title>LUMN ${VERSION}</title>
  <organization>com.mceastlandaudio</organization>
  <options customize="allow" require-scripts="false" hostArchitectures="arm64,x86_64"/>
  <os-version min="11.0"/>
  <choices-outline>
    <line choice="vst3"/>
    <line choice="au"/>
    <line choice="app"/>
    <line choice="ivst3"/>
    <line choice="iau"/>
  </choices-outline>
  <choice id="vst3" title="LUMN VST3 (Ableton Live and most DAWs)"><pkg-ref id="$ID.vst3"/></choice>
  <choice id="au"   title="LUMN Audio Unit (Logic, GarageBand)"><pkg-ref id="$ID.au"/></choice>
  <choice id="app"  title="LUMN Standalone app"><pkg-ref id="$ID.app"/></choice>
  <choice id="ivst3" title="LUMN Instrument VST3 (for MIDI tracks)"><pkg-ref id="$ID.instrument.vst3"/></choice>
  <choice id="iau"   title="LUMN Instrument Audio Unit (Logic, GarageBand)"><pkg-ref id="$ID.instrument.au"/></choice>
  <pkg-ref id="$ID.vst3" version="$VERSION">LUMN-VST3.pkg</pkg-ref>
  <pkg-ref id="$ID.au"   version="$VERSION">LUMN-AU.pkg</pkg-ref>
  <pkg-ref id="$ID.app"  version="$VERSION">LUMN-App.pkg</pkg-ref>
  <pkg-ref id="$ID.instrument.vst3" version="$VERSION">LUMN-Instrument-VST3.pkg</pkg-ref>
  <pkg-ref id="$ID.instrument.au"   version="$VERSION">LUMN-Instrument-AU.pkg</pkg-ref>
</installer-gui-script>
XML

PKG="$OUT/LUMN-${VERSION}-mac.pkg"
SIGN_ARGS=()
[[ -n "${LUMN_INSTALLER_SIGN_ID:-}" ]] && SIGN_ARGS=(--sign "$LUMN_INSTALLER_SIGN_ID")
productbuild --distribution "$OUT/distribution.xml" --package-path "$OUT/pkgs" ${SIGN_ARGS[@]+"${SIGN_ARGS[@]}"} "$PKG"

if [[ -n "${LUMN_NOTARY_PROFILE:-}" && -n "${LUMN_INSTALLER_SIGN_ID:-}" ]]; then
  xcrun notarytool submit "$PKG" --keychain-profile "$LUMN_NOTARY_PROFILE" --wait
  xcrun stapler staple "$PKG"
fi

echo "Built $PKG"
