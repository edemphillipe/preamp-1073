#!/bin/bash
# Builds "Ruby 73 Installer.pkg" from the built AU and VST3 bundles.
# Usage: packaging/build_pkg.sh <artefacts dir> <version> <output.pkg>
set -euo pipefail

ART="$1"; VERSION="$2"; OUT="$3"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"

make_component () {   # $1 = bundle path, $2 = id suffix, $3 = install location
    local bundle="$1" id="com.edemaudio.ruby73.$2" loc="$3"
    local root="$WORK/root-$2"
    mkdir -p "$root"
    cp -R "$bundle" "$root/"
    # never let Installer "relocate" the plug-in to an old copy somewhere else
    cat > "$WORK/$2.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<array>
    <dict>
        <key>BundleHasStrictIdentifier</key><true/>
        <key>BundleIsRelocatable</key><false/>
        <key>BundleIsVersionChecked</key><false/>
        <key>BundleOverwriteAction</key><string>upgrade</string>
        <key>RootRelativeBundlePath</key><string>$(basename "$bundle")</string>
    </dict>
</array>
</plist>
PLIST
    pkgbuild --root "$root" --component-plist "$WORK/$2.plist" \
             --identifier "$id" --version "$VERSION" \
             --install-location "$loc" --scripts "$HERE/scripts" \
             "$WORK/$2.pkg"
}

make_component "$ART/AU/Ruby 73.component" au   "/Library/Audio/Plug-Ins/Components"
make_component "$ART/VST3/Ruby 73.vst3"    vst3 "/Library/Audio/Plug-Ins/VST3"

sed "s/@VERSION@/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"
mkdir -p "$WORK/resources"
cp "$HERE/welcome.html" "$HERE/conclusion.html" "$WORK/resources/"

productbuild --distribution "$WORK/distribution.xml" --package-path "$WORK" \
             --resources "$WORK/resources" "$OUT"
echo "Built $OUT"
