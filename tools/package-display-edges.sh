#!/bin/bash
# SPDX-License-Identifier: MIT
# Package a local, ad-hoc signed development build. No distribution credentials.
set -euo pipefail
build=${1:?Provide the CMake build directory}
out=${2:?Provide a new destination directory}
mkdir "$out"
ditto "$build/bin/Deskflow.app" "$out/Deskflow.app"
resource="$out/Deskflow.app/Contents/Resources"
cp LICENSE "$resource/LICENSE"
cp LICENSES/LicenseRef-OpenSSL-Exception.txt "$resource/LICENSE_EXCEPTION"
ditto LICENSES "$resource/LICENSES"
mkdir -p "$resource/docs"
cp docs/DisplayEdges.md "$resource/docs/"
cp "$build"/docs/*.md "$resource/docs/"
cd "$out"
app=Deskflow.app
info=$app/Contents/Info.plist
plutil -replace CFBundleIdentifier -string com.github.albert7519.deskflowedges "$info"
plutil -insert CFBundleDisplayName -string "Deskflow Edges" "$info"
plutil -replace CFBundleShortVersionString -string "0.2.0" "$info"
plutil -replace CFBundleName -string "Deskflow Edges" "$info"
# Homebrew installs QtSvg outside the QtBase prefix. Provide a local rpath lookup.
mkdir lib
ln -s "$(brew --prefix qtsvg)/lib/QtSvg.framework" lib/QtSvg.framework
macdeployqt "$app" -executable="$app/Contents/MacOS/deskflow-core" \
  -libpath="$(brew --prefix qtsvg)/lib" -codesign=- >deploy.log 2>&1
unlink lib/QtSvg.framework
rmdir lib
if grep 'ERROR:' deploy.log; then exit 1; fi
codesign --force --deep -s - "$app"
codesign --verify --strict --deep "$app"
"$app/Contents/MacOS/deskflow-core" --version
mv "$app" "Deskflow Edges.app"
ditto -c -k --sequesterRsrc --keepParent "Deskflow Edges.app" Deskflow-Edges.zip
shasum -a 256 Deskflow-Edges.zip
