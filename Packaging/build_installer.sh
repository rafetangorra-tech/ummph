#!/bin/bash
# Builds the macOS installer for Ummph: dist/Ummph-<version>-macOS.pkg
#
# The installer puts these on the Mac it runs on:
#   /Library/Audio/Plug-Ins/Components/Ummph.component   (Audio Unit)
#   /Library/Audio/Plug-Ins/VST3/Ummph.vst3              (VST3)
#   /Library/Audio/Presets/Joe2Pro/Ummph/*.aupreset      (five presets)
#
# Test build, not for sharing (macOS will warn about it):
#   Packaging/build_installer.sh
#
# Release build, signed and notarized. Needs an Apple Developer Program membership,
# its two "Developer ID" certificates in the keychain, and notary credentials stored
# once with:  xcrun notarytool store-credentials ummph-notary
#
#   UMMPH_SIGN_APP="Developer ID Application: NAME (TEAMID)" \
#   UMMPH_SIGN_INSTALLER="Developer ID Installer: NAME (TEAMID)" \
#   UMMPH_NOTARY_PROFILE=ummph-notary \
#   Packaging/build_installer.sh
#
# The preset files in Packaging/presets are written by Tools/make_aupresets.cpp.
# Regenerate and copy them here whenever a preset's values change.

set -euo pipefail
cd "$(dirname "$0")/.."

VERSION=$(sed -n 's/^project(Ummph VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)
[ -n "$VERSION" ] || { echo "Could not read the version from CMakeLists.txt" >&2; exit 1; }

SIGN_APP="${UMMPH_SIGN_APP:-}"
SIGN_INSTALLER="${UMMPH_SIGN_INSTALLER:-}"
NOTARY_PROFILE="${UMMPH_NOTARY_PROFILE:-}"

if { [ -n "$SIGN_APP" ] && [ -z "$SIGN_INSTALLER" ]; } || { [ -z "$SIGN_APP" ] && [ -n "$SIGN_INSTALLER" ]; }; then
    echo "Set both UMMPH_SIGN_APP and UMMPH_SIGN_INSTALLER, or neither." >&2; exit 1
fi
if [ -n "$NOTARY_PROFILE" ] && [ -z "$SIGN_APP" ]; then
    echo "Notarizing needs UMMPH_SIGN_APP and UMMPH_SIGN_INSTALLER as well." >&2; exit 1
fi

PKG_ID=com.joe2pro.ummph.pkg
WORK=build/installer
ROOT=$WORK/root
OUT=dist/Ummph-$VERSION-macOS.pkg

echo "== Building Ummph $VERSION (Release)"
[ -d build ] || cmake -B build -G Xcode > /dev/null
cmake --build build --config Release 2>&1 | grep -E "(error|warning):|BUILD (SUCCEEDED|FAILED)" | grep -v "JUCE/modules" || true

AU=build/Ummph_artefacts/Release/AU/Ummph.component
VST3=build/Ummph_artefacts/Release/VST3/Ummph.vst3
[ -d "$AU" ] && [ -d "$VST3" ] || { echo "The build did not produce the plugins" >&2; exit 1; }
ls Packaging/presets/*.aupreset > /dev/null

echo "== Staging"
rm -rf "$WORK"
mkdir -p "$ROOT/Library/Audio/Plug-Ins/Components" "$ROOT/Library/Audio/Plug-Ins/VST3" \
         "$ROOT/Library/Audio/Presets/Joe2Pro/Ummph" dist
ditto "$AU" "$ROOT/Library/Audio/Plug-Ins/Components/Ummph.component"
ditto "$VST3" "$ROOT/Library/Audio/Plug-Ins/VST3/Ummph.vst3"
cp Packaging/presets/*.aupreset "$ROOT/Library/Audio/Presets/Joe2Pro/Ummph/"
xattr -cr "$ROOT"

for bundle in "$ROOT/Library/Audio/Plug-Ins/Components/Ummph.component" "$ROOT/Library/Audio/Plug-Ins/VST3/Ummph.vst3"; do
    archs=$(lipo -archs "$bundle/Contents/MacOS/Ummph")
    case "$archs" in *arm64*x86_64*|*x86_64*arm64*) ;; *) echo "$bundle is not a universal binary ($archs)" >&2; exit 1;; esac

    if [ -n "$SIGN_APP" ]; then
        codesign --force --options runtime --timestamp --sign "$SIGN_APP" "$bundle"
        codesign --verify --strict "$bundle"
    fi
done

echo "== Packaging"
# Install to the fixed paths above, even if another copy of Ummph is somewhere else on the Mac.
pkgbuild --analyze --root "$ROOT" "$WORK/components.plist" > /dev/null
python3 -I - "$WORK/components.plist" <<'EOF'
import plistlib, sys
path = sys.argv[1]
with open(path, "rb") as f:
    components = plistlib.load(f)
for component in components:
    component["BundleIsRelocatable"] = False
    component["BundleIsVersionChecked"] = False
with open(path, "wb") as f:
    plistlib.dump(components, f)
EOF

pkgbuild --root "$ROOT" --component-plist "$WORK/components.plist" --identifier "$PKG_ID" \
         --version "$VERSION" --install-location / --ownership recommended "$WORK/ummph.pkg" > /dev/null

cat > "$WORK/distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>Ummph by Joe2Pro</title>
    <welcome file="welcome.html" mime-type="text/html"/>
    <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_anywhere="false" enable_currentUserHome="false" enable_localSystem="true"/>
    <volume-check>
        <allowed-os-versions><os-version min="12.0"/></allowed-os-versions>
    </volume-check>
    <choices-outline><line choice="ummph"/></choices-outline>
    <choice id="ummph" title="Ummph" visible="false"><pkg-ref id="$PKG_ID"/></choice>
    <pkg-ref id="$PKG_ID" version="$VERSION" onConclusion="none">ummph.pkg</pkg-ref>
</installer-gui-script>
EOF

rm -f "$OUT"
if [ -n "$SIGN_INSTALLER" ]; then
    productbuild --distribution "$WORK/distribution.xml" --resources Packaging/resources --package-path "$WORK" \
                 --sign "$SIGN_INSTALLER" --timestamp "$OUT" > /dev/null
else
    productbuild --distribution "$WORK/distribution.xml" --resources Packaging/resources --package-path "$WORK" "$OUT" > /dev/null
fi

if [ -n "$NOTARY_PROFILE" ]; then
    echo "== Notarizing (this waits for Apple, usually a few minutes)"
    xcrun notarytool submit "$OUT" --keychain-profile "$NOTARY_PROFILE" --wait
    xcrun stapler staple "$OUT"
    spctl --assess --type install -vv "$OUT"
fi

echo "== Done"
echo "$OUT"
echo "SHA-256: $(shasum -a 256 "$OUT" | cut -d' ' -f1)"
if [ -z "$SIGN_APP" ]; then
    echo "UNSIGNED TEST BUILD. Do not share this file: macOS will warn people about it."
elif [ -z "$NOTARY_PROFILE" ]; then
    echo "Signed but NOT notarized. Do not share this file yet."
else
    echo "Signed and notarized. Ready to share."
fi
